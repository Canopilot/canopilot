// La preparación por zona la publica el master, así Hoy, Programas e Instalación leen lo
// mismo: válvula y su equipo, máximo informado por el nodo, caudal medido y lo que le falta para regar (missing; ready =
// nada). Sale de GET /cp/api/irrigation/zones, no de /state, que sondea Estado.
// El equipo recién descubierto contesta, así que acá no falta «device_silent» (lo cubre test_riego_zonas_listas.cpp).
#include <string>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
JsonDocument state(Master &m, uint32_t ms) {
  JsonDocument d;
  deserializeJson(d, m.api("GET", "/cp/api/irrigation/zones", "", "", at(10, 0), ms).body);
  return d;
}
JsonObjectConst zone(const JsonDocument &d, int n) {
  for (JsonObjectConst z : d["zones"].as<JsonArrayConst>())
    if (z["zone"].as<int>() == n) return z;
  return JsonObjectConst();
}
std::string missing(JsonObjectConst z) {
  std::string out;
  for (JsonVariantConst m : z["missing"].as<JsonArrayConst>()) out += std::string(out.empty() ? "" : ",") + m.as<const char *>();
  return out;
}
}  // namespace

TEST_CASE("riego preparación: el estado dice por zona válvula, máximo, caudal y qué falta") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
                 {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
                 {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}]})",
                 at(10, 0), 0).status, 200);
  // La zona 3 tiene programa y no tiene válvula.
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":false,"unit":"s","flow_ml_min":12.5,"programmed":true,)"
      R"("blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]},)"
      R"({"zone":3,"enabled":true,"unit":"s","flow_ml_min":0,"blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);

  JsonDocument d = state(m, 500);
  CHECK_EQ(std::string(d["pump"] | ""), "riego1/bomba");
  JsonObjectConst z1 = zone(d, 1);
  CHECK(!z1.isNull());
  CHECK_EQ(std::string(z1["valve"] | ""), "riego1/zona1");
  CHECK_EQ(std::string(z1["device"] | ""), "riego1");
  CHECK(z1["max_s"].isNull());  // el equipo todavía no informó el máximo
  CHECK_NEAR(z1["flow_ml_min"].as<double>(), 12.5, 0.01);
  CHECK_EQ(missing(z1), "max_unknown");
  CHECK(!z1["ready"].as<bool>());
  JsonObjectConst z3 = zone(d, 3);
  CHECK(!z3.isNull());
  CHECK(z3["valve"].isNull());
  CHECK_EQ(missing(z3), "valve");
  CHECK(zone(d, 2).isNull());  // sin válvula ni programa no se lista

  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":0,"min_value":"0","max_value":"604800"})", ""}, at(10, 0), 1000);
  d = state(m, 1100);
  CHECK_EQ(missing(zone(d, 1)), "max_zero");
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":90,"min_value":"0","max_value":"604800"})", ""}, at(10, 0), 1200);
  d = state(m, 1300);
  CHECK_NEAR(zone(d, 1)["max_s"].as<double>(), 90.0, 0.01);
  CHECK_EQ(missing(zone(d, 1)), "");
  CHECK(zone(d, 1)["ready"].as<bool>());
}
