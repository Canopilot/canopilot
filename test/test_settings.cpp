// Ajustes de los equipos (number/* de ESPHome) y cebado por zona.
#include <algorithm>
#include <ArduinoJson.h>
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

using namespace cp;

TEST_CASE("select: opciones del volcado, eventos posteriores y orden validada") {
  // El escenario completo se declara después del fixture Riego.
  const auto st = parse_esphome_state(R"({"id":"select/Protocolo","state":"Coolix","option":["Coolix","Midea IR"]})");
  CHECK(st.options_present);
  CHECK_EQ(st.options.size(), 2U);
  const auto later = parse_esphome_state(R"({"id":"select/Protocolo","state":"Midea IR"})");
  CHECK(!later.options_present);
}
namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
JsonDocument json(const std::string &body) {
  JsonDocument d; CHECK(!deserializeJson(d, body)); return d;
}
struct Riego {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)};
  uint32_t ms{1000};
  Riego() { m.begin(); }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall, ms); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
  }
  void confirmar() {
    CHECK_EQ(post("devices/add", R"({"id":"riego1","driver":"esphome","host":"127.0.0.9"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"riego1","kind":"riego","links":[
      {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
      {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}]})").status, 200);
    m.take_outbox();
  }
  // Volcado inicial de ESPHome 2026.8: min/max/step como texto, unidad en uom.
  void volcado(const std::string &name, const std::string &value, const std::string &min, const std::string &max,
               const std::string &unit = "s", const std::string &step = "1") {
    const std::string data = "{\"id\":\"number/" + name + "\",\"name\":\"" + name + "\",\"state\":\"" + value + " " + unit +
        "\",\"value\":" + value + ",\"min_value\":\"" + min + "\",\"max_value\":\"" + max + "\",\"step\":\"" + step +
        "\",\"mode\":0,\"uom\":\"" + unit + "\",\"entity_category\":1}";
    m.on_esphome_event("riego1", SseEvent{"state", data, ""}, wall, ms);
  }
  JsonDocument settings() {
    auto doc = json(get("devices").body);
    for (JsonObject d : doc["devices"].as<JsonArray>())
      if (d["id"] == "riego1") { JsonDocument out; out.set(d["settings"]); return out; }
    JsonDocument none; return none;
  }
};
JsonObjectConst find_setting(const JsonDocument &doc, const char *entity) {
  for (JsonObjectConst s : doc.as<JsonArrayConst>())
    if (s["entity"] == entity) return s;
  return JsonObjectConst();
}
}  // namespace

TEST_CASE("select: conserva opciones y valida órdenes") {
  Riego r; r.confirmar();
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Protocolo","state":"Coolix","option":["Coolix","Midea IR"],"entity_category":1})", ""}, r.wall, r.ms);
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Protocolo","state":"Midea IR"})", ""}, r.wall, r.ms);
  const auto doc = r.settings();
  const auto select = find_setting(doc, "select/Protocolo");
  CHECK_EQ(std::string(select["kind"].as<const char *>()), std::string("select"));
  CHECK_EQ(std::string(select["value"].as<const char *>()), std::string("Midea IR"));
  CHECK_EQ(select["options"].size(), 2U);
  CHECK(select["config"].as<bool>());
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"select/Protocolo","value":"Midea IR"})").status, 200);
  const auto out = r.m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  if (out.size() == 1) CHECK_EQ(out[0].path, std::string("/select/Protocolo/set?option=Midea%20IR"));
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"select/Protocolo","value":"otro"})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"select/Protocolo","value":1})").status, 400);
  CHECK_EQ(r.m.take_outbox().size(), 0U);
}

TEST_CASE("ajustes: el volcado de un number trae valor, unidad y limites") {
  const auto st = parse_esphome_state(
      R"({"id":"number/Zona max","name":"Zona max","state":"600 s","value":600,"min_value":"0","max_value":"3600","step":"1","mode":0,"uom":"s","entity_category":1})");
  CHECK(st.ok);
  CHECK_EQ(st.domain, std::string("number"));
  CHECK_EQ(st.name, std::string("Zona max"));
  CHECK_NEAR(st.value, 600.0f, 0.001);
  CHECK_NEAR(st.min_value, 0.0f, 0.001);
  CHECK_NEAR(st.max_value, 3600.0f, 0.001);
  CHECK_NEAR(st.temp_step, 1.0f, 0.001);
  CHECK_EQ(st.unit, std::string("s"));
  CHECK_EQ(st.entity_category, 1);
  // Un estado posterior no trae detalle: los limites quedan sin dato.
  const auto later = parse_esphome_state(R"({"id":"number/Zona max","state":"300 s","value":300})");
  CHECK(!std::isfinite(later.min_value));
  CHECK(!std::isfinite(later.max_value));
  CHECK(later.unit.empty());
  CHECK_EQ(later.entity_category, -1);
}

TEST_CASE("ajustes: un equipo lista sus number con valor, unidad y limites") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  r.volcado("Deshumidificador descanso", "900", "0", "7200");
  const auto doc = r.settings();
  CHECK_EQ(doc.size(), 2U);
  const auto zona = find_setting(doc, "number/Zona max abierta");
  CHECK(!zona.isNull());
  CHECK_EQ(std::string(zona["name"].as<const char *>()), std::string("Zona max abierta"));
  CHECK_NEAR(zona["value"].as<float>(), 600.0f, 0.001);
  CHECK_EQ(std::string(zona["unit"].as<const char *>()), std::string("s"));
  CHECK_NEAR(zona["min"].as<float>(), 0.0f, 0.001);
  CHECK_NEAR(zona["max"].as<float>(), 3600.0f, 0.001);
  CHECK_NEAR(zona["step"].as<float>(), 1.0f, 0.001);
  CHECK(zona["config"].as<bool>());
}

TEST_CASE("ajustes: un estado posterior cambia el valor y conserva los limites del volcado") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"number/Zona max abierta","state":"120 s","value":120})", ""}, r.wall, r.ms);
  const auto doc = r.settings();
  const auto zona = find_setting(doc, "number/Zona max abierta");
  CHECK_NEAR(zona["value"].as<float>(), 120.0f, 0.001);
  CHECK_NEAR(zona["max"].as<float>(), 3600.0f, 0.001);
  CHECK_EQ(std::string(zona["unit"].as<const char *>()), std::string("s"));
}

TEST_CASE("ajustes: un number sin dato de limites sale con null, no con cero") {
  Riego r; r.confirmar();
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"number/Zona max abierta","state":"120","value":120})", ""}, r.wall, r.ms);
  const auto doc = r.settings();
  const auto zona = find_setting(doc, "number/Zona max abierta");
  CHECK(zona["min"].isNull());
  CHECK(zona["max"].isNull());
  CHECK(zona["unit"].isNull());
}

TEST_CASE("ajustes: los sensores y switches no son ajustes") {
  Riego r; r.confirmar();
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"sensor/pH tanque","state":"6.1","value":6.1})", ""}, r.wall, r.ms);
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"switch/Bomba","state":"OFF","value":false})", ""}, r.wall, r.ms);
  CHECK_EQ(r.settings().size(), 0U);
}

TEST_CASE("ajustes: cambiar un ajuste manda POST number/<nombre>/set?value=") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  const auto res = r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":300})");
  CHECK_EQ(res.status, 200);
  const auto out = r.m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  if (out.size() == 1) {
    CHECK_EQ(out[0].method, std::string("POST"));
    CHECK_EQ(out[0].path, std::string("/number/Zona%20max%20abierta/set?value=300"));
    CHECK_EQ(out[0].host, std::string("127.0.0.9"));
    CHECK(out[0].purpose == HttpRequest::Purpose::COMMAND);
    CHECK(!out[0].energizes);
  }
}

