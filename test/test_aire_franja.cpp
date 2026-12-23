// Casos complementarios de la espera de aprendizaje al iniciar/cambiar franja.
#include "aire_setpoint.h"
#include "harness.h"

using namespace cp;

namespace {

constexpr uint32_t kMinuteMs = 60000U;
constexpr uint32_t kStartMs = 1000U;
constexpr int64_t kEpoch = 1795000000LL;

AireSetpointConfig franja_config(uint32_t settle_min) {
  AireSetpointConfig config;
  config.enabled = true;
  config.mode = AireMode::PHASE;
  config.step_max_c = 1.0f;
  config.franja_settle_min = settle_min;
  return config;
}

// Tick cada 30 s, hora real válida y confirmación inmediata del nodo. La temperatura
// es una entrada independiente: no simula la respuesta térmica del equipo.
struct FranjaSim {
  AireSetpoint ctl;
  uint32_t now_ms{kStartMs};
  AireFranja franja{AireFranja::DAY};
  float target_c{27.0f};
  float setpoint_c{25.0f};
  unsigned sets{0};
  unsigned ons{0};
  bool have_setpoint{true};

  explicit FranjaSim(const AireSetpointConfig &config) { ctl.set_config(config); }

  AireSetpointActions tick(float temp_c) {
    AireSetpointInput in;
    in.now_ms = now_ms;
    in.epoch_s = kEpoch + now_ms / 1000U;
    in.have_temp = std::isfinite(temp_c);
    in.temp_c = temp_c;
    in.franja = franja;
    in.target_c = target_c;
    in.have_setpoint = have_setpoint;
    in.setpoint_c = setpoint_c;
    in.device_min_c = 17.0f;
    in.device_max_c = 30.0f;
    in.device_step_c = 1.0f;
    const auto out = ctl.step(in);
    if (out.set) {
      setpoint_c = out.value;
      ++sets;
    }
    if (out.send_on) ++ons;
    now_ms += 30000U;
    return out;
  }

  // Incluye el tick del instante pedido; la próxima llamada sigue 30 s después.
  void until(float minutes, float temp_c) {
    const uint32_t end_ms = kStartMs + static_cast<uint32_t>(minutes * kMinuteMs);
    while (now_ms <= end_ms) tick(temp_c);
  }

  float mean_at(unsigned minutes) const {
    return ctl.window_mean(kStartMs + minutes * kMinuteMs);
  }
};

const AireSetpoint::LearnedError *entry_for(const FranjaSim &sim, AireFranja franja, float setpoint_c) {
  for (const auto &entry : sim.ctl.learned_errors()) {
    if (entry.franja == franja && std::fabs(entry.setpoint_c - setpoint_c) < 0.01f) return &entry;
  }
  return nullptr;
}

}  // namespace

TEST_CASE("aire franja: espera 90 min y dos revisiones limpias antes de reprobar") {
  FranjaSim sim(franja_config(90));
  sim.ctl.restore_learning({{AireFranja::DAY, 25.0f, -0.4f, 27.0f, kEpoch},
                            {AireFranja::DAY, 24.0f, -0.8f, 27.0f, kEpoch}});
  // Con +0,9 el vecino guardado no mejora 0,2: sólo una deriva confirmada
  // en dos revisiones habilita volver a ensayarlo.
  for (const unsigned minute : {30U, 60U, 90U}) {
    sim.until(static_cast<float>(minute), 27.9f);
    CHECK_EQ(sim.sets, 0U);
    CHECK_EQ(sim.ctl.learned_errors().size(), 2U);
    CHECK(!sim.ctl.learning_dirty());
    const auto *current = entry_for(sim, AireFranja::DAY, 25.0f);
    CHECK(current != nullptr);
    if (current) {
      CHECK_NEAR(current->error_c, -0.4f, 0.001f);
      CHECK_EQ(current->measured_at, kEpoch);
    }
  }
  sim.until(120, 27.9f);  // primera revisión con los 15 min posteriores a la espera
  CHECK_EQ(sim.sets, 0U);
  CHECK(sim.ctl.learning_dirty());
  const auto *current = entry_for(sim, AireFranja::DAY, 25.0f);
  CHECK(current != nullptr);
  if (current) CHECK_NEAR(current->error_c, 0.25f, 0.001f);
  CHECK(entry_for(sim, AireFranja::DAY, 24.0f) != nullptr);
  sim.ctl.learning_saved();
  sim.until(150, 27.9f);  // segunda deriva limpia: recién ahora reprueba 24
  CHECK_EQ(sim.sets, 1U);
  CHECK_NEAR(sim.setpoint_c, 24.0f, 0.01f);
  CHECK(sim.ctl.why() == AireWhy::CONTROL);
  CHECK(sim.ctl.learning_dirty());
  CHECK(entry_for(sim, AireFranja::DAY, 24.0f) == nullptr);
}

