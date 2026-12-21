#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "profile.h"
#include "vpd.h"

using namespace cp;
namespace {
struct BancoStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool fail{false};
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    if (fail) return false;
    data[key] = value; return true;
  }
};
JsonDocument json(const std::string &body) {
  JsonDocument d; CHECK(!deserializeJson(d, body)); return d;
}
JsonDocument shortcut_state(const std::string &body) {
  auto state = json(body); JsonDocument result; result.set(state["shortcut"]); return result;
}
struct Banco {
  BancoStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)};
  uint32_t ms{1000};
  Banco() { m.begin(); }
  ApiResponse get(const std::string &path, const std::string &query = "") {
    return m.api("GET", "/cp/api/" + path, query, "", wall, ms);
  }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
  }
  void tick(uint32_t dt = 0) { ms += dt; wall = cptest::at_second(36000 + ms / 1000); m.tick(wall, ms); }
  // Una válvula de gas necesita un sensor de CO2 en la sala para armarse: va en el mismo equipo (p/co2).
  // El equipo publica el tope de CO2: sin ese ajuste no se confirma una válvula con rol co2 o co2_valvula.
  void ajuste_co2() { m.on_esphome_event("p", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, wall, ms); }
  void output(const std::string &role = "deshumidificador", const char *kind = "potencia") {
    CHECK_EQ(post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
    const bool valvula = role == "co2" || role == "co2_valvula";
    if (valvula) ajuste_co2();
    const std::string entidad = valvula ? "switch/Valvula CO2" : "switch/Salida";
    const std::string co2 = valvula ? R"(,{"entity":"sensor/CO2","key":"p/co2","role":""})" : "";
    CHECK_EQ(post("devices/confirm", "{\"id\":\"p\",\"kind\":\"" + std::string(kind) + "\",\"links\":[{\"entity\":\"" + entidad + "\",\"key\":\"p/out\",\"role\":\"" + role + "\",\"protection\":false}" + co2 + "]}").status, 200);
    m.take_outbox();
  }
  void shortcut_config(int minutes, const std::string &actions = R"([{"target":"co2","do":"off"}])") {
    CHECK_EQ(post("shortcuts", R"({"shortcuts":[{"id":"presencia","name":"Estoy en la sala","minutes":)" +
        std::to_string(minutes) + R"(,"actions":)" + actions + R"(}]})").status, 200);
  }
  ApiResponse start_shortcut(int minutes, const std::string &actions = R"([{"target":"co2","do":"off"}])") {
    shortcut_config(minutes, actions); return post("shortcut", R"({"id":"presencia"})");
  }
  // Un equipo de clima confirmado con temp y HR: los virtuales sólo aceptan puntos que existen.
  void clima(const std::string &id, const std::string &host) {
    CHECK_EQ(post("devices/add", "{\"id\":\"" + id + "\",\"driver\":\"esphome\",\"host\":\"" + host + "\"}").status, 200);
    CHECK_EQ(post("devices/confirm", "{\"id\":\"" + id + "\",\"kind\":\"clima\",\"links\":[{\"entity\":\"sensor/Temperatura\",\"key\":\"" + id + "/temp\",\"role\":\"\"},{\"entity\":\"sensor/Humedad\",\"key\":\"" + id + "/rh\",\"role\":\"\"}]}").status, 200);
    m.take_outbox();
  }
};
}

TEST_CASE("reasignar función desactiva reglas y tareas de ese borne incluso tras reiniciar") {
  Banco p;
  p.output("extractor");
  const std::string task = R"({"id":"ventilar","name":"Ventilar","path":"manual","body":{"output":"p/out","on":true,"minutes":3}})";
  CHECK_EQ(p.post("tasks", "{\"tasks\":[" + task + "]}").status, 200);
  CHECK_EQ(p.post("rules", R"({"rules":[{"id":"vieja","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"p/out","on":true,"minutes":3}]},{"id":"aviso","when":{"kind":"every","minutes":1},"do":[{"kind":"notify","text":"x"}]}]})").status, 200);
  auto result = p.post("devices/confirm", R"({"id":"p","links":[{"entity":"switch/Salida","key":"p/out","role":"","apagar_sin_dueno":false},{"entity":"switch/Salida 8","key":"p/ocho","role":"extractor"}]})");
  CHECK_EQ(result.status, 200);
  CHECK_EQ(json(result.body)["review"]["rules"].as<int>(), 1);
  CHECK_EQ(json(result.body)["review"]["tasks"].as<int>(), 1);
  Master reboot(&p.store, nullptr, nullptr);
  reboot.begin();
  const auto api = [&](const char *method, const std::string &path, const std::string &body = "") {
    return reboot.api(method, "/cp/api/" + path, "", body, p.wall, p.ms);
  };
  const auto rules = json(api("GET", "rules").body);
  CHECK(rules["rules"][0]["review"].as<bool>());
  CHECK(!rules["rules"][0]["enabled"].as<bool>());
  CHECK(rules["rules"][1]["enabled"].as<bool>());
  CHECK(json(api("GET", "tasks").body)["tasks"][0]["review"].as<bool>());
  CHECK_EQ(api("POST", "rules/enable", R"({"id":"vieja","on":true})").status, 409);
  CHECK_EQ(api("POST", "tasks/run", "{\"task\":" + task + "}").status, 409);
  CHECK_EQ(api("POST", "tasks", "{\"tasks\":[" + task + "]}").status, 200);
  CHECK_EQ(api("POST", "tasks/run", "{\"task\":" + task + "}").status, 409);
  reboot.tick(p.wall, p.ms);
  reboot.tick(p.wall, p.ms + 60001);
  for (const auto &r : reboot.take_outbox()) CHECK(r.output != "p/out" || !r.energizes);
}

TEST_CASE("reasignar función descarta órdenes pendientes y el atajo encuentra el borne nuevo") {
  Banco p;
  p.output("extractor");
  const std::string task = R"({"id":"ventilar","name":"Ventilar","path":"manual","body":{"output":"p/out","on":true,"minutes":3}})";
  CHECK_EQ(p.post("tasks", "{\"tasks\":[" + task + "]}").status, 200);
  CHECK_EQ(p.post("tasks/run", "{\"task\":" + task + "}").status, 200);
  p.tick();
  CHECK(p.m.room().arbiter().resolve("p/out").on);
  const char *move = R"({"id":"p","links":[{"entity":"switch/Salida","key":"p/out","role":"","apagar_sin_dueno":false},{"entity":"switch/Salida 8","key":"p/ocho","role":"extractor"}]})";
  p.store.fail = true;
  CHECK_EQ(p.post("devices/confirm", move).status, 500);
  CHECK(!json(p.get("tasks").body)["tasks"][0]["review"].as<bool>());
  // Quitar el equipo guarda antes el bloqueo de la tarea: si falla se deshace, y no dice «Aplicado».
  const auto quitar = p.post("devices/remove", R"({"id":"p"})");
  CHECK_EQ(quitar.status, 500);
  CHECK_EQ(json(quitar.body)["error"].as<std::string>(), "no se pudo guardar tasks");
  CHECK(p.m.registry().find("p") != nullptr);
  CHECK(!json(p.get("tasks").body)["tasks"][0]["review"].as<bool>());
  p.store.fail = false;
  CHECK_EQ(p.post("devices/confirm", move).status, 200);
  CHECK(!p.m.room().arbiter().resolve("p/out").on);
  p.tick(2000);
  for (const auto &request : p.m.take_outbox()) CHECK(request.output != "p/out" || !request.energizes);
  CHECK_EQ(p.start_shortcut(3, R"([{"target":"extractor","do":"on"}])").status, 200);
  bool new_borne_on = false;
  for (const auto &request : p.m.take_outbox()) {
    CHECK(request.output != "p/out" || !request.energizes);
    new_borne_on = new_borne_on || (request.output == "p/ocho" && request.energizes);
  }
  CHECK(new_borne_on);
}

TEST_CASE("reasignar un borne prendido manda OFF al borne viejo y la purga no descarta apagados") {
  Banco p;
  p.output("extractor");
  const std::string task = R"({"id":"ventilar","name":"Ventilar","path":"manual","body":{"output":"p/out","on":true,"minutes":3}})";
  CHECK_EQ(p.post("tasks", "{\"tasks\":[" + task + "]}").status, 200);
  CHECK_EQ(p.post("tasks/run", "{\"task\":" + task + "}").status, 200);
  p.tick();
  CHECK(p.m.room().output_sent_on("p/out"));
  // La clave p/out pasa a otra entidad: la vieja (switch/Salida) queda prendida si nadie la apaga.
  const char *move = R"({"id":"p","links":[{"entity":"switch/Salida","key":"p/otra","role":""},{"entity":"switch/Salida 8","key":"p/out","role":"extractor"}]})";
  CHECK_EQ(p.post("devices/confirm", move).status, 200);
  bool off_to_old = false;
  for (const auto &request : p.m.take_outbox()) {
    if (request.output != "p/out") continue;
    CHECK(!request.energizes);  // el ON pendiente se purgó; el OFF sobrevive
    off_to_old = off_to_old || request.path.find("turn_off") != std::string::npos;
  }
  CHECK(off_to_old);
}

TEST_CASE("VPD real y virtual llega a estado, grafico y CSV; vence con sus entradas") {
  Banco p; p.clima("a", "127.0.0.3");
  CHECK_EQ(p.post("virtuals", R"({"virtuals":[{"id":"clima","op":"average","points":["a"]}]})").status, 200);
  p.m.room().on_sensor("a/temp", 25, p.ms);
  p.m.room().on_sensor("a/rh", 60, p.ms);
  p.tick();
  float v = 0;
  CHECK(p.m.room().signals().get("a/vpd", p.ms, v));
  CHECK_NEAR(v, vpd_leaf_kpa(25, 60, 0), .001);
  CHECK(p.m.room().signals().get("clima/vpd", p.ms, v));
  auto state = json(p.get("state").body);
  bool found = false;
  for (JsonObject s : state["sensors"].as<JsonArray>()) if (s["key"] == "clima/vpd") found = s["value"].is<float>();
  CHECK(found);
  auto chart = json(p.get("data", "key=a/vpd").body);
  CHECK_EQ(chart["samples"].size(), 1U);
  bool logged = false;
  for (const auto &r : p.log.records) if (r.kind == LogKind::SENSOR && r.id == "a/vpd") logged = true;
  CHECK(logged);
  p.tick(180001);
  CHECK(!p.m.room().signals().get("a/vpd", p.ms, v));
  CHECK(!p.m.room().signals().get("clima/vpd", p.ms, v));
  CHECK_EQ(p.post("virtuals", R"({"virtuals":[]})").status, 200);
  state = json(p.get("state").body);
  for (JsonObject s : state["sensors"].as<JsonArray>()) CHECK(s["key"] != "clima/vpd");
}