TEST_CASE("ajustes: cada cambio deja un evento «ajuste» con actor, equipo, entidad, valor anterior y nuevo") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Protocolo","state":"Coolix","option":["Coolix","Midea IR"],"entity_category":1})", ""}, r.wall, r.ms);
  const auto ajustes = [&r]() {
    std::vector<LogRecord> out;
    for (const auto &rec : r.log.records) if (rec.kind == LogKind::EVENT && rec.id == "ajuste") out.push_back(rec);
    return out;
  };
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":300,"actor":"ana"})").status, 200);
  auto eventos = ajustes();
  CHECK_EQ(eventos.size(), 1U);
  if (eventos.size() == 1) {
    CHECK_EQ(eventos[0].cause, std::string("ana"));
    const auto v = json(eventos[0].value);
    CHECK_EQ(std::string(v["device"] | ""), std::string("riego1"));
    CHECK_EQ(std::string(v["entity"] | ""), std::string("number/Zona max abierta"));
    CHECK_EQ(v["from"].as<int>(), 600);
    CHECK_EQ(v["to"].as<int>(), 300);
  }
  // Un select: el valor anterior y el nuevo son las opciones.
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"select/Protocolo","value":"Midea IR"})").status, 200);
  eventos = ajustes();
  CHECK_EQ(eventos.size(), 2U);
  if (eventos.size() == 2) {
    CHECK_EQ(eventos[1].cause, std::string("web"));  // sin actor en el pedido, el mismo «web» de las demás órdenes
    const auto v = json(eventos[1].value);
    CHECK_EQ(std::string(v["from"] | ""), std::string("Coolix"));
    CHECK_EQ(std::string(v["to"] | ""), std::string("Midea IR"));
  }
  // Un pedido rechazado no deja evento.
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":3601})").status, 400);
  CHECK_EQ(ajustes().size(), 2U);
}

TEST_CASE("vigia V30: lo vigente en el equipo deja un evento «ajuste-nodo» al conectar y en cada cambio") {
  Riego r;
  // Sin confirmar, nada: el log no se llena con lo que muestra cualquier equipo descubierto.
  CHECK_EQ(r.post("devices/add", R"({"id":"riego1","driver":"esphome","host":"127.0.0.9"})").status, 200);
  r.volcado("Zona max abierta", "600", "0", "3600");
  const auto vigentes = [&r]() {
    std::vector<LogRecord> out;
    for (const auto &rec : r.log.records) if (rec.kind == LogKind::EVENT && rec.id == "ajuste-nodo") out.push_back(rec);
    return out;
  };
  CHECK_EQ(vigentes().size(), 0U);
  CHECK_EQ(r.post("devices/confirm", R"({"id":"riego1","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"}]})").status, 200);
  r.m.take_outbox();
  r.volcado("Zona max abierta", "600", "0", "3600");  // ya estaba en la caché: no cambió
  CHECK_EQ(vigentes().size(), 0U);
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Ventilador","name":"Ventilador","state":"Baja","option":["Auto","Baja","Media","Alta"],"entity_category":1})", ""}, r.wall, r.ms);
  auto e = vigentes();
  CHECK_EQ(e.size(), 1U);
  if (e.size() == 1) {
    CHECK_EQ(e[0].cause, std::string("nodo"));
    const auto v = json(e[0].value);
    CHECK_EQ(std::string(v["device"] | ""), std::string("riego1"));
    CHECK_EQ(std::string(v["entity"] | ""), std::string("select/Ventilador"));
    CHECK(v["from"].isNull());
    CHECK_EQ(std::string(v["to"] | ""), std::string("Baja"));
  }
  // El mismo valor repetido no suma; un cambio desde el equipo (p. ej. el control remoto), sí.
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Ventilador","state":"Baja"})", ""}, r.wall, r.ms);
  CHECK_EQ(vigentes().size(), 1U);
  r.m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"select/Ventilador","state":"Media"})", ""}, r.wall, r.ms);
  r.volcado("Zona max abierta", "300", "0", "3600");
  e = vigentes();
  CHECK_EQ(e.size(), 3U);
  if (e.size() == 3) {
    const auto f = json(e[1].value);
    CHECK_EQ(std::string(f["from"] | ""), std::string("Baja"));
    CHECK_EQ(std::string(f["to"] | ""), std::string("Media"));
    const auto z = json(e[2].value);
    CHECK_EQ(z["from"].as<int>(), 600);
    CHECK_EQ(z["to"].as<int>(), 300);
  }
}

TEST_CASE("ajustes: se rechaza lo que el equipo no mostro, lo fuera de limites y lo que no es numero") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Otro","value":1})").status, 404);
  CHECK_EQ(r.post("devices/setting", R"({"device":"nadie","entity":"number/Zona max abierta","value":1})").status, 404);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":3601})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":-1})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":"300"})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":null})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":true})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta"})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"switch/Bomba","value":1})").status, 400);
  CHECK_EQ(r.m.take_outbox().size(), 0U);
}

TEST_CASE("ajustes: un equipo sin confirmar no recibe cambios") {
  Riego r;
  CHECK_EQ(r.post("devices/add", R"({"id":"riego1","driver":"esphome","host":"127.0.0.9"})").status, 200);
  r.volcado("Zona max abierta", "600", "0", "3600");
  r.m.take_outbox();  // la sonda de cp_node del alta
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Zona max abierta","value":300})").status, 409);
  CHECK_EQ(r.m.take_outbox().size(), 0U);
}

TEST_CASE("ajustes: Shelly y Tasmota no tienen ajustes") {
  Riego r;
  CHECK_EQ(r.post("devices/add", R"({"id":"tas","driver":"tasmota","host":"127.0.0.10"})").status, 200);
  CHECK_EQ(r.post("devices/confirm", R"({"id":"tas","kind":"potencia","links":[{"entity":"POWER","key":"tas/out","role":""}]})").status, 200);
  CHECK_EQ(r.post("devices/setting", R"({"device":"tas","entity":"number/X","value":1})").status, 400);
}

TEST_CASE("ajustes: un valor con decimales se manda sin ruido y con el nombre escapado") {
  Riego r; r.confirmar();
  r.volcado("Pendiente pH", "-5.7", "-50", "50", "", "0.001");
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"number/Pendiente pH","value":-5.75})").status, 200);
  const auto out = r.m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  if (out.size() == 1) CHECK_EQ(out[0].path, std::string("/number/Pendiente%20pH/set?value=-5.75"));
}

TEST_CASE("cebado: es por zona, se guarda con la sala y se lee de vuelta") {
  Riego r;
  auto room = json(r.get("room").body);
  CHECK_EQ(room["prime_s"].size(), 8U);
  for (int i = 0; i < 8; i++) CHECK_EQ(room["prime_s"][i].as<int>(), 0);
  CHECK_EQ(r.post("room", R"({"id":"Sala","light_mode":"schedule","on_lux":300,"off_lux":100,"prime_s":[20,0,5,0]})").status, 200);
  room = json(r.get("room").body);
  CHECK_EQ(room["prime_s"][0].as<int>(), 20);
  CHECK_EQ(room["prime_s"][2].as<int>(), 5);
  Master reboot(&r.store, &r.log, nullptr); reboot.begin();
  room = json(reboot.api("GET", "/cp/api/room", "", "", r.wall, 0).body);
  CHECK_EQ(room["prime_s"][0].as<int>(), 20);
}

TEST_CASE("cebado: se rechaza un valor negativo, no numerico o demasiado largo") {
  Riego r;
  const std::string base = R"({"id":"Sala","light_mode":"schedule","on_lux":300,"off_lux":100,"prime_s":)";
  CHECK_EQ(r.post("room", base + "[-1,0,0,0]}").status, 400);
  CHECK_EQ(r.post("room", base + "[\"a\",0,0,0]}").status, 400);
  CHECK_EQ(r.post("room", base + "[3601,0,0,0]}").status, 400);
  CHECK_EQ(r.post("room", base + "[1,2,3,4,5,6,7,8,9]}").status, 400);
}

