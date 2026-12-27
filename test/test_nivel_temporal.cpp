// Nivel temporal de luz: dura hasta que las luces se apagan por horario; al día siguiente manda la fase.
#include <ArduinoJson.h>
#include <map>
#include <string>
#include <vector>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {

struct Disco : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  unsigned writes{0};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    ++writes;
    data[key] = value;
    return true;
  }
};

uint32_t ms_de(const WallTime &wall) {
  return static_cast<uint32_t>((static_cast<int64_t>(wall.day) * 86400 + wall.sec_of_day) * 1000 + 1000);
}

JsonDocument leer(const std::string &body) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, body));
  return doc;
}

ApiResponse pedir(Master &m, const char *method, const std::string &path, const std::string &body, const WallTime &wall) {
  return m.api(method, "/cp/api/" + path, "", body, wall, ms_de(wall));
}

JsonDocument luz(Master &m, const WallTime &wall) {
  JsonDocument out;
  out.set(leer(pedir(m, "GET", "state", "", wall).body)["light"]);
  return out;
}

int temporal(Master &m, const WallTime &wall) { return luz(m, wall)["phase_override_pct"] | -1; }

void horario(Master &m, const char *on, int minutos, const WallTime &wall) {
  const auto activa = leer(pedir(m, "GET", "phases", "", wall).body)["active"].as<std::string>();
  CHECK_EQ(pedir(m, "POST", "phases", R"({"patch":true,"phases":[{"name":")" + activa + R"(","lights_on":")" + on +
                 R"(","light_minutes":)" + std::to_string(minutos) + R"(,"light_pct":48}]})", wall).status, 200);
}

void nivel(Master &m, const char *pct, const WallTime &wall) {
  const auto activa = leer(pedir(m, "GET", "phases", "", wall).body)["active"].as<std::string>();
  CHECK_EQ(pedir(m, "POST", "light/level", R"({"phase":")" + activa + R"(","pct":)" + pct + "}", wall).status, 200);
}

// Un dimmer por horario: prende 06:00, 12 h, 48 % de la fase.
void sala(Master &m, bool bundle = false) {
  const WallTime wall = cptest::at(9, 0);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", false, 1000);
  CHECK_EQ(pedir(m, "POST", "devices/confirm",
                 R"({"id":"pot","links":[{"entity":"light/Luces","key":"pot/luces","role":"luz"}]})", wall).status, 200);
  if (bundle) CHECK_EQ(pedir(m, "POST", "backup", pedir(m, "GET", "backup", "", wall).body, wall).status, 200);
  horario(m, "06:00", 720, wall);
}

// Un tick con el nodo contestando lo que se le mandó, y otro que ya lo ve.
void pasar(Master &m, const WallTime &wall, uint32_t ms) {
  m.tick(wall, ms);
  const auto st = leer(m.api("GET", "/cp/api/state", "", "", wall, ms).body);
  for (JsonObjectConst o : st["outputs"].as<JsonArrayConst>())
    if (o["key"] == "pot/luces")
      m.on_esphome_event("pot", SseEvent{"state", std::string(R"({"id":"light/Luces","name":"Luces","state":")") +
                         (o["on"] == true ? "ON" : "OFF") + R"("})", ""}, wall, ms, 1);
  m.tick(wall, ms);
}
void pasar(Master &m, const WallTime &wall) { pasar(m, wall, ms_de(wall)); }

}  // namespace

TEST_CASE("nivel temporal: termina al apagarse las luces por horario y al día siguiente manda la fase") {
  Disco disco;
  cptest::FakeLog log;
  Master m(&disco, &log, nullptr);
  sala(m);
  pasar(m, cptest::at(10, 0));
  nivel(m, "38", cptest::at(10, 0));
  pasar(m, cptest::at(17, 59, 58));
  CHECK_EQ(temporal(m, cptest::at(17, 59, 58)), 38);
  CHECK_EQ(luz(m, cptest::at(17, 59, 58))["level_pct"].as<int>(), 38);
  pasar(m, cptest::at(18, 0));
  CHECK_EQ(temporal(m, cptest::at(18, 0)), -1);
  const auto writes = disco.writes;
  pasar(m, cptest::at(18, 1));
  CHECK_EQ(disco.writes, writes);
  pasar(m, cptest::at(6, 0, 0, 1));
  pasar(m, cptest::at(6, 1, 0, 1));
  CHECK_EQ(luz(m, cptest::at(6, 1, 0, 1))["level_pct"].as<int>(), 48);
  CHECK_EQ(luz(m, cptest::at(6, 1, 0, 1))["level_source"].as<std::string>(), "fase");

  // El fin deja su evento, con el nivel que había.
  unsigned fines = 0;
  for (const auto &rec : log.records)
    if (rec.id == "nivel-temporal" && rec.cause == "horario") {
      ++fines;
      const auto v = leer(rec.value);
      CHECK(v["pct"].isNull());
      CHECK_EQ(v["before"].as<int>(), 38);
    }
  CHECK_EQ(fines, 1U);

  // Y el fin quedó guardado: un reinicio no lo revive.
  Master otro(&disco, nullptr, nullptr);
  otro.begin();
  CHECK_EQ(temporal(otro, cptest::at(7, 0, 0, 1)), -1);
}