TEST_CASE("humedad invalida y temperatura ausente no publican VPD valido") {
  Banco p;
  p.m.room().on_sensor("a/rh", 50, p.ms);
  p.tick();
  float v = 0;
  CHECK(!p.m.room().signals().get("a/vpd", p.ms, v));
  p.m.room().on_sensor("a/temp", 25, p.ms);
  p.m.room().on_sensor("a/rh", NAN, p.ms);
  p.tick();
  CHECK(!p.m.room().signals().get("a/vpd", p.ms, v));
}

TEST_CASE("inicio por fase, dias y semanas locales, programacion persistida y una sola vez") {
  Banco p;
  CHECK_EQ(p.post("phases", R"({"automatic":true})").status, 200);
  p.wall.day = days_from_civil(2026, 9, 14);
  CHECK_EQ(p.post("phases/activate", R"({"name":"flora","started_on":"2026-09-01"})").status, 200);
  p.wall.day = days_from_civil(2026, 9, 14);
  auto state = json(p.get("state").body);
  CHECK_EQ(state["phase_progress"]["day"].as<int>(), 14);
  CHECK_EQ(state["phase_progress"]["week"].as<int>(), 2);
  CHECK_EQ(p.post("phases/schedule", R"({"name":"secado","on":"2026-10-15"})").status, 200);
  Master reboot(&p.store, &p.log, nullptr); reboot.begin();
  auto phases = json(reboot.api("GET", "/cp/api/phases", "", "", p.wall, 0).body);
  CHECK(phases["scheduled"]["name"] == "secado");
  reboot.tick(cptest::no_time(), 1000);
  CHECK_EQ(reboot.room().phases().active().name, std::string("flora"));
  p.wall.day = days_from_civil(2026, 10, 16);
  reboot.tick(p.wall, 2000);
  CHECK_EQ(reboot.room().phases().active().name, std::string("secado"));
  phases = json(reboot.api("GET", "/cp/api/phases", "", "", p.wall, 2000).body);
  CHECK(phases["scheduled"].isNull());
  state = json(reboot.api("GET", "/cp/api/state", "", "", p.wall, 2000).body);
  CHECK_EQ(state["phase_progress"]["day"].as<int>(), 2);
  reboot.tick(p.wall, 3000);
  int events = 0;
  for (const auto &r : p.log.records) if (r.id == "fase" && r.value == "secado") events++;
  CHECK_EQ(events, 1);
}

TEST_CASE("fechas imposibles, futura al activar, fase desconocida y cancelar") {
  Banco p;
  p.wall.day = days_from_civil(2026, 9, 29);
  CHECK_EQ(p.post("phases/activate", R"({"name":"flora","started_on":"2026-02-30"})").status, 400);
  CHECK_EQ(p.post("phases/activate", R"({"name":"flora","started_on":"2027-01-01"})").status, 400);
  CHECK_EQ(p.post("phases/schedule", R"({"name":"nada","on":"2026-10-15"})").status, 404);
  CHECK_EQ(p.post("phases/schedule", R"({"name":"flora","on":"2026-09-29"})").status, 400);
  CHECK_EQ(p.post("phases/schedule", R"({"name":"flora","on":"2026-10-15"})").status, 200);
  CHECK_EQ(p.post("phases/schedule", R"({"scheduled":null})").status, 200);
  CHECK(json(p.get("phases").body)["scheduled"].isNull());
}

TEST_CASE("manual: cada pedido deja un evento «manual» aunque la salida ya estuviera así") {
  Banco p; p.output();
  const auto manuales = [&p]() {
    std::vector<LogRecord> out;
    for (const auto &rec : p.log.records) if (rec.kind == LogKind::EVENT && rec.id == "manual") out.push_back(rec);
    return out;
  };
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true,"minutes":30,"actor":"ana"})").status, 200); p.tick();
  p.m.room().on_device_state("p/out", true, p.wall, p.ms);
  // Ya prendida: no sale orden, pero el reclamo y su plazo tienen que quedar.
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 200); p.tick(1000);
  CHECK_EQ(p.post("manual/extend", R"({"key":"p/out","minutes":10})").status, 409);  // sin plazo: no hay temporizado
  CHECK_EQ(p.post("auto", R"({"output":"p/out"})").status, 200); p.tick(1000);
  CHECK_EQ(p.post("manual", R"({"output":"nada","on":true})").status, 404);  // rechazado: sin evento
  const auto ev = manuales();
  CHECK_EQ(ev.size(), 3U);
  if (ev.size() == 3) {
    CHECK_EQ(ev[0].cause, std::string("ana"));
    auto v = json(ev[0].value);
    CHECK_EQ(std::string(v["output"] | ""), std::string("p/out"));
    CHECK_EQ(std::string(v["op"] | ""), std::string("on"));
    CHECK_EQ(v["minutes"].as<int>(), 30);
    CHECK_EQ(ev[1].cause, std::string("web"));
    v = json(ev[1].value);
    CHECK(v["minutes"].isNull());
    CHECK_EQ(std::string(json(ev[2].value)["op"] | ""), std::string("auto"));
  }
}

TEST_CASE("acciones con causa, hora, conteos de flancos y filtros") {
  Banco p; p.output();
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 200); p.tick();
  // Reporte real y reafirmación no son otro encendido.
  p.m.room().on_device_state("p/out", true, p.wall, p.ms);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":false})").status, 200); p.tick(1000);
  // El actuador confirma el corte antes de aceptar otro encendido.
  p.m.room().on_device_state("p/out", false, p.wall, p.ms);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 200); p.tick(1000);
  auto res = p.get("history"); CHECK_EQ(res.status, 200);
  auto h = json(res.body);
  CHECK_EQ(h["actions"].size(), 3U);
  CHECK(h["actions"][0]["value"] == "on");
  CHECK(h["actions"][0]["cause"] == "manual");
  CHECK(h["actions"][0]["epoch"].is<int64_t>());
  CHECK_EQ(h["starts"]["p/out"].as<int>(), 2);
  h = json(p.get("history", "limit=1&key=p%2Fout").body);
  CHECK_EQ(h["actions"].size(), 1U);
  CHECK_EQ(h["starts"]["p/out"].as<int>(), 2); // cuenta toda la ventana, no sólo la página
  h = json(p.get("history", "key=otro").body); CHECK_EQ(h["actions"].size(), 0U);
  CHECK_EQ(p.get("history", "limit=0").status, 400);
  CHECK_EQ(p.get("history", "since=basura").status, 400);
}

TEST_CASE("sin SD, sin hora, fallos no son acciones y memoria acotada") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  auto get = [&]() { return m.api("GET", "/cp/api/history", "", "", cptest::no_time(), 0); };
  m.room().manual("no-existe/out", true, 0); m.tick(cptest::no_time(), 0);
  CHECK_EQ(get().status, 200); CHECK_EQ(json(get().body)["actions"].size(), 0U);
  Banco p; p.output(); p.wall = cptest::no_time();
  for (int i = 0; i < 300; i++) {
    p.m.room().manual("p/out", i % 2 == 0, p.ms);
    p.m.tick(p.wall, p.ms);
    // Actuador ideal: aplica la orden y reporta el estado, como room_sim/Sim.
    p.m.room().on_device_state("p/out", i % 2 == 0, p.wall, p.ms);
    p.ms++;
  }
  auto h = json(p.get("history", "limit=256").body);
  CHECK_EQ(h["actions"].size(), 256U);
  CHECK(h["actions"][0]["epoch"].isNull());
  CHECK_EQ(h["starts"]["p/out"].as<int>(), 128);
}

TEST_CASE("alerta activa por silencio y resolucion al volver, historial acotado") {
  Banco p; p.output();
  p.m.on_esphome_event("p", SseEvent{"ping", "", ""}, p.wall, p.ms);
  p.tick(300000);
  auto res = p.get("alerts"); CHECK_EQ(res.status, 200);
  auto a = json(res.body);
  bool silent = false;
  for (JsonObject x : a["active"].as<JsonArray>()) if (x["key"] == "sin-senal:p") silent = true;
  CHECK(silent);
  p.m.on_esphome_event("p", SseEvent{"ping", "", ""}, p.wall, p.ms);
  a = json(p.get("alerts").body);
  for (JsonObject x : a["active"].as<JsonArray>()) CHECK(x["key"] != "sin-senal:p");
  CHECK(a["history"].size() >= 2);
  CHECK(a["history"][0]["active"] == false);
  for (int i = 0; i < 150; i++) p.m.room().alerts().raise("test" + std::to_string(i), "aviso", p.ms++);
  a = json(p.get("alerts").body); CHECK_EQ(a["history"].size(), 128U);
}

TEST_CASE("manual mas de 12 horas avisa y se resuelve al soltar") {
  Banco p; p.output();
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":false})").status, 200);
  p.tick(); p.tick(43200000);
  auto a = json(p.get("alerts").body);
  for (JsonObject x : a["active"].as<JsonArray>()) CHECK(x["key"] != "manual-largo:p/out");
  p.tick(1000); a = json(p.get("alerts").body);
  bool manual = false;
  for (JsonObject x : a["active"].as<JsonArray>()) if (x["key"] == "manual-largo:p/out") manual = true;
  CHECK(manual);
  CHECK_EQ(p.post("auto", R"({"output":"p/out"})").status, 200); p.tick(1000);
  a = json(p.get("alerts").body);
  for (JsonObject x : a["active"].as<JsonArray>()) CHECK(x["key"] != "manual-largo:p/out");
}

