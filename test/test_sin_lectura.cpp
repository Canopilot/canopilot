#include <ArduinoJson.h>
#include <map>
#include <string>
#include <vector>

#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {
constexpr uint32_t ten_min = 600000;
constexpr const char *alert_key = "sin-lectura:clima/co2";

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = data.find(section);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    data[section] = value;
    return true;
  }
};

struct Fixture {
  MemStore store;
  cptest::FakeLog log;
  Master master{&store, &log, nullptr};

  Fixture() {
    master.begin();
    master.on_discovered(DriverKind::ESPHOME, "192.0.2.1", "cp-co2", true, 0);
    confirm();
  }
  ApiResponse post(const std::string &path, const std::string &body, uint32_t ms = 0) {
    return master.api("POST", "/cp/api/" + path, "", body, cptest::at_second(ms / 1000), ms);
  }
  void confirm(uint32_t ms = 0) {
    CHECK_EQ(post("devices/confirm", R"({"id":"cp-co2","new_id":"cp-co2","links":[
      {"entity":"sensor/CO2 del clima","key":"clima/co2"},
      {"entity":"switch/Salida","key":"clima/out"}]})", ms).status, 200);
  }
  void tick(uint32_t ms, bool online = true) {
    if (online) master.room().on_device_seen("cp-co2", ms);
    master.tick(cptest::at_second(ms / 1000), ms);
    master.take_outbox();
  }
  void reading(float value, uint32_t ms) {
    SseEvent e;
    e.event = "state";
    e.data = std::string(R"({"id":"sensor/CO2 del clima","value":)") +
             (std::isfinite(value) ? std::to_string(value) : "null") + "}";
    master.on_esphome_event("cp-co2", e, cptest::at_second(ms / 1000), ms);
    float observed = 0;
    CHECK_EQ(master.room().signals().get("clima/co2", ms, observed), std::isfinite(value));
    if (std::isfinite(value)) CHECK_NEAR(observed, value, 0.001f);
  }
  bool active(const std::string &key = alert_key) { return master.room().alerts().active().count(key) != 0; }
  size_t events(const std::string &key = alert_key) const {
    size_t count = 0;
    for (const auto &r : log.records) count += r.kind == LogKind::EVENT && r.id == key;
    return count;
  }
  size_t raised(const std::string &key = alert_key) {
    size_t count = 0;
    for (const auto &e : master.room().alerts().history()) count += e.key == key && e.active;
    return count;
  }
};
}

TEST_CASE("settings: sensor sin lectura con 20 min en Ajustes avisa a los 20 y lo dice en el texto") {
  Fixture f;
  CHECK_EQ(f.post("settings", R"({"sensor_no_reading_min":20})").status, 200);
  const uint32_t twenty_min = 20U * 60000U;
  for (uint32_t ms = 0; ms < twenty_min; ms += 60000) {
    f.reading(NAN, ms);
    f.tick(ms);
    CHECK(!f.active());
  }
  f.reading(NAN, twenty_min - 1);
  f.tick(twenty_min - 1);
  CHECK(!f.active());
  f.tick(twenty_min);
  CHECK(f.active());
  if (f.active()) CHECK_EQ(f.master.room().alerts().active().at(alert_key).text,
                         std::string("CO₂ · CO2 del clima sin lectura hace 20 min"));
}

TEST_CASE("sin-lectura: NaN continuo avisa a los 10 min con nombre, EVENT y anti-repeat") {
  Fixture f;
  CHECK_EQ(f.master.api("POST", "/cp/api/settings", "", R"({"alert_repeat_min":10})", cptest::at(10, 0), 0).status, 200);  // de fábrica es 0
  for (uint32_t ms = 0; ms < ten_min; ms += 60000) {
    f.reading(NAN, ms);
    f.tick(ms);
    CHECK(!f.active());
  }
  f.reading(NAN, ten_min - 1);
  f.tick(ten_min - 1);
  CHECK(!f.active());
  f.tick(ten_min);
  CHECK(f.active());
  CHECK_EQ(f.raised(), 1U);
  CHECK_EQ(f.events(), 1U);
  if (f.active()) CHECK_EQ(f.master.room().alerts().active().at(alert_key).text,
                         std::string("CO₂ · CO2 del clima sin lectura hace 10 min"));
  for (uint32_t ms = ten_min + 60000; ms < 2 * ten_min; ms += 60000) {
    f.reading(NAN, ms);
    f.tick(ms);
  }
  f.tick(2 * ten_min - 1);
  CHECK_EQ(f.raised(), 1U);
  CHECK_EQ(f.events(), 1U);
  f.tick(2 * ten_min);
  CHECK_EQ(f.raised(), 2U);
  CHECK_EQ(f.events(), 2U);
  for (const auto &r : f.log.records) if (r.id == alert_key) {
    CHECK_EQ(r.cause, std::string(alert_key));
    CHECK(r.time_valid);
    CHECK(r.ms == ten_min || r.ms == 2 * ten_min);
  }
}

