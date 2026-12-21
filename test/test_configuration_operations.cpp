// Caracterización de POST room/settings, incluidos los guardados parciales históricos.
#include <ArduinoJson.h>
#include <map>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
namespace {
struct RecordingStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::vector<std::string> writes;
  size_t fail_at{0};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key);
    if (fail_at == writes.size()) return false;
    data[key] = value; return true;
  }
};
JsonDocument parse(const std::string &text) {
  JsonDocument doc; CHECK(!deserializeJson(doc, text)); return doc;
}
ApiResponse post(Master &m, const char *path, const std::string &body) {
  // Sin reloj: la prueba cuenta sólo escrituras de configuración.
  return m.api("POST", std::string("/cp/api/") + path, "", body, {}, 1000);
}
std::string get(Master &m, const char *path) {
  return m.api("GET", std::string("/cp/api/") + path, "", "", {}, 1000).body;
}
void seed(Master &m, RecordingStore &store, bool bundle) {
  CHECK_EQ(post(m, "devices/add", R"({"id":"equipo","driver":"esphome","host":"127.0.0.9"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"equipo","kind":"potencia","links":[]})").status, 200);
  CHECK_EQ(post(m, "room", R"({"id":"Sala","light_mode":"schedule","on_lux":300,"off_lux":100,"leaf_offset":-1})").status, 200);
  CHECK_EQ(post(m, "settings", R"({"co2_max_ppm":1800})").status, 200);
  if (bundle) store.data["config"] = get(m, "backup");
  store.writes.clear();
}
}

TEST_CASE("config operations: datos invalidos no mutan ni guardan sala, equipos, MQTT o ajustes") {
  RecordingStore store; cptest::FakeLog log; Master m(&store, &log, nullptr); m.begin();
  seed(m, store, false);
  const auto before = get(m, "backup"); const auto generation = m.mqtt_generation();
  const auto room = post(m, "room", R"({"id":"nuevo","light_mode":"schedule","on_lux":10,"off_lux":20})");
  CHECK_EQ(room.status, 400);
  CHECK_EQ(parse(room.body)["error"].as<std::string>(), "umbrales de luz: el de apagar tiene que ser menor que el de prender");
  const auto settings = post(m, "settings", R"({"mqtt_host":"nuevo","signal_max_age_s":1})");
  CHECK_EQ(settings.status, 400);
  CHECK_EQ(parse(settings.body)["campo"].as<std::string>(), "signal_max_age_s");
  CHECK_EQ(get(m, "backup"), before); CHECK(store.writes.empty());
  CHECK_EQ(m.mqtt_generation(), generation);
}

TEST_CASE("config operations: renombrar conserva el orden y los resultados parciales al fallar Store") {
  for (bool bundle : {false, true}) for (size_t fail : {size_t{0}, size_t{1}, size_t{2}}) {
    RecordingStore store; cptest::FakeLog log;
    { Master initial(&store, &log, nullptr); initial.begin(); seed(initial, store, bundle); }
    Master m(&store, &log, nullptr); m.begin(); store.writes.clear(); store.fail_at = fail;
    const auto result = post(m, "room", R"({"id":"nuevo","light_mode":"sensor","on_lux":500,"off_lux":200})");
    CHECK_EQ(result.status, fail ? 500 : 200);
    if (fail) CHECK_EQ(parse(result.body)["error"].as<std::string>(), fail == 1 ? "Aplicado, pero no se pudo guardar devices: rige hasta que el master reinicie"
                                                                                : "Aplicado, pero no se pudo guardar room: rige hasta que el master reinicie");
    CHECK_EQ(store.writes.size(), 2U);
    if (store.writes.size() == 2) {
      CHECK_EQ(store.writes[0], bundle ? "config" : "devices");
      CHECK_EQ(store.writes[1], bundle ? "config" : "room");
    }
    CHECK_EQ(m.room().config().id, "nuevo");
    CHECK(m.room().config().light_mode == LightMode::SENSOR);
    CHECK_NEAR(m.room().config().leaf_offset_c, -1, 0.001);
    CHECK_EQ(m.registry().find("equipo")->room, "nuevo");
    Master reboot(&store, &log, nullptr); reboot.begin();
    CHECK_EQ(reboot.room().config().id, fail == 2 ? "Sala" : "nuevo");
    // En bundle la segunda escritura exitosa incluye también el movimiento de equipos.
    CHECK_EQ(reboot.registry().find("equipo")->room, !bundle && fail == 1 ? "Sala" : "nuevo");
  }
}

TEST_CASE("config operations: settings aplica aun con fallo, invalida MQTT una vez y reinicia desde Store") {
  for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore store; cptest::FakeLog log;
    { Master initial(&store, &log, nullptr); initial.begin(); seed(initial, store, bundle); }
    Master m(&store, &log, nullptr); m.begin(); store.writes.clear(); store.fail_at = fail ? 1 : 0;
    const auto generation = m.mqtt_generation();
    m.on_mqtt_status(true, "", 900);
    const auto result = post(m, "settings", R"({"co2_max_ppm":1900,"mqtt_host":"broker"})");
    CHECK_EQ(result.status, fail ? 500 : 200);
    if (fail) CHECK_EQ(parse(result.body)["error"].as<std::string>(), "Aplicado, pero no se pudo guardar: rige hasta que el master reinicie");
    CHECK_EQ(store.writes.size(), 1U);
    CHECK_EQ(store.writes.front(), bundle ? "config" : "settings");
    CHECK_NEAR(m.room().co2_guard().config().max_ppm, 1900, 0.001);
    CHECK_EQ(m.mqtt_generation(), generation + 1);
    CHECK_EQ(m.settings().mqtt_host, "broker");
    Master reboot(&store, &log, nullptr); reboot.begin();
    CHECK_NEAR(reboot.room().co2_guard().config().max_ppm, fail ? 1800 : 1900, 0.001);
    CHECK_EQ(reboot.settings().mqtt_host, fail ? "" : "broker");
    CHECK_EQ(post(m, "settings", R"({"mqtt_password":"***"})").status, 200);
    CHECK_EQ(m.mqtt_generation(), generation + 1);
  }
}
