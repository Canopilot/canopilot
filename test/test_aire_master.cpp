// Consigna del aire en el master: un nodo Aire (switch/Aire + number/Consigna) y un Clima, por la API y el stream.
// El master manda el number del nodo y el ON del switch; nunca un OFF.
#include <ArduinoJson.h>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::map<std::string, int> writes;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    writes[key]++;
    return true;
  }
};

struct Aire {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  int64_t second{10 * 3600};  // 10:00, de día en vege (luces 06:00 a 00:00, objetivo de día 25 °C)
  uint32_t ms{1000};
  float consigna{25.0f};
  float outlet{NAN};
  bool reporte_on{true};
  bool aire_habla{true};  // false: el nodo Aire deja de mandar eventos (colgado, sin señal)
  bool estimated_time{false};
  std::vector<HttpRequest> sent;

  explicit Aire(bool apagar_sin_dueno = false) {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"aire1","driver":"esphome","host":"127.0.0.7"})").status, 200);
    CHECK_EQ(post("devices/confirm", std::string(R"({"id":"aire1","kind":"aire","links":[
      {"entity":"switch/Aire","key":"aire1/aire","role":"aire","apagar_sin_dueno":)") +
                                         (apagar_sin_dueno ? "true" : "false") + "}]}")
                 .status,
             200);
    CHECK_EQ(post("devices/add", R"({"id":"clima1","driver":"esphome","host":"127.0.0.6"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"clima1","kind":"clima","links":[
      {"entity":"sensor/Temp","key":"clima1/temp","role":""}]})").status, 200);
    volcado();
    m.take_outbox();
  }
  Aire(const MemStore &saved, float initial, int64_t start)
      : store(saved), second(start), consigna(initial) {
    m.begin();
    volcado();
    m.take_outbox();
  }
  WallTime wall() const {
    auto wall = cptest::at_second(second);
    wall.est = estimated_time;
    return wall;
  }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall(), ms); }
  void evento_aire(const char *json) { m.on_esphome_event("aire1", SseEvent{"state", json, ""}, wall(), ms); }
  void asistente_publico() {
    evento_aire(R"({"id":"select/Tipo","name":"Tipo","state":"Frío","option":["Frío","Frío y calor"]})");
    evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Midea IR","option":["Sin elegir","Midea IR","Coolix"]})");
    evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","entity_category":2,"state":"{\"estado\":\"idle\"}"})");
  }
  // El nodo muestra su consigna (volcado inicial, con límites).
  void volcado(const char *min = "17", const char *max = "30", const char *step = "1") {
    char buf[256];
    snprintf(buf, sizeof(buf),
             R"({"id":"number/Consigna","name":"Consigna","state":"%g °C","value":%g,"min_value":"%s","max_value":"%s","step":"%s","mode":1,"uom":"°C"})",
             static_cast<double>(consigna), static_cast<double>(consigna), min, max, step);
    m.on_esphome_event("aire1", SseEvent{"state", buf, ""}, wall(), ms);
  }
  void temp(float value) {
    char buf[160];
    snprintf(buf, sizeof(buf), R"({"id":"sensor/Temp","name":"Temp","state":"%.1f °C","value":%.2f,"uom":"°C"})",
             static_cast<double>(value), static_cast<double>(value));
    const std::string report = std::isfinite(value) ? buf : R"({"id":"sensor/Temp","name":"Temp","state":"NA","value":null,"uom":"°C"})";
    m.on_esphome_event("clima1", SseEvent{"state", report, ""}, wall(), ms);
    if (!aire_habla) return;
    if (std::isfinite(outlet)) {
      snprintf(buf, sizeof(buf), R"({"id":"sensor/Salida del aire","name":"Salida del aire","state":"%g °C","value":%g,"uom":"°C"})",
               static_cast<double>(outlet), static_cast<double>(outlet));
      evento_aire(buf);
    }
    evento_aire(reporte_on ? R"({"id":"switch/Aire","name":"Aire","state":"ON","value":true})"
                           : R"({"id":"switch/Aire","name":"Aire","state":"OFF","value":false})");
  }
  // Corre `minutes` de a 30 s con el canopy en `value`. El nodo aplica la consigna que le llega.
  void run(float minutes, float value) {
    const int n = static_cast<int>(minutes * 2.0f);
    for (int i = 0; i < n; i++) {
      temp(value);
      m.tick(wall(), ms);
      for (auto &r : m.take_outbox()) {
        const auto p = r.path.find("/number/Consigna/set?value=");
        if (p != std::string::npos) {
          consigna = std::stof(r.path.substr(p + 27));
          volcado();
        }
        sent.push_back(std::move(r));
      }
      second += 30;
      ms += 30000U;
    }
  }
  void plant(float minutes, float offset = 1.65f) {
    for (int i = 0; i < static_cast<int>(minutes * 2); i++) run(0.5f, consigna + offset);
  }
  int count_prefix(const std::string &prefix) const {
    int n = 0;
    for (const auto &r : sent)
      if (r.path.compare(0, prefix.size(), prefix) == 0) n++;
    return n;
  }
  int count(const std::string &path) const {
    int n = 0;
    for (const auto &r : sent)
      if (r.path == path) n++;
    return n;
  }
  bool any_off() const {
    for (const auto &r : sent)
      if (r.path.find("/switch/Aire/turn_off") != std::string::npos) return true;
    return false;
  }
  bool alert_active(const char *key) {
    JsonDocument d;
    CHECK(!deserializeJson(d, get("alerts").body));
    for (JsonObject x : d["active"].as<JsonArray>())
      if (x["key"] == key) return true;
    return false;
  }
  JsonDocument state() {
    JsonDocument d;
    CHECK(!deserializeJson(d, get("state").body));
    return d;
  }
};
}  // namespace

TEST_CASE("aire memoria: aprende en Store y tras reiniciar arranca en la mejor sin alternar") {
  Aire a;
  // Aísla la persistencia: el ensayo anterior registraba también la consigna inicial a los 30 min.
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_max_c":1,"band_c":0.3,"franja_settle_min":0}})").status, 200);
  a.consigna = 22;
  a.volcado();
  a.plant(125);
  CHECK_NEAR(a.consigna, 23, 0.01);
  CHECK(a.store.data.count("aire_learn") == 1);
  JsonDocument learned;
  CHECK(!deserializeJson(learned, a.store.data["aire_learn"]));
  CHECK(learned["entries"].size() >= 3);
  for (JsonObjectConst entry : learned["entries"].as<JsonArrayConst>()) {
    CHECK_NEAR(entry["target_c"].as<float>(), 25, 0.01);
    CHECK(entry["measured_at"].as<int64_t>() > a.wall().epoch_s - 3 * 3600);
  }
  const int writes = a.store.writes["aire_learn"];
  a.run(1, 24.65f);  // sin revisión nueva: no escribe flash en cada tick
  CHECK_EQ(a.store.writes["aire_learn"], writes);
  Aire reboot(a.store, 24, a.second);
  reboot.plant(0.5f);
  CHECK_NEAR(reboot.consigna, 23, 0.01);  // aplica la mejor al arrancar, sin esperar otro ensayo
  const int changes = reboot.count_prefix("/number/Consigna/set");
  reboot.plant(240);
  CHECK_NEAR(reboot.consigna, 23, 0.01);
  CHECK_EQ(reboot.count_prefix("/number/Consigna/set"), changes);

  // El reloj estimado del boot no demuestra que siga fresco. Al sincronizar aplica la mejor sin otro ensayo.
  Aire pending_clock(a.store, 24, a.second);
  pending_clock.estimated_time = true;
  const int before_clock = pending_clock.store.writes["aire_learn"];
  pending_clock.plant(0.5f);
  CHECK_NEAR(pending_clock.consigna, 24, 0.01);
  CHECK_EQ(pending_clock.store.writes["aire_learn"], before_clock);
  pending_clock.estimated_time = false;
  pending_clock.plant(0.5f);
  CHECK_NEAR(pending_clock.consigna, 23, 0.01);
}

