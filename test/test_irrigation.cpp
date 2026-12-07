#include "harness.h"
#include "room_sim.h"

#include <map>

using namespace cp;
using cptest::H;
using cptest::M;
using cptest::Sim;

TEST_CASE("riego: la secuencia respeta el orden (válvula, bomba, M min, bomba, válvula)") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(10 * H + 10 * M);

  const int64_t valve_on = sim.when("riego1/zona1", true);
  const int64_t pump_on = sim.when("riego1/bomba", true);
  const int64_t pump_off = sim.when("riego1/bomba", false);
  const int64_t valve_off = sim.when("riego1/zona1", false);
  CHECK(valve_on >= 0 && pump_on >= 0 && pump_off >= 0 && valve_off >= 0);
  CHECK(valve_on < pump_on);
  CHECK(pump_on < pump_off);
  CHECK(pump_off < valve_off);
  // El orden también en la secuencia de órdenes que salen, no sólo en los segundos del log.
  std::vector<std::string> order;
  for (const auto &c : sim.io.sent)
    order.push_back(c.output + (c.on ? "+" : "-"));
  const std::vector<std::string> expected = {"riego1/zona1+", "riego1/bomba+", "riego1/bomba-", "riego1/zona1-"};
  CHECK(order == expected);
  CHECK_EQ(pump_off - pump_on, 5 * M);
  CHECK_EQ(sim.io.to("riego1/bomba").size(), 2U);  // un prendido y un apagado, nada más
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego: la bomba no prende sin válvula abierta") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(10 * H);
  sim.room.manual("riego1/bomba", true, sim.ms());
  sim.run_until(10 * H + 30);
  CHECK_EQ(sim.when("riego1/bomba", true), -1);
  CHECK(sim.cause_of("riego1/bomba", false).find("bomba sin válvula abierta") == 0);

  // Una válvula que se abrió y se volvió a cerrar no habilita la bomba.
  sim.room.manual("riego1/zona3", true, sim.ms());
  sim.room.manual("riego1/zona3", false, sim.ms());
  sim.run_until(10 * H + 40);
  CHECK_EQ(sim.when("riego1/bomba", true), -1);

  // Con la válvula abierta, la misma orden manual sí prende la bomba, y la válvula sale antes.
  sim.room.manual("riego1/zona3", true, sim.ms());
  sim.run_until(10 * H + 42);
  CHECK(sim.when("riego1/bomba", true) > 0);
  size_t valve_at = sim.io.sent.size();
  size_t pump_at = sim.io.sent.size();
  for (size_t i = 0; i < sim.io.sent.size(); i++) {
    const auto &c = sim.io.sent[i];
    if (c.output == "riego1/zona3" && c.on && valve_at == sim.io.sent.size())
      valve_at = i;
    if (c.output == "riego1/bomba" && c.on && pump_at == sim.io.sent.size())
      pump_at = i;
  }
  CHECK(valve_at < pump_at);
}

TEST_CASE("riego: sin flujo a los 15 s avisa; con flujo no") {
  Sim dry;
  dry.room.configure(cptest::irrigation_room());
  dry.each_second = [](Sim &s) { s.room.on_sensor("riego1/flujo", 0.0f, s.ms()); };
  dry.start_at(8 * H);
  dry.room.irrigate_manual(2, 2 * 60 * 1000);
  const int64_t start = dry.s;
  dry.run_until(start + 15);  // bomba prendida hace 14 s
  CHECK_EQ(dry.notifier.texts.size(), 0U);
  dry.run_until(start + 17);
  CHECK_EQ(dry.notifier.texts.size(), 1U);
  dry.run_until(start + 100);
  CHECK_EQ(dry.notifier.texts.size(), 1U);

  Sim wet;
  wet.room.configure(cptest::irrigation_room());
  wet.each_second = [](Sim &s) { s.room.on_sensor("riego1/flujo", s.room.irrigation().running() ? 1.0f : 0.0f, s.ms()); };
  wet.start_at(8 * H);
  wet.room.irrigate_manual(2, 2 * 60 * 1000);
  wet.run_until(8 * H + 3 * M);
  CHECK_EQ(wet.notifier.texts.size(), 0U);
}