TEST_CASE("sin-lectura: finito limpia al llegar y NaN no mueve el ultimo valido") {
  Fixture f;
  f.tick(ten_min);
  CHECK(f.active());
  f.reading(420, ten_min + 1);
  CHECK(!f.active());  // sin esperar otro tick
  f.reading(NAN, ten_min + 60000);
  f.tick(2 * ten_min);
  CHECK(!f.active());
  f.tick(2 * ten_min + 1);
  CHECK(f.active());
}

TEST_CASE("sin-lectura: equipo silencioso tiene solo sin-senal y tapa una alerta previa") {
  Fixture f;
  f.reading(NAN, 0);
  f.tick(300000, false);
  f.tick(ten_min, false);
  CHECK(f.active("sin-senal:cp-co2"));
  CHECK(!f.active());
  CHECK_EQ(f.raised(), 0U);
  CHECK_EQ(f.master.room().alerts().active().size(), 1U);
  f.tick(ten_min + 1);
  CHECK(f.active());
  f.tick(ten_min + 300001, false);
  CHECK(!f.active());
  CHECK(f.active("sin-senal:cp-co2"));
  CHECK_EQ(f.master.room().alerts().active().size(), 1U);
}

TEST_CASE("sin-lectura: dato finito vencido y NaN tienen el mismo plazo de 10 min") {
  Fixture stale, nan;
  stale.reading(400, 1000);
  nan.reading(400, 1000);
  nan.reading(NAN, 2000);
  float value = 0;
  CHECK(!nan.master.room().signals().get("clima/co2", 2000, value));
  CHECK(stale.master.room().signals().get("clima/co2", 2000, value));
  stale.tick(181001);
  CHECK(!stale.master.room().signals().get("clima/co2", 181001, value));
  for (auto *f : {&stale, &nan}) {
    f->tick(ten_min);
    CHECK(!f->active());
    f->tick(ten_min + 1000);
    CHECK(f->active());
  }
}

TEST_CASE("sin-lectura: arranque sin ninguna lectura espera 10 min y config no reinicia plazo") {
  Fixture f;
  f.tick(ten_min - 1);
  CHECK(!f.active());
  CHECK_EQ(f.post("room", R"({"id":"cuarto","light_mode":"schedule","on_lux":1000,"off_lux":100,"prime_s":[10]})",
                  ten_min - 1).status, 200);
  f.tick(ten_min);
  CHECK(f.active());
  // Carga del registro persistido: no hereda lecturas ni edades de otra instancia.
  cptest::FakeLog log;
  Master reboot(&f.store, &log, nullptr);
  reboot.begin();
  reboot.room().on_device_seen("cp-co2", ten_min - 1);
  reboot.tick(cptest::no_time(), ten_min - 1);
  CHECK_EQ(reboot.room().alerts().active().count(alert_key), 0U);
  reboot.room().on_device_seen("cp-co2", ten_min);
  reboot.tick(cptest::no_time(), ten_min);
  CHECK_EQ(reboot.room().alerts().active().count(alert_key), 1U);
}

TEST_CASE("sin-lectura: solo sensores confirmados, sin salidas, virtuales ni sueltos") {
  Fixture f;
  f.master.on_discovered(DriverKind::ESPHOME, "192.0.2.2", "nuevo", false, 0);
  f.master.registry().find("nuevo")->links = {{"sensor/Temp", "nuevo/temp", ""}};
  SseEvent loose;
  loose.event = "state";
  loose.data = R"({"id":"sensor/Suelto","value":null})";
  f.master.on_esphome_event("cp-co2", loose, cptest::at(0, 0), 0);
  f.master.on_esphome_event("nuevo", loose, cptest::at(0, 0), 0);
  CHECK_EQ(f.post("virtuals", R"({"virtuals":[{"id":"virtual","op":"average","points":["clima"]}]})").status, 200);
  f.tick(ten_min);
  CHECK(f.active());
  CHECK_EQ(f.master.room().alerts().active().size(), 1U);
}