TEST_CASE("aire memoria: mas de 72 horas borra el registro y vuelve a ensayar como nuevo") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_max_c":1,"band_c":0.3}})").status, 200);
  a.store.data["aire_learn"] = std::string(R"({"v":1,"entries":[{"franja":"dia","setpoint_c":24,"error_c":0.55,"target_c":25,"measured_at":)") +
      std::to_string(a.wall().epoch_s - 72 * 3600 - 1) + "}]}";
  Aire reboot(a.store, 23, a.second);
  reboot.plant(0.5f);
  JsonDocument saved;
  CHECK(!deserializeJson(saved, reboot.store.data["aire_learn"]));
  CHECK_EQ(saved["entries"].size(), size_t{0});
  reboot.plant(31);
  CHECK_NEAR(reboot.consigna, 24, 0.01);  // el vecino vencido ya no lo bloquea
}

TEST_CASE("aire memoria: otro objetivo conserva lo aprendido y lo compara contra el nuevo") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_max_c":1,"band_c":0.3}})").status, 200);
  const std::string stamp = std::to_string(a.wall().epoch_s);
  a.store.data["aire_learn"] = std::string(R"({"v":1,"entries":[{"franja":"dia","setpoint_c":24,"error_c":0.55,"target_c":26,"measured_at":)") + stamp +
      R"(},{"franja":"noche","setpoint_c":22,"error_c":0,"target_c":99,"measured_at":)" + stamp + "}]}";
  Aire reboot(a.store, 23, a.second);
  reboot.plant(0.5f);
  JsonDocument saved;
  CHECK(!deserializeJson(saved, reboot.store.data["aire_learn"]));
  CHECK_EQ(saved["entries"].size(), size_t{2});
  // Con 24 el canopy quedó en 26,55: contra 25 es +1,55, así que retoma un grado abajo, 23.
  CHECK_NEAR(reboot.consigna, 23, 0.01);
}

TEST_CASE("aire memoria: a las 72 horas sigue fresco y remedir renueva solo esa consigna") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_max_c":1,"band_c":0.3}})").status, 200);
  const int64_t measured = a.wall().epoch_s - 72 * 3600;
  a.store.data["aire_learn"] = std::string(R"({"v":1,"entries":[{"franja":"dia","setpoint_c":23,"error_c":-0.45,"target_c":25,"measured_at":)") +
      std::to_string(measured) + "}]}";
  Aire boundary(a.store, 24, a.second);
  boundary.plant(0.5f);
  CHECK_NEAR(boundary.consigna, 23, 0.01);

  // Dos registros próximos a vencer, con margen para la nueva espera de arranque y la revisión limpia.
  // Sólo se vuelve a medir la consigna activa; dos horas después debe vencer la otra.
  const int64_t old = a.wall().epoch_s - 70 * 3600;
  a.store.data["aire_learn"] = std::string(R"({"v":1,"entries":[{"franja":"dia","setpoint_c":23,"error_c":-0.45,"target_c":25,"measured_at":)") +
      std::to_string(old) + R"(},{"franja":"dia","setpoint_c":24,"error_c":0.55,"target_c":25,"measured_at":)" + std::to_string(old) + "}]}";
  Aire renewed(a.store, 23, a.second);
  renewed.plant(61);  // remide con una ventana entera después de la espera de arranque
  JsonDocument saved;
  CHECK(!deserializeJson(saved, renewed.store.data["aire_learn"]));
  CHECK_EQ(saved["entries"].size(), size_t{2});
  for (JsonObjectConst entry : saved["entries"].as<JsonArrayConst>()) {
    if (entry["setpoint_c"] == 23) CHECK(entry["measured_at"].as<int64_t>() > old);
    else CHECK_EQ(entry["measured_at"].as<int64_t>(), old);
  }
  renewed.second += 2 * 3600;  // uptime no prueba frescura: vence por hora real
  renewed.plant(0.5f);
  CHECK(!deserializeJson(saved, renewed.store.data["aire_learn"]));
  CHECK_EQ(saved["entries"].size(), size_t{1});
  CHECK_EQ(saved["entries"][0]["setpoint_c"].as<int>(), 23);
  renewed.plant(31);
  CHECK_NEAR(renewed.consigna, 24, 0.01);
}

TEST_CASE("aire memoria: la reprueba por deriva sigue andando despues de restaurar") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_max_c":1,"band_c":0.3,"franja_settle_min":0}})").status, 200);
  a.consigna = 22;
  a.volcado();
  a.plant(331);
  Aire reboot(a.store, 23, a.second);
  reboot.plant(31);  // establece la revisión con el error aprendido antes de la deriva
  const int changes = reboot.count_prefix("/number/Consigna/set");
  reboot.plant(30, 2.45f);
  CHECK_EQ(reboot.count_prefix("/number/Consigna/set"), changes);
  reboot.plant(30, 2.45f);
  CHECK_EQ(reboot.count_prefix("/number/Consigna/set"), changes + 1);
  CHECK_NEAR(reboot.consigna, 22, 0.01);
}

TEST_CASE("aire memoria: parametros de edad y espera de puerta se guardan y validan") {
  Aire a;
  JsonDocument settings;
  CHECK(!deserializeJson(settings, a.get("settings").body));
  CHECK_EQ(settings["aire"]["learn_max_age_h"].as<int>(), 72);
  CHECK_EQ(settings["aire"]["door_settle_min"].as<int>(), 15);
  CHECK_EQ(a.post("settings", R"({"aire":{"learn_max_age_h":0}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"door_settle_min":-1}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"learn_max_age_h":24,"door_settle_min":7}})").status, 200);
  Aire reboot(a.store, 25, a.second);
  CHECK(!deserializeJson(settings, reboot.get("settings").body));
  CHECK_EQ(settings["aire"]["learn_max_age_h"].as<int>(), 24);
  CHECK_EQ(settings["aire"]["door_settle_min"].as<int>(), 7);
}

TEST_CASE("aire franja: Ajustes valida 0-240 y persiste la espera entre reinicios") {
  Aire a;
  JsonDocument settings;
  CHECK(!deserializeJson(settings, a.get("settings").body));
  CHECK_EQ(settings["aire"]["franja_settle_min"].as<int>(), 30);
  for (const auto *invalid : {"-1", "241", "1.5", "null", "true", "\"30\""}) {
    const auto response = a.post("settings", std::string(R"({"aire":{"franja_settle_min":)") + invalid + "}}");
    CHECK_EQ(response.status, 400);
    CHECK(response.body.find("franja_settle_min") != std::string::npos);
  }
  for (const int minutes : {0, 240, 45}) {
    CHECK_EQ(a.post("settings", std::string(R"({"aire":{"franja_settle_min":)") +
        std::to_string(minutes) + "}}").status, 200);
    Aire reboot(a.store, 25, a.second);
    CHECK(!deserializeJson(settings, reboot.get("settings").body));
    CHECK(settings["aire"]["franja_settle_min"].is<int>());
    CHECK_EQ(settings["aire"]["franja_settle_min"].as<int>(), minutes);
    // Un PATCH ajeno conserva el valor ya guardado.
    CHECK_EQ(reboot.post("settings", R"({"aire":{"door_settle_min":7}})").status, 200);
    CHECK(!deserializeJson(settings, reboot.get("settings").body));
    CHECK_EQ(settings["aire"]["franja_settle_min"].as<int>(), minutes);
  }
  a.store.data["settings"] = R"({"aire":{"door_settle_min":7}})";  // respaldo anterior al parámetro
  Aire old(a.store, 25, a.second);
  CHECK(!deserializeJson(settings, old.get("settings").body));
  CHECK_EQ(settings["aire"]["franja_settle_min"].as<int>(), 30);
  CHECK_EQ(settings["aire"]["door_settle_min"].as<int>(), 7);
}