TEST_CASE("riego: flujo que se corta a mitad de corrida corta la corrida y avisa (zona Z)") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  // Hay flujo los primeros 30 s con la bomba prendida; después, en seco.
  int64_t wet_until = 0;
  sim.each_second = [&wet_until](Sim &s) {
    s.room.on_sensor("riego1/flujo", s.room.irrigation().running() && s.s < wet_until ? 1.0f : 0.0f, s.ms());
  };
  sim.start_at(8 * H);
  const int64_t start = sim.s;
  wet_until = start + 30;
  CHECK(sim.room.irrigate_manual(2, 2 * 60 * 1000));
  sim.run_until(start + 2 * M + 10);
  // Sin flujo desde el segundo 30: con el chequeo de 15 s seguidos la bomba se apaga antes del minuto 1, no al minuto 2.
  const int64_t pump_off = sim.when("riego1/bomba", false);
  CHECK(pump_off >= 0);
  CHECK(pump_off < start + M);
  bool warned = false;
  for (const auto &t : sim.notifier.texts)
    if (t.find("Sin flujo a mitad de riego (zona 2)") != std::string::npos) warned = true;
  CHECK(warned);
}

TEST_CASE("riego: el enclavamiento apaga la bomba a mitad de corrida: la corrida se corta y avisa (zona 1)") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  // Desde el segundo 60 la válvula deja de confirmar abierta: el enclavamiento apaga la bomba aunque el riego siga.
  int64_t stuck_from = 0;
  sim.each_second = [&stuck_from](Sim &s) {
    if (stuck_from > 0 && s.s >= stuck_from) s.room.on_device_state("riego1/zona1", false, s.wall(), s.ms());
  };
  sim.start_at(8 * H);
  const int64_t start = sim.s;
  stuck_from = start + 60;
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(start + 10 * M);

  const int64_t pump_off = sim.when("riego1/bomba", false);
  CHECK(pump_off >= stuck_from && pump_off < stuck_from + 5);
  const auto &runs = sim.room.irrigation().runs();
  CHECK_EQ(runs.size(), 1U);
  if (runs.size() == 1) CHECK(!runs[0].completed);
  bool warned = false;
  for (const auto &t : sim.notifier.texts)
    if (t.find("Riego cortado (zona 1): bomba sin válvula abierta") != std::string::npos) warned = true;
  CHECK(warned);
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego sin bomba (gravedad): la corrida espera que la válvula confirme y cuenta desde ahí") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.irrigation.pump.clear();
  c.irrigation.flow_key.clear();
  sim.room.configure(c);
  // La válvula tarda 20 s en confirmar abierta: hasta entonces la observación dice cerrada.
  int64_t confirm_at = 0;
  sim.each_second = [&confirm_at](Sim &s) {
    if (confirm_at > 0 && s.s < confirm_at) s.room.on_device_state("riego1/zona1", false, s.wall(), s.ms());
  };
  sim.start_at(8 * H);
  const int64_t start = sim.s;
  confirm_at = start + 20;
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(start + 10 * M);

  const int64_t off = sim.when("riego1/zona1", false);
  CHECK(off >= 0);
  // 5 min desde la confirmación (con 1 s de tolerancia por el tick), no desde la orden.
  CHECK(off - confirm_at >= 5 * M - 1 && off - confirm_at <= 5 * M + 1);
  CHECK(!sim.room.irrigation().running());
}

TEST_CASE("riego sin bomba: si la válvula no confirma a tiempo avisa «no confirmó» y no corre el reloj") {
  Sim sim;
  RoomConfig c = cptest::irrigation_room();
  c.irrigation.pump.clear();
  c.irrigation.flow_key.clear();
  sim.room.configure(c);
  // La válvula nunca confirma abierta: la observación dice cerrada en cada segundo.
  sim.each_second = [](Sim &s) { s.room.on_device_state("riego1/zona1", false, s.wall(), s.ms()); };
  sim.start_at(8 * H);
  const int64_t start = sim.s;
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(start + 4 * M);

  bool warned = false;
  for (const auto &t : sim.notifier.texts)
    if (t.find("La válvula de la zona 1 no confirmó") != std::string::npos) warned = true;
  CHECK(warned);
  CHECK(sim.room.irrigation().running());
  CHECK(sim.when("riego1/zona1", false) < 0);
}

