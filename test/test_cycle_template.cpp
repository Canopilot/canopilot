#include <ArduinoJson.h>
#include <map>
#include "harness.h"
#include "master.h"
#include "fakes.h"
#include "configured_store.h"
using namespace cp;
namespace {
JsonDocument exported(Master &m) {
  JsonDocument d;
  const auto r = m.api("GET", "/cp/api/cycle/template", "", "", cptest::at(10, 0), 0);
  CHECK_EQ(r.status, 200); CHECK(!deserializeJson(d, r.body)); return d;
}
ApiResponse import(Master &m, const JsonDocument &d, bool validate = false, const WallTime &wall = cptest::at(10, 0)) {
  std::string raw; serializeJson(d, raw);
  return m.api("POST", validate ? "/cp/api/cycle/template/validate" : "/cp/api/cycle/template", "", raw, wall, 0);
}
std::string snapshot(Master &m) { std::string s; serializeJson(exported(m), s); return s; }
struct TemplateStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &k, std::string &v) override {
    const auto it = data.find(k); if (it == data.end()) return false; v = it->second; return true;
  }
  bool save(const std::string &k, const std::string &v) override { data[k] = v; return true; }
};
}
TEST_CASE("plantilla ciclo: ida vuelta sin fechas historial ni hardware") {
  Master source(nullptr, nullptr, nullptr); source.begin();
  CHECK_EQ(source.api("POST", "/cp/api/phases", "", R"({"patch":true,"automatic":true,"gradient":true,"phases":[{"name":"vege","duration_days":20,"next":"flora","day":{"temp":26,"vpd":1.1,"final":{"temp":24,"vpd":1.3}}}]})", cptest::at(10,0), 0).status, 200);
  auto d = exported(source);
  CHECK(d["active"].isUnbound()); CHECK(d["cycle"].isUnbound()); CHECK(d["scheduled"].isUnbound());
  for (JsonObjectConst p : d["phases"].as<JsonArrayConst>()) CHECK(p["started_on"].isUnbound());
  Master dest(nullptr, nullptr, nullptr); dest.begin();
  CHECK_EQ(import(dest, d).status, 200);
  CHECK_EQ(snapshot(source), snapshot(dest));
  CHECK(dest.room().phases().active().started_on.empty());
  CHECK(dest.room().phases().cycle().empty()); CHECK(dest.room().phases().scheduled_name().empty());
}
TEST_CASE("plantilla ciclo: validacion previa y rechazo atomico de limites y version") {
  Master m(nullptr, nullptr, nullptr); m.begin(); const auto before = snapshot(m);
  auto d = exported(m); d["phases"][0]["duration_days"] = 12;
  CHECK_EQ(import(m, d, true).status, 200); CHECK_EQ(snapshot(m), before);
  for (int kind = 0; kind < 7; ++kind) {
    d = exported(m);
    if (kind == 0) d["version"] = 2;
    if (kind == 1) d["formato"] = "otro";
    if (kind == 2) d["phases"][0]["day"]["temp"] = 51;
    if (kind == 3) d["phases"][0]["next"] = "inexistente";
    if (kind == 4) d["phases"][0]["next"] = "vege";
    if (kind == 5) d["phases"][0]["light_pct"] = 101;
    if (kind == 6) d["automatic"] = "true";
    CHECK_EQ(import(m, d).status, 400); CHECK_EQ(snapshot(m), before);
  }
}
TEST_CASE("plantilla ciclo: riego portable conserva calibracion y rechaza sin cambios") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", R"({"zones":[{"zone":1,"enabled":false,"unit":"s","flow_ml_min":80,"prime_s":7,"blocks":[{"count":2,"amount":10,"start_min":60,"every_min":60}]}],"programs_by_phase":true,"phase_programs":{"vege":{"zones":[{"zone":1,"enabled":true,"unit":"ml","blocks":[{"count":2,"amount":10,"start_min":60,"every_min":60}]}]}}})", cptest::at(10,0), 0).status, 200);
  auto d = exported(m);
  const auto zone = d["irrigation"]["phase_programs"]["vege"]["zones"][0];
  CHECK(zone["flow_ml_min"].isUnbound()); CHECK(zone["prime_s"].isUnbound());
  const auto before = snapshot(m);
  CHECK_EQ(import(m, d).status, 200); CHECK_EQ(snapshot(m), before);
  JsonDocument programs;
  deserializeJson(programs, m.api("GET", "/cp/api/irrigation/programs", "", "", cptest::at(10,0), 0).body);
  CHECK_EQ(programs["zones"][0]["flow_ml_min"].as<int>(), 80);
  CHECK_EQ(programs["zones"][0]["prime_s"].as<int>(), 7);
  d["phases"][0]["duration_days"] = 33;
  d["irrigation"]["phase_programs"]["vege"]["zones"][0]["blocks"][0]["count"] = 49;
  CHECK_EQ(import(m, d).status, 400); CHECK_EQ(snapshot(m), before);
  Master uncalibrated(nullptr, nullptr, nullptr); uncalibrated.begin();
  d = exported(m); CHECK_EQ(import(uncalibrated, d).status, 400);
}
TEST_CASE("plantilla ciclo: reemplaza nombres y descarta fechas del archivo") {
  Master m(nullptr, nullptr, nullptr); m.begin(); auto d = exported(m);
  d["phases"][0]["name"] = "receta compartida";
  d["phases"][0]["started_on"] = "2020-01-01";
  d["active"] = "flora"; d["scheduled"]["name"] = "flora";
  CHECK_EQ(import(m, d).status, 200);
  CHECK_EQ(m.room().phases().active().name, "receta compartida");
  CHECK(m.room().phases().active().started_on.empty()); CHECK(!m.room().phases().find("vege"));
}
TEST_CASE("plantilla ciclo: CO2 sin identidades persiste y rechaza objetivos invalidos") {
  TemplateStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", R"({"controllers":[{"id":"privado","name":"mi ambiente","variable":"co2","enabled":false,"source":{"op":"average","points":[]},"band":100,"outputs":[],"targets":[{"phase":"vege","day":900,"night":600}]}]})", cptest::at(10,0), 0).status, 200);
  auto d = exported(m);
  CHECK_EQ(d["co2"].size(), 1U); CHECK_EQ(d["co2"][0][0]["day"].as<int>(), 900);
  CHECK(d["co2"][0][0]["id"].isUnbound());
  d["co2"][0][0]["day"] = 1100;
  CHECK_EQ(import(m, d).status, 200);
  const auto before = snapshot(m);
  Master restored(&store, nullptr, nullptr); restored.begin(); CHECK_EQ(snapshot(restored), before);
  d["co2"][0][0]["day"] = "invalido";
  CHECK_EQ(import(m, d).status, 400); CHECK_EQ(snapshot(m), before);
  d = exported(m); d["co2"][0][0]["phase"] = "inexistente";
  CHECK_EQ(import(m, d).status, 400); CHECK_EQ(snapshot(m), before);
  Master empty(nullptr, nullptr, nullptr); empty.begin();
  CHECK_EQ(import(empty, exported(m)).status, 400);
}