TEST_CASE("aire 1c: Dinámico valida y guarda la consigna mínima y respeta el paso sin limitar la emergencia") {
  Aire a;
  JsonDocument settings;
  CHECK(!deserializeJson(settings, a.get("settings").body));
  CHECK_NEAR(settings["aire"]["min_c"].as<float>(), 20.0f, 0.01);
  CHECK_EQ(settings["aire"]["no_response_min"].as<int>(), 90);
  CHECK_EQ(a.post("settings", R"({"aire":{"min_c":16}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"max_c":20}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"min_c":26.5}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","min_c":23.5}})").status, 200);
  CHECK(!deserializeJson(settings, a.get("settings").body));
  CHECK_NEAR(settings["aire"]["min_c"].as<float>(), 23.5f, 0.01);
  a.run(90, 27.0f);
  CHECK_NEAR(a.consigna, 24.0f, 0.01);
  a.run(2, 29.0f);
  a.run(2, 31.0f);
  a.run(15, 34.0f);
  CHECK(a.state()["aire"]["emergency"] == true);
  CHECK_NEAR(a.consigna, 17.0f, 0.01);

  a.store.data["settings"] = R"({"aire":{"mode":"phase","max_c":18}})";
  Master restored{&a.store, &a.log, nullptr};
  restored.begin();
  CHECK(!deserializeJson(settings, restored.api("GET", "/cp/api/settings", "", "", a.wall(), a.ms).body));
  CHECK_NEAR(settings["aire"]["min_c"].as<float>(), 17.0f, 0.01);
  CHECK_NEAR(settings["aire"]["max_c"].as<float>(), 18.0f, 0.01);
}

TEST_CASE("aire 1c: Dinámico congela la consigna por falta de respuesta y retoma al bajar el canopy") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","min_c":17,"step_min":5,"step_max_c":1,"window_min":2,"no_response_min":20}})").status, 200);
  a.run(20, 27.4f);
  CHECK(!a.alert_active("aire:sin_respuesta"));
  a.run(5, 27.4f);
  CHECK(a.state()["aire"]["idle"] == "sin_respuesta");
  CHECK(a.state()["aire"]["why"] == "sin_respuesta");
  CHECK(a.alert_active("aire:sin_respuesta"));
  CHECK(a.consigna > 17.0f);
  const float retenida = a.consigna;
  a.run(20, 27.4f);
  CHECK_NEAR(a.consigna, retenida, 0.01);
  a.run(8, 26.9f);
  CHECK(!a.alert_active("aire:sin_respuesta"));
  CHECK(a.consigna < retenida);
}

TEST_CASE("aire 1c: sin respuesta a una baja de 3 °C usa el sensor de salida y retoma al cambiar de franja") {
  for (const auto &caso : {std::make_pair(21.0f, "está enfriando pero no le alcanza la potencia"),
                           std::make_pair(25.0f, "no está enfriando: revisar que reciba la señal"),
                           std::make_pair(23.0f, "Puede que no reciba la señal"),
                           std::make_pair(NAN, "Puede que no reciba la señal")}) {
    Aire a;
    a.outlet = caso.first;
    a.volcado();
    CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","min_c":17,"step_min":5,"step_max_c":1,"window_min":2,"no_response_min":20}})").status, 200);
    a.run(25, 27.4f);
    CHECK(a.alert_active("aire:sin_respuesta"));
    CHECK(a.consigna > 17.0f);
    CHECK(a.state()["aire"]["text"].as<std::string>().find(caso.second) != std::string::npos);
    CHECK(a.get("alerts").body.find(caso.second) != std::string::npos);
    CHECK(a.get("alerts").body.find("en su mínima") == std::string::npos);
    a.second += 16 * 3600;
    a.run(1, 27.4f);
    CHECK(!a.alert_active("aire:sin_respuesta"));
    CHECK(a.state()["aire"]["idle"] == "");
  }
}

// Con la consigna quieta en la mínima el aviso mandaba a revisar la señal, sin nada que lo probara.
TEST_CASE("aire 1c: con la consigna ya en la mínima el aviso da los datos y no habla de la señal") {
  for (const float salida : {21.0f, 25.0f, 23.0f, NAN}) {
    Aire a;
    a.consigna = 20.0f;
    a.outlet = salida;
    a.volcado();
    CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_min":5,"window_min":2,"no_response_min":5}})").status, 200);
    a.run(9, 27.5f);
    CHECK(a.alert_active("aire:sin_respuesta"));
    CHECK_EQ(a.state()["aire"]["text"].as<std::string>(),
             std::string("El aire está en su mínima, 20 °C, y el canopy sigue en 27,5 °C; objetivo 25 °C"));
    CHECK(a.get("alerts").body.find("El aire está en su mínima, 20 °C, y el canopy sigue en 27,5 °C; objetivo 25 °C") !=
          std::string::npos);
    CHECK(a.get("alerts").body.find("señal") == std::string::npos);
    CHECK_NEAR(a.consigna, 20.0f, 0.01);
    // El dato del aviso activo es el de ahora, no el de cuando saltó.
    a.run(4, 28.0f);
    CHECK_EQ(a.state()["aire"]["text"].as<std::string>(),
             std::string("El aire está en su mínima, 20 °C, y el canopy sigue en 28 °C; objetivo 25 °C"));
    CHECK_NEAR(a.consigna, 20.0f, 0.01);
    a.second += 16 * 3600;
    a.run(1, 28.0f);
    CHECK(!a.alert_active("aire:sin_respuesta"));
    CHECK(a.state()["aire"]["idle"] == "");
  }
}

TEST_CASE("aire 1c: al perder el canopy espera 30 min y vuelve a la mejor consigna de la franja") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_min":5,"window_min":2}})").status, 200);
  a.run(36, 25.0f);  // aprende la mejor al minuto 35, tras los 30 de espera y 2 de media
  CHECK_NEAR(a.state()["aire"]["best_day"].as<float>(), 25.0f, 0.01);
  a.run(5, 27.0f);
  CHECK_NEAR(a.consigna, 23.0f, 0.01);
  const int ons = a.count("/switch/Aire/turn_on");
  a.run(29.5f, NAN);
  CHECK_NEAR(a.consigna, 23.0f, 0.01);
  CHECK(!a.alert_active("aire:sin_canopy"));
  a.run(1, NAN);
  CHECK_NEAR(a.consigna, 25.0f, 0.01);
  CHECK(a.state()["aire"]["idle"] == "sin_canopy");
  CHECK(a.alert_active("aire:sin_canopy"));
  CHECK(a.get("alerts").body.find("Sin dato del canopy: el aire quedó en 25 °C") != std::string::npos);
  CHECK(a.count("/switch/Aire/turn_on") > ons);
  a.run(1, 25.0f);
  CHECK(!a.alert_active("aire:sin_canopy"));
}

TEST_CASE("aire 1c: sin canopy y sin mejor conocida conserva la consigna de la franja") {
  Aire a;
  a.consigna = 24.0f;
  a.volcado();
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  a.run(31, NAN);
  CHECK_EQ(a.count_prefix("/number/Consigna/set"), 0);
  CHECK(a.get("alerts").body.find("Sin dato del canopy: el aire quedó en 24 °C") != std::string::npos);
}