TEST_CASE("riego: una zona pedida mientras otra riega arranca al terminar; pedirla dos veces no la duplica") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 3 * 60 * 1000));
  sim.run_until(9 * H + 30);
  CHECK(sim.room.irrigate_manual(2, 3 * 60 * 1000));
  CHECK(sim.room.irrigate_manual(2, 3 * 60 * 1000));
  CHECK(sim.room.irrigate_manual(1, 3 * 60 * 1000));  // la 1 está regando: no se encola
  CHECK_EQ(sim.room.irrigation().queued(), 1U);
  sim.run_until(9 * H + 20 * M);

  CHECK(sim.when("riego1/zona2", true) > sim.when("riego1/zona1", false));
  CHECK_EQ(sim.when("riego1/zona2", true, 1), -1);  // una sola vez
  CHECK_EQ(sim.when("riego1/zona1", true, 1), -1);
  CHECK_EQ(sim.io.to("riego1/bomba").size(), 4U);   // dos riegos: on/off y on/off
}

TEST_CASE("riego: sin duración o zona inexistente no riega (D4)") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  CHECK(!sim.room.irrigate_manual(1, 0));
  CHECK(!sim.room.irrigate_manual(5, 60000));
  CHECK(!sim.room.irrigate_manual(0, 60000));
}

TEST_CASE("riego: pausa conserva restante y cola; reanudar no suma cebado otra vez") {
  Sim sim;
  auto config = cptest::irrigation_room();
  config.irrigation.prime_s = {5, 0, 0, 0};
  sim.room.configure(config);
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * M * 1000));
  sim.run_until(9 * H + 30);
  const int64_t remaining = sim.room.irrigation().remaining_ms(sim.ms());
  CHECK_EQ(remaining, 277000);
  CHECK(sim.room.irrigate_manual(2, M * 1000));
  CHECK(sim.room.pause_irrigation(sim.ms()));
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pause_requested"));
  CHECK_EQ(sim.room.irrigation().remaining_ms(sim.ms()), remaining);

  sim.run_until(9 * H + 40);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  CHECK_EQ(sim.room.irrigation().remaining_ms(sim.ms()), remaining);
  CHECK_EQ(sim.room.irrigation().current_zone(), 1);
  CHECK_EQ(sim.room.irrigation().queued(), 1U);

  CHECK(sim.room.resume_irrigation());
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("resume_requested"));
  sim.run_until(9 * H + 42);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("pumping"));
  CHECK_EQ(sim.room.irrigation().current_requested_ms(), 5U * M * 1000U);
  CHECK_EQ(sim.room.irrigation().queued(), 1U);
  sim.run_until(9 * H + 42 + remaining / 1000 + 4);
  CHECK_EQ(sim.when("riego1/bomba", false, 1) - sim.when("riego1/bomba", true, 1), remaining / 1000);

  Sim stopped;
  stopped.room.configure(cptest::irrigation_room());
  stopped.start_at(9 * H);
  CHECK(stopped.room.irrigate_manual(1, 5 * M * 1000));
  stopped.run_until(9 * H + 30);
  CHECK(stopped.room.pause_irrigation(stopped.ms()));
  stopped.run_until(9 * H + 40);
  CHECK_EQ(std::string(stopped.room.irrigation().stage()), std::string("paused"));
  CHECK(stopped.room.irrigate_manual(2, M * 1000));
  stopped.room.stop_irrigation();
  CHECK(!stopped.room.irrigation().running());
  CHECK_EQ(stopped.room.irrigation().queued(), 0U);
}

