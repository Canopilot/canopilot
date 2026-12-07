// Marcas de riego (dedupe por día y reinicio) portadas del modelo de reglas al programa por zona.
#include <algorithm>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

constexpr int64_t kT959 = 9 * 3600 + 59 * 60;  // segundos desde el día 0
constexpr int64_t kT1000 = 10 * 3600;
constexpr int64_t kDia = 86400;
const std::string kPumpOn = "/switch/Bomba/turn_on";
const std::string kPumpOff = "/switch/Bomba/turn_off";
const std::string kValve1On = "/switch/Z1/turn_on";
const std::string kValve1Off = "/switch/Z1/turn_off";
const std::string kValve2On = "/switch/Z2/turn_on";

// Store con marcas de riego observables: cuenta los guardados de riego_run y puede hacer fallar esos guardados.
struct MarkStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool fail_marks{false};
  size_t mark_calls{0};
  std::function<void()> before_mark;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    if (key == "riego_run") {
      ++mark_calls;
      if (before_mark) before_mark();
      if (fail_marks) return false;
    }
    data[key] = value;
    return true;
  }
};

// Lo que sale hacia los actuadores: secuencia de órdenes (y del guardado de marca) y el ms de cada orden.
struct Traza {
  uint32_t ahora{0};
  std::vector<std::string> sec;
  std::map<std::string, std::vector<uint32_t>> ms;
};

// Primer ms en que salió la orden `path`, o -1 si nunca salió.
int64_t primer_ms(const Traza &t, const std::string &path) {
  const auto it = t.ms.find(path);
  if (it == t.ms.end() || it->second.empty()) return -1;
  return static_cast<int64_t>(it->second.front());
}

// Avanza el reloj de a 1 s entre dos segundos absolutos y confirma cada orden de switch como lo haría ESPHome.
void correr(Master &m, Traza &t, int64_t desde, int64_t hasta) {
  for (int64_t s = desde; s <= hasta; ++s) {
    const WallTime wall = cptest::at_second(s);
    t.ahora = static_cast<uint32_t>(s * 1000);
    m.tick(wall, t.ahora);
    for (const auto &r : m.take_outbox()) {
      if (r.path.compare(0, 8, "/switch/") != 0) continue;
      const size_t last = r.path.rfind('/');
      if (last == std::string::npos) continue;
      t.sec.push_back(r.path);
      t.ms[r.path].push_back(t.ahora);
      const bool on = r.path.substr(last + 1) == "turn_on";
      JsonDocument d;
      d["id"] = r.path.substr(1, last - 1);
      d["state"] = on ? "ON" : "OFF";
      d["value"] = on;
      SseEvent e;
      e.event = "state";
      serializeJson(d, e.data);
      m.on_esphome_event("nodo", e, wall, t.ahora);
    }
  }
}

// Cuarto armado como en la aceptación: nodo con bomba y, si `valvulas`, zonas 1 y 2; luz de 10:00 durante 12 h;
// un turno de 20 s a las 10:00 en cada zona de `zonas`. Los programas van después de confirmar porque se re-derivan de las entidades.
void armar(Master &m, bool valvulas, const std::vector<int> &zonas) {
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "127.0.0.1", "nodo", false, 100);
  JsonDocument d;
  d["id"] = "nodo";
  d["room"] = "cuarto";
  d["kind"] = "riego";
  auto links = d["links"].to<JsonArray>();
  auto pump = links.add<JsonObject>();
  pump["entity"] = "switch/Bomba";
  pump["key"] = "nodo/bomba";
  pump["role"] = "bomba";
  if (valvulas)
    for (int n : {1, 2}) {
      auto v = links.add<JsonObject>();
      v["entity"] = "switch/Z" + std::to_string(n);
      v["key"] = "nodo/z" + std::to_string(n);
      v["role"] = "zona" + std::to_string(n);
    }
  std::string body;
  serializeJson(d, body);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(9, 50), 100).status, 200);

  const std::string luz =
      R"JSON({"active":"vege","phases":[{"name":"vege","lights_on":"10:00","light_minutes":720,)JSON"
      R"JSON("day":{"temp":24,"rh":60},"night":{"temp":20,"rh":60}}]})JSON";
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", luz, at(9, 50), 100).status, 200);

  std::string prog = R"({"zones":[)";
  for (size_t i = 0; i < zonas.size(); ++i) {
    if (i) prog += ",";
    prog += R"({"zone":)" + std::to_string(zonas[i]) +
            R"(,"enabled":true,"unit":"s","flow_ml_min":0,"blocks":[{"count":1,"amount":20,"start_min":0,"every_min":120}]})";
  }
  prog += "]}";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(9, 50), 100).status, 200);
  m.take_outbox();
}

size_t mark_count(const MarkStore &s) {
  const auto it = s.data.find("riego_run");
  if (it == s.data.end()) return 0;
  JsonDocument d;
  CHECK(!deserializeJson(d, it->second));
  CHECK_EQ(d["v"].as<int>(), 1);
  return d["turns"].size();
}

// Hubo un registro de riego con ese valor y esa causa (lo que loguea el admit de Room).
bool hay_registro(const cptest::FakeLog &log, const std::string &valor, const std::string &causa) {
  for (const auto &r : log.records)
    if (r.id == "riego" && r.value.find(valor) != std::string::npos && r.cause.find(causa) != std::string::npos)
      return true;
  return false;
}

}  // namespace