TEST_CASE("nivel temporal: un reinicio con luz lo conserva; si el apagado pasó con el master caído, ya terminó") {
  for (const bool bundle : {false, true}) {
    Disco disco;
    Master m(&disco, nullptr, nullptr);
    sala(m, bundle);
    pasar(m, cptest::at(10, 0));
    nivel(m, "38", cptest::at(10, 0));
    const auto guardado = disco.data;

    Master con_luz(&disco, nullptr, nullptr);
    con_luz.begin();
    pasar(con_luz, cptest::at(12, 0));
    pasar(con_luz, cptest::at(12, 1));
    CHECK_EQ(luz(con_luz, cptest::at(12, 1))["level_pct"].as<int>(), 38);
    pasar(con_luz, cptest::at(18, 0));
    CHECK_EQ(temporal(con_luz, cptest::at(18, 0)), -1);

    // Vuelve de noche, vuelve al día siguiente con luz: en los dos casos el apagado pasó sin master.
    for (const WallTime &vuelta : {cptest::at(19, 0), cptest::at(10, 0, 0, 1)}) {
      disco.data = guardado;
      Master caido(&disco, nullptr, nullptr);
      caido.begin();
      pasar(caido, vuelta);
      CHECK_EQ(temporal(caido, vuelta), -1);
      Master despues(&disco, nullptr, nullptr);
      despues.begin();
      CHECK_EQ(temporal(despues, vuelta), -1);
    }
  }
}

TEST_CASE("nivel temporal: sin hora al arrancar espera la hora para saber si terminó") {
  Disco disco;
  Master m(&disco, nullptr, nullptr);
  sala(m);
  pasar(m, cptest::at(10, 0));
  nivel(m, "38", cptest::at(10, 0));
  const auto guardado = disco.data;
  for (const bool mismo_dia : {true, false}) {
    disco.data = guardado;
    Master vuelve(&disco, nullptr, nullptr);
    vuelve.begin();
    for (uint32_t s = 1; s <= 300; s += 10) vuelve.tick(cptest::no_time(), s * 1000);
    const WallTime hora = cptest::at(11, 0, 0, mismo_dia ? 0 : 1);
    pasar(vuelve, hora, 310000);
    pasar(vuelve, hora, 311000);
    const auto st = leer(vuelve.api("GET", "/cp/api/state", "", "", hora, 311000).body);
    CHECK_EQ(st["light"]["phase_override_pct"] | -1, mismo_dia ? 38 : -1);
    CHECK_EQ(st["light"]["level_pct"].as<int>(), mismo_dia ? 38 : 48);
  }
}

TEST_CASE("nivel temporal: con luz 24 h no hay apagado y sigue; al pasar a 12 h termina en el suyo") {
  Disco disco;
  Master m(&disco, nullptr, nullptr);
  sala(m);
  horario(m, "06:00", 1440, cptest::at(9, 0));
  pasar(m, cptest::at(10, 0));
  nivel(m, "38", cptest::at(10, 0));
  for (int32_t dia = 0; dia < 3; ++dia)
    for (int32_t h = dia == 0 ? 10 : 0; h < 24; ++h) pasar(m, cptest::at(h, 30, 0, dia));
  CHECK_EQ(temporal(m, cptest::at(23, 31, 0, 2)), 38);
  Master vuelve(&disco, nullptr, nullptr);
  vuelve.begin();
  pasar(vuelve, cptest::at(10, 0, 0, 5));
  CHECK_EQ(temporal(vuelve, cptest::at(10, 0, 0, 5)), 38);
  horario(vuelve, "06:00", 720, cptest::at(10, 1, 0, 5));
  pasar(vuelve, cptest::at(10, 2, 0, 5));
  CHECK_EQ(temporal(vuelve, cptest::at(10, 2, 0, 5)), 38);
  pasar(vuelve, cptest::at(18, 0, 0, 5));
  CHECK_EQ(temporal(vuelve, cptest::at(18, 0, 0, 5)), -1);
}

