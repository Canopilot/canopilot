#include <ArduinoJson.h>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"

#include "../sim/master_host/history_reader.h"

namespace f2_pc {
#include "audit-filelog.inc"
}

namespace f2_sd {
class SdLog : public cp::DataLog {
 public:
  std::string dir;
  bool mounted_{true};
  std::string room_{"Sala"};
  cp::CsvWriter csv_{{32 * 1024, 30000, 8}};
  bool ready() const override { return mounted_ && csv_.pending() == 0; }
  void append(const cp::LogRecord &) override;
};
#include "audit-sdlog.inc"
}

using namespace cp;
namespace {
JsonDocument get(Master &m, const std::string &path, uint32_t ms, const WallTime &wall = cptest::at(10, 0),
                 const std::string &query = "") {
  const auto response = m.api("GET", "/cp/api/" + path, query, "", wall, ms);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  return doc;
}
}

TEST_CASE("estado: salida sin respuesta al fallar el sondeo y confirmada al volver") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.80", "pot", false, 1000);
  auto *device = m.registry().find("pot");
  if (!device) { CHECK(device != nullptr); return; }
  device->status = DeviceStatus::CONFIRMED;
  device->seen_once = false;
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.81", "nuevo", false, 1000);
  CHECK_EQ(get(m, "state", 1000)["devices"]["responding"].as<int>(), 0);
  CHECK_EQ(get(m, "state", 1000)["devices"]["total"].as<int>(), 1);
  CHECK(get(m, "devices", 1000)["devices"][0]["contact"] == "pending");
  HttpRequest poll;
  // R4: el segundo on_discovered puede mover el vector de equipos y dejar `device` colgando (con Device un byte más
  // grande pasó a fallar casi siempre: el puerto salía de memoria liberada). Se vuelve a buscar.
  poll.device = "pot"; poll.host = "192.0.2.80"; poll.port = m.registry().find("pot")->port;
  poll.purpose = HttpRequest::Purpose::POLL;
  m.on_response(poll, -1, "", cptest::at(10, 0), 2000);
  CHECK(get(m, "state", 2000)["devices"]["silent"][0] == "pot");
  CHECK(get(m, "devices", 2000)["devices"][0]["contact"] == "silent");
  m.on_response(poll, 200, R"({"id":"switch/rele","value":false})", cptest::at(10, 0), 3000);
  CHECK_EQ(get(m, "state", 3000)["devices"]["responding"].as<int>(), 1);
  CHECK(get(m, "devices", 3000)["devices"][0]["contact"] == "responding");
}

TEST_CASE("un equipo mudo vence con la misma vigencia que una lectura, antes del aviso") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.80", "pot", false, 1000);
  auto *device = m.registry().find("pot");
  if (!device) { CHECK(device != nullptr); return; }
  device->status = DeviceStatus::CONFIRMED;
  device->seen(1000);
  const uint32_t vigencia = m.settings().signal_max_age_s * 1000U;
  CHECK(vigencia < m.settings().device_silent_min * 60000U);
  CHECK(get(m, "devices", 1000 + vigencia)["devices"][0]["contact"] == "responding");
  CHECK(get(m, "devices", 1001 + vigencia)["devices"][0]["contact"] == "silent");
  CHECK(get(m, "state", 1001 + vigencia)["devices"]["silent"][0] == "pot");
}

TEST_CASE("manual timed, indefinite, no clock, renewed and expired") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  const uint32_t start = UINT32_MAX - 500;
  m.room().manual("p/out", true, start, 60000);
  auto state = get(m, "state", 499);
  CHECK(state["outputs"][0]["manual_remaining_s"].is<uint32_t>());
  CHECK_EQ(state["outputs"][0]["manual_remaining_s"].as<uint32_t>(), 59U);
  CHECK_EQ(state["outputs"][0]["manual_until_s"].as<int64_t>(), cptest::at(10, 0).epoch_s + 59);
  // R2: manual() registra el origen; sin otro, es la web (unica fuente hoy).
  CHECK_EQ(state["outputs"][0]["manual_by"].as<std::string>(), std::string("web"));
  state = get(m, "state", 499, cptest::no_time());
  CHECK(state["outputs"][0]["manual_until_s"].isNull());
  CHECK_EQ(state["outputs"][0]["manual_remaining_s"].as<int>(), 59);
  m.room().manual("p/out", false, 499, 120000);
  state = get(m, "state", 1000);
  CHECK_EQ(state["outputs"][0]["manual_remaining_s"].as<int>(), 120);
  m.tick(cptest::no_time(), 120499);
  state = get(m, "state", 120499);
  CHECK(!state["outputs"][0]["manual"].as<bool>());
  CHECK(state["outputs"][0]["manual_remaining_s"].isNull());
  m.room().manual("p/out", false, 120500);
  state = get(m, "state", 120500);
  CHECK(state["outputs"][0]["manual"].as<bool>());
  CHECK(state["outputs"][0]["manual_remaining_s"].isNull());
  CHECK(state["outputs"][0]["manual_until_s"].isNull());
  m.room().manual_release("p/out");
  state = get(m, "state", 120501);
  CHECK(!state["outputs"][0]["manual"].as<bool>());
}