TEST_CASE("riego: pausa espera observaciones de cierre y Parar durante esa transición vacía la cola") {
  Irrigation irrigation(cptest::irrigation_room().irrigation);
  Arbiter arbiter;
  std::map<std::string, bool> observed{{"riego1/zona1", true}, {"riego1/bomba", true}};
  std::map<std::string, uint32_t> observed_at{{"riego1/zona1", 1000}, {"riego1/bomba", 1000}};
  CHECK(irrigation.request(1, 120000, Owner::MANUAL, "manual"));
  irrigation.tick(0, arbiter, &observed, &observed_at);
  irrigation.tick(1000, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pumping"));
  CHECK(irrigation.request(2, 60000, Owner::MANUAL, "manual"));
  CHECK(irrigation.pause(1000));

  irrigation.tick(1001, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pausing"));
  CHECK_EQ(arbiter.resolve("riego1/bomba").on, false);
  irrigation.tick(20000, arbiter, &observed, &observed_at);  // la bomba todavía no confirmó el OFF
  CHECK_EQ(std::string(irrigation.stage()), std::string("pausing"));
  CHECK_EQ(irrigation.queued(), 1U);

  observed["riego1/bomba"] = false;
  observed_at["riego1/bomba"] = 20000;
  irrigation.tick(20001, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("pausing"));  // pidió cerrar la válvula
  irrigation.tick(40000, arbiter, &observed, &observed_at);  // la válvula sigue confirmada abierta
  CHECK_EQ(std::string(irrigation.stage()), std::string("pausing"));

  irrigation.stop_all();  // Parar durante el cierre no adelanta la secuencia ni deja el trabajo en pausa.
  observed["riego1/zona1"] = false;
  observed_at["riego1/zona1"] = 40000;
  irrigation.tick(40001, arbiter, &observed, &observed_at);
  CHECK_EQ(std::string(irrigation.stage()), std::string("idle"));
  CHECK(!irrigation.running());
  CHECK_EQ(irrigation.queued(), 0U);
  CHECK(!arbiter.has_claim("riego1/bomba", Owner::MANUAL, kIrrigationClaimant));
  CHECK(!arbiter.has_claim("riego1/zona1", Owner::MANUAL, kIrrigationClaimant));
}

TEST_CASE("riego: mientras queda pausado conserva los reclamos OFF contra un pedido anterior") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  sim.room.manual("riego1/bomba", true, sim.ms());  // reclamo previo del mismo nivel de prioridad
  CHECK(sim.room.irrigate_manual(1, 5 * M * 1000));
  sim.run_until(9 * H + 30);
  CHECK(sim.room.pause_irrigation(sim.ms()));
  sim.run_until(9 * H + 40);
  CHECK_EQ(std::string(sim.room.irrigation().stage()), std::string("paused"));
  const auto while_paused = sim.room.arbiter().resolve("riego1/bomba");
  CHECK(while_paused.known && !while_paused.on);
  CHECK_EQ(while_paused.claimant, std::string(kIrrigationClaimant));

  sim.room.stop_irrigation();
  CHECK(!sim.room.irrigation().running());
  sim.run_until(9 * H + 41);  // elimina el OFF de riego antes de evaluar los reclamos restantes
  CHECK(sim.room.arbiter().resolve("riego1/bomba").on);
}

TEST_CASE("riego: request de la zona activa sigue siendo idempotente; no crea turno posterior") {
  Irrigation irrigation(cptest::irrigation_room().irrigation);
  Arbiter arbiter;
  irrigation.request(1, 120000, Owner::MANUAL, "manual");
  irrigation.tick(0, arbiter);
  CHECK(irrigation.request(1, 60000, Owner::MANUAL, "manual"));
  CHECK_EQ(irrigation.queued(), 0U);
  CHECK(irrigation.request(1, 90000, Owner::MANUAL, "manual"));
  CHECK_EQ(irrigation.queued(), 0U);
}

TEST_CASE("riego: con parada pendiente, un pedido a la zona en curso se encola tras la parada; repetirlo reemplaza, no suma un lugar") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 3 * 60 * 1000));
  sim.run_until(9 * H + 30);
  sim.room.stop_irrigation();
  CHECK(sim.room.irrigate_manual(1, 60 * 1000));  // la 1 está cortando: el pedido queda detrás de la parada
  CHECK(sim.room.irrigate_manual(2, 60 * 1000));
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));  // reemplaza a la 1 encolada: un lugar por zona
  CHECK_EQ(sim.room.irrigation().queued(), 2U);
  CHECK_EQ(sim.room.irrigation().queued_duration_ms(1), 5 * 60 * 1000U);
  sim.run_until(9 * H + 20 * M);

  CHECK_EQ(sim.when("riego1/zona1", true, 2), -1);  // la 1 corre dos veces: la original y la reemplazada
  CHECK_EQ(sim.when("riego1/bomba", false, 1) - sim.when("riego1/bomba", true, 1), 5 * 60);
  CHECK(sim.when("riego1/zona2", true) > sim.when("riego1/zona1", false, 1));
  CHECK_EQ(sim.room.irrigation().queued(), 0U);
}