TEST_CASE("aire 1c sensores: descarta temperatura fuera de rango y un salto aislado") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","step_min":5,"window_min":2}})").status, 200);
  a.run(2, 65.0f);
  CHECK(a.state()["aire"]["temp"].isNull());
  a.run(2, 25.0f);
  a.run(0.5f, 37.0f);
  CHECK(a.state()["aire"]["temp"].isNull());
  a.run(2, 25.0f);
  CHECK_NEAR(a.state()["aire"]["temp"].as<float>(), 25.0f, 0.01);
  CHECK(!a.state()["aire"]["emergency"].as<bool>());
}

TEST_CASE("aire 1c sensores: excluye el punto que se aparta y avisa con su nombre") {
  Aire a;
  CHECK_EQ(a.post("devices/confirm", R"({"id":"clima1","kind":"clima","links":[
    {"entity":"sensor/Temp","key":"clima1/temp","role":""},
    {"entity":"sensor/Temp2","key":"dos/temp","role":""},
    {"entity":"sensor/Temp3","key":"tres/temp","role":""}]})").status, 200);
  a.m.on_esphome_event("clima1", SseEvent{"state", R"({"id":"sensor/Temp2","value":25})", ""}, a.wall(), a.ms);
  a.m.on_esphome_event("clima1", SseEvent{"state", R"({"id":"sensor/Temp3","value":38})", ""}, a.wall(), a.ms);
  a.run(0.5f, 25.0f);
  CHECK_NEAR(a.state()["aire"]["temp"].as<float>(), 25.0f, 0.01);
  CHECK(a.get("alerts").body.find("tres") != std::string::npos);
}

TEST_CASE("aire 1c sensores: publica la salida sólo mientras tenga un dato válido") {
  Aire a;
  CHECK(a.state()["aire"]["outlet_c"].isNull());
  a.outlet = 12.5f;
  a.run(0.5f, 25.0f);
  CHECK_NEAR(a.state()["aire"]["outlet_c"].as<float>(), 12.5f, 0.01);
  a.evento_aire(R"({"id":"sensor/Salida del aire","name":"Salida del aire","state":"NA","value":null})");
  CHECK(a.state()["aire"]["outlet_c"].isNull());
  a.outlet = -127;
  a.run(0.5f, 25.0f);
  CHECK(a.state()["aire"]["outlet_c"].isNull());
}

TEST_CASE("aire master: de fábrica Manual, reenvía ON y conserva la consigna de rutina") {
  Aire a;
  a.run(40, 28.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 2);
  CHECK_EQ(a.count_prefix("/number/Consigna/set"), 0);
  CHECK(!a.any_off());
  auto st = a.state();
  CHECK(st["aire"]["enabled"] == false);
  CHECK(st["aire"]["idle"] == "");
  CHECK(st["aire"]["mode"] == "manual");
  CHECK_EQ(st["aire"]["setpoint"].as<float>(), 25.0f);
  CHECK_EQ(st["aire"]["temp"].as<float>(), 28.0f);
  CHECK_EQ(st["aire"]["target"].as<float>(), 25.0f);
}

TEST_CASE("aire master: prendido reenvía ON, mueve la consigna con el canopy y nunca apaga") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"enabled":true}})").status, 200);  // sin puntos: los de los Clima
  a.run(1, 27.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 1);
  a.run(30, 27.0f);  // 27 contra 25 de día: dos grados abajo
  CHECK_EQ(a.count("/number/Consigna/set?value=23"), 1);
  CHECK_NEAR(a.consigna, 23.0f, 0.01);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 2);
  auto st = a.state();
  CHECK(st["aire"]["idle"] == "");
  CHECK(st["aire"]["why"] == "control");
  CHECK(st["aire"]["franja"] == "dia");
  CHECK_NEAR(st["aire"]["setpoint"].as<float>(), 23.0f, 0.01);
  CHECK_NEAR(st["aire"]["target"].as<float>(), 25.0f, 0.01);
  CHECK(st["aire"]["output"] == "aire1/aire");
  CHECK_EQ(st["aire"]["points"].size(), 1U);
  CHECK(st["aire"]["points"][0] == "clima1");
  CHECK(!a.any_off());
  bool logged = false;
  for (const auto &r : a.log.records)
    if (r.id == "aire-consigna" && r.cause.rfind("control:", 0) == 0) logged = true;
  CHECK(logged);
}

TEST_CASE("aire master: la emergencia baja a 17, avisa y al pasar vuelve con un grado menos") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"enabled":true,"points":["clima1"],"fixed_day_c":25}})").status, 200);
  a.run(5, 25.0f);
  CHECK_EQ(a.post("settings", R"({"aire":{"fixed_day_c":null}})").status, 200);
  a.run(11, 31.0f);
  CHECK_NEAR(a.consigna, 17.0f, 0.01);
  CHECK_EQ(a.count("/number/Consigna/set?value=17"), 1);
  auto st = a.state();
  CHECK(st["aire"]["emergency"] == true);
  CHECK(st["aire"]["why"] == "emergencia");
  CHECK(a.alert_active("aire:emergencia"));
  a.run(12, 26.0f);
  CHECK_NEAR(a.consigna, 24.0f, 0.01);
  st = a.state();
  CHECK(st["aire"]["emergency"] == false);
  CHECK(st["aire"]["why"] == "fin_emergencia");
  CHECK_NEAR(st["aire"]["best_day"].as<float>(), 24.0f, 0.01);
  CHECK(!a.alert_active("aire:emergencia"));
  CHECK(!a.any_off());
}

TEST_CASE("aire master: «Apagar si queda prendida sin dueño» no frena al módulo: la sala ya exime a su aire") {
  Aire a(true);
  a.reporte_on = false;
  CHECK_EQ(a.post("settings", R"({"aire":{"enabled":true,"points":["clima1"]}})").status, 200);
  a.run(40, 31.0f);
  CHECK(a.count("/switch/Aire/turn_on") >= 1);
  CHECK_EQ(a.count("/number/Consigna/set?value=17"), 1);
  CHECK(a.state()["aire"]["idle"] == "");
  CHECK(!a.any_off());
}

TEST_CASE("aire master: el nodo que deja de hablar queda sin_contacto y no recibe consigna ni ON") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":26,"fixed_night_c":22}})").status, 200);
  a.run(3, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "");
  a.aire_habla = false;
  a.run(8, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_contacto");
  const int ons = a.count("/switch/Aire/turn_on");
  const int sets = a.count_prefix("/number/Consigna/set");
  a.run(30, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_contacto");
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons);
  CHECK_EQ(a.count_prefix("/number/Consigna/set"), sets);
  a.aire_habla = true;
  a.volcado();
  a.run(2, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "");
}

// El nodo reiniciado no le repite nada al split: si la orden cambió mientras no transmitía, el split queda con la vieja.
// Que el master lo haga no puede depender de que un tick caiga justo a mitad del volcado de la reconexión.
TEST_CASE("vigia V56: el nodo Aire reinicia y vuelve entre dos ticks: el master reenvía ON una vez, sin esperar 30 min") {
  Aire a;
  const auto vuelve = [&](uint32_t connection, const char *uptime, bool tick_en_el_medio) {
    a.m.on_esphome_event("aire1", SseEvent{"state", uptime, ""}, a.wall(), a.ms, connection);
    if (tick_en_el_medio) a.m.tick(a.wall(), a.ms);
    a.volcado();
  };
  vuelve(1, R"({"id":"sensor/Prendido","name":"Prendido","state":"9000 s","value":9000})", false);
  a.run(5, 25.0f);
  int ons = a.count("/switch/Aire/turn_on");
  a.run(3, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons);
  // Corte de luz corto: conexión nueva y tiempo encendido de cero.
  vuelve(2, R"({"id":"sensor/Prendido","name":"Prendido","state":"30 s","value":30})", false);
  a.run(2, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons + 1);
  a.run(5, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons + 1);
  // El mismo corte con un tick en el medio del volcado tampoco lo duplica.
  vuelve(3, R"({"id":"sensor/Prendido","name":"Prendido","state":"30 s","value":30})", true);
  a.run(5, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons + 2);
  // Una reconexión sin reinicio (WiFi) no es motivo para repetir.
  ons = a.count("/switch/Aire/turn_on");
  vuelve(4, R"({"id":"sensor/Prendido","name":"Prendido","state":"330 s","value":330})", false);
  a.run(3, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons);
  CHECK(!a.any_off());
}