TEST_CASE("irrigation stages, remaining budget, FIFO and prime") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  RoomConfig config;
  config.irrigation.pump = "p/pump";
  config.irrigation.zone_valves = {"p/z1", "p/z2", "p/z3"};
  config.irrigation.prime_s = {2, 3, 0};
  m.room().configure(config);
  CHECK(m.room().irrigate_manual(1, 60000));
  CHECK(m.room().irrigate_manual(3, 180000));
  CHECK(m.room().irrigate_manual(2, 120000));
  auto state = get(m, "state", 0);
  CHECK(state["irrigation"]["stage"] == "idle");
  CHECK_EQ(state["irrigation"]["queue"].size(), 3U);
  CHECK_EQ(state["irrigation"]["total_remaining_s"].as<uint64_t>(), 365U);
  m.tick(cptest::no_time(), 0);
  state = get(m, "state", 1000);
  CHECK(state["irrigation"]["stage"] == "valve_open");
  CHECK(state["irrigation"]["remaining_s"].isNull());
  CHECK_EQ(state["irrigation"]["queue"][0]["zone"].as<int>(), 3);
  CHECK_NEAR(state["irrigation"]["queue"][1]["minutes"].as<double>(), 2.05, .0001);
  m.room().on_device_state("p/z1", true, cptest::no_time(), 1000);
  m.tick(cptest::no_time(), 1000);
  state = get(m, "state", 2500);
  CHECK(state["irrigation"]["stage"] == "pumping");
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), 61);
  CHECK_EQ(state["irrigation"]["total_remaining_s"].as<uint64_t>(), 364U);
  m.room().stop_irrigation(); m.tick(cptest::no_time(), 3000);
  state = get(m, "state", 3000);
  CHECK(state["irrigation"]["stage"] == "pump_stopped");
  CHECK(state["irrigation"]["remaining_s"].isNull());
  CHECK_EQ(state["irrigation"]["total_remaining_s"].as<int>(), 0);
  CHECK_EQ(state["irrigation"]["queue"].size(), 0U);
  m.room().on_device_state("p/pump", false, cptest::no_time(), 4000);
  m.tick(cptest::no_time(), 4000);
  CHECK(get(m, "state", 4000)["irrigation"]["stage"] == "valve_closed");
  m.room().on_device_state("p/z1", false, cptest::no_time(), 5000);
  m.tick(cptest::no_time(), 5000);
  state = get(m, "state", 5000);
  CHECK(state["irrigation"]["stage"] == "idle");
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), 0);
}

TEST_CASE("el riego en curso expone sus minutos pedidos sin cebado, aparte del último pedido manual") {
  // "Deshacer" de Parar riego relanza la corrida parada: la web toma zona y minutos de acá, no de last.
  Master m(nullptr, nullptr, nullptr); m.begin();
  RoomConfig config;
  config.irrigation.pump = "p/pump";
  config.irrigation.zone_valves = {"p/z1", "p/z2", "p/z3"};
  config.irrigation.prime_s = {2, 3, 0};
  m.room().configure(config);
  CHECK(m.room().irrigate_manual(1, 300000));  // la corrida en curso, pedida sin la API (como una regla)
  m.tick(cptest::no_time(), 0);
  const auto rechazado = m.api("POST", "/cp/api/irrigate", "", R"({"zone":2,"seconds":180})", cptest::at(10, 0), 0);
  CHECK_EQ(rechazado.status, 409);
  CHECK(rechazado.body.find("ya hay un riego en curso") != std::string::npos);
  auto state = get(m, "state", 1000);
  CHECK_EQ(state["irrigation"]["zone"].as<int>(), 1);
  CHECK_NEAR(state["irrigation"]["minutes"].as<double>(), 5.0, .0001);
  CHECK(state["irrigation"]["last"].isNull());  // el 409 no registra pedido manual
}

TEST_CASE("storage absent and SD status comes from DataLog ready") {
  Master absent(nullptr, nullptr, nullptr); absent.begin();
  auto state = get(absent, "state", 0);
  CHECK(state["storage"]["kind"] == "none");
  CHECK(state["storage"]["ok"].is<bool>());
  CHECK(!state["storage"]["ok"].as<bool>());
  CHECK(state["storage"]["last_error"].isNull());
  struct SdStatus : cptest::FakeLog {
    bool available{true};
    bool ready() const override { return available; }
  } log;
  Master sd(nullptr, &log, nullptr); sd.begin();
  state = get(sd, "state", 0);
  CHECK(state["storage"]["kind"] == "sd");
  CHECK(state["storage"]["ok"].as<bool>());
  log.available = false;
  state = get(sd, "state", 0);
  CHECK(!state["storage"]["ok"].as<bool>());
  CHECK(state["storage"]["last_error"].is<const char *>());
  CHECK(!state["storage"]["system_card"].as<bool>());
  CHECK(state["platform"].is<const char *>());
  struct SystemCard : cptest::FakeLog {
    bool on_system_card() const override { return true; }
  } card;
  Master pi(nullptr, &card, nullptr); pi.begin();
  CHECK(get(pi, "state", 0)["storage"]["system_card"].as<bool>());
}