TEST_CASE("riego journal: una corrida manual que termina queda completed, con su hora de arranque") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 60 * 1000));
  sim.run_until(9 * H + 5 * M);

  const auto &runs = sim.room.irrigation().runs();
  CHECK_EQ(runs.size(), 1U);
  if (runs.size() == 1) {
    CHECK_EQ(runs[0].zone, 1);
    CHECK(runs[0].owner == Owner::MANUAL);
    CHECK_EQ(runs[0].requested_ms, 60000U);
    CHECK(runs[0].at == "09:00");
    CHECK(runs[0].completed);
  }
}

TEST_CASE("riego journal: una parada a mitad deja la corrida sin completed") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 5 * 60 * 1000));
  sim.run_until(9 * H + 60);
  sim.room.stop_irrigation();
  sim.run_until(9 * H + 10 * M);

  const auto &runs = sim.room.irrigation().runs();
  CHECK_EQ(runs.size(), 1U);
  if (runs.size() == 1) CHECK(!runs[0].completed);
}

TEST_CASE("riego journal: al cambiar de día el journal de corridas se vacía") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  sim.start_at(9 * H);
  CHECK(sim.room.irrigate_manual(1, 60 * 1000));
  sim.run_until(9 * H + 5 * M);
  CHECK_EQ(sim.room.irrigation().runs().size(), 1U);

  sim.run_until(24 * H + M);  // día 1
  CHECK(sim.room.irrigation().runs().empty());
}

TEST_CASE("riego: la cola tiene tope de 16 zonas; la 17.ª se rechaza y repetir una encolada la reemplaza sin sumar") {
  IrrigationConfig cfg;
  for (int zone = 1; zone <= 17; ++zone) cfg.zone_valves.push_back("riego1/zona" + std::to_string(zone));
  Irrigation irrigation(cfg);
  for (int zone = 1; zone <= 16; ++zone) CHECK(irrigation.request(zone, 60 * 1000, Owner::RULE, "prueba"));
  CHECK(irrigation.queue_full());
  CHECK(!irrigation.request(17, 60 * 1000, Owner::RULE, "prueba"));
  CHECK(!irrigation.zone_busy(17));
  CHECK(irrigation.request(3, 2 * 60 * 1000, Owner::RULE, "prueba"));  // la 3 ya está en cola: reemplaza, no suma lugar
  CHECK_EQ(irrigation.queued(), 16U);
  CHECK_EQ(irrigation.queued_duration_ms(3), 2 * 60 * 1000U);
}

TEST_CASE("riego: flujo binario con OFF real a mitad de corrida corta y avisa (zona 2)") {
  Sim sim;
  sim.room.configure(cptest::irrigation_room());
  // Un binario de flujo publica sólo al cambiar: ON una vez al prender la bomba y OFF real 60 s después.
  bool on_sent = false;
  bool off_sent = false;
  int64_t off_at = -1;
  sim.each_second = [&](Sim &s) {
    if (!on_sent && s.when("riego1/bomba", true) >= 0) {
      s.room.on_sensor("riego1/flujo", 1.0f, s.ms());
      on_sent = true;
      off_at = s.s + 60;
    }
    if (on_sent && !off_sent && s.s >= off_at) {
      s.room.on_sensor("riego1/flujo", 0.0f, s.ms());
      off_sent = true;
    }
  };
  sim.start_at(8 * H);
  CHECK(sim.room.irrigate_manual(2, 5 * 60 * 1000));
  sim.run_until(sim.s + 8 * M);
  const int64_t pump_off = sim.when("riego1/bomba", false);
  CHECK(pump_off >= off_at);
  CHECK(pump_off - off_at <= 20);
  bool warned = false;
  for (const auto &t : sim.notifier.texts)
    if (t.find("Sin flujo a mitad de riego (zona 2)") != std::string::npos) warned = true;
  CHECK(warned);
}