TEST_CASE("RSSI SSE se engancha solo, ultimo contacto e IP, sin dato al vencer o reiniciar") {
  Banco p; p.output();
  auto d = json(p.get("devices").body);
  CHECK(d["devices"][0]["last_seen_epoch"].isNull());
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/WiFi senal","value":-67})", ""}, p.wall, p.ms);
  d = json(p.get("devices").body);
  CHECK(d["devices"][0]["ip"] == "127.0.0.1");
  CHECK_EQ(d["devices"][0]["rssi_dbm"].as<int>(), -67);
  CHECK_EQ(d["devices"][0]["last_seen_age_s"].as<int>(), 0);
  CHECK_EQ(d["devices"][0]["last_seen_epoch"].as<int64_t>(), p.wall.epoch_s);
  float v = 0;
  CHECK(p.m.room().signals().get("p/rssi", p.ms, v)); CHECK_NEAR(v, -67, .01);
  const auto count = p.m.registry().find("p")->links.size();
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/WiFi senal","value":-66})", ""}, p.wall, p.ms);
  CHECK_EQ(p.m.registry().find("p")->links.size(), count);
  p.tick(180001);
  d = json(p.get("devices").body); CHECK(d["devices"][0]["rssi_dbm"].isNull());
  Master reboot(&p.store, nullptr, nullptr); reboot.begin();
  d = json(reboot.api("GET", "/cp/api/devices", "", "", p.wall, 0).body);
  CHECK(d["devices"][0]["rssi_dbm"].isNull());
  CHECK(d["devices"][0]["last_seen_epoch"].isNull());
  CHECK_EQ(reboot.registry().find("p")->links.size(), count);
}

TEST_CASE("equipo nuevo muestra RSSI pero no publica sensores a la sala") {
  Banco p;
  p.m.on_discovered(DriverKind::ESPHOME, "127.0.0.2", "nuevo", false, p.ms);
  p.m.on_esphome_event("nuevo", SseEvent{"state", R"({"id":"sensor/WiFi senal","value":-80})", ""}, p.wall, p.ms);
  auto d = json(p.get("devices").body);
  CHECK_EQ(d["devices"][0]["rssi_dbm"].as<int>(), -80);
  float v = 0; CHECK(!p.m.room().signals().get("nuevo/rssi", p.ms, v));
}

TEST_CASE("Salida del aire y Prendido se enganchan solos y llegan al CSV como el RSSI") {
  Banco p; p.output();
  const auto count = p.m.registry().find("p")->links.size();
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":24.5})", ""}, p.wall, p.ms);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Prendido","value":120})", ""}, p.wall, p.ms);
  float v = 0;
  CHECK(p.m.room().signals().get("p/salida_aire", p.ms, v)); CHECK_NEAR(v, 24.5, .01);
  CHECK(p.m.room().signals().get("p/uptime", p.ms, v)); CHECK_NEAR(v, 120, .01);
  CHECK_EQ(p.m.registry().find("p")->links.size(), count + 2);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":25})", ""}, p.wall, p.ms);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Prendido","value":180})", ""}, p.wall, p.ms);
  CHECK_EQ(p.m.registry().find("p")->links.size(), count + 2);  // no se repite el enlace
  p.tick(61000);
  bool salida = false, uptime = false;
  for (const auto &r : p.log.records) {
    if (r.kind == LogKind::SENSOR && r.id == "p/salida_aire") salida = true;
    if (r.kind == LogKind::SENSOR && r.id == "p/uptime") uptime = true;
  }
  CHECK(salida);
  CHECK(uptime);
  CHECK(p.m.take_outbox().empty());  // registrar no manda nada a los nodos
}

TEST_CASE("Salida del aire: sin sonda o con el valor de arranque no se engancha; equipo nuevo no publica") {
  Banco p; p.output();
  const auto count = p.m.registry().find("p")->links.size();
  float v = 0;
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","state":"NA","value":null})", ""}, p.wall, p.ms);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":85})", ""}, p.wall, p.ms);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":-127})", ""}, p.wall, p.ms);
  CHECK_EQ(p.m.registry().find("p")->links.size(), count);
  CHECK(!p.m.room().signals().get("p/salida_aire", p.ms, v));
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":24.5})", ""}, p.wall, p.ms);
  CHECK(p.m.room().signals().get("p/salida_aire", p.ms, v)); CHECK_NEAR(v, 24.5, .01);
  p.m.on_esphome_event("p", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":85})", ""}, p.wall, p.ms);
  CHECK(!p.m.room().signals().get("p/salida_aire", p.ms, v));  // el 85 de arranque queda como sin dato
  p.m.on_discovered(DriverKind::ESPHOME, "127.0.0.2", "nuevo", false, p.ms);
  p.m.on_esphome_event("nuevo", SseEvent{"state", R"({"id":"sensor/Salida del aire","value":20})", ""}, p.wall, p.ms);
  p.m.on_esphome_event("nuevo", SseEvent{"state", R"({"id":"sensor/Prendido","value":60})", ""}, p.wall, p.ms);
  CHECK(!p.m.room().signals().get("nuevo/salida_aire", p.ms, v));
  CHECK(!p.m.room().signals().get("nuevo/uptime", p.ms, v));
}

TEST_CASE("respaldo completo ida y vuelta, reinicio y edicion posterior persistida") {
  Banco source; source.output(); source.wall.day = days_from_civil(2026, 9, 29);
  CHECK_EQ(source.post("phases/activate", R"({"name":"flora","started_on":"2026-09-01"})").status, 200);
  CHECK_EQ(source.post("phases/schedule", R"({"name":"secado","on":"2026-10-15"})").status, 200);
  source.clima("c", "127.0.0.3");
  CHECK_EQ(source.post("virtuals", R"({"virtuals":[{"id":"clima","op":"average","points":["c"]}]})").status, 200);
  CHECK_EQ(source.post("controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status, 200);
  CHECK_EQ(source.post("rules", R"({"rules":[{"id":"ventilar","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"p/out","on":false}]}]})").status, 200);
  auto backup = source.get("backup"); CHECK_EQ(backup.status, 200);
  auto b = json(backup.body); CHECK_EQ(b["version"].as<int>(), 1);
  Banco target;
  CHECK_EQ(target.post("backup", backup.body).status, 200);
  CHECK_EQ(target.get("backup").body, backup.body);
  Master reboot(&target.store, nullptr, nullptr); reboot.begin();
  CHECK_EQ(reboot.api("GET", "/cp/api/backup", "", "", target.wall, 0).body, backup.body);
  CHECK_EQ(target.post("rules", R"({"rules":[]})").status, 200);
  Master next(&target.store, nullptr, nullptr); next.begin();
  CHECK_EQ(json(next.api("GET", "/cp/api/rules", "", "", target.wall, 0).body)["rules"].size(), 0U);
}

TEST_CASE("validacion completa antes de tocar memoria o disco, y fallo de Store") {
  Banco p; p.output();
  auto before = p.get("backup").body;
  auto b = json(before);
  b["version"] = 999;
  std::string bad; serializeJson(b, bad);
  CHECK_EQ(p.post("backup", bad).status, 400);
  b = json(before); b["config"]["devices"]["devices"][0]["id"] = "";
  bad.clear(); serializeJson(b, bad); CHECK_EQ(p.post("backup", bad).status, 400);
  b = json(before); b["config"].remove("virtuals");
  bad.clear(); serializeJson(b, bad); CHECK_EQ(p.post("backup", bad).status, 400);
  CHECK_EQ(p.get("backup").body, before);
  auto disk = p.store.data; p.store.fail = true;
  CHECK_EQ(p.post("backup", before).status, 503);
  CHECK(p.store.data == disk); CHECK_EQ(p.get("backup").body, before);
}

TEST_CASE("atajo cierra CO2 incluso con on pendiente, persiste y reinicia sin reloj") {
  Banco p; p.output("co2");
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true,"minutes":5})").status, 200); p.tick();
  const int64_t until = p.wall.epoch_s + 120;
  CHECK_EQ(p.start_shortcut(2).status, 200);
  auto active = shortcut_state(p.get("state").body);
  CHECK(active["active"] == true); CHECK_EQ(active["until_epoch"].as<int64_t>(), until);
  CHECK(p.store.data.count("shortcut") == 1);
  bool off = false;
  for (const auto &r : p.m.take_outbox()) {
    CHECK(r.path.find("turn_on") == std::string::npos);
    if (r.path.find("turn_off") != std::string::npos) off = true;
  }
  CHECK(off);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 409);
  Master reboot(&p.store, nullptr, nullptr); reboot.begin();
  reboot.tick(cptest::no_time(), 0);
  active = shortcut_state(reboot.api("GET", "/cp/api/state", "", "", cptest::no_time(), 0).body);
  // Tras reboot sin hora real se conserva la pausa, pero el reloj anterior no permite conocer el restante.
  CHECK(active["active"] == true); CHECK(active["remaining_s"].isNull());
  for (const auto &r : reboot.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
  p.wall.epoch_s = until - 1; reboot.tick(p.wall, 1000);
  CHECK(shortcut_state(reboot.api("GET", "/cp/api/state", "", "", p.wall, 1000).body)["active"] == true);
  p.wall.epoch_s = until; reboot.tick(p.wall, 2000);
  CHECK(shortcut_state(reboot.api("GET", "/cp/api/state", "", "", p.wall, 2000).body)["active"] == false);
  for (const auto &r : reboot.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
}

TEST_CASE("manual y regla no saltean la pausa, no se restaura el on anterior al vencer") {
  Banco p; p.output("co2");
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true,"minutes":5})").status, 200); p.tick();
  CHECK_EQ(p.start_shortcut(1).status, 200); p.m.take_outbox();
  CHECK_EQ(p.post("rules", R"({"rules":[{"id":"gas","when":{"kind":"every","minutes":0.1},"do":[{"kind":"switch","output":"p/out","on":true,"minutes":1}]}]})").status, 200);
  p.m.room().manual("p/out", true, p.ms); p.tick(10000);
  for (const auto &r : p.m.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
  CHECK_EQ(p.post("rules", R"({"rules":[]})").status, 200);
  p.tick(50000);
  for (const auto &r : p.m.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
  CHECK(shortcut_state(p.get("state").body)["active"] == false);
}

TEST_CASE("control CO2 no abre en pausa y retoma automatizacion despues, sin offset de aire") {
  Banco p; p.output("co2");
  p.ajuste_co2();
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"sensor/CO2","key":"p/co2","role":""},{"entity":"switch/Valvula CO2","key":"p/out","role":"co2"},{"entity":"switch/Luz","key":"p/luz","role":"luz"},{"entity":"switch/Extractor","key":"p/extractor","role":"extractor"}]})").status, 200);
  CHECK_EQ(p.post("controllers", R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,"outputs":[{"role":"co2","direction":"raises"}],"pulse_s":5,"wait_s":5}]})").status, 200);
  // Permisos fisicos del gas: luz observada ON y extractor observado OFF, ambos frescos.
  p.m.room().on_device_state("p/luz", true, p.wall, p.ms);
  p.m.room().on_device_state("p/extractor", false, p.wall, p.ms);
  p.m.room().on_sensor("p/co2", 400, p.ms); p.tick();
  bool opened = false;
  for (const auto &r : p.m.take_outbox())
    if (r.output == "p/out" && r.path.find("turn_on") != std::string::npos) opened = true;
  CHECK(opened);
  p.m.room().on_device_state("p/out", true, p.wall, p.ms);
  CHECK_EQ(p.start_shortcut(1).status, 200);
  bool closed = false;
  for (const auto &r : p.m.take_outbox()) {
    CHECK(r.path.find("turn_on") == std::string::npos);
    if (r.output == "p/out" && r.path.find("turn_off") != std::string::npos) closed = true;
  }
  CHECK(closed);
  // El equipo aplica el OFF de la pausa; sin esta observacion sigue el corte pendiente.
  p.m.room().on_device_state("p/out", false, p.wall, p.ms);
  for (int i = 0; i < 5; i++) {
    p.tick(10000);
    for (const auto &r : p.m.take_outbox()) CHECK(r.path.find("turn_on") == std::string::npos);
  }
  bool on = false;
  for (int i = 0; i < 3; i++) {
    p.m.room().on_sensor("p/co2", 400, p.ms); p.tick(10000);
    for (const auto &r : p.m.take_outbox()) if (r.path.find("turn_on") != std::string::npos) on = true;
  }
  CHECK(on);
}

