// Tras reiniciar el master, el historial de avisos y el «Hoy» del riego no quedan en blanco: se recargan del
// registro (ayer y hoy) y de las marcas persistidas, sin re-notificar, y el historial dice cuándo arrancó el master.
#include <map>
#include <ArduinoJson.h>
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
constexpr int32_t kDay = 20400;
// Hora local con un huso real (UTC-3): el registro escribe el huso en cada línea.
WallTime at(int32_t hh, int32_t mm, int32_t ss = 0, int32_t day = 0) {
  const int32_t sec = hh * 3600 + mm * 60 + ss;
  return {true, int64_t(day) * 86400 + sec + 3 * 3600, sec, day};
}
struct Disco : DataLog {
  std::map<int32_t, std::vector<std::string>> rows;
  bool listo{true};
  uint32_t reads{0};
  void append(const LogRecord &r) override { rows[r.day].push_back(csv_line(r, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &cb) override {
    ++reads;
    for (const auto &row : rows[day]) cb(row);
    return true;
  }
  bool ready() const override { return listo; }
  void put(const WallTime &t, LogKind kind, const std::string &id, const std::string &value, const std::string &cause) {
    LogRecord r;
    r.time_valid = true; r.epoch_s = t.epoch_s; r.day = t.day; r.sec_of_day = t.sec_of_day;
    r.kind = kind; r.id = id; r.value = value; r.cause = cause;
    append(r);
  }
};
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
JsonDocument json(const std::string &s) {
  JsonDocument d;
  CHECK(!deserializeJson(d, s));
  return d;
}
}  // namespace

TEST_CASE("reinicio: el historial de avisos vuelve del registro y dice cuándo arrancó el master") {
  Disco disco;
  MemStore store;
  disco.put(at(22, 0, 0, kDay - 1), LogKind::EVENT, "temp-alta", "Temperatura alta: 31 °C en cuarto", "temp-alta");
  disco.put(at(23, 30, 0, kDay - 1), LogKind::SENSOR, "cuarto/temp", "25", "");
  disco.put(at(3, 15, 0, kDay), LogKind::EVENT, "puerta", "Puerta abierta", "puerta");
  disco.put(at(3, 16, 0, kDay), LogKind::EVENT, "fase", "flora", "manual");  // evento, no aviso
  disco.put(at(5, 40, 0, kDay), LogKind::SENSOR, "cuarto/temp", "26", "");
  Master m(&store, &disco, nullptr);
  m.begin();
  m.tick(at(6, 0, 0, kDay), 1000);
  const JsonDocument d = json(m.api("GET", "/cp/api/alerts", "", "", at(6, 0, 1, kDay), 2000).body);
  CHECK_EQ(d["active"].size(), 0U);
  const JsonArrayConst h = d["history"].as<JsonArrayConst>();
  CHECK_EQ(h.size(), 3U);  // más nuevo primero: arranque, puerta, temp-alta
  CHECK_EQ(std::string(h[0]["key"].as<const char *>()), "master-arranque");
  CHECK_EQ(std::string(h[0]["text"].as<const char *>()), "El master arrancó a las 06:00; último registro a las 05:40");
  CHECK_EQ(std::string(h[1]["text"].as<const char *>()), "Puerta abierta");
  CHECK_EQ(std::string(h[2]["key"].as<const char *>()), "temp-alta");
  CHECK_EQ(h[2]["epoch"].as<int64_t>(), at(22, 0, 0, kDay - 1).epoch_s);
  // Un segundo tick no recarga ni duplica.
  const uint32_t leidas = disco.reads;
  m.tick(at(6, 1, 0, kDay), 61000);
  CHECK_EQ(disco.reads, leidas);
  CHECK_EQ(json(m.api("GET", "/cp/api/alerts", "", "", at(6, 1, 1, kDay), 62000).body)["history"].size(), 3U);
}

TEST_CASE("reinicio: sin registro previo (instalación nueva) el historial queda vacío; sin SD todo sigue como hoy") {
  Disco vacio;
  MemStore a;
  Master m(&a, &vacio, nullptr);
  m.begin();
  m.tick(at(6, 0, 0, kDay), 1000);
  const JsonDocument d = json(m.api("GET", "/cp/api/alerts", "", "", at(6, 0, 1, kDay), 2000).body);
  CHECK_EQ(d["history"].size(), 0U);  // Sin «Historial (1)» con sólo el arranque

  Disco roto;
  roto.listo = false;
  roto.put(at(3, 15, 0, kDay), LogKind::EVENT, "puerta", "Puerta abierta", "puerta");
  MemStore b;
  Master n(&b, &roto, nullptr);
  n.begin();
  n.tick(at(6, 0, 0, kDay), 1000);
  CHECK_EQ(roto.reads, 5U);  // sólo la precarga del contexto de análisis, que ya leía antes
  CHECK_EQ(json(n.api("GET", "/cp/api/alerts", "", "", at(6, 0, 1, kDay), 2000).body)["history"].size(), 0U);
}

TEST_CASE("reinicio: el historial recargado tiene tope y no pasa de 128") {
  Disco disco;
  MemStore store;
  for (int i = 0; i < 200; ++i)
    disco.put(at(1, i % 60, i / 60, kDay), LogKind::EVENT, "puerta", "Puerta " + std::to_string(i), "puerta");
  Master m(&store, &disco, nullptr);
  m.begin();
  m.tick(at(6, 0, 0, kDay), 1000);
  const JsonDocument d = json(m.api("GET", "/cp/api/alerts", "", "", at(6, 0, 1, kDay), 2000).body);
  CHECK_EQ(d["history"].size(), 128U);
  CHECK_EQ(std::string(d["history"][1]["text"].as<const char *>()), "Puerta 199");
}

TEST_CASE("reinicio: el riego de hoy vuelve de las marcas persistidas") {
  Disco disco;
  MemStore store;
  store.data["riego_run"] = R"({"v":1,"turns":[{"slot":"prog:z1:660","day":20400},{"slot":"prog:z1:840","day":20399}]})";
  Master m(&store, &disco, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})", at(10, 0, 0, kDay), 0).status, 200);
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":4,"amount":120,"start_min":300,"every_min":180}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0, 0, kDay), 0).status, 200);
  Master r(&store, &disco, nullptr);  // «reinicio»: mismo store, RAM nueva
  r.begin();
  r.tick(at(12, 0, 0, kDay), 1000);
  const JsonDocument s = json(r.api("GET", "/cp/api/state", "", "", at(12, 0, 1, kDay), 2000).body);
  const JsonArrayConst today = s["irrigation"]["today"].as<JsonArrayConst>();
  CHECK_EQ(today.size(), 1U);  // la marca de ayer no cuenta
  CHECK_EQ(std::string(today[0]["at"].as<const char *>()), "11:00");
  CHECK_EQ(today[0]["zone"].as<int>(), 1);
}