TEST_CASE("programa marca: la marca se guarda antes del primer ON de la secuencia") {
  MarkStore store;
  Master m(&store, nullptr, nullptr);
  armar(m, true, {1});
  Traza t;
  store.before_mark = [&] {
    for (const auto &r : m.take_outbox()) {  // lo que salió antes del guardado, con su ms
      t.sec.push_back(r.path);
      t.ms[r.path].push_back(t.ahora);
    }
    t.sec.push_back("guardado de marca");
  };
  correr(m, t, kT959, kT1000 + 60);

  const auto guardado = std::find(t.sec.begin(), t.sec.end(), std::string("guardado de marca"));
  CHECK(guardado != t.sec.end());
  if (guardado != t.sec.end()) {
    CHECK_EQ(std::count(t.sec.begin(), guardado, kPumpOn), 0);
    CHECK_EQ(std::count(guardado, t.sec.end(), kPumpOn), 1);
  }
  CHECK_EQ(primer_ms(t, kPumpOn) - primer_ms(t, kValve1On), 1000);     // la válvula abre 1 s antes de la bomba
  CHECK_EQ(primer_ms(t, kPumpOff) - primer_ms(t, kPumpOn), 20000);     // la duración se mide en la bomba
  CHECK_EQ(primer_ms(t, kValve1Off) - primer_ms(t, kPumpOff), 1000);   // la válvula cierra 1 s después
  CHECK_EQ(store.mark_calls, 1U);
  CHECK_EQ(mark_count(store), 1U);
}

TEST_CASE("programa marca: reinicio con la marca guardada no repite el turno") {
  MarkStore store;
  Master antes(&store, nullptr, nullptr);
  armar(antes, true, {1});
  Traza t1;
  correr(antes, t1, kT959, kT1000 + 1);
  CHECK(primer_ms(t1, kPumpOn) >= 0);  // control: el turno sí corrió antes del reinicio
  CHECK_EQ(mark_count(store), 1U);

  cptest::FakeLog log;
  Master despues(&store, &log, nullptr);  // reinicio: Master nuevo, mismo store
  despues.begin();
  JsonDocument doc;
  CHECK(!deserializeJson(doc, despues.api("GET", "/cp/api/irrigation/programs", "", "", at(9, 59), 0).body));
  CHECK_EQ(doc["zones"][0]["enabled"].as<bool>(), true);  // control: el programa sobrevive al reinicio
  Traza t2;
  correr(despues, t2, kT959, kT1000 + 30);
  CHECK_EQ(t2.ms.count(kPumpOn), 0U);
  CHECK(hay_registro(log, "turno no iniciado", "turno ya iniciado"));  // lo frena la marca, no la falta de programa
  CHECK_EQ(store.mark_calls, 1U);
}

TEST_CASE("programa marca: falla de guardado avisa y no inicia el turno") {
  MarkStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  armar(m, true, {1});
  store.fail_marks = true;
  Traza t;
  correr(m, t, kT959, kT1000 + 1);
  CHECK_EQ(t.ms.count(kPumpOn), 0U);
  CHECK_EQ(t.ms.count(kValve1On), 0U);
  CHECK_EQ(store.mark_calls, 1U);
  CHECK(hay_registro(log, "turno no iniciado", "no se pudo guardar una marca fiable"));
  CHECK_EQ(mark_count(store), 0U);
}

TEST_CASE("programa marca: el mismo horario puede iniciar al dia siguiente") {
  MarkStore store;
  Master dia0(&store, nullptr, nullptr);
  armar(dia0, true, {1});
  Traza t0;
  correr(dia0, t0, kT959, kT1000 + 1);
  CHECK_EQ(mark_count(store), 1U);

  Master dia1(&store, nullptr, nullptr);  // reinicio al día siguiente, mismo store
  dia1.begin();
  Traza t1;
  correr(dia1, t1, kDia + kT959, kDia + kT1000 + 1);
  CHECK(primer_ms(t1, kPumpOn) >= 0);
  CHECK_EQ(mark_count(store), 2U);
}

TEST_CASE("programa marca: riego en cola guarda al iniciar y falla sin abrir la zona") {
  MarkStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  armar(m, true, {2});
  CHECK(m.room().irrigate_manual(1, 60000));  // zona 1 manual: ocupa el riego hasta ~10:00:02
  Traza t;
  correr(m, t, kT959, kT1000);
  CHECK(primer_ms(t, kValve1On) >= 0);  // control: el manual sí arrancó
  CHECK_EQ(store.mark_calls, 0U);       // la zona 2 espera en cola: todavía no consumió el turno
  CHECK_EQ(t.ms.count(kValve2On), 0U);
  store.fail_marks = true;
  correr(m, t, kT1000 + 1, kT1000 + 65);
  CHECK_EQ(t.ms.count(kValve2On), 0U);  // el guardado falló al iniciar: la zona 2 no se abre
  CHECK_EQ(store.mark_calls, 1U);
  CHECK(hay_registro(log, "turno no iniciado", "no se pudo guardar una marca fiable"));
  CHECK_EQ(mark_count(store), 0U);
}
