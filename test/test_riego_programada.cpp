// «programada» tiene una sola regla, en el master: la zona queda programada cuando se
// guarda desde Programas (programmed: true). Sin el campo, o en false, conserva lo guardado: el POST no lo deduce de los
// valores. Se persiste sólo en true.
#include <map>
#include <string>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

// El harness no trae REQUIRE: corta el caso tras el CHECK fallido.
#define RP_REQUIRE(e) do { CHECK(e); if (!(e)) return; } while (0)
#define RP_REQUIRE_EQ(a, b) do { CHECK_EQ(a, b); if (!((a) == (b))) return; } while (0)
using cptest::at;

namespace {
struct RpStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
bool rp_programmed(Master &m, int zone) {
  JsonDocument d;
  deserializeJson(d, m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  for (JsonObjectConst z : d["zones"].as<JsonArrayConst>())
    if (z["zone"].as<int>() == zone) return z["programmed"] == true;
  return false;
}
std::string rp_zone(int zone, const char *extra, int count = 4) {
  return R"({"zone":)" + std::to_string(zone) + R"(,"enabled":false,"unit":"s","flow_ml_min":0,"blocks":[{"count":)" +
         std::to_string(count) + R"(,"amount":120,"start_min":120,"every_min":120}])" + extra + "}";
}
size_t rp_count(const std::string &s, const std::string &needle) {
  size_t n = 0;
  for (size_t at = s.find(needle); at != std::string::npos; at = s.find(needle, at + 1)) ++n;
  return n;
}
}  // namespace

TEST_CASE("programada: el POST no la deduce de los valores; sólo Programas la marca y no se desmarca") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  // Valores propios sin programmed (otro cliente, Instalación): no queda programada.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", "{\"zones\":[" + rp_zone(1, "", 2) + "]}", at(10, 0), 0).status, 200);
  CHECK(!rp_programmed(m, 1));
  // Guardada desde Programas con el bloque de fábrica: programada.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", "{\"zones\":[" + rp_zone(1, "", 2) + "," + rp_zone(2, R"(,"programmed":true)") + "]}", at(10, 0), 0).status, 200);
  CHECK(rp_programmed(m, 2));
  // Un guardado posterior que la manda en false o sin el campo no la desprograma.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", "{\"zones\":[" + rp_zone(1, "", 2) + "," + rp_zone(2, R"(,"programmed":false)") + "]}", at(10, 0), 0).status, 200);
  CHECK(rp_programmed(m, 2));
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", "{\"zones\":[" + rp_zone(1, "", 2) + "," + rp_zone(2, "") + "]}", at(10, 0), 0).status, 200);
  CHECK(rp_programmed(m, 2));
  CHECK(!rp_programmed(m, 1));
}

TEST_CASE("programada: se persiste sólo en true y sobrevive al reinicio") {
  RpStore store;
  Master a(&store, nullptr, nullptr);
  a.begin();
  CHECK_EQ(a.api("POST", "/cp/api/irrigation/programs", "", "{\"zones\":[" + rp_zone(3, R"(,"programmed":true)") + "]}", at(10, 0), 0).status, 200);
  std::string guardado;
  for (const auto &entry : store.data) guardado += entry.second;
  RP_REQUIRE(guardado.find("\"zone\":3") != std::string::npos);
  CHECK_EQ(rp_count(guardado, "\"programmed\""), 1U);
  Master b(&store, nullptr, nullptr);
  b.begin();
  CHECK(rp_programmed(b, 3));
  CHECK(!rp_programmed(b, 1));
}
