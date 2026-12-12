// Hora del master: se guarda cada 15 min; sin SNTP al arrancar, la hora es la guardada + uptime y va
// marcada como estimada; el latido lleva epoch/epoch_est; el atajo sin hora real vence por uptime.
#include <ArduinoJson.h>

#include <map>
#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
namespace {
struct CountStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::map<std::string, int> saves;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    saves[key]++;
    return true;
  }
};
JsonDocument parse(const std::string &body) {
  JsonDocument d;
  CHECK(!deserializeJson(d, body));
  return d;
}
// Cuerpo del primer latido de la salida, o "" si no hay ninguno.
std::string heartbeat_body(const std::vector<HttpRequest> &out) {
  for (const auto &r : out)
    if (r.purpose == HttpRequest::Purpose::HEARTBEAT) return r.body;
  return "";
}
// Un nodo cp confirmado en la sala: sólo así el master le manda latido.
void add_cp_node(Master &m) {
  m.registry().discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  m.registry().confirm("cp-riego", "", "Sala", "riego", {});
}
}  // namespace

TEST_CASE("hora del master: guarda la hora real en el primer tick y despues cada 15 min") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  m.tick(cptest::at(10, 0), 1000);
  CHECK_EQ(store.saves["clock"], 1);
  m.tick(cptest::at(10, 14), 1000 + 14 * 60000U);
  CHECK_EQ(store.saves["clock"], 1);
  m.tick(cptest::at(10, 15), 1000 + 15 * 60000U);
  CHECK_EQ(store.saves["clock"], 2);
  CHECK_EQ(parse(store.data["clock"])["epoch"].as<int64_t>(), cptest::at(10, 15).epoch_s);
}

TEST_CASE("hora del master: sin SNTP al arrancar, la hora es la guardada + uptime y va marcada estimada") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  m.tick(cptest::at(10, 0), 1000);
  const int64_t saved = cptest::at(10, 0).epoch_s;
  Master reboot{&store, nullptr, nullptr};
  reboot.begin();
  const auto est = parse(reboot.api("GET", "/cp/api/state", "", "", cptest::no_time(), 30000).body);
  CHECK(est["time"]["valid"] == true);
  CHECK(est["time"]["est"] == true);
  CHECK_EQ(est["time"]["epoch"].as<int64_t>(), saved + 30);
  // Llega SNTP: la hora real manda y deja de estar marcada.
  const auto real = parse(reboot.api("GET", "/cp/api/state", "", "", cptest::at(10, 5), 31000).body);
  CHECK(real["time"]["est"] == false);
  CHECK_EQ(real["time"]["epoch"].as<int64_t>(), cptest::at(10, 5).epoch_s);
}

TEST_CASE("latido: el body de /cp/hb lleva epoch y epoch_est, y sin ninguna hora epoch nulo") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  add_cp_node(m);
  m.tick(cptest::at(10, 0), 1000);
  const auto real = parse(heartbeat_body(m.take_outbox()));
  CHECK_EQ(real["epoch"].as<int64_t>(), cptest::at(10, 0).epoch_s);
  CHECK(real["epoch_est"] == false);

  Master reboot{&store, nullptr, nullptr};
  reboot.begin();
  add_cp_node(reboot);
  reboot.tick(cptest::no_time(), 31000);
  const auto est = parse(heartbeat_body(reboot.take_outbox()));
  CHECK_EQ(est["epoch"].as<int64_t>(), cptest::at(10, 0).epoch_s + 31);
  CHECK(est["epoch_est"] == true);

  CountStore empty;
  Master none{&empty, nullptr, nullptr};
  none.begin();
  add_cp_node(none);
  none.tick(cptest::no_time(), 1000);
  const auto sin = parse(heartbeat_body(none.take_outbox()));
  CHECK(sin["epoch"].isNull());
  CHECK(sin["epoch_est"] == false);
  CHECK(sin["light_off_in_s"].isNull());
}