TEST_CASE("vigia V56: en plena emergencia, el reinicio del nodo también repite el ON aunque el nodo se crea prendido") {
  Aire a;
  const auto prendido = [&](const char *json, uint32_t connection) {
    a.m.on_esphome_event("aire1", SseEvent{"state", json, ""}, a.wall(), a.ms, connection);
    a.volcado();
  };
  prendido(R"({"id":"sensor/Prendido","name":"Prendido","state":"9000 s","value":9000})", 1);
  a.run(20, 34.0f);
  CHECK(a.state()["aire"]["emergency"] == true);
  const int ons = a.count("/switch/Aire/turn_on");
  prendido(R"({"id":"sensor/Prendido","name":"Prendido","state":"30 s","value":30})", 2);
  a.run(5, 34.0f);
  CHECK(a.state()["aire"]["emergency"] == true);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons + 1);
}

TEST_CASE("vigia V56: con el aire apagado a propósito, el reinicio del nodo no lo prende") {
  Aire a;
  a.m.on_esphome_event("aire1", SseEvent{"state", R"({"id":"sensor/Prendido","name":"Prendido","state":"9000 s","value":9000})", ""},
                       a.wall(), a.ms, 1);
  a.volcado();
  a.run(3, 25.0f);
  CHECK_EQ(a.post("manual", R"({"output":"aire1/aire","on":false})").status, 200);
  a.run(1, 25.0f);
  const int ons = a.count("/switch/Aire/turn_on");
  a.m.on_esphome_event("aire1", SseEvent{"state", R"({"id":"sensor/Prendido","name":"Prendido","state":"30 s","value":30})", ""},
                       a.wall(), a.ms, 2);
  a.volcado();
  a.run(10, 25.0f);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons);
}

TEST_CASE("aire master: con dos salidas de rol Aire avisa que maneja una sola") {
  Aire a;
  a.run(1, 25.0f);
  CHECK(!a.alert_active("aire:varios"));
  CHECK_EQ(a.post("devices/add", R"({"id":"aire2","driver":"esphome","host":"127.0.0.8"})").status, 200);
  CHECK_EQ(a.post("devices/confirm", R"({"id":"aire2","kind":"aire","links":[
    {"entity":"switch/Aire","key":"aire2/aire","role":"aire","apagar_sin_dueno":false}]})").status, 200);
  a.run(1, 25.0f);
  CHECK(a.alert_active("aire:varios"));
  CHECK_EQ(a.post("devices/confirm", R"({"id":"aire2","kind":"aire","links":[
    {"entity":"switch/Aire","key":"aire2/aire","role":"","apagar_sin_dueno":false}]})").status, 200);
  a.run(1, 25.0f);
  CHECK(!a.alert_active("aire:varios"));
}

TEST_CASE("aire master: la alarma del canopy sigue con el módulo parado y ve más de 45 °C") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  a.run(2, 25.0f);
  CHECK_EQ(a.post("manual", R"({"output":"aire1/aire","on":false})").status, 200);
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "apagado_forzado");
  a.run(20, 34.0f);
  CHECK(a.state()["aire"]["idle"] == "apagado_forzado");
  CHECK(a.alert_active("aire:alarma"));
  a.run(20, 25.0f);
  CHECK(!a.alert_active("aire:alarma"));

  Aire b;
  CHECK_EQ(b.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  b.run(20, 50.0f);
  CHECK(b.alert_active("aire:alarma"));
}

TEST_CASE("aire master: con la salida asignada pero el nodo sin contestar dice sin_contacto, sin salida sin_aire") {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  m.begin();
  const auto wall = cptest::at_second(10 * 3600);
  uint32_t ms = 1000;
  const auto post = [&](const char *path, const std::string &body) {
    return m.api("POST", std::string("/cp/api/") + path, "", body, wall, ms).status;
  };
  const auto idle = [&]() {
    JsonDocument d;
    CHECK(!deserializeJson(d, m.api("GET", "/cp/api/state", "", "", wall, ms).body));
    return std::string(d["aire"]["idle"].as<const char *>());
  };
  CHECK_EQ(post("settings", R"({"aire":{"enabled":true}})"), 200);
  m.tick(wall, ms += 30000U);
  CHECK(idle() == "sin_aire");
  CHECK_EQ(post("devices/add", R"({"id":"aire1","driver":"esphome","host":"127.0.0.7"})"), 200);
  CHECK_EQ(post("devices/confirm", R"({"id":"aire1","kind":"aire","links":[
    {"entity":"switch/Aire","key":"aire1/aire","role":"aire","apagar_sin_dueno":false}]})"), 200);
  m.tick(wall, ms += 30000U);
  CHECK(idle() == "sin_contacto");
  m.on_esphome_event("aire1", SseEvent{"state",
      R"({"id":"number/Consigna","name":"Consigna","state":"26 °C","value":26,"min_value":"17","max_value":"30","step":"1","mode":1,"uom":"°C"})", ""},
      wall, ms);
  m.tick(wall, ms += 30000U);
  CHECK(idle() != "sin_contacto");
  CHECK(idle() != "sin_aire");
}

TEST_CASE("aire master: Ajustes valida la consigna del aire y la devuelve") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"window_min":40}})").status, 400);  // más larga que el paso (30)
  CHECK_EQ(a.post("settings", R"({"aire":{"alarm_c":29}})").status, 400);    // menor que la emergencia (30)
  CHECK_EQ(a.post("settings", R"({"aire":{"max_c":31}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"fixed_night_c":16}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":"si"})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"enabled":true,"band_c":0.5,"fixed_night_c":24,"max_c":27}})").status, 200);
  JsonDocument d;
  CHECK(!deserializeJson(d, a.get("settings").body));
  CHECK(d["aire"]["enabled"] == true);
  CHECK_NEAR(d["aire"]["band_c"].as<float>(), 0.5f, 0.001);
  CHECK_NEAR(d["aire"]["fixed_night_c"].as<float>(), 24.0f, 0.001);
  CHECK(d["aire"]["fixed_day_c"].isNull());
  CHECK_EQ(d["aire"]["step_min"].as<int>(), 30);
  // Un campo ausente conserva el valor; null borra la fija.
  CHECK_EQ(a.post("settings", R"({"aire":{"fixed_night_c":null}})").status, 200);
  CHECK(!deserializeJson(d, a.get("settings").body));
  CHECK(d["aire"]["fixed_night_c"].isNull());
  CHECK_NEAR(d["aire"]["band_c"].as<float>(), 0.5f, 0.001);
}