TEST_CASE("aire franja: terminar la espera no habilita una ventana parcialmente anterior") {
  FranjaSim sim(franja_config(20));
  sim.until(30, 27.2f);  // espera terminada, ventana 15-30 todavía cruza el minuto 20
  CHECK_NEAR(sim.mean_at(30), 27.2f, 0.01f);
  CHECK_EQ(sim.sets, 0U);
  CHECK(sim.ctl.learned_errors().empty());
  CHECK(!sim.ctl.learning_dirty());
  CHECK(!std::isfinite(sim.ctl.best(AireFranja::DAY)));
  sim.until(60, 27.2f);
  CHECK_NEAR(sim.ctl.best(AireFranja::DAY), 25.0f, 0.01f);
  const auto *learned = entry_for(sim, AireFranja::DAY, 25.0f);
  CHECK(learned != nullptr);
  if (learned) CHECK_NEAR(learned->error_c, 0.2f, 0.01f);
}

TEST_CASE("aire franja: retorno aprendido y emergencia siguen activos durante la espera") {
  FranjaSim sim(franja_config(90));
  sim.ctl.restore_learning({{AireFranja::DAY, 25.0f, 0.1f, 27.0f, kEpoch},
                            {AireFranja::NIGHT, 23.0f, 0.1f, 24.0f, kEpoch}});
  sim.tick(27.0f);
  sim.franja = AireFranja::NIGHT;
  sim.target_c = 24.0f;
  const auto returning = sim.tick(24.0f);
  CHECK(returning.set);
  CHECK_NEAR(returning.value, 23.0f, 0.01f);
  CHECK(sim.ctl.why() == AireWhy::FRANJA);
  CHECK(!sim.ctl.learning_dirty());
  const unsigned before_on = sim.ons;
  sim.until(12, 35.0f);
  CHECK(sim.ctl.emergency());
  CHECK(sim.ctl.alarm());
  CHECK_NEAR(sim.setpoint_c, 17.0f, 0.01f);
  CHECK(sim.ctl.why() == AireWhy::EMERGENCY);
  CHECK(sim.ons > before_on);
  CHECK(!sim.ctl.learning_dirty());
  CHECK_EQ(sim.ctl.learned_errors().size(), 2U);
}

TEST_CASE("aire franja: cambio sin temperatura ancla la espera antes de recuperar canopy") {
  FranjaSim sim(franja_config(30));
  sim.until(0.5f, 27.0f);
  sim.franja = AireFranja::NIGHT;
  // Mismo objetivo para que sólo cambie la franja. Se informa el cambio al minuto 1,
  // aunque el canopy recién vuelve al 50: el reloj no arranca en esa lectura.
  sim.until(49.5f, NAN);
  CHECK(sim.ctl.franja() == AireFranja::NIGHT);
  CHECK(sim.ctl.learned_errors().empty());
  CHECK(!sim.ctl.learning_dirty());
  sim.until(60, 27.2f);
  CHECK_NEAR(sim.mean_at(60), 27.2f, 0.01f);
  CHECK_NEAR(sim.ctl.best(AireFranja::NIGHT), 25.0f, 0.01f);
  CHECK(sim.ctl.learning_dirty());
  const auto *learned = entry_for(sim, AireFranja::NIGHT, 25.0f);
  CHECK(learned != nullptr);
  if (learned) {
    CHECK_NEAR(learned->error_c, 0.2f, 0.01f);
    CHECK(learned->measured_at < kEpoch + 61 * 60);
  }
}

