// T94 distancia lámpara → copa: la medición lleva su fecha, cada cambio deja un evento `altura`, el aviso es opcional y
// todo persiste con la config de la sala. Ninguna orden a equipos cambia.
#include <map>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
struct MemLog : DataLog {
  std::vector<LogRecord> records;
  void append(const LogRecord &record) override { records.push_back(record); }
  LogRecord last(const std::string &id) const {
    for (auto r = records.rbegin(); r != records.rend(); ++r)
      if (r->kind == LogKind::EVENT && r->id == id) return *r;
    return {};
  }
  size_t count(const std::string &id) const {
    size_t n = 0;
    for (const auto &r : records) n += (r.kind == LogKind::EVENT && r.id == id) ? 1 : 0;
    return n;
  }
};
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &k, std::string &v) override {
    const auto it = data.find(k);
    if (it == data.end()) return false;
    v = it->second;
    return true;
  }
  bool save(const std::string &k, const std::string &v) override { data[k] = v; return true; }
};
JsonDocument room_of(Master &m, const WallTime &w) {
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/room", "", "", w, 0).body);
  return doc;
}
}  // namespace

TEST_CASE("altura de la lámpara: la medición pone su fecha, deja el evento altura y persiste") {
  MemLog log; MemStore store;
  const WallTime now = at(12, 0, 0, 5);
  {
    Master m(&store, &log, nullptr); m.begin();
    JsonDocument doc = room_of(m, now);
    CHECK(doc["lamp_height_cm"].isNull());
    CHECK(doc["lamp_height_at"].isNull());
    CHECK(doc["lamp_height_max_cm"].isNull());
    CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"cm":130})", now, 0).status, 200);
    doc = room_of(m, now);
    CHECK_EQ(doc["lamp_height_cm"].as<float>(), 130.0f);
    CHECK_EQ(doc["lamp_height_at"].as<int64_t>(), now.epoch_s);
    CHECK_EQ(log.count("altura"), 1U);
    CHECK_EQ(log.last("altura").value, std::string("130"));
    // Sólo cambiar el límite no es una medición: la fecha y el evento quedan.
    CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"max_cm":60})", at(13, 0, 0, 5), 0).status, 200);
    doc = room_of(m, now);
    CHECK_EQ(doc["lamp_height_at"].as<int64_t>(), now.epoch_s);
    CHECK_EQ(doc["lamp_height_max_cm"].as<float>(), 60.0f);
    CHECK_EQ(log.count("altura"), 1U);
    // Otra sección de la sala, por /room, no la toca ni la pisa.
    CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"Sala","light_mode":"schedule","on_lux":1000,"off_lux":100,"leaf_offset":1,"lamp_height_cm":5})", now, 0).status, 200);
    CHECK_EQ(room_of(m, now)["lamp_height_cm"].as<float>(), 130.0f);
  }
  Master again(&store, &log, nullptr); again.begin();
  const JsonDocument doc = room_of(again, now);
  CHECK_EQ(doc["lamp_height_cm"].as<float>(), 130.0f);
  CHECK_EQ(doc["lamp_height_at"].as<int64_t>(), now.epoch_s);
  CHECK_EQ(doc["lamp_height_max_cm"].as<float>(), 60.0f);
}

TEST_CASE("altura de la lámpara: valores inválidos dan 400 y sin hora la medición no lleva fecha") {
  MemLog log;
  Master m(nullptr, &log, nullptr); m.begin();
  const WallTime now = at(12, 0, 0, 5);
  const auto post = [&](const char *body, const WallTime &w) { return m.api("POST", "/cp/api/light/height", "", body, w, 0).status; };
  CHECK_EQ(post(R"({})", now), 400);
  CHECK_EQ(post(R"({"cm":0})", now), 400);
  CHECK_EQ(post(R"({"cm":501})", now), 400);
  CHECK_EQ(post(R"({"cm":"lejos"})", now), 400);
  CHECK_EQ(post(R"({"max_cm":-3})", now), 400);
  CHECK_EQ(log.count("altura"), 0U);
  CHECK_EQ(post(R"({"cm":40})", WallTime{}), 200);
  CHECK(room_of(m, now)["lamp_height_at"].isNull());
  CHECK_EQ(post(R"({"cm":null})", now), 200);
  CHECK(room_of(m, now)["lamp_height_cm"].isNull());
  CHECK_EQ(log.last("altura").value, std::string("sin medir"));
}

TEST_CASE("altura de la lámpara: avisa sólo con límite puesto y distancia mayor, y se calla al corregir") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  const WallTime now = at(12, 0, 0, 5);
  const auto activa = [&]() { return m.room().alerts().active().count("altura-lampara") != 0; };
  CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"cm":130})", now, 0).status, 200);
  m.tick(now, 1000);
  CHECK(!activa());  // sin límite no hay aviso
  CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"max_cm":60})", now, 0).status, 200);
  m.tick(now, 2000);
  CHECK(activa());
  CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"cm":50})", now, 0).status, 200);
  m.tick(now, 3000);
  CHECK(!activa());
  CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"cm":90})", now, 0).status, 200);
  m.tick(now, 4000);
  CHECK(activa());
  CHECK_EQ(m.api("POST", "/cp/api/light/height", "", R"({"max_cm":null})", now, 0).status, 200);
  m.tick(now, 5000);
  CHECK(!activa());
}