TEST_CASE("iniciar valida id y hora real; persistencia fallida inhibe CO2 y respaldo no cancela") {
  Banco p; p.output("co2"); p.shortcut_config(5);
  for (const auto &body : {"{}", R"({"id":""})", R"({"id":true})", R"({"id":5})"})
    CHECK_EQ(p.post("shortcut", body).status, 400);
  CHECK_EQ(p.post("shortcut", R"({"id":"inexistente"})").status, 404);
  p.wall = cptest::no_time(); CHECK_EQ(p.post("shortcut", R"({"id":"presencia"})").status, 409);
  p.wall = cptest::at(10, 0); p.store.fail = true;
  CHECK_EQ(p.post("shortcut", R"({"id":"presencia"})").status, 503);
  CHECK(shortcut_state(p.get("state").body)["active"] == true);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 409);
  p.store.fail = false; CHECK_EQ(p.post("shortcut", R"({"id":"presencia"})").status, 200);
  auto backup = p.get("backup").body;
  CHECK_EQ(p.post("backup", backup).status, 200);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 409);
  Master reboot(&p.store, nullptr, nullptr); reboot.begin();
  CHECK(shortcut_state(reboot.api("GET", "/cp/api/state", "", "", p.wall, 0).body)["active"] == true);
}

TEST_CASE("shortcuts valida minutos, destinos y acciones sin permitir prender CO2 ni riego") {
  Banco p;
  const std::string before = p.get("shortcuts").body;
  for (const auto &body : {
      R"({})", R"({"shortcuts":{}})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":0,"actions":[]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1441,"actions":[]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1.5,"actions":[]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":true,"actions":[]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":"5","actions":[]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[{"target":"co2","do":"on"}]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[{"target":"riego","do":"on"}]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[{"target":"luz","do":"on"}]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[{"target":"aire","do":"off"}]}]})",
      R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[{"target":"extractor","do":"level","percent":10}]}]})"}) {
    CHECK_EQ(p.post("shortcuts", body).status, 400);
    CHECK_EQ(p.get("shortcuts").body, before);
  }
  CHECK_EQ(p.post("shortcuts", R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[]},{"id":"b","name":"B","minutes":1,"actions":[]},{"id":"c","name":"C","minutes":1,"actions":[]},{"id":"d","name":"D","minutes":1,"actions":[]},{"id":"e","name":"E","minutes":1,"actions":[]}]})").status,400);
  CHECK_EQ(p.post("shortcuts", R"({"shortcuts":[{"id":"a","name":"A","minutes":1,"actions":[]},{"id":"a","name":"B","minutes":1,"actions":[]}]})").status,400);
  CHECK_EQ(p.post("shortcuts", R"({"shortcuts":[]})").status,200);
  CHECK_EQ(json(p.get("shortcuts").body)["shortcuts"].size(),0U);
  Master reboot(&p.store, nullptr, nullptr); reboot.begin();
  CHECK_EQ(json(reboot.api("GET", "/cp/api/shortcuts", "", "", p.wall, 0).body)["shortcuts"].size(),0U);
}

TEST_CASE("level sin luz o con luz no regulable se guarda, restaura y no manda DIM") {
  for (const bool switch_light : {false, true}) {
    Banco p;
    if (switch_light) p.output("luz");
    p.shortcut_config(5, R"([{"target":"luz","do":"level","percent":10}])");
    const std::string definitions = p.get("shortcuts").body;
    const auto backup = p.get("backup");
    CHECK_EQ(backup.status, 200);
    Banco restored;
    CHECK_EQ(restored.post("backup", backup.body).status, 200);
    CHECK_EQ(restored.get("backup").body, backup.body);
    CHECK_EQ(restored.get("shortcuts").body, definitions);
    Master reboot(&restored.store, nullptr, nullptr); reboot.begin();
    CHECK_EQ(reboot.api("GET", "/cp/api/shortcuts", "", "", p.wall, p.ms).body, definitions);
    CHECK_EQ(json(reboot.api("GET", "/cp/api/state", "", "", p.wall, p.ms).body)["config_errors"].size(), 0U);
    // Sin luz el atajo se activa y esa acción no hace nada; con luz de relé no se activa: «nivel» necesita una luz regulable.
    CHECK_EQ(reboot.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", p.wall, p.ms).status, switch_light ? 400 : 200);
    reboot.take_outbox();
    if (switch_light) reboot.room().on_device_state("p/out", true, p.wall, p.ms);
    reboot.tick(p.wall, p.ms + 1000);
    for (const auto &request : reboot.take_outbox()) CHECK(request.command.kind != CommandKind::DIM);
    CHECK_EQ(reboot.api("POST", "/cp/api/shortcut/stop", "", "{}", p.wall, p.ms + 2000).status, 200);
    for (const auto &request : reboot.take_outbox()) CHECK(request.command.kind != CommandKind::DIM);
  }
}

TEST_CASE("quitar la luz no invalida respaldo ni arranque por secciones o bundle") {
  for (const bool bundle : {false, true}) {
    Banco p; p.output("luz");
    CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Luz","key":"p/luz","role":"luz"}]})").status, 200);
    p.shortcut_config(5, R"([{"target":"luz","do":"level","percent":10}])");
    const std::string definitions = p.get("shortcuts").body;
    if (bundle) CHECK_EQ(p.post("backup", p.get("backup").body).status, 200);
    CHECK_EQ(p.post("devices/remove", R"({"id":"p"})").status, 200);
    CHECK_EQ(p.store.data.count("config") != 0, bundle);
    const auto after_remove = p.get("backup");
    CHECK_EQ(after_remove.status, 200);
    auto saved = json(after_remove.body);
    CHECK_EQ(saved["config"]["devices"]["devices"].size(), 0U);
    CHECK_EQ(saved["config"]["shortcuts"]["shortcuts"][0]["actions"][0]["percent"].as<int>(), 10);
    // Reiniciar antes de restaurar distingue el camino de secciones del bundle.
    Master reboot(&p.store, nullptr, nullptr); reboot.begin();
    CHECK_EQ(reboot.api("GET", "/cp/api/backup", "", "", p.wall, p.ms).body, after_remove.body);
    CHECK_EQ(reboot.api("GET", "/cp/api/shortcuts", "", "", p.wall, p.ms).body, definitions);
    CHECK_EQ(json(reboot.api("GET", "/cp/api/state", "", "", p.wall, p.ms).body)["config_errors"].size(), 0U);
    CHECK_EQ(reboot.api("POST", "/cp/api/backup", "", after_remove.body, p.wall, p.ms).status, 200);
    Master restored(&p.store, nullptr, nullptr); restored.begin();
    CHECK_EQ(restored.api("GET", "/cp/api/backup", "", "", p.wall, p.ms).body, after_remove.body);
    CHECK_EQ(json(restored.api("GET", "/cp/api/state", "", "", p.wall, p.ms).body)["config_errors"].size(), 0U);
  }
}

TEST_CASE("manual con level en switch envia SWITCH y no reintenta DIM") {
  Banco p; p.output();
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true,"level":50})").status, 200);
  bool switched_on = false;
  for (int tick = 0; tick < 5; ++tick) {
    p.tick(1000);
    for (const auto &request : p.m.take_outbox()) if (request.output == "p/out") {
      CHECK(request.command.kind == CommandKind::SWITCH);
      if (request.command.kind == CommandKind::SWITCH && request.command.on) switched_on = true;
    }
    p.m.room().on_device_state("p/out", true, p.wall, p.ms);
  }
  CHECK(switched_on);
  Command last; CHECK(p.m.room().sent_command("p/out", last));
  CHECK(last.kind == CommandKind::SWITCH); CHECK(last.on);
  for (const auto &record : p.log.records) CHECK(record.value.find("orden no enviada") == std::string::npos);
}