TEST_CASE("potencia luz: master manda fin vigente y null de noche, por sensor o sin fin") {
  const auto body_at = [](int hour, LightMode mode, int start_minute, int duration) {
    CountStore store;
    Master m{&store, nullptr, nullptr};
    m.begin();
    add_cp_node(m);
    PhaseTable phases = m.room().phases();
    Phase phase = phases.active();
    phase.lights_on_minute = start_minute;
    phase.light_minutes = duration;
    CHECK(phases.upsert(phase));
    m.room().set_phases(phases);
    auto config = m.room().config();
    config.light_mode = mode;
    m.room().configure(config);
    m.tick(cptest::at(hour, 0), 1000);
    return parse(heartbeat_body(m.take_outbox()));
  };
  CHECK_EQ(body_at(10, LightMode::SCHEDULE, 6 * 60, 12 * 60)["light_off_in_s"].as<int>(), 8 * 3600);
  CHECK_EQ(body_at(23, LightMode::SCHEDULE, 20 * 60, 12 * 60)["light_off_in_s"].as<int>(), 9 * 3600);
  CHECK(body_at(19, LightMode::SCHEDULE, 6 * 60, 12 * 60)["light_off_in_s"].isNull());
  CHECK(body_at(10, LightMode::SENSOR, 6 * 60, 12 * 60)["light_off_in_s"].isNull());
  CHECK(body_at(10, LightMode::SCHEDULE, 0, 1440)["light_off_in_s"].isNull());
}

TEST_CASE("potencia luz: master manda el horario de 24 h con hora real y fuera de mantenimiento") {
  const auto body_at = [](const WallTime &wall, int start_minute, int duration, bool maintenance) {
    CountStore store;
    Master m{&store, nullptr, nullptr};
    m.begin();
    add_cp_node(m);
    PhaseTable phases = m.room().phases();
    Phase phase = phases.active();
    phase.lights_on_minute = start_minute;
    phase.light_minutes = duration;
    CHECK(phases.upsert(phase));
    m.room().set_phases(phases);
    if (maintenance) m.room().set_light_maintenance(true);
    m.tick(wall, 1000);
    return parse(heartbeat_body(m.take_outbox()));
  };
  // 06:00 a 18:00. A las 10, la próxima franja arranca en 20 h; a las 19, en 11 h.
  auto body = body_at(cptest::at(10, 0), 6 * 60, 12 * 60, false);
  CHECK_EQ(body["light_on_in_s"].as<int>(), 20 * 3600);
  CHECK_EQ(body["light_on_s"].as<int>(), 12 * 3600);
  body = body_at(cptest::at(19, 0), 6 * 60, 12 * 60, false);
  CHECK_EQ(body["light_on_in_s"].as<int>(), 11 * 3600);
  CHECK_EQ(body["light_on_s"].as<int>(), 12 * 3600);
  body = body_at(cptest::at(10, 0), 0, 1440, false);  // siempre prendidas
  CHECK_EQ(body["light_on_in_s"].as<int>(), 0);
  CHECK_EQ(body["light_on_s"].as<int>(), 86400);
  CHECK(body_at(cptest::at(10, 0), 6 * 60, 0, false)["light_on_s"].isNull());       // nunca prenden
  CHECK(body_at(cptest::at(10, 0), 6 * 60, 12 * 60, true)["light_on_s"].isNull());  // mantenimiento
  CHECK(body_at(cptest::no_time(), 6 * 60, 12 * 60, false)["light_on_s"].isNull());  // sin hora real
}