TEST_CASE("cebado: se suma al riego pedido, en la zona que lo tiene y en ninguna otra") {
  IrrigationConfig cfg;
  cfg.pump = "riego1/bomba";
  cfg.zone_valves = {"riego1/zona1", "riego1/zona2"};
  cfg.prime_s = {30, 0};
  Irrigation irrigation(cfg);
  CHECK(irrigation.request(1, 60000, Owner::MANUAL, "t"));
  CHECK_EQ(irrigation.queued_duration_ms(1), 90000U);
  CHECK(irrigation.request(2, 60000, Owner::MANUAL, "t"));
  CHECK_EQ(irrigation.queued_duration_ms(2), 60000U);
}

namespace {
// Nodo de potencia con Salida 1 (compresor del deshumidificador) y Salida 2 (libre): cada una con sus cuatro protecciones.
struct Potencia {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)};
  uint32_t ms{1000};
  Potencia() {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/salida1","role":""},
      {"entity":"switch/Salida 2","key":"pot1/salida2","role":""}]})").status, 200);
    for (const char *salida : {"Salida 1", "Salida 2"})
      for (const char *p : {"min prendido", "min apagado", "max prendido", "descanso"}) volcado(std::string(salida) + " " + p);
    m.take_outbox();
  }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
  }
  static SseEvent lectura(const std::string &name, int value) {
    const std::string data = "{\"id\":\"number/" + name + "\",\"name\":\"" + name + "\",\"value\":" + std::to_string(value) + "," +
        "\"min_value\":\"0\",\"max_value\":\"7200\",\"step\":\"1\",\"mode\":0,\"uom\":\"s\",\"entity_category\":1}";
    return {"state", data, ""};
  }
  void volcado(const std::string &name, int value = 0) {
    m.on_esphome_event("pot1", lectura(name, value), wall, ms);
  }
  ApiResponse rol(const char *salida1, const char *salida2) {
    return post("devices/confirm", std::string(R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/salida1","role":")") + salida1 + R"("},
      {"entity":"switch/Salida 2","key":"pot1/salida2","role":")" + salida2 + R"("}]})");
  }
};
bool sent(const std::vector<HttpRequest> &out, const std::string &path) {
  for (const auto &r : out) if (r.path == path) return true;
  return false;
}
// Un confirm tambien manda la sonda de cp_node: se cuentan solo los cambios de number.
size_t numbers(const std::vector<HttpRequest> &out) {
  size_t n = 0;
  for (const auto &r : out) if (r.path.compare(0, 8, "/number/") == 0) n++;
  return n;
}
}  // namespace

TEST_CASE("salidas: asignar deshumidificador a una salida propone sus protecciones y no toca la otra") {
  Potencia p;
  CHECK_EQ(p.rol("deshumidificador", "").status, 200);
  const auto out = p.m.take_outbox();
  CHECK(sent(out, "/number/Salida%201%20min%20prendido/set?value=300"));
  CHECK(sent(out, "/number/Salida%201%20min%20apagado/set?value=300"));
  CHECK(sent(out, "/number/Salida%201%20max%20prendido/set?value=0"));
  CHECK(sent(out, "/number/Salida%201%20descanso/set?value=900"));
  for (const auto &r : out) CHECK(r.path.find("Salida%202") == std::string::npos);
}

TEST_CASE("salidas: reconfirmar con el mismo rol no pisa lo que el usuario ajustó; cambiar de rol propone de nuevo") {
  Potencia p;
  p.rol("deshumidificador", ""); p.m.take_outbox();
  p.rol("deshumidificador", "");
  CHECK_EQ(numbers(p.m.take_outbox()), 0U);
  // El aire no va en una salida del Potencia: el cambio de rol pasa por luz y vuelve al compresor.
  p.rol("luz", ""); p.m.take_outbox();
  p.rol("deshumidificador", "");
  const auto out = p.m.take_outbox();
  CHECK(sent(out, "/number/Salida%201%20min%20apagado/set?value=300"));
}

TEST_CASE("salidas: aparecer o reconectar con piso 0 no escribe; CH9 queda bloqueada hasta que la persona confirma 180") {
  Potencia p;
  // Confirmar sin volcado todavía: los roles quedan guardados hasta que el nodo aparezca.
  const std::string roles = R"({"id":"pot1","kind":"potencia","links":[
    {"entity":"switch/Salida 9","key":"pot1/salida9","role":"deshumidificador"},
    {"entity":"switch/Salida 6","key":"pot1/salida6","role":"calefactor"}]})";
  CHECK_EQ(p.post("devices/confirm", roles).status, 200);
  p.m.take_outbox();
  p.volcado("Salida 9 piso apagado");
  p.volcado("Salida 6 piso apagado", 180);  // CH6 restaurada desde firmware anterior
  // La aparición no escribe: CH9 con piso 0 queda bloqueada; CH6 (calefactor) no tiene bloqueo.
  auto out = p.m.take_outbox();
  CHECK_EQ(numbers(out), 0U);
  CHECK(p.m.room().output_waiting_protection("pot1/salida9"));
  CHECK(!p.m.room().output_waiting_protection("pot1/salida6"));
  // Lo confirma la persona con 180: un solo POST, y el eco libera la salida.
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 9 piso apagado","value":180})").status, 200);
  out = p.m.take_outbox();
  CHECK_EQ(numbers(out), 1U);
  CHECK(sent(out, "/number/Salida%209%20piso%20apagado/set?value=180"));
  CHECK(p.m.room().output_waiting_protection("pot1/salida9"));
  p.volcado("Salida 9 piso apagado", 180);
  CHECK(!p.m.room().output_waiting_protection("pot1/salida9"));
  // Acuse: reconfirmar el mismo rol conserva tiempos personalizados.
  p.volcado("Salida 9 piso apagado", 180);
  p.volcado("Salida 6 piso apagado");
  CHECK_EQ(p.post("devices/confirm", roles).status, 200);
  CHECK_EQ(numbers(p.m.take_outbox()), 0U);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 9 piso apagado","value":0})").status, 400);
  // Reconectar con el piso en 0 tampoco escribe: CH9 vuelve bloqueada y sólo la confirmación de 180 manda un POST.
  p.volcado("Salida 9 piso apagado");
  CHECK_EQ(numbers(p.m.take_outbox()), 0U);
  CHECK(p.m.room().output_waiting_protection("pot1/salida9"));
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 9 piso apagado","value":180})").status, 200);
  out = p.m.take_outbox();
  CHECK_EQ(numbers(out), 1U);
  CHECK(sent(out, "/number/Salida%209%20piso%20apagado/set?value=180"));
  p.volcado("Salida 9 piso apagado", 180);
  CHECK(!p.m.room().output_waiting_protection("pot1/salida9"));
}

TEST_CASE("salidas: CH6 de firmware anterior no pierde su proteccion") {
  Potencia p;
  p.volcado("Salida 6 min apagado", 300);
  CHECK_EQ(p.post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
    {"entity":"switch/Salida 6","key":"pot1/salida6","role":"deshumidificador"}]})").status, 200);
  auto out = p.m.take_outbox();
  CHECK(sent(out, "/number/Salida%206%20min%20apagado/set?value=300"));
  for (const auto &r : out) CHECK(r.path.find("value=0") == std::string::npos);
}