TEST_CASE("Stop persiste sin hora, otro atajo reemplaza y el mismo id arranca de cero") {
  Banco p;
  // Sin salidas GET no lista las plantillas de fábrica: las definiciones se leen del respaldo.
  CHECK_EQ(json(p.get("shortcuts").body)["shortcuts"].size(),0U);
  auto full=json(p.get("backup").body);
  JsonDocument defaults;defaults.set(full["config"]["shortcuts"]);
  CHECK_EQ(defaults["shortcuts"].size(),2U);
  CHECK_EQ(defaults["shortcuts"][0]["id"].as<std::string>(),std::string("presencia"));
  CHECK_EQ(defaults["shortcuts"][0]["minutes"].as<int>(),15);
  CHECK_EQ(defaults["shortcuts"][1]["id"].as<std::string>(),std::string("fumigar"));
  CHECK_EQ(defaults["shortcuts"][1]["minutes"].as<int>(),30);
  CHECK_EQ(defaults["shortcuts"][1]["actions"].size(),4U);
  CHECK_EQ(p.post("shortcut",R"({"id":"presencia"})").status,200);
  const auto first_until=shortcut_state(p.get("state").body)["until_epoch"].as<int64_t>();
  p.tick(30000);
  CHECK_EQ(p.post("shortcut",R"({"id":"presencia"})").status,200);
  auto current=shortcut_state(p.get("state").body);
  CHECK(current["until_epoch"].as<int64_t>()>first_until);
  CHECK_EQ(current["remaining_s"].as<int>(),900);
  CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[{"id":"presencia","name":"Estoy en la sala","minutes":1,"actions":[{"target":"co2","do":"off"}]},{"id":"fumigar","name":"Fumigar","minutes":30,"actions":[{"target":"luz","do":"off"}]}]})").status,200);
  CHECK_EQ(p.post("shortcut",R"({"id":"presencia"})").status,200);
  current=shortcut_state(p.get("state").body);
  CHECK_EQ(current["remaining_s"].as<int>(),60);
  CHECK(current["until_epoch"].as<int64_t>()<first_until);
  CHECK_EQ(p.post("shortcut",R"({"id":"fumigar"})").status,200);
  current=shortcut_state(p.get("state").body);
  CHECK_EQ(current["id"].as<std::string>(),std::string("fumigar"));
  CHECK_EQ(current["remaining_s"].as<int>(),1800);
  p.wall=cptest::no_time(); CHECK_EQ(p.post("shortcut/stop","{}").status,200);
  CHECK(shortcut_state(p.get("state").body)["active"]==false);
  CHECK_EQ(p.post("shortcut/stop","{}").status,200);
  Master reboot(&p.store,nullptr,nullptr); reboot.begin();
  CHECK(shortcut_state(reboot.api("GET","/cp/api/state","","",p.wall,0).body)["active"]==false);
  p.wall=cptest::at(10,1);
  CHECK_EQ(p.post("shortcut",R"({"id":"fumigar"})").status,200);
  CHECK_EQ(shortcut_state(p.get("state").body)["remaining_s"].as<int>(),1800);
  const auto state=json(p.get("state").body); CHECK(state["presence"].isNull());
  CHECK_EQ(p.post("presence",R"({"minutes":5})").status,404);
}

TEST_CASE("editar o restaurar shortcuts no cambia la copia activa y el respaldo incluye config") {
  Banco p; p.output("co2");
  CHECK_EQ(p.post("shortcut",R"({"id":"fumigar"})").status,200);
  auto before=shortcut_state(p.get("state").body);
  CHECK_EQ(before["name"].as<std::string>(),std::string("Fumigar"));
  CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[]})").status,200);
  const auto backup_body=p.get("backup").body;
  auto backup=json(backup_body);
  CHECK_EQ(p.post("backup",backup_body).status,200);
  // Vaciar la lista visible borra «Estoy en la sala» (hay CO2); «Fumigar» sigue oculta (faltan sus otras salidas) y se conserva.
  CHECK_EQ(backup["config"]["shortcuts"]["shortcuts"].size(),1U);
  CHECK_EQ(backup["config"]["shortcuts"]["shortcuts"][0]["id"].as<std::string>(),std::string("fumigar"));
  CHECK(backup["config"]["shortcut"].isNull());
  auto current=shortcut_state(p.get("state").body);
  CHECK(current["active"]==true); CHECK_EQ(current["actions"].size(),4U);
  CHECK_EQ(current["until_epoch"].as<int64_t>(),before["until_epoch"].as<int64_t>());
  Master reboot(&p.store,nullptr,nullptr); reboot.begin();
  current=shortcut_state(reboot.api("GET","/cp/api/state","","",cptest::no_time(),0).body);
  CHECK(current["active"]==true); CHECK_EQ(current["id"].as<std::string>(),std::string("fumigar"));
  CHECK_EQ(current["actions"].size(),4U);
  CHECK_EQ(reboot.api("POST","/cp/api/manual","",R"({"output":"p/out","on":true})",p.wall,0).status,409);
  CHECK_EQ(reboot.api("POST","/cp/api/shortcut/stop","","{}",cptest::no_time(),0).status,200);
}

TEST_CASE("fumigar vence y ventilador y luz vuelven con su automatizacion") {
  Banco p; p.output("ventilador");
  CHECK_EQ(p.post("devices/confirm",R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Ventilador","key":"p/fan","role":"ventilador"},{"entity":"switch/Luz","key":"p/luz","role":"luz"}]})").status,200);
  p.tick(); p.m.take_outbox();
  p.m.room().on_device_state("p/fan",true,p.wall,p.ms);
  p.m.room().on_device_state("p/luz",true,p.wall,p.ms);
  CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":1,"actions":[{"target":"co2","do":"off"},{"target":"extractor","do":"off"},{"target":"ventilador","do":"off"},{"target":"luz","do":"off"}]}]})").status,200);
  CHECK_EQ(p.post("shortcut",R"({"id":"fumigar"})").status,200);
  bool fan_off=false,light_off=false;
  for(const auto &r:p.m.take_outbox()) {
    if(r.output=="p/fan") {CHECK(!r.energizes);fan_off=true;}
    if(r.output=="p/luz") {CHECK(!r.energizes);light_off=true;}
  }
  CHECK(fan_off); CHECK(light_off);
  p.m.room().on_device_state("p/fan",false,p.wall,p.ms);
  p.m.room().on_device_state("p/luz",false,p.wall,p.ms);
  p.tick(60000);
  bool fan_on=false,light_on=false;
  for(const auto &r:p.m.take_outbox()) {
    if(r.output=="p/fan" && r.energizes) fan_on=true;
    if(r.output=="p/luz" && r.energizes) light_on=true;
  }
  CHECK(fan_on); CHECK(light_on);
  CHECK(shortcut_state(p.get("state").body)["active"]==false);
}

TEST_CASE("luz level valida percent y restaura su nivel normal incluso tras reiniciar") {
  Banco p; p.output("luz");
  CHECK_EQ(p.post("devices/confirm",R"({"id":"p","kind":"potencia","links":[{"entity":"light/Lampara","key":"p/luz","role":"luz"}]})").status,200);
  for(const auto &percent:{"0","101","true","1.5","\"10\"","null"}) {
    const std::string body=R"({"shortcuts":[{"id":"bajar","name":"Bajar luz","minutes":1,"actions":[{"target":"luz","do":"level","percent":)"+std::string(percent)+R"(}]}]})";
    CHECK_EQ(p.post("shortcuts",body).status,400);
  }
  CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[{"id":"bajar","name":"Bajar luz","minutes":1,"actions":[{"target":"luz","do":"level","percent":10}]}]})").status,200);
  OutputReport report; report.has_on=true;report.on=true;report.has_level=true;report.level=70;
  p.m.room().on_device_report("p/luz",report,p.wall,p.ms);
  p.tick();p.m.take_outbox();
  CHECK_EQ(p.post("shortcut",R"({"id":"bajar"})").status,200);
  bool dimmed=false;
  for(const auto &r:p.m.take_outbox()) if(r.output=="p/luz" && r.command.kind==CommandKind::DIM) {
    CHECK_NEAR(r.command.level_pct,10,.01); dimmed=true;
  }
  CHECK(dimmed);
  Master reboot(&p.store,nullptr,nullptr);reboot.begin();
  CHECK(shortcut_state(reboot.api("GET","/cp/api/state","","",cptest::no_time(),0).body)["remaining_s"].isNull());
  reboot.room().on_device_state("p/luz",true,cptest::at(10,0),0);
  reboot.take_outbox();
  CHECK_EQ(reboot.api("POST","/cp/api/shortcut/stop","","{}",cptest::at(10,0),1000).status,200);
  bool restored=false;
  for(const auto &r:reboot.take_outbox()) if(r.output=="p/luz" && r.command.kind==CommandKind::DIM) {
    CHECK_NEAR(r.command.level_pct,70,.01);restored=true;
  }
  CHECK(restored);
}

TEST_CASE("level manual invalido no corrompe el atajo persistido y el nivel valido queda normal") {
  Banco p;p.output("luz");
  CHECK_EQ(p.post("devices/confirm",R"({"id":"p","kind":"potencia","links":[{"entity":"light/Lampara","key":"p/luz","role":"luz"}]})").status,200);
  p.shortcut_config(1,R"([{"target":"luz","do":"level","percent":10}])");
  p.m.room().on_device_state("p/luz",true,p.wall,p.ms);p.tick();p.m.take_outbox();
  CHECK_EQ(p.post("shortcut",R"({"id":"presencia"})").status,200);
  const auto saved=p.store.data["shortcut"];
  for(const auto &level:{"200","-1","true","\"65\""}) {
    const std::string body=R"({"output":"p/luz","on":true,"minutes":1,"level":)"+std::string(level)+"}";
    CHECK_EQ(p.post("manual",body).status,400);
    CHECK_EQ(p.store.data["shortcut"],saved);
  }
  Master invalid_reboot(&p.store,nullptr,nullptr);invalid_reboot.begin();
  auto active=shortcut_state(invalid_reboot.api("GET","/cp/api/state","","",cptest::no_time(),0).body);
  CHECK(active["active"]==true);CHECK_EQ(active["id"].as<std::string>(),std::string("presencia"));
  CHECK_EQ(active["actions"][0]["percent"].as<int>(),10);
  CHECK_EQ(p.post("manual",R"({"output":"p/luz","on":true,"minutes":1,"level":65})").status,200);
  Master valid_reboot(&p.store,nullptr,nullptr);valid_reboot.begin();
  valid_reboot.room().on_device_state("p/luz",true,cptest::at(10,0),0);
  CHECK_EQ(valid_reboot.api("POST","/cp/api/shortcut/stop","","{}",cptest::at(10,0),1000).status,200);
  bool restored=false;
  for(const auto &r:valid_reboot.take_outbox()) if(r.output=="p/luz" && r.command.kind==CommandKind::DIM) {
    CHECK_NEAR(r.command.level_pct,65,.01);restored=true;
  }
  CHECK(restored);
}