TEST_CASE("potencia luz: master pierde hora pero sigue enviando el presupuesto vigente por uptime") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  add_cp_node(m);
  PhaseTable phases = m.room().phases();
  Phase phase = phases.active();
  phase.lights_on_minute = 6 * 60;
  phase.light_minutes = 12 * 60;
  CHECK(phases.upsert(phase));
  m.room().set_phases(phases);
  m.tick(cptest::at(17, 59), 1000);
  CHECK_EQ(parse(heartbeat_body(m.take_outbox()))["light_off_in_s"].as<int>(), 60);
  m.tick(cptest::no_time(), 31000);
  CHECK_EQ(parse(heartbeat_body(m.take_outbox()))["light_off_in_s"].as<int>(), 30);
  m.tick(cptest::no_time(), 61000);
  CHECK(parse(heartbeat_body(m.take_outbox()))["light_off_in_s"].isNull());
}

TEST_CASE("atajo persistido sin hora real espera hora confiable y no inventa restante") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  m.tick(cptest::at(10, 0), 1000);
  CHECK_EQ(m.api("POST", "/cp/api/shortcuts", "", R"({"shortcuts":[{"id":"presencia","name":"Estoy en la sala","minutes":2,"actions":[{"target":"co2","do":"off"}]}]})", cptest::at(10, 0), 1000).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", cptest::at(10, 0), 1000).status, 200);
  Master reboot{&store, nullptr, nullptr};
  reboot.begin();
  const auto p0 = parse(reboot.api("GET", "/cp/api/state", "", "", cptest::no_time(), 0).body);
  CHECK(p0["shortcut"]["active"] == true);
  CHECK(p0["shortcut"]["remaining_s"].isNull());
  CHECK(parse(reboot.api("GET", "/cp/api/state", "", "", cptest::no_time(), 119000).body)["shortcut"]["active"] == true);
  CHECK(parse(reboot.api("GET", "/cp/api/state", "", "", cptest::no_time(), 121000).body)["shortcut"]["active"] == true);
  CHECK(parse(reboot.api("GET", "/cp/api/state", "", "", cptest::at(10,2), 122000).body)["shortcut"]["active"] == false);
}

TEST_CASE("hora estimada no abre un atajo nuevo: pide hora real") {
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  m.tick(cptest::at(10, 0), 1000);
  Master reboot{&store, nullptr, nullptr};
  reboot.begin();
  CHECK_EQ(reboot.api("POST", "/cp/api/shortcut", "", R"({"id":"presencia"})", cptest::no_time(), 1000).status, 409);
}

// Vigía V15: el nodo lee el latido en char body_[192] (components/cp_node/cp_node.h). Uno más largo no se lee: cuenta
// como vida pero sin hora ni horario, y una Potencia con firmware viejo deja las lámparas en OFF sin error visible. El
// cuerpo más largo que arma el master (hora real de 10 cifras, luz prendida con fin y horario de 5 cifras) tiene que
// entrar.
TEST_CASE("latido: el cuerpo más largo que arma el master entra en los 192 bytes que lee el nodo") {
  constexpr size_t kBodyNodo = 192;  // cp_node.h: char body_[192]
  CountStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  add_cp_node(m);
  PhaseTable phases = m.room().phases();
  Phase phase = phases.active();
  phase.lights_on_minute = 6 * 60;
  phase.light_minutes = 1439;  // el horario más largo que no es «siempre prendidas»: fin y horario con 5 cifras
  CHECK(phases.upsert(phase));
  m.room().set_phases(phases);
  WallTime wall = cptest::at(6, 1);
  wall.epoch_s = UINT32_MAX;  // la hora más larga que el nodo acepta
  m.tick(wall, 1000);
  const std::string body = heartbeat_body(m.take_outbox());
  fprintf(stderr, "  latido de %zu B: %s\n", body.size(), body.c_str());
  const JsonDocument d = parse(body);
  CHECK(d["epoch_est"] == false);
  CHECK(d["light_off_in_s"].as<int>() >= 10000);
  CHECK(d["light_on_in_s"].as<int>() >= 10000);
  CHECK(d["light_on_s"].as<int>() >= 10000);
  CHECK(body.size() <= kBodyNodo);
}