TEST_CASE("sin-lectura: quitar link elimina vigilancia y alta tardia espera su propio plazo") {
  Fixture f;
  f.tick(ten_min);
  CHECK(f.active());
  CHECK_EQ(f.post("devices/confirm", R"({"id":"cp-co2","links":[]})", ten_min).status, 200);
  CHECK(!f.active());
  f.confirm(2 * ten_min);
  f.tick(3 * ten_min - 1);
  CHECK(!f.active());
  f.tick(3 * ten_min);
  CHECK(f.active());
  CHECK_EQ(f.post("devices/remove", R"({"id":"cp-co2"})", 3 * ten_min).status, 200);
  CHECK(!f.active());
}

TEST_CASE("sin-lectura: Shelly nombra la potencia, Tasmota conserva el respaldo y ambos excluyen salidas") {
  for (const auto *driver : {"shelly", "tasmota"}) {
    Fixture f;
    CHECK_EQ(f.post("devices/remove", R"({"id":"cp-co2"})").status, 200);
    CHECK_EQ(f.post("devices/add", std::string(R"({"id":"medidor","host":"192.0.2.3","driver":")") + driver + "\"}").status, 200);
    const bool shelly = std::string(driver) == "shelly";
    CHECK_EQ(f.post("devices/confirm", std::string(R"({"id":"medidor","links":[{"entity":")") +
      (shelly ? "switch:0/apower" : "ENERGY.Power") + R"(","key":"medidor/power"},{"entity":")" +
      (shelly ? "switch:0" : "POWER1") + R"(","key":"medidor/out"}]})").status, 200);
    f.master.room().on_sensor("medidor/power", INFINITY, 0);
    f.master.room().on_device_seen("medidor", ten_min);
    f.tick(ten_min, false);
    const std::string key = "sin-lectura:medidor/power";
    CHECK(f.active(key));
    if (f.active(key)) CHECK_EQ(f.master.room().alerts().active().at(key).text,
                              std::string(shelly ? "Medidor · Potencia sin lectura hace 10 min"
                                                 : "medidor/power sin lectura hace 10 min"));
    CHECK_EQ(f.master.room().alerts().active().size(), 1U);
  }
}

TEST_CASE("sin-lectura: no revive por rollover de millis y finito si resuelve") {
  Fixture f;
  const uint32_t start = UINT32_MAX - 300000;
  f.reading(410, start);
  f.tick(start);
  f.tick(start + ten_min - 1);
  CHECK(!f.active());
  f.tick(start + ten_min);
  CHECK(f.active());
  f.tick(start);  // tras otra vuelta no olvida la falla latcheada
  CHECK(f.active());
  f.reading(410, start + 1);
  CHECK(!f.active());
}

namespace {
// Textos de los mensajes de Telegram que hay en el outbox (campo "text" del cuerpo).
std::vector<std::string> telegram_texts(Master &m) {
  std::vector<std::string> texts;
  for (const auto &r : m.take_outbox()) {
    if (r.host != "api.telegram.org") continue;
    JsonDocument doc;
    CHECK(!deserializeJson(doc, r.body));
    texts.push_back(doc["text"].as<std::string>());
  }
  return texts;
}
}  // namespace

TEST_CASE("sin-lectura vuelta: el aviso que salio por Telegram vuelve con «Volvió» cuando llega una lectura") {
  Fixture f;
  CHECK_EQ(f.post("settings", R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})").status, 200);
  f.reading(NAN, 0);
  for (uint32_t ms = 60000; ms < ten_min; ms += 60000) f.tick(ms);
  f.tick(ten_min);
  CHECK(f.active());
  f.master.room().on_device_seen("cp-co2", 606000);
  f.master.tick(cptest::at_second(606), 606000);
  const auto antes = telegram_texts(f.master);
  CHECK_EQ(antes.size(), size_t{1});
  if (antes.size() == 1) CHECK(antes[0] == "⚠️ CO₂ · CO2 del clima sin lectura hace 10 min");
  f.reading(21.0f, 700000);
  f.master.tick(cptest::at_second(712), 712000);
  const auto despues = telegram_texts(f.master);
  CHECK_EQ(despues.size(), size_t{1});
  if (despues.size() == 1) CHECK(despues[0] == "✅ CO₂ · CO2 del clima volvió a dar lectura");
  CHECK(!f.active());
}

TEST_CASE("alertas: el aviso de sin lectura lleva el equipo del sensor") {
  Fixture f;
  for (uint32_t ms = 0; ms < ten_min; ms += 60000) {
    f.reading(NAN, ms);
    f.tick(ms);
  }
  f.reading(NAN, ten_min - 1);
  f.tick(ten_min - 1);
  f.tick(ten_min);
  CHECK(f.active());
  if (f.active()) CHECK_EQ(f.master.room().alerts().active().at(alert_key).device, std::string("cp-co2"));
}