// Importar un plan reemplaza el ciclo en curso: tiene que quedar archivado, o no importarse nada.
struct ArchivoRoto : TemplateStore {
  bool roto{false};
  bool save(const std::string &k, const std::string &v) override {
    if (this->roto && k.compare(0, 6, "ciclo-") == 0) return false;
    return TemplateStore::save(k, v);
  }
};
TEST_CASE("plantilla ciclo: importar con un ciclo en marcha lo archiva, y si no puede no toca nada") {
  ArchivoRoto store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const auto wall = cptest::at(10, 0, 0, 20400);  // una fecha real: el inicio no puede ser anterior a 1970
  const std::string desde = phase_date(wall.day - 20);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"vege","new_cycle":true,"started_on":")" + desde + "\"}", wall, 0).status, 200);
  const auto d = exported(m);
  store.roto = true;
  CHECK_EQ(import(m, d, false, wall).status, 503);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  store.roto = false;
  CHECK_EQ(import(m, d, true, wall).status, 200);
  CHECK(store.data.count("ciclo-1") == 0);  // validar no archiva
  CHECK_EQ(import(m, d, false, wall).status, 200);
  CHECK(m.room().phases().cycle().empty());
  JsonDocument one;
  CHECK(!deserializeJson(one, m.api("GET", "/cp/api/cycle/archive", "n=1", "", wall, 0).body));
  CHECK_EQ(one["inicio"].as<std::string>(), desde);
  CHECK_EQ(one["fin"].as<std::string>(), phase_date(wall.day));
}