TEST_CASE("L1 confirmar: un compresor espera el valor publicado por el nodo") {
  Potencia p;
  p.volcado("Salida 1 piso apagado");
  CHECK_EQ(p.rol("deshumidificador", "").status, 200);
  const auto queued = p.m.take_outbox();
  const auto adjustment = std::find_if(queued.begin(), queued.end(), [](const auto &request) {
    return request.path == "/number/Salida%201%20piso%20apagado/set?value=180";
  });
  CHECK(adjustment != queued.end());
  if (adjustment == queued.end()) return;
  const auto status = [&] {
    return json(p.m.api("GET", "/cp/api/devices", "", "", p.wall, p.ms).body);
  };
  const auto on = [&] {
    return p.post("manual", R"({"output":"pot1/salida1","on":true,"minutes":1})");
  };
  const auto pending_on = [&] {
    CHECK_EQ(on().status, 200);
    p.m.tick(p.wall, p.ms);
    CHECK(!sent(p.m.take_outbox(), "/switch/Salida%201/turn_on"));
  };
  CHECK_EQ(status()["devices"][0]["protection_updates"][0]["state"].as<std::string>(), "pending");
  pending_on();
  CHECK_EQ(p.post("manual", R"({"output":"pot1/salida1","on":false,"minutes":1})").status, 200);
  p.m.on_response(*adjustment, 500, "", p.wall, p.ms);
  CHECK_EQ(status()["devices"][0]["protection_updates"][0]["state"].as<std::string>(), "failed");
  pending_on();
  // Un fallo sólo se reintenta con reset: el mismo rol es conciliación y no escribe el piso, así que se cambia de rol.
  // El aire no va en una salida del Potencia: el cambio pasa por luz y vuelve al compresor.
  CHECK_EQ(p.rol("luz", "").status, 200);
  p.m.take_outbox();
  CHECK_EQ(p.rol("deshumidificador", "").status, 200);
  const auto retried = p.m.take_outbox();
  const auto retry = std::find_if(retried.begin(), retried.end(), [&](const auto &request) { return request.path == adjustment->path; });
  CHECK(retry != retried.end());
  if (retry == retried.end()) return;
  CHECK(retry->tag != adjustment->tag);
  p.m.on_response(*adjustment, 500, "", p.wall, p.ms);
  CHECK_EQ(status()["devices"][0]["protection_updates"][0]["state"].as<std::string>(), "pending");
  p.m.on_response(*retry, 200, "{}", p.wall, p.ms);
  pending_on();
  Master reboot(&p.store, nullptr, nullptr);
  reboot.begin();
  CHECK(reboot.room().output_waiting_protection("pot1/salida1"));
  const auto reboot_on = [&] {
    return reboot.api("POST", "/cp/api/manual", "", R"({"output":"pot1/salida1","on":true,"minutes":1})", p.wall, p.ms);
  };
  CHECK_EQ(reboot_on().status, 200);
  reboot.tick(p.wall, p.ms);
  CHECK(!sent(reboot.take_outbox(), "/switch/Salida%201/turn_on"));
  reboot.on_esphome_event("pot1", p.lectura("Salida 1 piso apagado", 0), p.wall, p.ms);
  CHECK_EQ(reboot_on().status, 200);
  reboot.tick(p.wall, p.ms);
  CHECK(!sent(reboot.take_outbox(), "/switch/Salida%201/turn_on"));
  reboot.on_esphome_event("pot1", p.lectura("Salida 1 piso apagado", 180), p.wall, p.ms);
  reboot.tick(p.wall, p.ms + 1000);
  CHECK(sent(reboot.take_outbox(), "/switch/Salida%201/turn_on"));
  p.volcado("Salida 1 piso apagado", 180);
  CHECK_EQ(status()["devices"][0]["protection_updates"].size(), 0U);
  p.m.tick(p.wall, p.ms + 1000);
  CHECK(sent(p.m.take_outbox(), "/switch/Salida%201/turn_on"));
}

TEST_CASE("L1 confirmar: cambiar el endpoint requiere una observacion nueva del piso") {
  Potencia p;
  p.volcado("Salida 1 piso apagado", 180);
  CHECK_EQ(p.rol("deshumidificador", "").status, 200);
  CHECK(!p.m.room().output_waiting_protection("pot1/salida1"));
  const auto previous = p.m.registry().find("pot1")->endpoint_revision;
  CHECK_EQ(p.post("devices/confirm", R"({"id":"pot1","port":8080,"kind":"potencia","links":[
    {"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador"}]})").status, 200);
  CHECK(p.m.room().output_waiting_protection("pot1/salida1"));
  const auto report = p.lectura("Salida 1 piso apagado", 180);
  p.m.on_esphome_event("pot1", report, p.wall, p.ms, 2, previous);
  CHECK(p.m.room().output_waiting_protection("pot1/salida1"));
  const char *request = R"({"output":"pot1/salida1","on":true,"minutes":1})";
  CHECK_EQ(p.post("manual", request).status, 200);
  p.m.tick(p.wall, p.ms);
  CHECK(!sent(p.m.take_outbox(), "/switch/Salida%201/turn_on"));
  const auto current = p.m.registry().find("pot1")->endpoint_revision;
  p.m.on_esphome_event("pot1", report, p.wall, p.ms, 1, current);
  CHECK(!p.m.room().output_waiting_protection("pot1/salida1"));
  p.m.tick(p.wall, p.ms + 1000);
  const auto queued = p.m.take_outbox();
  CHECK(std::any_of(queued.begin(), queued.end(), [](const auto &r) {
    return r.port == 8080 && r.path == "/switch/Salida%201/turn_on";
  }));
}

TEST_CASE("L1 confirmar: una orden base espera proteccion sin consumirse") {
  Potencia p;
  p.volcado("Salida 1 piso apagado");
  CHECK_EQ(p.post("devices/confirm", R"({"id":"pot1","links":[
    {"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador"},
    {"entity":"sensor/T","key":"pot1/temp"}]})").status, 200);
  CHECK_EQ(p.post("rules", R"({"rules":[{"id":"arranque","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},
    "do":[{"kind":"switch","output":"pot1/salida1","on":true}]}]})").status, 200);
  p.m.take_outbox();
  p.m.room().on_sensor("pot1/temp", 20.0f, p.ms, p.wall);
  p.m.tick(p.wall, p.ms);
  p.m.room().on_sensor("pot1/temp", 30.0f, p.ms, p.wall);
  p.ms += 1000;
  p.m.tick(p.wall, p.ms);
  CHECK(p.m.room().arbiter().resolve("pot1/salida1").owner == Owner::BASE);
  CHECK(p.m.room().arbiter().resolve("pot1/salida1").on);
  CHECK(!sent(p.m.take_outbox(), "/switch/Salida%201/turn_on"));
  CHECK(std::none_of(p.log.records.begin(), p.log.records.end(), [](const auto &r) {
    return r.id == "pot1/salida1" && r.value == "orden bloqueada por atajo";
  }));
  p.volcado("Salida 1 piso apagado", 180);
  p.m.tick(p.wall, p.ms + 1000);
  CHECK(sent(p.m.take_outbox(), "/switch/Salida%201/turn_on"));
}

TEST_CASE("salidas: un rol sin protecciones no propone nada") {
  Potencia p;
  p.rol("luz", "ventilador");
  CHECK_EQ(numbers(p.m.take_outbox()), 0U);
}

// El aire no va en una salida del Potencia: las dos salidas son el compresor que queda ahí.
TEST_CASE("salidas: con rol de compresor un min apagado menor a 180 s es error; con otro rol o sin rol pasa") {
  Potencia p;
  p.rol("deshumidificador", "deshumidificador"); p.m.take_outbox();
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 min apagado","value":179})").status, 400);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 2 min apagado","value":60})").status, 400);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 min apagado","value":180})").status, 200);
  CHECK_EQ(numbers(p.m.take_outbox()), 1U);
  p.rol("luz", ""); p.m.take_outbox();
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 min apagado","value":0})").status, 200);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 2 min apagado","value":0})").status, 200);
}

