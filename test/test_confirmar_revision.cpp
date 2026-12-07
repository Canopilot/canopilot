// Confirmar un equipo que reasigna salidas: la revisión de reglas y tareas viaja con el equipo en un solo guardado,
// y la orden de una regla que la protección del nodo frenó sale cuando el nodo la confirma.
#include <algorithm>
#include <map>
#include <ArduinoJson.h>
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
using namespace cp;
namespace {
// Falla el guardado que lleve `fail_if_contains`: así el corte cae sobre la unidad del equipo sea cual sea el orden o la
// cantidad de guardados con que se implemente.
struct CorteStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::vector<std::string> writes;
  std::string fail_if_contains;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key);
    if (!fail_if_contains.empty() && value.find(fail_if_contains) != std::string::npos) return false;
    data[key] = value;
    return true;
  }
};
JsonDocument parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
ApiResponse post(Master &m, const char *path, const std::string &body, const WallTime &w = {}, uint32_t ms = 1000) {
  return m.api("POST", std::string("/cp/api/") + path, "", body, w, ms);
}
std::string get(Master &m, const char *path) { return m.api("GET", std::string("/cp/api/") + path, "", "", {}, 1000).body; }
const Rule *room_rule(Master &m, const std::string &id) {
  for (const auto &r : m.room().config().rules) if (r.id == id) return &r;
  return nullptr;
}
bool has_path(const std::vector<HttpRequest> &out, const std::string &path) {
  return std::any_of(out.begin(), out.end(), [&](const HttpRequest &r) { return r.path == path; });
}
SseEvent numero(const std::string &name, int value) {
  const std::string data = "{\"id\":\"number/" + name + "\",\"name\":\"" + name + "\",\"value\":" + std::to_string(value) + "," +
      "\"min_value\":\"0\",\"max_value\":\"7200\",\"step\":\"1\",\"mode\":0,\"uom\":\"s\",\"entity_category\":1}";
  return {"state", data, ""};
}
}  // namespace

TEST_CASE("confirmar con revision: un guardado fallido deja RAM, motor, cola y disco como antes y el reintento la aplica") {
  for (bool bundle : {true, false}) {
    CorteStore s;
    {
      Master initial(&s, nullptr, nullptr); initial.begin();
      CHECK_EQ(post(initial, "devices/add", R"({"id":"eq","driver":"esphome","host":"192.0.2.1"})").status, 200);
      CHECK_EQ(post(initial, "devices/confirm", R"({"id":"eq","links":[{"entity":"switch/S","key":"eq/out","role":"extractor"}]})").status, 200);
      CHECK_EQ(post(initial, "rules", R"({"rules":[{"id":"r","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"eq/out","on":true}]}]})").status, 200);
      CHECK_EQ(post(initial, "tasks", R"({"tasks":[{"id":"t","name":"Ventilar","path":"manual","body":{"output":"eq/out","on":true,"minutes":2}}]})").status, 200);
      if (bundle) s.data["config"] = get(initial, "backup");
    }
    Master m(&s, nullptr, nullptr); m.begin(); m.take_outbox();
    CHECK(room_rule(m, "r") != nullptr && room_rule(m, "r")->enabled);
    const auto disk = s.data;
    const auto before = get(m, "backup");
    s.writes.clear();
    s.fail_if_contains = "calefactor";
    const char *request = R"({"id":"eq","links":[{"entity":"switch/S","key":"eq/out","role":"calefactor"}]})";
    const auto failed = post(m, "devices/confirm", request);
    CHECK_EQ(failed.status, 500);
    CHECK(failed.body.find("review") == std::string::npos);
    CHECK_EQ(s.writes.size(), 1U);  // una sola unidad: no hay revisión guardada por su cuenta
    CHECK(s.data == disk);
    CHECK_EQ(get(m, "backup"), before);
    const auto rules = parse(get(m, "rules"));
    CHECK(!rules["rules"][0]["review"].as<bool>());
    CHECK(rules["rules"][0]["enabled"].as<bool>());
    CHECK(!parse(get(m, "tasks"))["tasks"][0]["review"].as<bool>());
    CHECK(room_rule(m, "r") != nullptr && room_rule(m, "r")->enabled);  // el motor sigue con la regla
    CHECK_EQ(parse(get(m, "devices"))["devices"][0]["links"][0]["role"].as<std::string>(), "extractor");
    CHECK(m.take_outbox().empty());
    {
      Master reboot(&s, nullptr, nullptr); reboot.begin();
      CHECK_EQ(get(reboot, "backup"), before);
    }

    s.fail_if_contains.clear(); s.writes.clear();
    const auto retry = post(m, "devices/confirm", request);
    CHECK_EQ(retry.status, 200);
    CHECK_EQ(parse(retry.body)["review"]["rules"].as<int>(), 1);  // la revisión no se perdió en el intento fallido
    CHECK_EQ(parse(retry.body)["review"]["tasks"].as<int>(), 1);
    CHECK(s.writes == std::vector<std::string>{"config"});  // con revisión, un solo guardado agrupado también en el formato por secciones
    CHECK(room_rule(m, "r") != nullptr && !room_rule(m, "r")->enabled);
    CHECK(parse(get(m, "rules"))["rules"][0]["review"].as<bool>());
    CHECK(parse(get(m, "tasks"))["tasks"][0]["review"].as<bool>());
    Master reboot(&s, nullptr, nullptr); reboot.begin();
    CHECK(parse(get(reboot, "rules"))["rules"][0]["review"].as<bool>());
    CHECK(!parse(get(reboot, "rules"))["rules"][0]["enabled"].as<bool>());
    CHECK(parse(get(reboot, "tasks"))["tasks"][0]["review"].as<bool>());
    CHECK_EQ(parse(get(reboot, "devices"))["devices"][0]["links"][0]["role"].as<std::string>(), "calefactor");
  }
}