TEST_CASE("Stop y reemplazo retiran del outbox el ON reafirmado del atajo anterior") {
  for(const bool stop:{true,false}) {
    Banco p;p.output("extractor");
    CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[{"id":"aire","name":"Aire","minutes":1,"actions":[{"target":"extractor","do":"on"}]},{"id":"cerrar","name":"Cerrar","minutes":1,"actions":[{"target":"extractor","do":"off"}]}]})").status,200);
    CHECK_EQ(p.post("shortcut",R"({"id":"aire"})").status,200);p.m.take_outbox();
    p.m.room().on_device_state("p/out",false,p.wall,p.ms);
    p.tick();p.tick(5000);
    Command last;CHECK(p.m.room().sent_command("p/out",last));
    CHECK_EQ(last.cause,std::string("reafirma atajo:aire"));CHECK(last.on);
    CHECK_EQ(p.post(stop?"shortcut/stop":"shortcut",stop?"{}":R"({"id":"cerrar"})").status,200);
    bool off=false;
    for(const auto &r:p.m.take_outbox()) if(r.output=="p/out") {
      CHECK(!r.energizes);
      if(r.purpose==HttpRequest::Purpose::COMMAND && r.command.kind==CommandKind::SWITCH && !r.command.on) off=true;
    }
    CHECK(off);
  }
}

TEST_CASE("migra presencia de disco al unico atajo y Stop fallido solo termina en RAM") {
  Banco p;p.output("co2");
  p.store.data["presence"]=R"({"until_epoch":)"+std::to_string(p.wall.epoch_s+300)+R"(,"pause_extractors":true,"pause_irrigation":true})";
  Master reboot(&p.store,nullptr,nullptr);reboot.begin();
  auto active=shortcut_state(reboot.api("GET","/cp/api/state","","",cptest::no_time(),0).body);
  CHECK(active["active"]==true);CHECK_EQ(active["actions"].size(),3U);
  CHECK(p.store.data.count("shortcut")==1);
  CHECK_EQ(reboot.api("POST","/cp/api/manual","",R"({"output":"p/out","on":true})",p.wall,0).status,409);
  CHECK_EQ(reboot.api("GET","/cp/api/presence","","",p.wall,0).status,404);
  p.store.fail=true;
  CHECK_EQ(reboot.api("POST","/cp/api/shortcut/stop","","{}",cptest::no_time(),0).status,503);
  CHECK(shortcut_state(reboot.api("GET","/cp/api/state","","",cptest::no_time(),0).body)["active"]==false);
  p.store.fail=false;
  CHECK_EQ(reboot.api("POST","/cp/api/shortcut/stop","","{}",cptest::no_time(),0).status,200);
  Master next(&p.store,nullptr,nullptr);next.begin();
  CHECK(shortcut_state(next.api("GET","/cp/api/state","","",cptest::no_time(),0).body)["active"]==false);
}

TEST_CASE("respaldo anterior sin shortcuts restaura los defaults; lista vacia no los repone") {
  Banco p;
  auto backup=json(p.get("backup").body);backup["config"].remove("shortcuts");
  std::string legacy;serializeJson(backup,legacy);
  CHECK_EQ(p.post("shortcuts",R"({"shortcuts":[]})").status,200);
  CHECK_EQ(p.post("backup",legacy).status,200);
  // Sin salidas las dos plantillas siguen ocultas en GET: lo restaurado se mira en el respaldo.
  CHECK_EQ(json(p.get("backup").body)["config"]["shortcuts"]["shortcuts"].size(),2U);
  auto emptied=json(p.get("backup").body);
  emptied["config"]["shortcuts"]["shortcuts"].to<JsonArray>();
  std::string empty;serializeJson(emptied,empty);
  Banco target;CHECK_EQ(target.post("backup",empty).status,200);
  CHECK_EQ(json(target.get("backup").body)["config"]["shortcuts"]["shortcuts"].size(),0U);
}

TEST_CASE("regar ahora recuerda ultimo pedido, valida limites y pausa opcional de riego") {
  Banco p; p.output("bomba", "riego");
  CHECK_EQ(p.post("irrigate", "{}").status, 409);
  CHECK_EQ(p.post("irrigate", R"({"zone":1,"seconds":120})").status, 200);
  p.tick(); CHECK_EQ(p.post("irrigate/stop", "{}").status, 200);
  // Parada pendiente: un pedido nuevo mientras la zona sigue regando responde 409; no se encola.
  CHECK_EQ(p.post("irrigate", "{}").status, 409);
  p.tick(2000); p.m.room().on_device_state("p/out", false, p.wall, p.ms); p.tick(2000);  // la bomba confirma apagada
  CHECK_EQ(p.post("irrigate", "{}").status, 200);  // la parada terminó: el pedido arranca solo
  CHECK_EQ(p.post("irrigate", R"({"zone":1,"seconds":1e20})").status, 400);
  CHECK_EQ(p.start_shortcut(1, R"([{"target":"riego","do":"off"}])").status, 200);
  CHECK_EQ(p.post("irrigate", "{}").status, 409);
  CHECK_EQ(p.post("manual", R"({"output":"p/out","on":true})").status, 409);
  p.tick(60000); p.m.room().on_device_state("p/out", false, p.wall, p.ms); p.tick();  // la parada por atajo termina
  CHECK_EQ(p.post("irrigate", "{}").status, 200);
}

TEST_CASE("registro corrupto inhibe CO2 hasta Stop y fumigar apaga extractor") {
  for (const char *key : {"shortcut", "presence"}) {
    Banco p; p.output("co2");
    p.store.data[key] = "{";
    Master reboot(&p.store, nullptr, nullptr); reboot.begin();
    CHECK_EQ(reboot.api("POST", "/cp/api/manual", "", R"({"output":"p/out","on":true})", p.wall, 0).status, 409);
    const auto corrupted = reboot.api("GET", "/cp/api/state", "", "", p.wall, 0);
    CHECK(corrupted.body.find("atajo") != std::string::npos);
    CHECK(corrupted.body.find("registro") != std::string::npos);
    CHECK_EQ(reboot.api("POST", "/cp/api/shortcut", "", R"({"id":"fumigar"})", p.wall, 0).status, 409);
    CHECK_EQ(reboot.api("POST", "/cp/api/shortcut/stop", "", "{}", cptest::no_time(), 0).status, 200);
    CHECK_EQ(reboot.api("POST", "/cp/api/manual", "", R"({"output":"p/out","on":true,"minutes":5})", p.wall, 0).status, 200);
  }
  Banco e; e.output("extractor");
  CHECK_EQ(e.post("manual", R"({"output":"p/out","on":true})").status, 200); e.tick(); e.m.take_outbox();
  CHECK_EQ(e.post("shortcut", R"({"id":"fumigar"})").status, 200);
  bool off = false;
  for (const auto &r : e.m.take_outbox()) { CHECK(!r.energizes); if (r.output == "p/out") off = true; }
  CHECK(off);
  CHECK_EQ(e.post("manual", R"({"output":"p/out","on":true})").status, 409);
}

TEST_CASE("atajo pausa la salida con rol co2_valvula aunque no haya controlador de CO2") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles["co2_valvula"] = {"potencia/valvula"};
  room.configure(cfg);
  CHECK(!room.output_paused("potencia/valvula"));
  room.set_shortcut("presencia", "Estoy en la sala", {{"co2", "off", 0}}, 0);
  CHECK(room.output_paused("potencia/valvula"));
}

TEST_CASE("atajo distingue inyector de extractor que baja CO2 y corta bomba antes de valvula") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles["gas"] = {"p/gas"}; cfg.roles["extractor"] = {"p/extractor"};
  ControllerConfig ctrl; ctrl.id = "gas"; ctrl.variable = Variable::CO2;
  ctrl.outputs = {{"gas", Direction::RAISES}, {"extractor", Direction::LOWERS}};
  cfg.controllers = {ctrl};
  room.configure(cfg); room.set_shortcut("presencia", "Estoy en la sala", {{"co2", "off", 0}}, 0);
  CHECK(room.output_paused("p/gas")); CHECK(!room.output_paused("p/extractor"));
  Room irrigation(&io, nullptr, nullptr);
  RoomConfig water;
  water.irrigation.pump = "p/bomba"; water.irrigation.zone_valves = {"p/valvula"};
  water.output_sources["p/bomba"] = {"p", "switch/Bomba"};
  water.output_sources["p/valvula"] = {"p", "switch/Valvula"};
  irrigation.configure(water); CHECK(irrigation.irrigate_manual(1, 60000));
  irrigation.tick(cptest::at(10, 0), 0); irrigation.tick(cptest::at(10, 0, 1), 1000);
  io.sent.clear(); irrigation.set_shortcut("regar", "Pausar riego", {{"riego", "off", 0}}, 1000);
  irrigation.tick(cptest::at(10, 0, 1), 1000);
  // Decisión del dueño: bomba primero. La válvula espera el OFF observado de la bomba y recién entonces cierra.
  CHECK_EQ(io.sent.size(), 1U);
  if (io.sent.size() >= 1) { CHECK_EQ(io.sent[0].output, std::string("p/bomba")); CHECK(!io.sent[0].on); }
  irrigation.on_device_state("p/bomba", false, cptest::at(10, 0, 1), 1500);
  irrigation.tick(cptest::at(10, 0, 2), 2000);
  CHECK_EQ(io.sent.size(), 2U);
  if (io.sent.size() >= 2) { CHECK_EQ(io.sent[1].output, std::string("p/valvula")); CHECK(!io.sent[1].on); }
}

// ---- humedad de la fase por VPD o por HR, franja por franja ----