// ---- switch de configuración (entity_category config): un tilde que es un ajuste, no una salida ----
namespace {
void tilde(Riego &r, const std::string &name, bool on, bool with_category = true) {
  const std::string data = "{\"id\":\"switch/" + name + "\",\"name\":\"" + name + "\",\"state\":\"" + (on ? "ON" : "OFF") +
      "\",\"value\":" + (on ? "true" : "false") + (with_category ? ",\"entity_category\":1" : "") + "}";
  r.m.on_esphome_event("riego1", SseEvent{"state", data, ""}, r.wall, r.ms);
}
JsonDocument seen_of(Riego &r) {
  auto doc = json(r.get("devices").body);
  for (JsonObject d : doc["devices"].as<JsonArray>())
    if (d["id"] == "riego1") { JsonDocument out; out.set(d["seen"]); return out; }
  JsonDocument none; return none;
}
bool has_seen(const JsonDocument &seen, const char *entity) {
  for (JsonVariantConst e : seen.as<JsonArrayConst>())
    if (e == entity) return true;
  return false;
}
}  // namespace

TEST_CASE("ajustes: un switch config es un ajuste con kind switch y valor 1 o 0; un number dice kind number") {
  Riego r; r.confirmar();
  r.volcado("Zona max abierta", "600", "0", "3600");
  tilde(r, "Escalonar l\xC3\xA1mparas", true);
  auto doc = r.settings();
  CHECK_EQ(doc.size(), 2U);
  const auto sw = find_setting(doc, "switch/Escalonar l\xC3\xA1mparas");
  CHECK(!sw.isNull());
  if (!sw.isNull()) {
    CHECK_EQ(std::string(sw["kind"].as<const char *>()), std::string("switch"));
    CHECK_EQ(std::string(sw["name"].as<const char *>()), std::string("Escalonar l\xC3\xA1mparas"));
    CHECK_NEAR(sw["value"].as<float>(), 1.0f, 0.001);
    CHECK(sw["config"].as<bool>());
    CHECK(sw["min"].isNull());
    CHECK(sw["max"].isNull());
    CHECK(sw["unit"].isNull());
  }
  CHECK_EQ(std::string(find_setting(doc, "number/Zona max abierta")["kind"].as<const char *>()), std::string("number"));
  tilde(r, "Escalonar l\xC3\xA1mparas", false, false);  // un estado posterior no trae la categoría
  doc = r.settings();
  CHECK_NEAR(find_setting(doc, "switch/Escalonar l\xC3\xA1mparas")["value"].as<float>(), 0.0f, 0.001);
}

TEST_CASE("ajustes: un switch config nunca se ofrece para atar como salida, pero uno común sí") {
  Riego r; r.confirmar();
  tilde(r, "Escalonar l\xC3\xA1mparas", true);
  tilde(r, "Zona 2", false, false);
  const auto seen = seen_of(r);
  CHECK(!has_seen(seen, "switch/Escalonar l\xC3\xA1mparas"));
  CHECK(has_seen(seen, "switch/Zona 2"));
  // Un switch común sin categoría no es ajuste.
  CHECK_EQ(find_setting(r.settings(), "switch/Zona 2").isNull(), true);
}

TEST_CASE("ajustes: cambiar un tilde manda POST switch/<nombre>/turn_on o turn_off") {
  Riego r; r.confirmar();
  tilde(r, "Escalonar l\xC3\xA1mparas", true);
  CHECK_EQ(r.post("devices/setting", "{\"device\":\"riego1\",\"entity\":\"switch/Escalonar l\xC3\xA1mparas\",\"value\":0}").status, 200);
  CHECK_EQ(r.post("devices/setting", "{\"device\":\"riego1\",\"entity\":\"switch/Escalonar l\xC3\xA1mparas\",\"value\":1}").status, 200);
  const auto out = r.m.take_outbox();
  CHECK_EQ(out.size(), 2U);
  if (out.size() == 2) {
    CHECK_EQ(out[0].method, std::string("POST"));
    CHECK_EQ(out[0].path, std::string("/switch/Escalonar%20l%C3%A1mparas/turn_off"));
    CHECK_EQ(out[1].path, std::string("/switch/Escalonar%20l%C3%A1mparas/turn_on"));
    CHECK_EQ(out[0].host, std::string("127.0.0.9"));
    CHECK(out[0].purpose == HttpRequest::Purpose::COMMAND);
    CHECK(!out[0].energizes);
  }
}

TEST_CASE("ajustes: un tilde rechaza lo que no es 0 o 1, y un switch común no se cambia por aquí") {
  Riego r; r.confirmar();
  tilde(r, "Escalonar l\xC3\xA1mparas", true);
  tilde(r, "Zona 2", false, false);
  for (const char *v : {"2", "0.5", "-1", "\"1\"", "true", "null"})
    CHECK_EQ(r.post("devices/setting", std::string("{\"device\":\"riego1\",\"entity\":\"switch/Escalonar l\xC3\xA1mparas\",\"value\":") + v + "}").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"switch/Zona 2","value":1})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"switch/Bomba","value":1})").status, 400);
  CHECK_EQ(r.m.take_outbox().size(), 0U);
}

TEST_CASE("ajustes: atar un switch config como salida no lo vuelve salida (no entra en el arbitraje ni se apaga al restaurar)") {
  Riego r; r.confirmar();
  tilde(r, "Escalonar l\xC3\xA1mparas", true);
  const DeviceGateway &g = r.m.gateway();
  Device d; d.id = "riego1"; d.driver = DriverKind::ESPHOME;
  bool climate = false;
  CHECK(!g.output_link(d, EntityLink{"switch/Escalonar l\xC3\xA1mparas", "riego1/x", ""}, climate));
  CHECK(g.output_link(d, EntityLink{"switch/Zona 2", "riego1/zona2", ""}, climate));
}

// ---- button de configuración (entity_category config): un press que es un ajuste, no una salida ----
namespace {
void boton(Riego &r, const std::string &name, bool with_category = true) {
  // Forma del volcado de un button de ESPHome: id y name, sin state; la categoría config viene en el volcado.
  const std::string data = "{\"id\":\"button/" + name + "\",\"domain\":\"button\",\"name\":\"" + name + "\"" +
      (with_category ? ",\"entity_category\":1" : "") + "}";
  r.m.on_esphome_event("riego1", SseEvent{"state", data, ""}, r.wall, r.ms);
}
}  // namespace

TEST_CASE("ajustes: un button config es un ajuste kind button con valor null; uno sin categoria no es ajuste") {
  Riego r; r.confirmar();
  boton(r, "Calibrar CO2");
  boton(r, "Reiniciar", false);
  const auto doc = r.settings();
  const auto b = find_setting(doc, "button/Calibrar CO2");
  CHECK(!b.isNull());
  if (!b.isNull()) {
    CHECK_EQ(std::string(b["kind"].as<const char *>()), std::string("button"));
    CHECK_EQ(std::string(b["name"].as<const char *>()), std::string("Calibrar CO2"));
    CHECK(b["value"].isNull());
    CHECK(b["config"].as<bool>());
    CHECK(b["unit"].isNull());
  }
  CHECK(find_setting(doc, "button/Reiniciar").isNull());
}

TEST_CASE("ajustes: un button config no se ofrece para atar como salida, uno sin categoria si") {
  Riego r; r.confirmar();
  boton(r, "Calibrar CO2");
  boton(r, "Reiniciar", false);
  const auto seen = seen_of(r);
  CHECK(!has_seen(seen, "button/Calibrar CO2"));
  CHECK(has_seen(seen, "button/Reiniciar"));
}