TEST_CASE("confirmar con revision y renombre en la misma confirmacion: la regla revisada sigue la clave nueva") {
  CorteStore s;
  Master m(&s, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "devices/add", R"({"id":"eq","driver":"esphome","host":"192.0.2.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"eq","links":[{"entity":"sensor/T","key":"a/temp"},{"entity":"switch/S","key":"eq/out","role":"extractor"}]})").status, 200);
  CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"a/temp","compare":"above","value":30},"do":[{"kind":"switch","output":"eq/out","on":true}]}]})").status, 200);
  s.writes.clear();
  const auto ok = post(m, "devices/confirm", R"({"id":"eq","links":[{"entity":"sensor/T","key":"b/temp"},{"entity":"switch/S","key":"eq/out","role":"calefactor"}]})");
  CHECK_EQ(ok.status, 200);
  CHECK_EQ(parse(ok.body)["review"]["rules"].as<int>(), 1);
  CHECK(s.writes == std::vector<std::string>{"config"});
  const auto rules = parse(get(m, "rules"));
  CHECK(rules["rules"][0]["review"].as<bool>());
  CHECK_EQ(rules["rules"][0]["when"]["key"].as<std::string>(), "b/temp");
  CHECK(room_rule(m, "r") != nullptr && !room_rule(m, "r")->enabled);
  Master reboot(&s, nullptr, nullptr); reboot.begin();
  const auto after = parse(get(reboot, "rules"));
  CHECK(after["rules"][0]["review"].as<bool>());
  CHECK_EQ(after["rules"][0]["when"]["key"].as<std::string>(), "b/temp");
}

namespace {
// Un compresor con su protección publicada y una regla que lo prende cuando el sensor pasa de 25.
struct Compresor {
  CorteStore s;
  cptest::FakeLog log;
  Master m{&s, &log, nullptr};
  WallTime wall = cptest::at(10, 0);
  uint32_t ms = 1000;
  Compresor() {
    m.begin();
    CHECK_EQ(post(m, "devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})", wall, ms).status, 200);
    CHECK_EQ(post(m, "devices/confirm", R"({"id":"pot1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":""}]})", wall, ms).status, 200);
    for (const char *p : {"min prendido", "min apagado", "max prendido", "descanso"})
      m.on_esphome_event("pot1", numero(std::string("Salida 1 ") + p, 0), wall, ms);
    m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 180), wall, ms);
    CHECK_EQ(post(m, "devices/confirm", R"({"id":"pot1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador"},{"entity":"sensor/T","key":"pot1/temp"}]})", wall, ms).status, 200);
    CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"arranque","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},"do":[{"kind":"switch","output":"pot1/salida1","on":true}]}]})", wall, ms).status, 200);
    m.take_outbox();
    m.on_esphome_event("pot1", SseEvent{"state", R"({"id":"switch/Salida 1","name":"Salida 1","state":"OFF","value":false})", ""}, wall, ms);
    m.room().on_sensor("pot1/temp", 20.0f, ms, wall);
    m.tick(wall, ms);
  }
  // Cambia el puerto: otro endpoint es otro nodo y su protección hay que volver a verla.
  void mover(int port) {
    CHECK_EQ(post(m, "devices/confirm", std::string(R"({"id":"pot1","port":)") + std::to_string(port) +
        R"(,"kind":"potencia","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":"deshumidificador"},{"entity":"sensor/T","key":"pot1/temp"}]})", wall, ms).status, 200);
  }
  void publicar() {
    const uint32_t revision = m.registry().find("pot1")->endpoint_revision;
    m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 180), wall, ms, 1, revision);
    m.on_esphome_event("pot1", SseEvent{"state", R"({"id":"switch/Salida 1","name":"Salida 1","state":"OFF","value":false})", ""}, wall, ms, 1, revision);
  }
  size_t eventos() const {
    return static_cast<size_t>(std::count_if(log.records.begin(), log.records.end(), [](const LogRecord &r) {
      return r.kind == LogKind::EVENT && r.id == "pot1/salida1" && r.value == "protección pendiente";
    }));
  }
};
}  // namespace

