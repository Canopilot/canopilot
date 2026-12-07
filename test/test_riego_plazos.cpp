// Plazos de las esperas de confirmación del riego: un nodo de riego callado no deja al master trabado.
#include "harness.h"
#include "fakes.h"
#include "room_sim.h"
#include "master.h"

#include <map>
#include <string>

using namespace cp;

namespace {
const IrrigationConfig kRiego = cptest::irrigation_room().irrigation;
}  // namespace

TEST_CASE("riego plazo: la bomba no confirma el OFF de una parada; al vencer suelta los reclamos y vuelve a idle") {
  Irrigation irrigation(kRiego);
  Arbiter arbiter;
  std::map<std::string, bool> observed{{"riego1/zona1", true}, {"riego1/bomba", true}};
  std::map<std::string, uint32_t> observed_at{{"riego1/zona1", 1000}, {"riego1/bomba", 1000}};
  CHECK(irrigation.request(1, 5 * 60 * 1000, Owner::MANUAL, "manual"));
  irrigation.tick(0, arbiter, &observed, &observed_at);
  irrigation.tick(1000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pumping"));
  irrigation.stop_all();
  irrigation.tick(2000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pump_stopped"));
  // El nodo calla: la bomba sigue observada ON de antes de la orden de apagado.
  irrigation.tick(30000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pump_stopped"));

  irrigation.tick(10 * 60 * 1000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("idle"));
  CHECK(!irrigation.running());
  CHECK(!arbiter.has_claim("riego1/bomba", Owner::MANUAL, kIrrigationClaimant));
  CHECK(!arbiter.has_claim("riego1/zona1", Owner::MANUAL, kIrrigationClaimant));
  CHECK_EQ(irrigation.runs().size(), 1U);
  if (irrigation.runs().size() == 1) {
    CHECK(!irrigation.runs()[0].completed);
    CHECK(irrigation.runs()[0].cut.find("no confirmó la bomba apagada") != std::string::npos);
  }
}

TEST_CASE("riego plazo: la válvula no confirma abierta; al vencer no prende la bomba, vuelve a idle y sigue la cola") {
  Irrigation irrigation(kRiego);
  Arbiter arbiter;
  std::map<std::string, bool> observed;
  std::map<std::string, uint32_t> observed_at;
  CHECK(irrigation.request(1, 5 * 60 * 1000, Owner::MANUAL, "manual"));
  CHECK(irrigation.request(2, 5 * 60 * 1000, Owner::MANUAL, "manual"));
  irrigation.tick(0, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_open"));
  irrigation.tick(30000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_open"));

  irrigation.tick(10 * 60 * 1000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("idle"));
  CHECK(!arbiter.has_claim("riego1/zona1", Owner::MANUAL, kIrrigationClaimant));
  CHECK(!arbiter.has_claim("riego1/bomba", Owner::MANUAL, kIrrigationClaimant));
  CHECK_EQ(irrigation.runs().size(), 1U);
  if (!irrigation.runs().empty()) {
    CHECK(!irrigation.runs()[0].completed);
    CHECK(irrigation.runs()[0].cut.find("no confirmó la válvula abierta") != std::string::npos);
  }
  // La zona en cola arranca en el tick siguiente, con la orden de soltar ya salida.
  irrigation.tick(10 * 60 * 1000 + 1000, arbiter, &observed, &observed_at);
  CHECK_EQ(irrigation.current_zone(), 2);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_open"));
  CHECK(arbiter.has_claim("riego1/zona2", Owner::MANUAL, kIrrigationClaimant));
}

TEST_CASE("riego plazo: el plazo sale de la config y el corte se informa sólo en el tick que vence") {
  IrrigationConfig config = kRiego;
  CHECK_EQ(config.confirm_timeout_ms, kDefaultConfirmTimeoutMs);
  config.confirm_timeout_ms = 30000;
  Irrigation irrigation(config);
  Arbiter arbiter;
  std::map<std::string, bool> observed;
  std::map<std::string, uint32_t> observed_at;
  CHECK(irrigation.request(3, 60000, Owner::MANUAL, "manual"));
  irrigation.tick(0, arbiter, &observed, &observed_at);
  irrigation.tick(29999, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("valve_open"));
  CHECK_EQ(irrigation.confirm_timeout_zone(), 0);
  irrigation.tick(30000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("idle"));
  CHECK_EQ(irrigation.confirm_timeout_zone(), 3);
  CHECK_EQ(irrigation.confirm_timeout_cause(), std::string("el nodo no confirmó la válvula abierta en 30 s"));
  irrigation.tick(31000, arbiter, &observed, &observed_at);
  CHECK_EQ(irrigation.confirm_timeout_zone(), 0);
  CHECK(irrigation.confirm_timeout_cause().empty());
}

TEST_CASE("riego plazo: master con el nodo de riego callado una hora no queda en pump_stopped y avisa") {
  cp::Master master(nullptr, nullptr, nullptr);
  master.begin();
  const auto wall = cptest::at(10, 0);
  master.on_discovered(cp::DriverKind::ESPHOME, "127.0.0.1", "r", true, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "", R"({"id":"r","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"alias/pump","role":"bomba"},
    {"entity":"switch/Zona 1","key":"alias/valve","role":"zona1"}]})", wall, 0).status, 200);
  master.take_outbox();
  CHECK(master.room().irrigate_manual(1, 60000));
  master.tick(wall, 0);
  master.on_esphome_event("r", {"state", R"({"id":"switch/Zona 1","value":true})", ""}, wall, 1000);
  master.tick(wall, 1000);
  master.on_esphome_event("r", {"state", R"({"id":"switch/Bomba","value":true})", ""}, wall, 2000);
  bool hung_at_600s = true;
  for (uint32_t ms = 2000; ms <= 3600000; ms += 1000) {
    master.tick(wall, ms);
    for (const auto &request : master.take_outbox())
      if (request.purpose == cp::HttpRequest::Purpose::POLL) master.on_response(request, 503, "", wall, ms);
    if (ms == 600000) {
      hung_at_600s = std::string(master.room().irrigation().stage()) != "idle";
      const auto &active = master.room().alerts().active();
      // Se cierra la bomba primero.
      CHECK(active.count("riego-cierre-sin-confirmar") == 1);
      if (active.count("riego-cierre-sin-confirmar") == 1)
        CHECK_EQ(active.at("riego-cierre-sin-confirmar").text,
                 std::string("Venció la espera del apagado de la bomba. Se ordena cerrar la válvula sin confirmación."));
    }
  }
  CHECK(!hung_at_600s);
  CHECK_EQ(std::string(master.room().irrigation().stage()), std::string("idle"));
  CHECK(!master.room().irrigation().running());
}