TEST_CASE("ajustes: apretar un button config manda POST button/<nombre>/press; el valor no cuenta y uno sin categoria se rechaza") {
  Riego r; r.confirmar();
  boton(r, "Calibrar CO2");
  boton(r, "Reiniciar", false);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"button/Calibrar CO2","value":1})").status, 200);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"button/Calibrar CO2","value":0})").status, 200);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"button/Reiniciar","value":1})").status, 400);
  CHECK_EQ(r.post("devices/setting", R"({"device":"riego1","entity":"button/Calibrar CO2","value":"1"})").status, 400);
  const auto out = r.m.take_outbox();
  CHECK_EQ(out.size(), 2U);
  if (out.size() == 2) {
    CHECK_EQ(out[0].method, std::string("POST"));
    CHECK_EQ(out[0].path, std::string("/button/Calibrar%20CO2/press"));
    CHECK_EQ(out[1].path, std::string("/button/Calibrar%20CO2/press"));
    CHECK_EQ(out[0].host, std::string("127.0.0.9"));
    CHECK(out[0].purpose == HttpRequest::Purpose::COMMAND);
    CHECK(!out[0].energizes);
  }
}

namespace {
// Estado de un text_sensor (Calibracion CO2 y similares). entity_category 2 = diagnostico; < 0 = el evento no la trae.
void estado_texto(Riego &r, const char *device, const std::string &name, const std::string &value, int category) {
  std::string data = "{\"id\":\"text_sensor/" + name + "\",\"name\":\"" + name + "\",\"state\":\"" + value +
      "\",\"value\":\"" + value + "\"";
  if (category >= 0) data += ",\"entity_category\":" + std::to_string(category);
  data += "}";
  r.m.on_esphome_event(device, SseEvent{"state", data, ""}, r.wall, r.ms);
}
JsonDocument diagnosticos_de(Riego &r, const char *device) {
  auto doc = json(r.get("devices").body);
  for (JsonObject d : doc["devices"].as<JsonArray>())
    if (d["id"] == device) { JsonDocument out; out.set(d["diagnostics"]); return out; }
  JsonDocument none; return none;
}
}  // namespace

TEST_CASE("diagnosticos: un text_sensor sin categoria y no conocido no es diagnostico") {
  Riego r;
  r.confirmar();
  estado_texto(r, "riego1", "Calibracion CO2", "ok", -1);
  JsonDocument diag = diagnosticos_de(r, "riego1");
  CHECK(diag.is<JsonArrayConst>());  // el contrato trae diagnostics en cada equipo, aunque vacio
  CHECK_EQ(diag.size(), 0U);
}

TEST_CASE("diagnosticos: el volcado diagnostico se lista, un estado posterior actualiza su valor y un renombre lo conserva") {
  Riego r;
  CHECK_EQ(r.post("devices/add", R"({"id":"cp-riego","driver":"esphome","host":"127.0.0.9"})").status, 200);
  estado_texto(r, "cp-riego", "Calibracion CO2", "sin calibrar", 2);
  estado_texto(r, "cp-riego", "Calibracion CO2", "ok", -1);
  auto antes = diagnosticos_de(r, "cp-riego");
  CHECK_EQ(antes.size(), 1U);
  CHECK(find_setting(antes, "text_sensor/Calibracion CO2")["value"] == "ok");
  CHECK_EQ(r.post("devices/confirm", R"({"id":"cp-riego","new_id":"riego1","kind":"riego","links":[
      {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
      {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}]})").status, 200);
  auto despues = diagnosticos_de(r, "riego1");
  CHECK_EQ(despues.size(), 1U);
  CHECK(find_setting(despues, "text_sensor/Calibracion CO2")["value"] == "ok");
}

TEST_CASE("diagnosticos: un equipo lista como mucho 8 y un conocido sigue actualizando con el tope lleno") {
  Riego r;
  r.confirmar();
  for (int i = 1; i <= 9; ++i) estado_texto(r, "riego1", "Diag " + std::to_string(i), "ok", 2);
  auto diag = diagnosticos_de(r, "riego1");
  CHECK_EQ(diag.size(), 8U);
  CHECK(!find_setting(diag, "text_sensor/Diag 1").isNull());
  CHECK(find_setting(diag, "text_sensor/Diag 9").isNull());
  estado_texto(r, "riego1", "Diag 1", "no tomo", -1);
  auto despues = diagnosticos_de(r, "riego1");
  CHECK(find_setting(despues, "text_sensor/Diag 1")["value"] == "no tomo");
}

TEST_CASE("settings: los avisos de fabrica son los de hoy y un settings viejo los toma") {
  JsonDocument old = json(R"({"mqtt_port":1884})");
  MasterSettings s;
  std::string error;
  CHECK(read_master_settings(old.as<JsonObjectConst>(), s, error));
  CHECK_EQ(s.alert_repeat_min, 0U);  // de fábrica: una sola vez
  CHECK_EQ(s.device_silent_min, 5U);
  CHECK_EQ(s.sensor_no_reading_min, 10U);
  CHECK_EQ(s.signal_max_age_s, 180U);

  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  const JsonDocument shown = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(shown["alert_repeat_min"].as<int>(), 0);
  CHECK_EQ(shown["device_silent_min"].as<int>(), 5);
  CHECK_EQ(shown["sensor_no_reading_min"].as<int>(), 10);
  CHECK_EQ(shown["signal_max_age_s"].as<int>(), 180);
  CHECK_EQ(shown["light_night_min"].as<int>(), 10);  // luz en la noche: de fábrica 10 min
}

TEST_CASE("settings: el POST de avisos se aplica en caliente y sobrevive al reinicio") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                 R"({"alert_repeat_min":30,"device_silent_min":7,"sensor_no_reading_min":20,"signal_max_age_s":300})",
                 cptest::at(10, 0), 0)
               .status,
           200);
  const JsonDocument shown = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(shown["alert_repeat_min"].as<int>(), 30);
  CHECK_EQ(shown["device_silent_min"].as<int>(), 7);
  CHECK_EQ(shown["sensor_no_reading_min"].as<int>(), 20);
  CHECK_EQ(shown["signal_max_age_s"].as<int>(), 300);

  Master again(&store, &log, nullptr);
  again.begin();
  const JsonDocument back = json(again.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(back["alert_repeat_min"].as<int>(), 30);
  CHECK_EQ(back["device_silent_min"].as<int>(), 7);
  CHECK_EQ(back["sensor_no_reading_min"].as<int>(), 20);
  CHECK_EQ(back["signal_max_age_s"].as<int>(), 300);
}

TEST_CASE("settings: si el guardado en disco falla, el POST responde 500 con el aviso de guardado parcial y rige en caliente") {
  struct FailStore : cptest::ConfiguredStore {
    bool load(const std::string &, std::string &) override { return false; }
    bool save(const std::string &, const std::string &) override { return false; }
  } store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  const auto res = m.api("POST", "/cp/api/settings", "",
                         R"({"alert_repeat_min":30,"device_silent_min":7,"sensor_no_reading_min":20,"signal_max_age_s":300})",
                         cptest::at(10, 0), 0);
  CHECK_EQ(res.status, 500);
  CHECK(res.body.find("Aplicado, pero no se pudo guardar: rige hasta que el master reinicie") != std::string::npos);
  const JsonDocument shown = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(shown["alert_repeat_min"].as<int>(), 30);
}