namespace {
// La regla sigue pidiendo prender: con el nodo ya confirmado la orden tiene que salir en segundos, no esperar el reafirmado.
bool sale_en_segundos(Compresor &c) {
  for (int i = 0; i < 10; ++i) {
    c.ms += 1000; c.m.tick(c.wall, c.ms);
    if (has_path(c.m.take_outbox(), "/switch/Salida%201/turn_on")) return true;
  }
  return false;
}
}  // namespace

TEST_CASE("protección pendiente: la orden de una regla ya enviada vuelve a salir cuando el nodo la confirma") {
  Compresor c;
  c.m.room().on_sensor("pot1/temp", 30.0f, c.ms, c.wall);
  c.ms += 1000; c.m.tick(c.wall, c.ms);  // la regla prende: la orden queda como enviada
  CHECK(c.m.room().output_sent_on("pot1/salida1"));
  c.mover(8080);                         // ...y antes de salir, el equipo pasa a otro endpoint: reconfigurar la descarta
  CHECK(c.m.room().output_waiting_protection("pot1/salida1"));
  CHECK(!has_path(c.m.take_outbox(), "/switch/Salida%201/turn_on"));
  CHECK(!c.m.room().output_sent_on("pot1/salida1"));
  c.publicar();
  CHECK(!c.m.room().output_waiting_protection("pot1/salida1"));
  CHECK(sale_en_segundos(c));
}

TEST_CASE("protección pendiente: la orden que la protección frena al drenar la cola también vuelve a salir") {
  Compresor c;
  c.m.room().on_sensor("pot1/temp", 30.0f, c.ms, c.wall);
  c.ms += 1000; c.m.tick(c.wall, c.ms);  // la regla prende: la orden queda en la cola
  // El nodo publica un piso apagado que no es el pedido: se reescribe y el compresor espera, sin pasar por la API.
  c.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), c.wall, c.ms);
  CHECK(c.m.room().output_waiting_protection("pot1/salida1"));
  CHECK(!has_path(c.m.take_outbox(), "/switch/Salida%201/turn_on"));
  CHECK(!c.m.room().output_sent_on("pot1/salida1"));
  c.publicar();
  CHECK(!c.m.room().output_waiting_protection("pot1/salida1"));
  CHECK(sale_en_segundos(c));
}

TEST_CASE("protección pendiente: un compresor retenido deja un evento por retención") {
  Compresor c;
  c.m.room().on_sensor("pot1/temp", 30.0f, c.ms, c.wall);
  c.mover(8080);
  for (int i = 0; i < 5; ++i) { c.ms += 1000; c.m.tick(c.wall, c.ms); c.m.take_outbox(); }
  CHECK_EQ(c.eventos(), 1U);  // cinco ticks retenido, un solo evento
  c.publicar();
  c.ms += 1000; c.m.tick(c.wall, c.ms); c.m.take_outbox();
  CHECK_EQ(c.eventos(), 1U);
  c.mover(8081);                // otra retención
  for (int i = 0; i < 5; ++i) { c.ms += 1000; c.m.tick(c.wall, c.ms); c.m.take_outbox(); }
  CHECK_EQ(c.eventos(), 2U);
}