TEST_CASE("history commands explicitly have unknown observation") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  auto post = [&](const std::string &path, const std::string &body) {
    CHECK_EQ(m.api("POST", "/cp/api/" + path, "", body, cptest::at(10, 0), 0).status, 200);
  };
  post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})");
  post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Salida","key":"p/out","role":"deshumidificador","protection":false}]})");
  post("manual", R"({"output":"p/out","on":true})");
  m.tick(cptest::at(10, 0), 0);
  m.room().on_device_state("p/out", false, cptest::at(10, 0, 1), 1000);
  auto history = get(m, "history", 1000);
  CHECK(history["actions"][0]["source"] == "command");
  CHECK(history["actions"][0]["observed"].isNull());
  history = get(m, "history", 1000, cptest::at(10, 0, 2), "hours=6");
  CHECK(history["events"][0][4] == "command");
  CHECK(history["events"][0][5].isNull());
}

TEST_CASE("disk status and pending write failure from real PC wrapper") {
  f2_pc::FileLog log;
  Master m(nullptr, &log, nullptr); m.begin();
  CHECK(get(m, "state", 0)["storage"]["kind"] == "none");
  log.dir = ".build/f2-storage";
  std::filesystem::create_directories(log.dir);
  auto state = get(m, "state", 0);
  CHECK(state["storage"]["kind"] == "disk");
  CHECK(state["storage"]["ok"].as<bool>());
  CHECK(state["storage"]["last_error"].isNull());
  std::filesystem::remove_all(log.dir);
  log.append(LogRecord{});
  CHECK_EQ(log.unsaved().pending, 1U);
  std::filesystem::create_directories(log.dir);
  state = get(m, "state", 0);
  CHECK(!state["storage"]["ok"].as<bool>());
  CHECK(state["storage"]["last_error"] == "Error al escribir el historial en disco");
  std::filesystem::remove_all(log.dir);
  f2_sd::SdLog sd;
  sd.dir = ".build/f2-storage/missing";
  Master esp(nullptr, &sd, nullptr); esp.begin();
  sd.append(LogRecord{});
  state = get(esp, "state", 0);
  CHECK(state["storage"]["kind"] == "sd");
  CHECK(!state["storage"]["ok"].as<bool>());
  CHECK(state["storage"]["last_error"] == "SD no disponible");
}

// Sin bomba el conteo arranca al confirmar la válvula: ver "riego sin bomba (gravedad)" en test_irrigation.cpp.
TEST_CASE("pump only remaining time clamp and wrap") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  RoomConfig config;
  config.irrigation.pump = "p/pump";
  m.room().configure(config);
  CHECK(m.room().irrigate_manual(1, 60000));
  m.tick(cptest::no_time(), UINT32_MAX - 499);
  auto state = get(m, "state", 500);
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), 59);
  CHECK_EQ(state["irrigation"]["total_remaining_s"].as<int>(), 59);
  state = get(m, "state", 60000);
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), 0);
}

TEST_CASE("unknown: history registra ON, silencio y OFF con unknown nullable") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  const uint32_t on_ms = 1000;
  const uint32_t unknown_ms = on_ms + kDefaultSignalMaxAgeMs + 1000;
  const auto on_wall = cptest::at(10, 0, 1);
  const auto unknown_wall = cptest::at(10, 3, 2);
  const auto off_wall = cptest::at(10, 3, 3);

  m.room().on_device_state("p/out", true, on_wall, on_ms);
  m.tick(unknown_wall, unknown_ms);
  m.tick(unknown_wall, unknown_ms + 1);  // no repite el límite mientras sigue desconocido
  m.room().on_device_state("p/out", false, off_wall, unknown_ms + 1000);

  const auto history = get(m, "history", unknown_ms + 1000, off_wall,
                           "hours=6&observed=1");
  const auto events = history["events"];
  CHECK_EQ(events.size(), 3U);
  if (events.size() == 3U) {
    CHECK(events[0][2] == "on");
    CHECK(events[0][5] == true);
    CHECK(events[1][0].as<int64_t>() == unknown_wall.epoch_s);
    CHECK(events[1][2] == "unknown");
    CHECK(events[1][3] == "silencio");
    CHECK(events[1][4] == "observed");
    CHECK(events[1][5].isNull());
    CHECK(events[2][2] == "off");
    CHECK(events[2][5] == false);
  }
}