TEST_CASE("settings: un aviso fuera de rango, con decimales o como texto rechaza el POST entero") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  const char *bad[] = {
      R"({"alert_repeat_min":121})",
      R"({"device_silent_min":61})",
      R"({"sensor_no_reading_min":0})",
      R"({"sensor_no_reading_min":121})",
      R"({"signal_max_age_s":59})",
      R"({"signal_max_age_s":601})",
      R"({"signal_max_age_s":-1})",
      R"({"alert_repeat_min":10.5})",
      R"({"alert_repeat_min":"10"})",
      R"({"alert_repeat_min":4294967296})",
      R"({"device_silent_min":9,"alert_repeat_min":-1})",
  };
  for (const char *body : bad) {
    CHECK_EQ(m.api("POST", "/cp/api/settings", "", body, cptest::at(10, 0), 0).status, 400);
  }
  const JsonDocument shown = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(shown["alert_repeat_min"].as<int>(), 0);
  CHECK_EQ(shown["device_silent_min"].as<int>(), 5);
  CHECK_EQ(shown["sensor_no_reading_min"].as<int>(), 10);
  CHECK_EQ(shown["signal_max_age_s"].as<int>(), 180);

  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                 R"({"alert_repeat_min":0,"device_silent_min":60,"sensor_no_reading_min":1,"signal_max_age_s":600})",
                 cptest::at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                 R"({"alert_repeat_min":120,"device_silent_min":1,"sensor_no_reading_min":120,"signal_max_age_s":60})",
                 cptest::at(10, 0), 0)
               .status,
           200);
  const JsonDocument edge = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_EQ(edge["alert_repeat_min"].as<int>(), 120);
  CHECK_EQ(edge["device_silent_min"].as<int>(), 1);
  CHECK_EQ(edge["sensor_no_reading_min"].as<int>(), 120);
  CHECK_EQ(edge["signal_max_age_s"].as<int>(), 60);
}

TEST_CASE("avisos globales: alta menor que baja, o igual, rechaza el POST entero y no muta nada") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"temp_high_c":30,"temp_low_c":10})", cptest::at(10, 0), 0).status, 200);
  // Un campo válido junto a un par inválido: el POST entero se rechaza, el alert_repeat_min tampoco cambia.
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"alert_repeat_min":7,"temp_high_c":5,"temp_low_c":10})", cptest::at(10, 0), 0).status,
           400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"temp_high_c":20,"temp_low_c":20})", cptest::at(10, 0), 0).status, 400);
  const JsonDocument kept = json(m.api("GET", "/cp/api/settings", "", "", cptest::at(10, 0), 0).body);
  CHECK_NEAR(kept["temp_high_c"].as<float>(), 30.0, 1e-6);
  CHECK_NEAR(kept["temp_low_c"].as<float>(), 10.0, 1e-6);
  CHECK_EQ(kept["alert_repeat_min"].as<int>(), 0);
  // Alta en 0 = no avisa: la baja puede quedar por encima de ella.
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"temp_high_c":0,"temp_low_c":40})", cptest::at(10, 0), 0).status, 200);
}

TEST_CASE("salidas: una lámpara va en NA; la API no suma un borne en NC ni pasa una lámpara a NC") {
  Potencia p;
  const auto ajuste = [&](const char *nombre, bool on) {
    p.m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"switch/)") + nombre + R"(","name":")" + nombre +
        R"(","state":")" + (on ? "ON" : "OFF") + R"(","value":)" + (on ? "true" : "false") + R"(,"entity_category":1})", ""}, p.wall, p.ms);
  };
  ajuste("Salida 1 en Lámparas", true);
  ajuste("Salida 1 NC", false);
  ajuste("Salida 2 en Lámparas", false);
  ajuste("Salida 2 NC", true);
  p.m.take_outbox();
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"switch/Salida 1 NC","value":1})").status, 409);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"switch/Salida 2 en Lámparas","value":1})").status, 409);
  CHECK(p.m.take_outbox().empty());
  // Lo que no arma una lámpara en NC pasa: sacar del grupo, volver a NA, NC fuera del grupo.
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"switch/Salida 1 en Lámparas","value":0})").status, 200);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"switch/Salida 2 NC","value":0})").status, 200);
  CHECK_EQ(p.post("devices/setting", R"({"device":"pot1","entity":"switch/Salida 2 NC","value":1})").status, 200);
}

namespace {
// La Potencia con lo que informa un nodo que tiene válvula: el select del puerto, los contactos y un sensor de CO2.
struct ConValvula : Potencia {
  ConValvula() { volcado("CO2 tope por hora", 120); }
  void contacto(int n, bool nc) {
    const std::string nombre = "Salida " + std::to_string(n) + " NC";
    m.on_esphome_event("pot1", SseEvent{"state", R"({"id":"switch/)" + nombre + R"(","name":")" + nombre + R"(","state":")" +
        (nc ? "ON" : "OFF") + R"(","value":)" + (nc ? "true" : "false") + R"(,"entity_category":1})", ""}, wall, ms);
  }
  void puerto(const char *canal) {
    m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":")") +
        canal + R"(","option":["CH1","CH2","CH3"],"entity_category":1})", ""}, wall, ms);
  }
  ApiResponse roles(const char *salida1, const char *salida2) {
    return post("devices/confirm", std::string(R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/salida1","role":")") + salida1 + R"("},
      {"entity":"switch/Salida 2","key":"pot1/salida2","role":")" + salida2 + R"("},
      {"entity":"sensor/CO2","key":"pot1/co2","role":""}]})");
  }
  ApiResponse nc(int n, int valor) {
    return post("devices/setting", R"({"device":"pot1","entity":"switch/Salida )" + std::to_string(n) + R"( NC","value":)" +
        std::to_string(valor) + "}");
  }
  ApiResponse elegir(const char *canal) {
    return post("devices/setting", std::string(R"({"device":"pot1","entity":"select/Puerto de la válvula CO2","value":")") + canal + "\"}");
  }
};
}  // namespace

TEST_CASE("válvula de CO2: va en NA; la API no la pasa a NC, ni la lleva ni la asigna a un borne en NC") {
  ConValvula p;
  p.puerto("CH1");
  p.contacto(1, false);
  p.contacto(2, true);
  p.m.take_outbox();
  // El borne que el nodo tiene como válvula, aunque todavía no tenga la función.
  const auto a_nc = p.nc(1, 1);
  CHECK_EQ(a_nc.status, 409);
  CHECK(a_nc.body.find("CH1 es la válvula de CO₂: va en NA") != std::string::npos);
  const auto a_ch2 = p.elegir("CH2");
  CHECK_EQ(a_ch2.status, 409);
  CHECK(a_ch2.body.find("CH2 está en NC") != std::string::npos);
  CHECK(p.m.take_outbox().empty());
  const auto rol = p.roles("", "co2_valvula");
  CHECK_EQ(rol.status, 409);
  CHECK(rol.body.find("CH2 está en NC") != std::string::npos);
  // Con CH2 en NA entra; y desde ahí tampoco sale a NC, aunque el nodo todavía informe el puerto viejo.
  CHECK_EQ(p.nc(2, 0).status, 200);
  p.contacto(2, false);
  CHECK_EQ(p.roles("", "co2_valvula").status, 200);
  CHECK_EQ(p.nc(2, 1).status, 409);
  CHECK_EQ(p.elegir("CH2").status, 200);
  p.puerto("CH2");
  // El borne que dejó de ser la válvula vuelve a elegir contacto. Uno sin dato de contacto se comporta como siempre.
  CHECK_EQ(p.nc(1, 1).status, 200);
  CHECK_EQ(p.elegir("CH3").status, 200);
}

