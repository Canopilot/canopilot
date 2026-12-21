// T92 litros y tubo: cuentas del gas de CO2. Sólo registro: ninguna orden a equipos cambia.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "co2_usage.h"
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
JsonDocument get(Master &m, const std::string &path, const WallTime &w) {
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", path, "", "", w, 0).body);
  return doc;
}
}  // namespace

TEST_CASE("uso de CO2: segundos de válvula por día, y el tubo cuenta desde que se anota") {
  Co2Usage u;
  uint32_t ms = 0;
  u.step(ms, false, 5, true);
  u.new_tube(1757750400, 5, 14.2f, 10.0f);
  u.step(ms += 1000, true, 5, true);
  for (int i = 0; i < 60; i++) u.step(ms += 1000, true, 5, true);  // 60 s abierta
  u.step(ms += 1000, false, 5, true);
  CHECK_NEAR(u.day_valve_s(5), 61.0, 0.01);
  CHECK_NEAR(u.tube().valve_s, 61.0, 0.01);
  CHECK(std::isnan(u.tube_days_left(5, 2.0f)));  // sin 3 días de datos no se estima
  // Sin hora real el tubo cuenta, ningún día.
  u.step(ms += 1000, true, 0, false);
  u.step(ms += 1000, true, 0, false);
  CHECK_NEAR(u.day_valve_s(0), 0.0, 0.01);
  CHECK(u.tube().valve_s > 61.5);
  // Un tick colgado no se cuenta entero: tope por tick.
  const double before = u.tube().valve_s;
  u.step(ms += 600000, true, 5, true);
  CHECK(u.tube().valve_s - before <= 10.01);
}

TEST_CASE("uso de CO2: días que quedan sólo con contenido, caudal y 3 días enteros de datos") {
  Co2Usage u;
  uint32_t ms = 0;
  u.step(ms, false, 10, true);
  u.new_tube(1757750400, 10, 0.0f, 10.0f);
  // Días 11, 12 y 13: 1 h de válvula cada uno (360 ticks de 10 s) y el resto cerrada. Hoy es el 14.
  const auto dia = [&](Co2Usage &uso, int32_t day, int ticks) {
    for (int i = 0; i < ticks; i++) uso.step(ms += 10000, i < 360, day, true);
  };
  for (int32_t day = 11; day <= 13; day++) dia(u, day, 8640);
  // 3 h de válvula a 2 L/min = 360 L = 0,6624 kg; por día 0,2208 kg.
  CHECK(std::isfinite(u.tube_days_left(14, 2.0f)));
  CHECK_NEAR(u.tube_days_left(14, 2.0f), (10.0 - 0.6624) / 0.2208, 0.5);
  CHECK(std::isnan(u.tube_days_left(14, 0.0f)));  // sin caudal no hay litros
  CHECK(std::isnan(u.tube_days_left(12, 2.0f)));  // con menos de 3 días enteros
  // Con el master apagado no se sabe cuánto gastó: ese día no entra, ni como cero ni para llegar a tres.
  Co2Usage hueco;
  hueco.step(ms, false, 10, true);
  hueco.new_tube(1757750400, 10, 0.0f, 10.0f);
  dia(hueco, 11, 8640);
  dia(hueco, 12, 2000);  // se apagó a la mañana
  dia(hueco, 14, 8640);
  CHECK(std::isnan(hueco.tube_days_left(15, 2.0f)));
  dia(hueco, 15, 8640);
  CHECK_NEAR(hueco.tube_days_left(16, 2.0f), (10.0 - 4 * 0.2208) / 0.2208, 0.5);
  // Tres días enteros mirados con la válvula siempre cerrada: no hay gasto del que estimar.
  Co2Usage cerrada;
  cerrada.step(ms, false, 10, true);
  cerrada.new_tube(1757750400, 10, 0.0f, 10.0f);
  for (int32_t day = 11; day <= 13; day++)
    for (int i = 0; i < 8640; i++) cerrada.step(ms += 10000, false, day, true);
  CHECK(std::isnan(cerrada.tube_days_left(14, 2.0f)));
  Co2Usage sin_contenido;
  sin_contenido.new_tube(1757750400, 10, 14.0f, 0.0f);
  CHECK(std::isnan(sin_contenido.tube_days_left(14, 2.0f)));
}

TEST_CASE("uso de CO2: lo anotado sobrevive a un reinicio") {
  Co2Usage u;
  u.new_tube(1757750400, 5, 14.2f, 10.0f);
  uint32_t ms = 0;
  u.step(ms, true, 5, true);
  u.step(ms += 5000, true, 5, true);
  JsonDocument doc;
  u.write(doc.to<JsonObject>());
  std::string raw;
  serializeJson(doc, raw);
  JsonDocument back;
  deserializeJson(back, raw);
  Co2Usage r;
  CHECK(r.read(back.as<JsonObjectConst>()));
  CHECK(r.tube().active);
  CHECK_EQ(r.tube().since_epoch, int64_t(1757750400));
  CHECK_NEAR(r.tube().weight_kg, 14.2, 0.001);
  CHECK_NEAR(r.tube().content_kg, 10.0, 0.001);
  CHECK_NEAR(r.day_valve_s(5), 5.0, 0.01);
  JsonDocument bad;
  deserializeJson(bad, R"({"v":9})");
  CHECK(!r.read(bad.as<JsonObjectConst>()));
}