// 06-12: el gradiente bajó el objetivo de noche de 24 a 23 y a las 18:00 el aire siguió en la consigna del día,
// porque se descartaba todo lo aprendido con otro objetivo y el control recién movía 30 min después.
TEST_CASE("aire franja 06-12: el objetivo de noche cambia y a las 18 salta igual con lo aprendido") {
  FranjaSim sim(franja_config(30));
  sim.setpoint_c = 27.0f;
  // Con 23 el canopy quedó en 23,38 y con 24 en 23,66, medidos contra 24.
  sim.ctl.restore_learning({{AireFranja::DAY, 27.0f, 0.1f, 27.0f, kEpoch},
                            {AireFranja::NIGHT, 23.0f, -0.62f, 24.0f, kEpoch},
                            {AireFranja::NIGHT, 24.0f, -0.34f, 24.0f, kEpoch}});
  sim.until(10, 27.0f);
  CHECK_EQ(sim.sets, 0U);
  sim.franja = AireFranja::NIGHT;
  sim.target_c = 23.0f;
  const auto out = sim.tick(27.0f);
  CHECK(out.set);
  CHECK_NEAR(out.value, 23.0f, 0.01f);
  CHECK(sim.ctl.why() == AireWhy::FRANJA);
  CHECK_NEAR(sim.ctl.best(AireFranja::NIGHT), 23.0f, 0.01f);
  CHECK_EQ(sim.ctl.learned_errors().size(), 3U);
}

TEST_CASE("aire franja: sin nada aprendido de noche, la consigna baja en el acto lo que baja el objetivo") {
  FranjaSim sim(franja_config(30));
  sim.setpoint_c = 27.0f;
  sim.until(10, 27.0f);
  CHECK_EQ(sim.sets, 0U);
  sim.franja = AireFranja::NIGHT;
  sim.target_c = 23.0f;
  const auto night = sim.tick(27.0f);
  CHECK(night.set);
  CHECK_NEAR(night.value, 23.0f, 0.01f);
  CHECK(night.text.find("27 °C → 23 °C") != std::string::npos);
  // Y al volver el día, lo mismo para arriba.
  sim.until(40, 23.0f);
  sim.franja = AireFranja::DAY;
  sim.target_c = 27.0f;
  const auto day = sim.tick(23.0f);
  CHECK(day.set);
  CHECK_NEAR(day.value, 27.0f, 0.01f);
}

TEST_CASE("aire franja: la mejor conocida fuera de banda con el objetivo nuevo se corre hacia él") {
  FranjaSim sim(franja_config(30));
  sim.setpoint_c = 27.0f;
  sim.ctl.restore_learning({{AireFranja::NIGHT, 24.0f, -0.34f, 24.0f, kEpoch}});
  sim.until(10, 27.0f);
  sim.franja = AireFranja::NIGHT;
  sim.target_c = 23.0f;
  const auto out = sim.tick(27.0f);
  CHECK(out.set);
  CHECK_NEAR(out.value, 23.0f, 0.01f);  // con 24 quedó en 23,66: +0,66 contra 23
  CHECK_NEAR(sim.ctl.best(AireFranja::NIGHT), 24.0f, 0.01f);
}

namespace {
// La sala 17-12 15:46: el control había bajado la consigna a 21 (la mejor del día era 25) y el nodo Aire se
// reinició; al volver, el master la tiraba a la de la franja.
FranjaSim paused_at_21() {
  FranjaSim sim(franja_config(30));
  sim.ctl.restore_learning({{AireFranja::DAY, 25.0f, 0.0f, 27.0f, kEpoch}});
  sim.tick(27.0f);
  sim.setpoint_c = 21.0f;  // a la que había llegado el control
  sim.until(10, 27.0f);
  return sim;
}
}  // namespace