TEST_CASE("válvula de CO2: la que ya estaba en NC avisa, no se le cambia el contacto y se puede reconfirmar") {
  ConValvula p;
  const std::string aviso = "valvula-nc:pot1/salida1";
  p.puerto("CH1");
  CHECK_EQ(p.roles("co2_valvula", "").status, 200);
  CHECK_EQ(p.m.room().alerts().active().count(aviso), 0U);  // sin dato del contacto no hay aviso
  p.m.take_outbox();
  p.contacto(1, true);
  const auto &activos = p.m.room().alerts().active();
  CHECK_EQ(activos.count(aviso), 1U);
  if (activos.count(aviso)) CHECK(activos.at(aviso).text.find("está en NC") != std::string::npos);
  CHECK_EQ(p.roles("co2_valvula", "").status, 200);
  for (const auto &r : p.m.take_outbox()) CHECK(r.path.find("NC") == std::string::npos);
  CHECK_EQ(p.nc(1, 0).status, 200);
  CHECK_EQ(activos.count(aviso), 1U);  // recién se cierra cuando el nodo lo informa
  p.contacto(1, false);
  CHECK_EQ(activos.count(aviso), 0U);
  // Sacarle la función también lo cierra.
  p.contacto(1, true);
  CHECK_EQ(activos.count(aviso), 1U);
  CHECK_EQ(p.roles("", "").status, 200);
  CHECK_EQ(activos.count(aviso), 0U);
}

TEST_CASE("válvula de CO2: se asigna a otro borne y no abre hasta que el nodo confirma el puerto") {
  Potencia p;
  const auto puerto = [&](const char *canal) {
    p.m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":")") +
        canal + R"(","option":["CH1","CH2","CH3","CH4","CH5","CH6","CH7","CH8","CH9","CH10","CH11","CH12"],"entity_category":1})", ""}, p.wall, p.ms);
  };
  p.volcado("CO2 tope por hora", 120);
  p.volcado("Salida 1 max prendido", 0);  // sin tope de pulso propio: lo pone la ruta por Valvula CO2
  puerto("CH2");
  const auto conf = p.post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
    {"entity":"switch/Salida 1","key":"pot1/salida1","role":"co2_valvula","apagar_sin_dueno":true},
    {"entity":"switch/Salida 2","key":"pot1/salida2","role":""},
    {"entity":"sensor/CO2","key":"pot1/co2","role":""}]})");
  CHECK_EQ(conf.status, 200);  // sin «Salida 1 max prendido»: alcanza con que el selector ofrezca CH1
  p.m.take_outbox();
  const auto retenida = p.post("manual", R"({"output":"pot1/salida1","on":true,"minutes":1})");
  CHECK_EQ(retenida.status, 409);
  CHECK(retenida.body.find("borne de la válvula") != std::string::npos);
  CHECK(p.m.take_outbox().empty());
  puerto("CH1");
  const auto libre = p.post("manual", R"({"output":"pot1/salida1","on":true,"minutes":1})");
  CHECK_EQ(libre.status, 200);
}

// La web dejó de copiar co2_port_pending. Contra el código sin ese cambio, el primer CHECK de valve_port falla
// («sin campo», el campo no existe en /state).
TEST_CASE("válvula de CO2: /state publica por salida el borne pedido y si el nodo lo confirmó") {
  Potencia p;
  const auto puerto = [&](const char *canal) {
    p.m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":")") +
        canal + R"(","option":["CH1","CH2","CH3","CH4","CH5","CH6","CH7","CH8","CH9","CH10","CH11","CH12"],"entity_category":1})", ""}, p.wall, p.ms);
  };
  // Lo que dice /state de la salida: "sin campo" o "CHN pendiente|confirmado".
  const auto borne = [&](const char *key) {
    JsonDocument doc;
    deserializeJson(doc, p.m.api("GET", "/cp/api/state", "", "", p.wall, p.ms).body);
    for (JsonObjectConst o : doc["outputs"].as<JsonArrayConst>()) {
      if (o["key"] != key) continue;
      if (o["valve_port"].isUnbound()) return std::string("sin campo");
      return o["valve_port"]["channel"].as<std::string>() + (o["valve_port"]["confirmed"].as<bool>() ? " confirmado" : " pendiente");
    }
    return std::string("sin salida");
  };
  p.volcado("CO2 tope por hora", 120);
  p.volcado("Salida 1 max prendido", 0);
  puerto("CH2");
  CHECK_EQ(p.post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
    {"entity":"switch/Salida 1","key":"pot1/salida1","role":"co2_valvula","apagar_sin_dueno":true},
    {"entity":"switch/Salida 2","key":"pot1/salida2","role":""},
    {"entity":"sensor/CO2","key":"pot1/co2","role":""}]})").status, 200);
  CHECK_EQ(borne("pot1/salida1"), "CH1 pendiente");
  CHECK_EQ(borne("pot1/salida2"), "sin campo");
  puerto("CH1");
  CHECK_EQ(borne("pot1/salida1"), "CH1 confirmado");
}

// Los bordes de valve_port. Es cobertura: con co2_route_ correcto, pasa también
// contra la base. Un nodo viejo sin el select y un canal que el select no ofrece no van por el select (sin campo). El rol
// viejo «co2» (sólo llega restaurando, el alta lo rechaza) está en test_co2_sigue_rol.cpp.
TEST_CASE("válvula de CO2: valve_port falta en un nodo sin el select o con un canal que el select no ofrece") {
  const auto borne = [](Potencia &p, const char *key) {
    JsonDocument doc;
    deserializeJson(doc, p.m.api("GET", "/cp/api/state", "", "", p.wall, p.ms).body);
    for (JsonObjectConst o : doc["outputs"].as<JsonArrayConst>()) {
      if (o["key"] != key) continue;
      if (o["valve_port"].isUnbound()) return std::string("sin campo");
      return o["valve_port"]["channel"].as<std::string>() + (o["valve_port"]["confirmed"].as<bool>() ? " confirmado" : " pendiente");
    }
    return std::string("sin salida");
  };
  const auto puerto = [](Potencia &p, const char *canal, const char *opciones) {
    p.m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":")") +
        canal + R"(","option":[)" + opciones + R"(],"entity_category":1})", ""}, p.wall, p.ms);
  };
  const auto valvula = [](Potencia &p, const char *rol) {
    return p.post("devices/confirm", std::string(R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/salida1","role":")") + rol + R"(","apagar_sin_dueno":true},
      {"entity":"switch/Salida 2","key":"pot1/salida2","role":""},
      {"entity":"sensor/CO2","key":"pot1/co2","role":""}]})").status;
  };
  {  // nodo viejo, sin el select: la válvula va por la Salida común con su tope
    Potencia p;
    p.volcado("Salida 1 max prendido", 30);
    CHECK_EQ(valvula(p, "co2_valvula"), 200);
    CHECK_EQ(borne(p, "pot1/salida1"), "sin campo");
  }
  {  // el select no ofrece el canal de la salida
    Potencia p;
    p.volcado("Salida 1 max prendido", 30);
    puerto(p, "CH7", R"("CH7","CH8")");
    CHECK_EQ(valvula(p, "co2_valvula"), 200);
    CHECK_EQ(borne(p, "pot1/salida1"), "sin campo");
  }
}

TEST_CASE("válvula de CO2: Equipos publica cuánto estuvo abierta en la última hora y la lectura vence") {
  Potencia p;
  // Lo que dice /devices de la apertura: "sin campo", "null" o el número.
  const auto hora = [&]() {
    JsonDocument doc;
    deserializeJson(doc, p.m.api("GET", "/cp/api/devices", "", "", p.wall, p.ms).body);
    const auto v = doc["devices"][0]["co2_valve_hour_s"];
    if (v.isUnbound()) return std::string("sin campo");
    if (v.isNull()) return std::string("null");
    return std::to_string(v.as<int>());
  };
  CHECK_EQ(hora(), "sin campo");
  p.m.on_esphome_event("pot1", SseEvent{"state", R"({"id":"sensor/CO2 valvula ultima hora","name":"CO2 valvula ultima hora","value":150,"state":"150 s","uom":"s"})", ""}, p.wall, p.ms);
  CHECK_EQ(hora(), "150");
  p.ms += 181000;
  CHECK_EQ(hora(), "null");
}