TEST_CASE("tubo de CO2: el botón anota fecha, deja el evento tubo y persiste") {
  MemLog log;
  MemStore store;
  const WallTime now = at(12, 0, 0, 5);
  {
    Master m(&store, &log, nullptr);
    m.begin();
    JsonDocument doc = get(m, "/cp/api/co2/usage", now);
    CHECK(doc["tube"].isNull());
    CHECK(doc["flow_l_min"].isNull());
    CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", R"({"weight_kg":14.2,"content_kg":10})", now, 0).status, 200);
    CHECK_EQ(log.count("tubo"), size_t(1));
    doc = get(m, "/cp/api/co2/usage", now);
    CHECK_EQ(doc["tube"]["since"].as<int64_t>(), now.epoch_s);
    CHECK_NEAR(doc["tube"]["weight_kg"].as<float>(), 14.2f, 0.001f);
    CHECK_NEAR(doc["tube"]["content_kg"].as<float>(), 10.0f, 0.001f);
    CHECK(doc["tube"]["days_left"].isNull());
    // Con el caudal cargado salen los litros y los kg (1 L = 1,84 g).
    CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_flow_l_min":2})", now, 0).status, 200);
    m.room().co2_usage().step(0, true, 5, true);
    m.room().co2_usage().step(5000, true, 5, true);  // 5 s abierta
    doc = get(m, "/cp/api/co2/usage", now);
    CHECK_NEAR(doc["tube"]["valve_s"].as<float>(), 5.0f, 0.01f);
    CHECK_NEAR(doc["tube"]["liters"].as<float>(), 5.0f * 2.0f / 60.0f, 0.001f);
    CHECK_NEAR(doc["tube"]["kg"].as<float>(), 5.0f * 2.0f / 60.0f * 0.00184f, 0.00001f);
    CHECK_NEAR(doc["today"]["valve_s"].as<float>(), 5.0f, 0.01f);
    m.tick(now, 11 * 60 * 1000);  // guarda cada 10 min
  }
  Master again(&store, &log, nullptr);
  again.begin();
  JsonDocument doc = get(again, "/cp/api/co2/usage", now);
  CHECK_EQ(doc["tube"]["since"].as<int64_t>(), now.epoch_s);
  CHECK_NEAR(doc["tube"]["valve_s"].as<float>(), 5.0f, 0.01f);
  CHECK_NEAR(doc["tube"]["content_kg"].as<float>(), 10.0f, 0.001f);
}

TEST_CASE("tubo de CO2: valores fuera de rango o sin hora real no se anotan, y sin caudal no hay litros") {
  MemLog log;
  MemStore store;
  Master m(&store, &log, nullptr);
  m.begin();
  const WallTime now = at(12, 0, 0, 5);
  CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", R"({"content_kg":-1})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", R"({"weight_kg":"x"})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", R"({"weight_kg":501})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", "{}", cptest::no_time(), 0).status, 409);
  CHECK_EQ(log.count("tubo"), size_t(0));
  CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", "{}", now, 0).status, 200);  // sin pesos también vale
  CHECK_EQ(log.count("tubo"), size_t(1));
  m.room().co2_usage().step(0, true, 5, true);
  m.room().co2_usage().step(5000, true, 5, true);
  JsonDocument doc = get(m, "/cp/api/co2/usage", now);
  CHECK(doc["today"]["liters"].isNull());  // de fábrica el caudal está vacío: sólo segundos
  CHECK_NEAR(doc["today"]["valve_s"].as<float>(), 5.0f, 0.01f);
  CHECK(doc["tube"]["liters"].isNull());
  CHECK(doc["tube"]["kg"].isNull());
}

TEST_CASE("tubo de CO2: si el disco no lo guarda, lo dice y lo reintenta") {
  struct RoStore : MemStore {
    bool rw{true};
    bool save(const std::string &section, const std::string &data) override { return this->rw && MemStore::save(section, data); }
  };
  MemLog log;
  RoStore store;
  const WallTime now = at(12, 0, 0, 5);
  {
    Master m(&store, &log, nullptr);
    m.begin();
    store.rw = false;
    CHECK_EQ(m.api("POST", "/cp/api/co2/tube", "", "{}", now, 0).status, 500);
    CHECK_EQ(get(m, "/cp/api/co2/usage", now)["tube"]["since"].as<int64_t>(), now.epoch_s);  // aplicado igual
    store.rw = true;
    m.tick(now, 11 * 60 * 1000);  // a los 10 min lo vuelve a intentar
  }
  Master again(&store, &log, nullptr);
  again.begin();
  CHECK_EQ(get(again, "/cp/api/co2/usage", now)["tube"]["since"].as<int64_t>(), now.epoch_s);
}

TEST_CASE("ajustes de CO2: el caudal del regulador de fábrica está vacío y se valida") {
  MemLog log;
  MemStore store;
  Master m(&store, &log, nullptr);
  m.begin();
  const WallTime now = at(12, 0, 0, 5);
  JsonDocument doc = get(m, "/cp/api/settings", now);
  CHECK_EQ(doc["co2_flow_l_min"].as<float>(), 0.0f);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_flow_l_min":-1})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_flow_l_min":101})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_flow_l_min":"x"})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_flow_l_min":2.5})", now, 0).status, 200);
  doc = get(m, "/cp/api/settings", now);
  CHECK_EQ(doc["co2_flow_l_min"].as<float>(), 2.5f);
}