TEST_CASE("aire vpd: Ajustes valida y guarda Cuidar el VPD; de fábrica y en un respaldo viejo, apagado") {
  Aire a;
  JsonDocument d;
  CHECK(!deserializeJson(d, a.get("settings").body));
  CHECK(d["aire"]["vpd_care"] == false);
  CHECK_NEAR(d["aire"]["healthy_c"].as<float>(), 1.0f, 0.001);
  for (const auto *invalid : {"0.4", "3.1", "null", "\"1\""}) {
    const auto r = a.post("settings", std::string(R"({"aire":{"healthy_c":)") + invalid + "}}");
    CHECK_EQ(r.status, 400);
    CHECK(r.body.find("healthy_c") != std::string::npos);
  }
  CHECK_EQ(a.post("settings", R"({"aire":{"vpd_care":1}})").status, 400);
  // Con la banda sana dentro del margen la opción no haría nada.
  CHECK_EQ(a.post("settings", R"({"aire":{"vpd_care":true,"healthy_c":0.7,"band_c":0.7}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"healthy_c":0.7,"band_c":0.7}})").status, 200);  // apagada no molesta
  CHECK_EQ(a.post("settings", R"({"aire":{"vpd_care":true,"healthy_c":1.5,"band_c":0.7}})").status, 200);
  Aire reboot(a.store, 25, a.second);
  CHECK_EQ(reboot.post("settings", R"({"aire":{"door_settle_min":7}})").status, 200);  // un PATCH ajeno los conserva
  CHECK(!deserializeJson(d, reboot.get("settings").body));
  CHECK(d["aire"]["vpd_care"] == true);
  CHECK_NEAR(d["aire"]["healthy_c"].as<float>(), 1.5f, 0.001);
  a.store.data["settings"] = R"({"aire":{"mode":"phase","band_c":1.2}})";
  Aire old(a.store, 25, a.second);
  CHECK(!deserializeJson(d, old.get("settings").body));
  CHECK(d["aire"]["vpd_care"] == false);
  CHECK_NEAR(d["aire"]["band_c"].as<float>(), 1.2f, 0.001);
}

TEST_CASE("aire vpd: el master le pasa el VPD que gobierna y si hay un deshu prendido") {
  // La sala está a 24,2 °C (objetivo 25) con el VPD bajo: con el deshu prendido no sube la consigna.
  struct Caso { const char *nombre; const char *cuidar; const char *controlador; const char *rol; const char *deshu; bool retiene; };
  const char *vpd = R"("variable":"vpd","enabled":true,"targets":[{"phase":"vege","day":1.2,"night":1.2}],"band":0.2)";
  const char *vpd_off = R"("variable":"vpd","enabled":false,"targets":[{"phase":"vege","day":1.2,"night":1.2}],"band":0.2)";
  const char *rh = R"("variable":"rh","enabled":true,"targets":[{"phase":"vege","day":80,"night":80}],"band":5)";
  for (const Caso &c : {Caso{"retiene", "true", vpd, "deshumidificador", "ON", true},
                        Caso{"opción apagada", "false", vpd, "deshumidificador", "ON", false},
                        Caso{"deshu apagado", "true", vpd, "deshumidificador", "OFF", false},
                        Caso{"deshu que nunca informó", "true", vpd, "deshumidificador", nullptr, false},
                        Caso{"sin rol deshu", "true", vpd, "otro", "ON", false},
                        Caso{"controlador apagado", "true", vpd_off, "deshumidificador", "ON", false},
                        Caso{"humedad por HR", "true", rh, "deshumidificador", "ON", false}}) {
    Aire a;
    a.consigna = 23;
    a.volcado();
    CHECK_EQ(a.post("devices/confirm", R"({"id":"clima1","kind":"clima","links":[
      {"entity":"sensor/Temp","key":"clima1/temp","role":""},{"entity":"sensor/HR","key":"clima1/rh","role":""}]})").status, 200);
    CHECK_EQ(a.post("devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})").status, 200);
    CHECK_EQ(a.post("devices/confirm", std::string(R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/s1","label":"Salida 1","role":")") + c.rol + R"("}]})").status, 200);
    CHECK_EQ(a.post("controllers", std::string(R"({"controllers":[{"id":"hum",)") + c.controlador +
                                       R"(,"source":{"op":"single","points":["clima1"]},"outputs":[]}]})").status, 200);
    CHECK_EQ(a.post("settings", std::string(R"({"aire":{"mode":"phase","vpd_care":)") + c.cuidar + "}}").status, 200);
    for (int i = 0; i < 62; i++) {
      a.m.on_esphome_event("clima1", SseEvent{"state", R"({"id":"sensor/HR","name":"HR","state":"68 %","value":68,"uom":"%"})", ""},
                           a.wall(), a.ms);
      if (c.deshu)
        a.m.on_esphome_event("pot1", SseEvent{"state", std::string(R"({"id":"switch/Salida 1","name":"Salida 1","state":")") +
                                 c.deshu + R"(","value":)" + (std::string(c.deshu) == "ON" ? "true" : "false") + "}", ""},
                             a.wall(), a.ms);
      a.run(0.5f, 24.2f);
    }
    const auto st = a.state();
    const std::string why = st["aire"]["why"] | "";
    if ((why == "vpd_bajo") != c.retiene) std::printf("      caso: %s (why %s)\n", c.nombre, why.c_str());
    CHECK_EQ(why, std::string(c.retiene ? "vpd_bajo" : "control"));
    CHECK_NEAR(a.consigna, c.retiene ? 23 : 24, 0.01);
    if (c.retiene)
      CHECK(std::string(st["aire"]["text"] | "").find(" kPa) con el deshumidificador al 100 %, no sube de 23") != std::string::npos);
  }
}

TEST_CASE("aire master: fija usa día y noche, no cambia por temperatura y lo mantiene prendido") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":28}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"auto"}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":28,"fixed_night_c":22}})").status, 200);
  a.run(40, 26.0f);
  CHECK_EQ(a.count("/number/Consigna/set?value=28"), 1);
  CHECK(a.count("/switch/Aire/turn_on") >= 1);
  CHECK(a.state()["aire"]["mode"] == "fixed");
  CHECK(a.state()["aire"]["emergency"] == false);
  // La fase vege del fixture prende de 06:00 a 00:00.
  a.second += 16 * 3600;
  a.run(2, 26.0f);
  CHECK_EQ(a.count("/number/Consigna/set?value=22"), 1);
  CHECK_EQ(a.state()["aire"]["fixed"].as<float>(), 22.0f);
  CHECK(!a.any_off());
}

TEST_CASE("aire master: manual reenvía ON, deja la consigna libre y la restaura tras la emergencia") {
  Aire a;
  a.consigna = 29.0f;  // por encima del tope de la rutina
  a.volcado();
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"manual"}})").status, 200);
  a.run(40, 27.0f);
  CHECK(a.state()["aire"]["mode"] == "manual");
  CHECK(a.state()["aire"]["idle"] == "");
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 2);
  CHECK_EQ(a.count_prefix("/number/Consigna/set"), 0);
  a.run(15, 34.0f);
  CHECK(a.alert_active("aire:emergencia"));
  CHECK(a.alert_active("aire:alarma"));
  CHECK_EQ(a.count("/number/Consigna/set?value=17"), 1);
  a.run(15, 25.0f);
  CHECK(!a.alert_active("aire:emergencia"));
  CHECK(!a.alert_active("aire:alarma"));
  CHECK_EQ(a.count("/number/Consigna/set?value=29"), 1);
  CHECK(!a.any_off());
}