TEST_CASE("fases API: cada franja fija la temperatura y UNA humedad (VPD o HR); la otra sale derivada") {
  Banco p;
  auto phases = json(p.get("phases").body);
  JsonObjectConst vege = phases["phases"][0];
  CHECK_EQ(std::string(vege["name"] | ""), std::string("vege"));
  CHECK_NEAR(vege["day"]["vpd"] | -1.0f, 1.1, 1e-4);
  CHECK(vege["day"]["rh"].isNull());
  CHECK_NEAR(vege["day"]["derived_rh"] | -1.0f, 65.2, 0.11);
  CHECK_NEAR(vege["night"]["vpd"] | -1.0f, 0.9, 1e-4);
  JsonObjectConst secado = phases["phases"][2];
  CHECK_NEAR(secado["day"]["rh"] | -1.0f, 60.0, 1e-4);
  CHECK(secado["day"]["vpd"].isNull());
  CHECK_NEAR(secado["day"]["derived_vpd"] | -1.0f, vpd_air_kpa(18.0f, 60.0f), 0.051);

  // Lo que devuelve el GET se puede devolver tal cual (POST reemplaza la tabla).
  CHECK_EQ(p.post("phases", p.get("phases").body).status, 200);
  CHECK(p.m.room().phases().find("vege")->day.by == HumidityBy::VPD);
  CHECK(p.m.room().phases().find("secado")->day.by == HumidityBy::RH);
}

TEST_CASE("fases API: {\"temp\":25,\"vpd\":1.1} o {\"temp\":25,\"rh\":65}; las dos juntas o ninguna dan 400 con texto") {
  Banco p;
  // La activa (vege) va en la lista: el POST no cambia de fase, así que una lista sin ella da 400.
  const auto with = [&](const std::string &day) {
    return p.post("phases", R"({"phases":[{"name":"vege","lights_on":"06:00","light_minutes":720,"day":{"temp":25,"rh":60},"night":{"temp":20,"rh":60}},{"name":"x","lights_on":"06:00","light_minutes":720,"day":)" + day +
                                R"(,"night":{"temp":20,"rh":60}}]})");
  };
  CHECK_EQ(with(R"({"temp":25,"vpd":1.1})").status, 200);
  CHECK(p.m.room().phases().find("x")->day.by == HumidityBy::VPD);
  CHECK_NEAR(p.m.room().phases().find("x")->day.vpd_kpa, 1.1, 1e-6);
  CHECK_EQ(with(R"({"temp":25,"rh":65})").status, 200);
  CHECK(p.m.room().phases().find("x")->day.by == HumidityBy::RH);  // una config con rh se queda en HR
  CHECK_NEAR(p.m.room().phases().find("x")->day.rh_pct, 65.0, 1e-6);

  const auto both = with(R"({"temp":25,"vpd":1.1,"rh":65})");
  CHECK_EQ(both.status, 400);
  CHECK(both.body.find("VPD") != std::string::npos && both.body.find("HR") != std::string::npos);
  CHECK(both.body.find("x") != std::string::npos);
  const auto none = with(R"({"temp":25})");
  CHECK_EQ(none.status, 400);
  CHECK(none.body.find("VPD") != std::string::npos && none.body.find("HR") != std::string::npos);
  CHECK_EQ(with(R"({"temp":25,"vpd":0})").status, 400);
  CHECK_EQ(with(R"({"temp":25,"vpd":9})").status, 400);
  CHECK_EQ(with(R"({"temp":25,"vpd":"alto"})").status, 400);
  // un rechazo no toca la tabla
  CHECK_NEAR(p.m.room().phases().find("x")->day.rh_pct, 65.0, 1e-6);
}

TEST_CASE("fases API: el modo de cada franja sobrevive a un reinicio") {
  Banco p;
  CHECK_EQ(p.post("phases", R"({"phases":[{"name":"vege","lights_on":"06:00","light_minutes":720,"day":{"temp":25,"rh":60},"night":{"temp":20,"rh":60}},{"name":"x","lights_on":"06:00","light_minutes":720,"day":{"temp":25,"vpd":1.3},"night":{"temp":20,"rh":58}}]})").status, 200);
  Master reboot(&p.store, &p.log, nullptr);
  reboot.begin();
  const Phase *x = reboot.room().phases().find("x");
  CHECK(x != nullptr);
  if (x == nullptr) return;
  CHECK(x->day.by == HumidityBy::VPD);
  CHECK_NEAR(x->day.vpd_kpa, 1.3, 1e-6);
  CHECK(x->night.by == HumidityBy::RH);
  CHECK_NEAR(x->night.rh_pct, 58.0, 1e-6);
}

TEST_CASE("regar otra zona mientras una riega responde 409 ya hay un riego en curso") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"riego","links":[{"entity":"switch/Bomba","key":"p/out","role":"bomba"},{"entity":"switch/Z1","key":"p/z1","role":"zona1"},{"entity":"switch/Z2","key":"p/z2","role":"zona2"}]})").status, 200);
  p.m.take_outbox();
  CHECK_EQ(p.post("irrigate", R"({"zone":1,"seconds":120})").status, 200);
  p.tick();  // la zona 1 arranca en el tick; con riego en curso, el pedido siguiente queda detrás
  const ApiResponse detras = p.post("irrigate", R"({"zone":2,"seconds":60})");
  CHECK_EQ(detras.status, 409);
  CHECK(detras.body.find("ya hay un riego en curso") != std::string::npos);
  const ApiResponse repetida = p.post("irrigate", R"({"zone":1,"seconds":180})");
  CHECK_EQ(repetida.status, 409);
  CHECK(repetida.body.find("ya hay un riego en curso") != std::string::npos);
}

TEST_CASE("pedido manual con otra zona encolada responde 409") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"riego","links":[{"entity":"switch/Bomba","key":"p/out","role":"bomba"},{"entity":"switch/Z1","key":"p/z1","role":"zona1"},{"entity":"switch/Z2","key":"p/z2","role":"zona2"}]})").status, 200);
  p.m.take_outbox();
  CHECK_EQ(p.post("irrigate", R"({"zone":1,"seconds":120})").status, 200);  // queda en cola: el tick todavía no la arrancó
  const ApiResponse detras = p.post("irrigate", R"({"zone":2,"seconds":60})");  // sin tick previo
  CHECK_EQ(detras.status, 409);
  CHECK(detras.body.find("ya hay un riego en curso") != std::string::npos);
}

TEST_CASE("atajos: controlador de CO2 con el campo exhaust_role viejo se guarda y el campo se ignora") {
  Banco p; p.output("co2");
  const std::string con_campo = R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,"outputs":[{"role":"co2","direction":"raises"}],"pulse_s":5,"wait_s":5,"exhaust_role":"ventilador"}]})";
  CHECK_EQ(p.post("controllers", con_campo).status, 200);
  CHECK_EQ(json(p.get("controllers").body)["controllers"].size(), 1U);
  CHECK(json(p.get("controllers").body)["controllers"][0]["exhaust_role"].isNull());
}

TEST_CASE("atajos: quitar el ultimo extractor deja cumplida su barrera y CO2 conserva la de luz") {
  Banco p; p.output("co2");
  p.ajuste_co2();
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"sensor/CO2","key":"p/co2","role":""},{"entity":"switch/Valvula CO2","key":"p/out","role":"co2"},{"entity":"switch/Luz","key":"p/luz","role":"luz"},{"entity":"switch/Extractor","key":"p/extractor","role":"extractor"}]})").status, 200);
  CHECK_EQ(p.post("controllers", R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,"outputs":[{"role":"co2","direction":"raises"}],"pulse_s":5,"wait_s":5}]})").status, 200);
  p.ajuste_co2();
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"sensor/CO2","key":"p/co2","role":""},{"entity":"switch/Valvula CO2","key":"p/out","role":"co2"},{"entity":"switch/Luz","key":"p/luz","role":"luz"},{"entity":"switch/Extractor","key":"p/extractor","role":""}]})").status, 200);
  p.m.room().on_device_state("p/luz", true, p.wall, p.ms);
  p.m.room().on_sensor("p/co2", 400, p.ms); p.tick();
  bool opened = false;
  for (const auto &r : p.m.take_outbox())
    if (r.output == "p/out" && r.path.find("turn_on") != std::string::npos) opened = true;
  CHECK(opened);
  JsonDocument st = json(p.get("state").body);
  CHECK(st["controllers"][0]["why"].as<std::string>() != std::string("co2_no_exhaust"));
}

TEST_CASE("sin dueño: apagar_sin_dueno llega del alta y un Guardar sin el campo lo conserva") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Lamparas","key":"p/lamparas","role":"","apagar_sin_dueno":false},{"entity":"switch/Salida 6","key":"p/deshumidificador","role":"deshumidificador"}]})").status, 200);
  // Un Guardar desde la web no trae el campo: la clave conserva false, y la que no lo tenia queda en true.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Lamparas","key":"p/lamparas","role":""},{"entity":"switch/Salida 6","key":"p/deshumidificador","role":"deshumidificador"}]})").status, 200);
  CHECK(p.m.room().config().sin_apagado_sin_dueno.count("p/lamparas") == 1);
  CHECK(p.m.room().config().sin_apagado_sin_dueno.count("p/deshumidificador") == 0);
  p.m.take_outbox();
  p.m.room().on_device_state("p/lamparas", true, p.wall, p.ms);
  p.m.room().on_device_state("p/deshumidificador", true, p.wall, p.ms);
  p.tick();
  bool lamparas_off = false, deshumidificador_off = false;
  for (const auto &r : p.m.take_outbox()) {
    if (r.output == "p/lamparas") lamparas_off = true;
    if (r.output == "p/deshumidificador" && r.path.find("turn_off") != std::string::npos) deshumidificador_off = true;
  }
  CHECK(!lamparas_off);
  CHECK(deshumidificador_off);
}

// apagar_sin_dueno=false no aplica a la valvula de CO2; si queda ON sin dueno, se apaga.
TEST_CASE("sin dueño: la valvula de CO2 con apagar_sin_dueno=false se apaga igual (roles co2_valvula y co2)") {
  for (const char *rol : {"co2_valvula", "co2"}) {
    Banco p;
    CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
    const std::string body = std::string(R"({"id":"p","kind":"potencia","links":[{"entity":"sensor/CO2","key":"p/co2","role":""},{"entity":"switch/Valvula CO2","key":"p/out","role":")") + rol +
        R"(","apagar_sin_dueno":false},{"entity":"switch/Luz","key":"p/luz","role":"luz"},{"entity":"switch/Extractor","key":"p/extractor","role":"extractor"}]})";
    p.ajuste_co2();
    CHECK_EQ(p.post("devices/confirm", body).status, 200);
    CHECK(p.m.room().config().sin_apagado_sin_dueno.count("p/out") == 0);
    p.m.take_outbox();
    int offs = 0;
    for (int s = 0; s < 20; s++) {
      p.m.room().on_device_state("p/luz", false, p.wall, p.ms);
      p.m.room().on_device_state("p/extractor", true, p.wall, p.ms);
      p.m.room().on_device_state("p/out", true, p.wall, p.ms);
      p.tick(1000);
      for (const auto &r : p.m.take_outbox())
        if (r.output == "p/out" && r.path.find("turn_off") != std::string::npos) ++offs;
    }
    CHECK(offs >= 1);
  }
}

