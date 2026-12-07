#include <cmath>
#include <map>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
constexpr uint32_t kMinute = 60000U;
constexpr uint32_t kHour = 60U * kMinute;
constexpr const char *kSilentKey = "sin-senal:cp-co2";
constexpr const char *kReadingKey = "sin-lectura:clima/co2";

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
    CHECK_EQ(call("devices/confirm", R"({"id":"cp-co2","new_id":"cp-co2","links":[
      {"entity":"sensor/CO2 del clima","key":"clima/co2"},
      {"entity":"switch/Salida","key":"clima/out"}]})").status, 200);
  }
  ApiResponse call(const std::string &path, const std::string &body, uint32_t ms = 0) {
    return master.api("POST", "/cp/api/" + path, "", body, cptest::at_second(ms / 1000), ms);
  }
  void tick(uint32_t ms, bool online = true) {
    if (online) master.room().on_device_seen("cp-co2", ms);
    master.tick(cptest::at_second(ms / 1000), ms);
    master.take_outbox();
  }
  void reading_nan(uint32_t ms) {
    SseEvent e;
    e.event = "state";
    e.data = R"({"id":"sensor/CO2 del clima","value":null})";
    master.on_esphome_event("cp-co2", e, cptest::at_second(ms / 1000), ms);
  }
  bool active(const std::string &key) { return master.room().alerts().active().count(key) != 0; }
};
}  // namespace

TEST_CASE("watch: pausa de 1 h calla 'Sin señal' y al vencer vuelve sola") {
  Fixture f;
  f.tick(0);
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":1})", 0).status, 200);
  for (uint32_t ms = kMinute; ms < kHour; ms += kMinute) {
    f.tick(ms, false);
    CHECK(!f.active(kSilentKey));
  }
  f.tick(kHour, false);
  CHECK(f.active(kSilentKey));
  if (f.active(kSilentKey))
    CHECK_EQ(f.master.room().alerts().active().at(kSilentKey).text, std::string("CO₂ sin señal"));
}

TEST_CASE("watch: pausa de 1 h calla el 'sin lectura' de sus sensores y vuelve al vencer") {
  Fixture f;
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":1})", 0).status, 200);
  for (uint32_t ms = 0; ms < 50U * kMinute; ms += kMinute) {
    f.reading_nan(ms);
    f.tick(ms);
    CHECK(!f.active(kReadingKey));
  }
  f.reading_nan(kHour);
  f.tick(kHour);
  CHECK(f.active(kReadingKey));
}

TEST_CASE("watch: hours -1 no vence y hours 0 reactiva en el acto") {
  Fixture f;
  f.tick(0);
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":-1})", 0).status, 200);
  f.tick(12U * kHour, false);
  CHECK(!f.active(kSilentKey));
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":0})", 12U * kHour).status, 200);
  f.tick(12U * kHour + kMinute, false);
  CHECK(f.active(kSilentKey));
}

TEST_CASE("watch: equipo inexistente da 404 y horas no válidas dan 400") {
  Fixture f;
  const ApiResponse missing = f.call("devices/watch", R"({"id":"nope","hours":1})");
  CHECK_EQ(missing.status, 404);
  CHECK(missing.body.find("no existe ese dispositivo") != std::string::npos);
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":"1"})").status, 400);
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":5.5})").status, 400);
}

TEST_CASE("watch: sin hora real no hay pausa por horas, pero hasta reactivar sí") {
  Fixture f;
  const ApiResponse timed = f.master.api("POST", "/cp/api/devices/watch", "",
                                         R"({"id":"cp-co2","hours":1})", cptest::no_time(), 0);
  CHECK_EQ(timed.status, 400);
  const ApiResponse indefinite = f.master.api("POST", "/cp/api/devices/watch", "",
                                              R"({"id":"cp-co2","hours":-1})", cptest::no_time(), 0);
  CHECK_EQ(indefinite.status, 200);
}

TEST_CASE("watch: la pausa se guarda, sobrevive a un reinicio y se ve en GET devices") {
  Fixture f;
  f.tick(0);
  CHECK_EQ(f.call("devices/watch", R"({"id":"cp-co2","hours":1})", 0).status, 200);
  CHECK(f.store.data["devices"].find("\"watch_pause_until\"") != std::string::npos);

  Master rebooted{&f.store, &f.log, nullptr};
  rebooted.begin();
  rebooted.tick(cptest::at_second(60), 60000);
  rebooted.take_outbox();
  const ApiResponse during = rebooted.api("GET", "/cp/api/devices", "", "", cptest::at_second(60), 60000);
  CHECK(during.body.find("\"watch_paused\":true") != std::string::npos);

  rebooted.tick(cptest::at_second(3600), kHour);
  rebooted.take_outbox();
  const ApiResponse after = rebooted.api("GET", "/cp/api/devices", "", "", cptest::at_second(3600), kHour);
  CHECK(after.body.find("\"watch_paused\":false") != std::string::npos);
}