TEST_CASE("avisos completos sobreviven al reinicio sin TSDB ni hora") {
  MemStore store;
  Master first(&store, nullptr, nullptr);
  first.begin();
  auto &alerts = first.room().alerts();
  alerts.set_time(at(5, 0, 0, kDay));
  CHECK(alerts.raise("puerta:p", "Puerta, abierta\narriba", 10, "equipos\np\npuerta", "p", "Puerta cerrada"));
  alerts.clear("puerta:p", 20);
  CHECK(alerts.notice("regla:r:mensaje", "Aviso de regla", 30, "control\nreglas\nr"));
  const auto expected = alerts.history();

  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  const auto &actual = restarted.room().alerts().history();
  CHECK_EQ(actual.size(), expected.size());
  for (size_t i = 0; i < expected.size() && i < actual.size(); ++i) {
    CHECK_EQ(actual[i].key, expected[i].key);
    CHECK_EQ(actual[i].text, expected[i].text);
    CHECK_EQ(actual[i].at_ms, expected[i].at_ms);
    CHECK_EQ(actual[i].epoch_s, expected[i].epoch_s);
    CHECK_EQ(actual[i].active, expected[i].active);
    CHECK_EQ(actual[i].ref, expected[i].ref);
    CHECK_EQ(actual[i].device, expected[i].device);
    CHECK_EQ(actual[i].back, expected[i].back);
  }
  CHECK(restarted.room().alerts().active().empty());
  CHECK(restarted.take_outbox().empty());
  const auto api = json(restarted.api("GET", "/cp/api/alerts", "", "", {}, 0).body);
  CHECK_EQ(api["history"].size(), 3U);
  CHECK_EQ(api["history"][0]["ref"][2].as<std::string>(), std::string("r"));
}

TEST_CASE("persistencia conserva ultimos 128 incluso sin hora y tras restaurar config") {
  MemStore store;
  Master first(&store, nullptr, nullptr);
  first.begin();
  for (int i = 0; i < 140; ++i)
    first.room().alerts().note("nota", std::to_string(i), 0);
  const auto backup = first.api("GET", "/cp/api/backup", "", "", {}, 0).body;
  CHECK_EQ(first.api("POST", "/cp/api/backup", "", backup, {}, 0).status, 200);
  first.room().alerts().note("nota", "despues del respaldo", 0);
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  const auto &h = restarted.room().alerts().history();
  CHECK_EQ(h.size(), 128U);
  if (h.empty()) return;
  CHECK_EQ(h.front().text, std::string("13"));
  CHECK_EQ(h.back().text, std::string("despues del respaldo"));
}

TEST_CASE("snapshot no duplica CSV y conserva avisos de mas de dos dias") {
  Disco disco;
  MemStore store;
  Master first(&store, &disco, nullptr);
  first.begin();
  first.tick(at(5, 0, 0, kDay), 1000);
  first.room().alerts().raise("puerta:p", "Abierta", 2000, "equipos\np", "p", "Cerrada");
  first.room().alerts().clear("puerta:p", 3000);
  // Las versiones anteriores recuperaban esta fila; con snapshot es la misma ocurrencia, no otro aviso.
  disco.put(at(5, 0, 0, kDay), LogKind::EVENT, "puerta:p", "Abierta", "puerta:p");
  Master restarted(&store, &disco, nullptr);
  restarted.begin();
  restarted.tick(at(6, 0, 0, kDay), 1000);
  CHECK_EQ(restarted.room().alerts().history().size(), 3U);  // apertura, cierre y arranque
  Master later(&store, &disco, nullptr);
  later.begin();
  later.tick(at(6, 0, 0, kDay + 4), 1000);
  size_t occurrences = 0;
  for (const auto &event : later.room().alerts().history()) {
    if (event.key != "puerta:p") continue;
    ++occurrences;
    CHECK_EQ(event.ref, std::string("equipos\np"));
    CHECK_EQ(event.device, std::string("p"));
    CHECK_EQ(event.back, std::string("Cerrada"));
  }
  CHECK_EQ(occurrences, 2U);
  CHECK(later.room().alerts().active().empty());
}