TEST_CASE("reglas: un offset de luz que no es entero da 400 y no cambia nada; ausente o null es 0") {
  Banco p;
  const auto regla = [](const std::string &offset) {
    return R"({"rules":[{"id":"luz","when":{"kind":"light","light":"on")" + offset + R"(},"do":[{"kind":"notify","text":"a"}]}]})";
  };
  CHECK_EQ(p.post("rules", regla(R"(,"offset_min":-60)")).status, 200);
  const auto antes = p.get("rules").body;
  for (const char *malo : {"-7.5", "\"-60\"", "true"}) {
    const auto r = p.post("rules", regla(std::string(",\"offset_min\":") + malo));
    CHECK_EQ(r.status, 400);
    CHECK(r.body.find("entero") != std::string::npos);
    CHECK_EQ(p.get("rules").body, antes);
  }
  for (const char *vacio : {"", ",\"offset_min\":null"}) {
    CHECK_EQ(p.post("rules", regla(vacio)).status, 200);
    CHECK_EQ(json(p.get("rules").body)["rules"][0]["when"]["offset_min"].as<int>(), 0);
  }
}

// Tilde Regulable: sin ella se admite SWITCH pero se rechaza guardar una regla DIM.
TEST_CASE("Regulable: conserva la tilde, rechaza DIM sin capacidad y lo admite al restaurarla") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Luces dim","key":"p/dim","role":"luz","dimmable":false}]})").status, 200);
  CHECK(p.m.room().config().dimmable_outputs.count("p/dim") == 0);
  CHECK(p.m.room().config().on_off_lights.count("p/dim") == 1);
  // Un Guardar sin el campo lo conserva; la config guardada lo lleva.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Luces dim","key":"p/dim","role":"luz"}]})").status, 200);
  CHECK(p.m.room().config().dimmable_outputs.count("p/dim") == 0);
  CHECK(json(p.store.data["devices"])["devices"][0]["links"][0]["dimmable"].as<bool>() == false);
  JsonDocument st = json(p.get("state").body);
  bool visto = false;
  for (JsonObjectConst o : st["outputs"].as<JsonArrayConst>())
    if (o["key"] == "p/dim") { visto = true; CHECK(o["dimmable"].as<bool>() == false); }
  CHECK(visto);
  p.m.take_outbox();
  const std::string dim_rule = R"({"rules":[{"id":"bajar","when":{"kind":"every","minutes":0.1},"do":[{"kind":"dim","output":"p/dim","percent":40,"ramp_min":0}]}]})";
  const auto before = p.get("rules").body;
  CHECK_EQ(p.post("rules", dim_rule).status, 400);
  CHECK_EQ(p.get("rules").body, before);
  CHECK_EQ(p.post("rules", R"({"rules":[{"id":"bajar","when":{"kind":"every","minutes":0.1},"do":[{"kind":"switch","output":"p/dim","on":true}]}]})").status, 200);
  p.tick(10000);
  bool prendio = false;
  for (const auto &r : p.m.take_outbox()) {
    if (r.output != "p/dim") continue;
    CHECK(r.path.find("brightness") == std::string::npos);
    if (r.path.find("turn_on") != std::string::npos) prendio = true;
  }
  CHECK(prendio);
  // Con la tilde puesta vuelve a ser regulable y el dim lleva brillo.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Luces dim","key":"p/dim","role":"luz","dimmable":true}]})").status, 200);
  CHECK(p.m.room().config().dimmable_outputs.count("p/dim") == 1);
  CHECK(p.m.room().config().on_off_lights.count("p/dim") == 0);
  CHECK_EQ(p.post("rules", dim_rule).status, 200);
  p.m.take_outbox();
  p.tick(10000);
  bool brillo = false;
  for (const auto &r : p.m.take_outbox())
    if (r.output == "p/dim" && r.path.find("brightness=102") != std::string::npos) brillo = true;
  CHECK(brillo);
}

TEST_CASE("Luz regulable: a mano o con atajo tarda 5 s; el horario usa la rampa de la placa") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Luces dim","key":"p/dim","role":"luz"}]})").status, 200);
  const auto ordenes = [&p] {
    std::vector<std::string> v;
    for (const auto &r : p.m.take_outbox())
      if (r.output == "p/dim" && r.path.find("/turn_") != std::string::npos) v.push_back(r.path);
    return v;
  };
  p.tick(1000);
  CHECK(ordenes() == std::vector<std::string>{"/light/Luces%20dim/turn_on"});
  CHECK_EQ(p.start_shortcut(10, R"([{"target":"luz","do":"level","percent":40}])").status, 200);
  p.tick(1000);
  CHECK(ordenes() == std::vector<std::string>{"/light/Luces%20dim/turn_on?brightness=102&transition=5"});
  CHECK_EQ(p.post("shortcut/stop", "{}").status, 200);
  p.tick(1000);
  CHECK(ordenes() == std::vector<std::string>{"/light/Luces%20dim/turn_on?brightness=255&transition=5"});
  CHECK_EQ(p.post("manual", R"({"output":"p/dim","on":false})").status, 200);
  p.tick(1000);
  CHECK(ordenes() == std::vector<std::string>{"/light/Luces%20dim/turn_off?transition=5"});
}

TEST_CASE("alertas: GET expone ocurrencia, equipo y descartado; el POST descarta sólo la ocurrencia vigente") {
  Banco p; p.output();
  p.m.on_esphome_event("p", SseEvent{"ping", "", ""}, p.wall, p.ms);
  p.tick(300000);
  auto a = json(p.get("alerts").body);
  JsonObject aviso;
  for (JsonObject x : a["active"].as<JsonArray>()) if (x["key"] == "sin-senal:p") aviso = x;
  CHECK(!aviso.isNull());
  CHECK(aviso["device"] == "p");
  CHECK(aviso["dismissed"] == false);
  const uint32_t ocurrencia = aviso["occurrence"].as<uint32_t>();
  CHECK(ocurrencia > 0U);
  auto viejo = p.post("alerts/dismiss", R"({"items":[{"key":"sin-senal:p","occurrence":1}]})");
  CHECK_EQ(viejo.status, 200);
  CHECK_EQ(json(viejo.body)["dismissed"].as<uint32_t>(), 0U);
  a = json(p.get("alerts").body);
  for (JsonObject x : a["active"].as<JsonArray>()) if (x["key"] == "sin-senal:p") CHECK(x["dismissed"] == false);
  auto vigente = p.post("alerts/dismiss", R"({"items":[{"key":"sin-senal:p","occurrence":)" + std::to_string(ocurrencia) + "}]}");
  CHECK_EQ(vigente.status, 200);
  CHECK_EQ(json(vigente.body)["dismissed"].as<uint32_t>(), 1U);
  a = json(p.get("alerts").body);
  for (JsonObject x : a["active"].as<JsonArray>()) if (x["key"] == "sin-senal:p") CHECK(x["dismissed"] == true);
  CHECK_EQ(p.post("alerts/dismiss", "{").status, 400);
  CHECK_EQ(p.post("alerts/dismiss", R"({"items":"sin-senal:p"})").status, 400);
  CHECK_EQ(p.post("alerts/dismiss", R"({"items":[{"key":"sin-senal:p"}]})").status, 400);
  CHECK_EQ(p.post("alerts/dismiss", R"({"items":[{"key":"sin-senal:p","occurrence":1},5]})").status, 400);
}

// Corrección por sensor (EntityLink::offset): llega del alta, se conserva en un Guardar sin el campo y se suma a cada lectura.
TEST_CASE("offset de sensor: se aplica a la lectura, se conserva y se valida") {
  Banco p;
  CHECK_EQ(p.post("devices/add", R"({"id":"c","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":-3.3},{"entity":"sensor/Temperatura","key":"c/temp","role":""}]})").status, 200);
  CHECK(p.m.room().config().sensor_offsets.count("c/rh") == 1);
  CHECK(p.m.room().config().sensor_offsets.count("c/temp") == 0);
  float v = 0;
  p.m.room().on_sensor("c/rh", 78.6f, p.ms);
  CHECK(p.m.room().signals().get("c/rh", p.ms, v));
  CHECK(std::fabs(v - 75.3f) < 0.01f);
  p.m.room().on_sensor("c/temp", 24.0f, p.ms);
  CHECK(p.m.room().signals().get("c/temp", p.ms, v));
  CHECK(std::fabs(v - 24.0f) < 0.001f);
  // Un Guardar sin el campo conserva la corrección; la lista de equipos la devuelve.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":""},{"entity":"sensor/Temperatura","key":"c/temp","role":""}]})").status, 200);
  CHECK(std::fabs(p.m.room().config().sensor_offsets.at("c/rh") + 3.3f) < 0.001f);
  CHECK(p.get("devices").body.find("\"offset\":-3.3") != std::string::npos);
  CHECK(p.store.data["devices"].find("\"offset\":-3.3") != std::string::npos);
  // La HR corregida se recorta igual a 100.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":4}]})").status, 200);
  p.m.room().on_sensor("c/rh", 98.0f, p.ms);
  CHECK(p.m.room().signals().get("c/rh", p.ms, v));
  CHECK(std::fabs(v - 100.0f) < 0.001f);
  // 0 borra la corrección; texto, null o fuera de rango se rechazan sin tocar lo guardado.
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":"x"}]})").status, 400);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":null}]})").status, 400);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":1001}]})").status, 400);
  CHECK(std::fabs(p.m.room().config().sensor_offsets.at("c/rh") - 4.0f) < 0.001f);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"c","links":[{"entity":"sensor/Humedad","key":"c/rh","role":"","offset":0}]})").status, 200);
  CHECK(p.m.room().config().sensor_offsets.count("c/rh") == 0);
  CHECK(p.store.data["devices"].find("\"offset\"") == std::string::npos);
}