TEST_CASE("aire master: la emergencia pone Frío antes de la consigna mínima y conserva el modo al salir") {
  for (const auto *settings : {R"({"aire":{"mode":"phase"}})",
                               R"({"aire":{"mode":"fixed","fixed_day_c":25,"fixed_night_c":23}})",
                               R"({"aire":{"mode":"manual"}})"}) {
    Aire a;
    a.evento_aire(R"({"id":"select/Modo","name":"Modo","state":"Calor","option":["Frío","Seco","Calor"]})");
    CHECK_EQ(a.post("settings", settings).status, 200);
    a.run(5, 25.0f);
    CHECK_EQ(a.count_prefix("/select/Modo/set"), 0);
    a.sent.clear();
    a.run(10, 34.0f);
    const std::string cool = "/select/Modo/set?option=Fr%C3%ADo";
    std::vector<std::string> commands;
    for (const auto &r : a.sent)
      if (r.method == "POST") commands.push_back(r.path);
    CHECK(commands.size() >= 3);
    if (commands.size() >= 3) {
      CHECK_EQ(commands[0], cool);
      CHECK_EQ(commands[1], "/number/Consigna/set?value=17");
      CHECK_EQ(commands[2], "/switch/Aire/turn_on");
    }
    CHECK(a.state()["aire"]["text"].as<std::string>().find("Frío") != std::string::npos);
    a.evento_aire(R"({"id":"select/Modo","name":"Modo","state":"Frío"})");
    const int modes = a.count_prefix("/select/Modo/set");
    a.run(15, 25.0f);
    CHECK_EQ(a.count_prefix("/select/Modo/set"), modes);
    CHECK(a.state()["aire"]["emergency"] == false);
  }
}

TEST_CASE("aire master: forzar apagado sobrevive al reinicio y Soltar lo borra") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  CHECK_EQ(a.post("manual", R"({"output":"aire1/aire","on":false})").status, 200);
  Master restored{&a.store, &a.log, nullptr};
  restored.begin();
  const auto post = [&](const char *path, const char *body) { return restored.api("POST", path, "", body, a.wall(), a.ms); };
  const auto get = [&](const char *path) {
    JsonDocument d;
    CHECK(!deserializeJson(d, restored.api("GET", path, "", "", a.wall(), a.ms).body));
    return d;
  };
  CHECK(get("/cp/api/settings")["aire"]["forced_off"] == true);
  restored.on_esphome_event("aire1", SseEvent{"state", R"({"id":"switch/Aire","state":"ON","value":true})", ""}, a.wall(), a.ms);
  restored.tick(a.wall(), a.ms);
  bool off = false;
  for (const auto &r : restored.take_outbox()) {
    off |= r.path == "/switch/Aire/turn_off";
    CHECK(r.path != "/switch/Aire/turn_on");
  }
  CHECK(off);
  CHECK(get("/cp/api/state")["aire"]["idle"] == "apagado_forzado");
  CHECK_EQ(post("/cp/api/auto", R"({"output":"aire1/aire"})").status, 200);
  CHECK(get("/cp/api/settings")["aire"]["forced_off"] == false);
  CHECK(a.store.data.at("settings").find(R"("forced_off":false)") != std::string::npos);
}

TEST_CASE("aire master: forzar apagado cancela la búsqueda antes de enviar OFF") {
  Aire a;
  a.asistente_publico();
  a.evento_aire(R"({"id":"button/Cancelar","name":"Cancelar","entity_category":1})");
  a.evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","state":"{\"estado\":\"running\"}"})");
  a.run(1, 25.0f);
  a.sent.clear();
  CHECK_EQ(a.post("manual", R"({"output":"aire1/aire","on":false})").status, 200);
  a.run(0.5f, 25.0f);
  std::vector<std::string> commands;
  for (const auto &r : a.sent)
    if (r.method == "POST") commands.push_back(r.path);
  CHECK_EQ(commands.size(), 2U);
  if (commands.size() == 2) {
    CHECK_EQ(commands[0], "/button/Cancelar/press");
    CHECK_EQ(commands[1], "/switch/Aire/turn_off");
  }
}

TEST_CASE("aire master: Fija valida el rango y el paso anclado en el mínimo del nodo") {
  Aire a;
  a.volcado("19.5", "27.5", "1");
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":29,"fixed_night_c":22.5}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":24,"fixed_night_c":22.5}})").status, 400);
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":24.5,"fixed_night_c":22.5}})").status, 200);
  a.run(1, 25.0f);
  CHECK_EQ(a.count("/number/Consigna/set?value=24.5"), 1);
}

TEST_CASE("aire master: en fija la emergencia actúa igual y al pasar vuelve a la fija") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":26,"fixed_night_c":22}})").status, 200);
  a.run(15, 34.0f);
  CHECK(a.state()["aire"]["emergency"] == true);
  CHECK_EQ(a.count("/number/Consigna/set?value=17"), 1);
  CHECK(a.count("/switch/Aire/turn_on") >= 1);
  a.run(15, 25.0f);
  CHECK(a.state()["aire"]["emergency"] == false);
  CHECK_EQ(a.count("/number/Consigna/set?value=26"), 2);
  CHECK(!a.any_off());
}

TEST_CASE("aire master: forzar apagado no le manda nada, ni en emergencia, hasta soltarlo") {
  Aire a;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  a.run(2, 25.0f);
  CHECK_EQ(a.post("manual", R"({"output":"aire1/aire","on":false})").status, 200);
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "apagado_forzado");
  const int ons = a.count("/switch/Aire/turn_on");
  const int sets = a.count_prefix("/number/Consigna/set");
  a.run(20, 34.0f);
  CHECK(a.state()["aire"]["idle"] == "apagado_forzado");
  CHECK(a.state()["aire"]["emergency"] == false);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), ons);
  CHECK_EQ(a.count_prefix("/number/Consigna/set"), sets);
  // Con Manual también se ve forzado, para que la página ofrezca Soltar.
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"manual"}})").status, 200);
  a.run(1, 34.0f);
  CHECK(a.state()["aire"]["idle"] == "apagado_forzado");
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  CHECK_EQ(a.post("auto", R"({"output":"aire1/aire"})").status, 200);
  a.run(15, 34.0f);
  CHECK(a.state()["aire"]["idle"] == "");
  CHECK(a.state()["aire"]["emergency"] == true);
  CHECK(a.count("/switch/Aire/turn_on") > ons);
}

TEST_CASE("aire master: sigue la fase ajusta la consigna y vuelve a prender un aire apagado") {
  Aire a;
  a.reporte_on = false;
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase"}})").status, 200);
  a.run(40, 27.0f);
  CHECK_EQ(a.count("/number/Consigna/set?value=23"), 1);
  CHECK(a.count("/switch/Aire/turn_on") >= 1);
  a.run(12, 34.0f);
  CHECK(a.state()["aire"]["emergency"] == true);
  CHECK(!a.any_off());
}

TEST_CASE("aire master: el nodo público espera la confirmación y pausa durante el barrido") {
  Aire a;
  a.asistente_publico();
  CHECK_EQ(a.post("settings", R"({"aire":{"mode":"phase","fixed_day_c":20}})").status, 200);
  a.run(1, 25.0f);
  auto st = a.state();
  CHECK(st["aire"]["idle"] == "sin_configurar");
  CHECK(st["aire"]["equipment"]["assistant"] == true);
  CHECK(st["aire"]["equipment"]["configured"] == false);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 0);
  CHECK_EQ(a.post("aire/equipment", R"({"device":"aire1","protocol":"Midea IR","type":"Frío"})").status, 400);
  CHECK_EQ(a.post("aire/equipment", R"({"device":"aire1","protocol":"Coolix","type":"Frío","tested":true})").status, 409);
  CHECK_EQ(a.post("settings", R"({"aire":{"equipment":{}}})").status, 400);
  const char *confirmed = R"({"device":"aire1","protocol":"Midea IR","type":"Frío","tested":true})";
  a.evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","state":"{\"estado\":\"running\"}"})");
  CHECK_EQ(a.post("aire/equipment", confirmed).status, 409);
  a.evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","state":"{\"estado\":\"found\"}"})");
  CHECK_EQ(a.post("aire/equipment", confirmed).status, 200);
  CHECK(a.state()["aire"]["equipment"]["configured"] == true);
  Master restored{&a.store, &a.log, nullptr};
  restored.begin();
  JsonDocument persisted;
  CHECK(!deserializeJson(persisted, restored.api("GET", "/cp/api/settings", "", "", a.wall(), a.ms).body));
  CHECK(persisted["aire"]["equipment"]["protocol"] == "Midea IR");
  CHECK(persisted["aire"]["mode"] == "phase");
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["fixed"].isNull());
  CHECK_EQ(a.count("/number/Consigna/set?value=20"), 0);
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 1);
  a.evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","state":"{\"estado\":\"running\"}"})");
  a.run(35, 29.0f);
  CHECK(a.state()["aire"]["idle"] == "buscando");
  CHECK_EQ(a.count("/switch/Aire/turn_on"), 1);
  a.evento_aire(R"({"id":"text_sensor/Candidatos","name":"Candidatos","state":"{\"estado\":\"cancelled\"}"})");
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Coolix"})");
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_configurar");
}