TEST_CASE("vigia V29: tras una pausa corta en la misma franja retoma la consigna que tenía") {
  FranjaSim sim = paused_at_21();
  const unsigned sets = sim.sets;
  for (int i = 0; i < 4; ++i) {  // 2 min sin contacto
    sim.ctl.idle(AireIdle::NO_CONTACT, sim.now_ms);
    sim.now_ms += 30000U;
  }
  const auto back = sim.tick(27.0f);
  CHECK(!(back.set && std::fabs(back.value - 25.0f) < 0.01f));
  CHECK(back.text.find("Pasó a día") == std::string::npos);
  CHECK_NEAR(sim.setpoint_c, 21.0f, 0.01f);
  CHECK(sim.ctl.last_text().find("Retomo") != std::string::npos);  // sin orden, el motivo igual cambia
  CHECK_EQ(sim.sets, sets);  // el nodo ya tiene 21: no hace falta orden
}

TEST_CASE("vigia V46: un corte del nodo en plena emergencia no retoma el piso") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 26; ++i) {
    sim.tick(31.0f);
    sim.now_ms += 30000U;
  }
  CHECK(sim.ctl.emergency());
  for (int i = 0; i < 50; ++i) {  // 25 min sin contacto
    sim.ctl.idle(AireIdle::NO_CONTACT, sim.now_ms);
    sim.now_ms += 30000U;
  }
  sim.tick(27.0f);
  CHECK(!sim.ctl.emergency());
  CHECK_NEAR(sim.setpoint_c, 25.0f, 0.01f);
}

TEST_CASE("vigia V29: con más de 30 min de pausa vuelve a la de la franja") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 62; ++i) {
    sim.ctl.idle(AireIdle::NO_CONTACT, sim.now_ms);
    sim.now_ms += 30000U;
  }
  const auto back = sim.tick(27.0f);
  CHECK(back.set);
  CHECK_NEAR(back.value, 25.0f, 0.01f);
}

TEST_CASE("vigia V29: si la franja cambió durante la pausa manda la de la franja nueva") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 4; ++i) {
    sim.ctl.idle(AireIdle::NO_CONTACT, sim.now_ms);
    sim.now_ms += 30000U;
  }
  sim.franja = AireFranja::NIGHT;
  sim.target_c = 23.0f;
  const auto back = sim.tick(27.0f);
  CHECK(back.text.find("Retomo") == std::string::npos);
  // Sin nada aprendido de noche, corre la consigna lo que bajó el objetivo, como sin pausa.
  CHECK(back.set);
  CHECK(back.value < 21.0f - 0.5f);
}

TEST_CASE("vigia V29: si el nodo vuelve sin consigna todavía, retoma cuando la informa") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 4; ++i) {
    sim.ctl.idle(AireIdle::SETUP, sim.now_ms);
    sim.now_ms += 30000U;
  }
  sim.have_setpoint = false;
  const auto first = sim.tick(27.0f);
  CHECK(!first.set);
  sim.have_setpoint = true;
  sim.setpoint_c = 24.0f;
  const auto back = sim.tick(27.0f);
  CHECK(back.set);
  CHECK_NEAR(back.value, 21.0f, 0.01f);
}

TEST_CASE("vigia V29: un apagado forzado no se retoma: vuelve a la de la franja") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 4; ++i) {
    sim.ctl.idle(AireIdle::FORCED_OFF, sim.now_ms);
    sim.now_ms += 30000U;
  }
  const auto back = sim.tick(27.0f);
  CHECK(back.set);
  CHECK_NEAR(back.value, 25.0f, 0.01f);
  CHECK(back.text.find("Pasó a día") == std::string::npos);  // no hubo cambio de franja
}

TEST_CASE("vigia V29: el nodo vuelve con otra consigna y el master le devuelve la que tenía") {
  FranjaSim sim = paused_at_21();
  for (int i = 0; i < 4; ++i) {
    sim.ctl.idle(AireIdle::NO_CONTACT, sim.now_ms);
    sim.now_ms += 30000U;
  }
  sim.setpoint_c = 24.0f;  // el split arranca en su default tras un corte
  const auto back = sim.tick(27.0f);
  CHECK(back.set);
  CHECK_NEAR(back.value, 21.0f, 0.01f);
}