TEST_CASE("nivel temporal: el mantenimiento no lo termina; el horario que pasa durante el mantenimiento, sí") {
  Disco disco;
  Master m(&disco, nullptr, nullptr);
  sala(m);
  pasar(m, cptest::at(10, 0));
  nivel(m, "38", cptest::at(10, 0));
  CHECK_EQ(pedir(m, "POST", "light/maintenance", R"({"on":true})", cptest::at(11, 0)).status, 200);
  pasar(m, cptest::at(11, 0, 1));
  CHECK_EQ(pedir(m, "POST", "light/maintenance", R"({"on":false})", cptest::at(12, 0)).status, 200);
  pasar(m, cptest::at(12, 0, 1));
  pasar(m, cptest::at(12, 1));
  CHECK_EQ(temporal(m, cptest::at(12, 1)), 38);
  CHECK_EQ(pedir(m, "POST", "light/maintenance", R"({"on":true})", cptest::at(17, 0)).status, 200);
  pasar(m, cptest::at(17, 0, 1));
  CHECK_EQ(temporal(m, cptest::at(17, 0, 1)), 38);
  pasar(m, cptest::at(18, 0));
  CHECK_EQ(temporal(m, cptest::at(18, 0)), -1);
}

TEST_CASE("nivel temporal: puesto de noche vale para el día que viene; mover el horario mueve su fin") {
  Disco disco;
  Master m(&disco, nullptr, nullptr);
  sala(m);
  pasar(m, cptest::at(20, 0));
  nivel(m, "38", cptest::at(20, 0));
  pasar(m, cptest::at(5, 0, 0, 1));
  CHECK_EQ(temporal(m, cptest::at(5, 0, 0, 1)), 38);
  pasar(m, cptest::at(6, 0, 0, 1));
  pasar(m, cptest::at(6, 1, 0, 1));
  CHECK_EQ(luz(m, cptest::at(6, 1, 0, 1))["level_pct"].as<int>(), 38);
  // Apagado más tarde: no termina en el viejo. Un reinicio antes del nuevo tampoco lo pierde.
  horario(m, "06:00", 840, cptest::at(17, 0, 0, 1));
  pasar(m, cptest::at(17, 0, 1, 1));
  Master vuelve(&disco, nullptr, nullptr);
  vuelve.begin();
  pasar(vuelve, cptest::at(18, 30, 0, 1));
  CHECK_EQ(temporal(vuelve, cptest::at(18, 30, 0, 1)), 38);
  // Apagado adelantado a antes de ahora: las luces se apagan ya, y con ellas el nivel.
  horario(vuelve, "06:00", 600, cptest::at(18, 31, 0, 1));
  pasar(vuelve, cptest::at(18, 31, 1, 1));
  CHECK_EQ(temporal(vuelve, cptest::at(18, 31, 1, 1)), -1);
}

TEST_CASE("nivel temporal: uno guardado por la versión anterior, sin su fin, termina en el próximo apagado") {
  Disco disco;
  Master m(&disco, nullptr, nullptr);
  sala(m);
  pasar(m, cptest::at(10, 0));
  auto fases = leer(disco.data["phases"]);
  fases["phase_override_pct"] = 38;
  disco.data["phases"].clear();
  serializeJson(fases, disco.data["phases"]);
  Master vuelve(&disco, nullptr, nullptr);
  vuelve.begin();
  pasar(vuelve, cptest::at(12, 0));
  CHECK_EQ(temporal(vuelve, cptest::at(12, 0)), 38);
  Master otra(&disco, nullptr, nullptr);  // el fin ya quedó anotado aunque el apagado pase sin master
  otra.begin();
  pasar(otra, cptest::at(12, 0, 0, 1));
  CHECK_EQ(temporal(otra, cptest::at(12, 0, 0, 1)), -1);
}