// Tras un corte, un nodo que no llegó a grabar el protocolo vuelve en «Sin elegir» y el master deja de mandarle.
// Eso tiene que verse como aviso en Estado, no sólo como una línea dentro de Salidas.
TEST_CASE("aire master: si el nodo pierde el protocolo confirmado avisa que el aire no obedece y se cierra al volver") {
  Aire a;
  a.asistente_publico();
  CHECK_EQ(a.post("aire/equipment", R"({"device":"aire1","protocol":"Midea IR","type":"Frío","tested":true})").status, 200);
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "");
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Sin elegir"})");
  a.run(1, 30.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_configurar");
  CHECK(!a.alert_active("aire:no_obedece"));  // un ratito de gracia: cambiar el protocolo en el asistente no avisa
  a.run(2, 30.0f);
  CHECK(a.alert_active("aire:no_obedece"));
  JsonDocument d;
  CHECK(!deserializeJson(d, a.get("alerts").body));
  std::string text;
  for (JsonObject x : d["active"].as<JsonArray>())
    if (x["key"] == "aire:no_obedece") text = x["text"].as<std::string>();
  CHECK(text.find("El aire no obedece") == 0);
  CHECK(text.find("Midea IR") != std::string::npos);
  CHECK(text.find("repetir la prueba") != std::string::npos);
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Midea IR"})");
  a.run(0.5f, 30.0f);
  CHECK(!a.alert_active("aire:no_obedece"));
  CHECK(a.state()["aire"]["idle"] == "");
}

// Al reiniciarse el nodo el volcado puede llegar sin «Protocolo»: eso no es haberlo perdido.
TEST_CASE("aire master: un protocolo que todavía no llegó no avisa que se perdió, y a los 10 min avisa que falta") {
  Aire a;
  a.asistente_publico();
  CHECK_EQ(a.post("aire/equipment", R"({"device":"aire1","protocol":"Midea IR","type":"Frío","tested":true})").status, 200);
  a.run(1, 25.0f);
  a.m.on_esphome_event("aire1", SseEvent{"ping", "{}", ""}, a.wall(), a.ms, 77);
  a.volcado();
  a.evento_aire(R"({"id":"select/Tipo","name":"Tipo","state":"Frío","option":["Frío","Frío y calor"]})");
  a.run(4, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_configurar");
  CHECK(!a.alert_active("aire:no_obedece"));
  a.run(7, 25.0f);
  CHECK(a.alert_active("aire:no_obedece"));
  const std::string alerts = a.get("alerts").body;
  CHECK(alerts.find("no informa su protocolo") != std::string::npos);
  CHECK(alerts.find("perdió el protocolo") == std::string::npos);
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Midea IR","option":["Sin elegir","Midea IR","Coolix"]})");
  a.run(0.5f, 25.0f);
  CHECK(!a.alert_active("aire:no_obedece"));
  CHECK(a.state()["aire"]["idle"] == "");
}

TEST_CASE("aire master: un aire nunca confirmado no avisa que no obedece: el asistente es el paso que falta") {
  Aire a;
  a.asistente_publico();
  a.run(5, 30.0f);
  CHECK(a.state()["aire"]["idle"] == "sin_configurar");
  CHECK(!a.alert_active("aire:no_obedece"));
}

// Restaurar el respaldo recién bajado conserva lo que el nodo había mostrado en el volcado (la consigna: «No hay un aire para manejar» hasta un reinicio) y el historial de avisos.
TEST_CASE("aire master: restaurar el respaldo recién bajado conserva el historial y pide reabrir los streams") {
  Aire a;
  a.asistente_publico();
  CHECK_EQ(a.post("aire/equipment", R"({"device":"aire1","protocol":"Midea IR","type":"Frío","tested":true})").status, 200);
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Sin elegir"})");
  a.run(3, 25.0f);
  a.evento_aire(R"({"id":"select/Protocolo","name":"Protocolo","state":"Midea IR"})");
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "");
  JsonDocument before;
  CHECK(!deserializeJson(before, a.get("alerts").body));
  const size_t history = before["history"].as<JsonArray>().size();
  CHECK(history >= 2U);
  const uint32_t generation = a.m.streams_generation();

  const std::string backup = a.get("backup").body;
  CHECK_EQ(a.post("backup", backup).status, 200);
  JsonDocument after;
  CHECK(!deserializeJson(after, a.get("alerts").body));
  CHECK_EQ(after["history"].as<JsonArray>().size(), history);
  // La sala nueva no sabe lo que los nodos mostraron: el host reabre los streams y vuelve el volcado, como al arrancar.
  CHECK_EQ(a.m.streams_generation(), generation + 1U);
  a.volcado();
  a.asistente_publico();
  a.run(1, 25.0f);
  CHECK(a.state()["aire"]["idle"] == "");
  CHECK(a.state()["aire"]["equipment"]["configured"] == true);
}

TEST_CASE("aire: el aviso de canopy apartado tiene histéresis (marca a 3 °C, suelta bajo 2,5 °C)") {
  Aire a;
  CHECK_EQ(a.post("devices/add", R"({"id":"clima2","driver":"esphome","host":"127.0.0.8"})").status, 200);
  CHECK_EQ(a.post("devices/confirm", R"({"id":"clima2","kind":"clima","links":[
    {"entity":"sensor/A","key":"clima2/a/temp","role":""},
    {"entity":"sensor/B","key":"clima2/b/temp","role":""},
    {"entity":"sensor/C","key":"clima2/c/temp","role":""}]})").status, 200);
  auto paso = [&](float apartado) {
    for (const char *id : {"A", "B", "C"}) {
      char buf[160];
      snprintf(buf, sizeof(buf), R"({"id":"sensor/%s","name":"%s","state":"25.0 °C","value":25.0,"uom":"°C"})", id, id);
      a.m.on_esphome_event("clima2", SseEvent{"state", buf, ""}, a.wall(), a.ms);
    }
    a.temp(apartado);
    a.m.tick(a.wall(), a.ms);
    a.m.take_outbox();
    a.second += 30;
    a.ms += 30000U;
  };
  paso(25.2f);
  CHECK(!a.alert_active("aire:canopy_atipico"));
  paso(28.2f);  // 3,2 °C: lo marca
  CHECK(a.alert_active("aire:canopy_atipico"));
  paso(27.8f);  // 2,8 °C: entre los dos cortes, sigue marcado
  CHECK(a.alert_active("aire:canopy_atipico"));
  paso(27.4f);  // 2,4 °C: lo suelta
  CHECK(!a.alert_active("aire:canopy_atipico"));
  paso(27.8f);  // 2,8 °C otra vez: no alcanza para volver a marcarlo
  CHECK(!a.alert_active("aire:canopy_atipico"));
}
