// Cuidar el VPD (aire_setpoint.h): en la banda sana de temperatura manda el VPD. Cada caso se corre con la opción y sin
// ella: sin ella tiene que dar lo de siempre.
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "aire_setpoint.h"
#include "harness.h"

using namespace cp;

namespace {

constexpr uint32_t kMin = 60000U;

AireSetpointConfig config(bool care) {
  AireSetpointConfig c;
  c.enabled = true;
  c.mode = AireMode::PHASE;
  c.vpd_care = care;
  return c;
}

// Corre el controlador cada 30 s; el nodo aplica cada consigna al toque. Borde del VPD: 1,2 ± 0,1.
struct Sim {
  AireSetpoint ctl;
  uint32_t start{1000};
  uint32_t now{1000};
  float setpoint{23.0f};
  float target{26.0f};
  AireFranja franja{AireFranja::DAY};
  bool door{false};
  bool clock{true};
  float vpd{1.2f};
  AireDehu dehu{AireDehu::OFF};
  std::vector<float> sent;
  std::vector<float> sent_min;
  std::vector<std::string> events;

  explicit Sim(const AireSetpointConfig &c, float setpoint_c = 23.0f) : setpoint(setpoint_c) { ctl.set_config(c); }

  float minute() const { return static_cast<float>(now - start) / kMin; }
  void tick(float temp) {
    AireSetpointInput in;
    in.now_ms = now;
    in.epoch_s = clock ? 1795000000LL + static_cast<int64_t>(now - start) / 1000 : 0;
    in.have_temp = std::isfinite(temp);
    in.temp_c = temp;
    in.door_open = door;
    in.franja = franja;
    in.target_c = target;
    in.have_setpoint = true;
    in.setpoint_c = setpoint;
    in.device_min_c = 17.0f;
    in.device_max_c = 30.0f;
    in.device_step_c = 1.0f;
    in.vpd_kpa = vpd;
    in.vpd_target_kpa = 1.2f;
    in.vpd_band_kpa = 0.2f;
    in.dehu = dehu;
    const auto out = ctl.step(in);
    if (out.set) {
      sent.push_back(out.value);
      sent_min.push_back(minute());
      setpoint = out.value;
    }
    if (!out.text.empty()) events.push_back(out.text);
  }
  void run(float minutes, float temp) {
    for (int i = 0; i < static_cast<int>(minutes * 2.0f); i++) {
      tick(temp);
      now += 30000U;
    }
  }
  // Deshu que cicla: `on_min` prendido de cada `cycle_min`, y mientras está prendido el canopy sube `heat`.
  void run_pulse(float minutes, float base, float heat, int cycle_min, int on_min, int first_on_min) {
    for (int i = 0; i < static_cast<int>(minutes * 2.0f); i++) {
      const float in_cycle = std::fmod(minute() - first_on_min + 10.0f * cycle_min, static_cast<float>(cycle_min));
      dehu = in_cycle < on_min ? AireDehu::ON : AireDehu::OFF;
      tick(base + (dehu == AireDehu::ON ? heat : 0.0f));
      now += 30000U;
    }
  }
};

constexpr float kLow = 1.0f, kHigh = 1.4f;

}  // namespace

TEST_CASE("aire vpd: con frío y VPD bajo no sube si el deshu ya está al máximo; lo demás, como sin la opción") {
  for (const bool care : {false, true})
    for (const float vpd : {kLow, kHigh, 1.15f})
      for (const AireDehu dehu : {AireDehu::ON, AireDehu::OFF}) {
        Sim s(config(care), 23);
        s.vpd = vpd;
        s.dehu = dehu;
        s.run(31, 25.2f);
        const bool holds = care && vpd == kLow && dehu == AireDehu::ON;
        CHECK_NEAR(s.setpoint, holds ? 23 : 24, 0.01);
        CHECK_EQ(std::string(to_string(s.ctl.why())), std::string(holds ? "vpd_bajo" : "control"));
        if (!holds) continue;
        CHECK_EQ(s.ctl.last_text(), std::string("Canopy 25,2 °C de media en 15 min contra 26 °C: VPD bajo (1,00 kPa) "
                                                "con el deshumidificador al 100 %, no sube de 23 °C."));
        // Sostenida, no repite el evento; cuando el deshu deja de estar al máximo sube como siempre.
        s.run(60, 25.2f);
        CHECK_EQ(s.events.size(), 1U);
        CHECK(s.sent.empty());
        s.dehu = AireDehu::OFF;
        s.run(30, 25.2f);
        CHECK_NEAR(s.setpoint, 24, 0.01);
        CHECK_EQ(std::string(to_string(s.ctl.why())), std::string("control"));
      }
}

TEST_CASE("aire vpd: con calor y VPD alto no baja si el deshu está apagado; lo demás, como sin la opción") {
  for (const bool care : {false, true})
    for (const float vpd : {kLow, kHigh, 1.25f})
      for (const AireDehu dehu : {AireDehu::ON, AireDehu::OFF}) {
        Sim s(config(care), 25);
        s.vpd = vpd;
        s.dehu = dehu;
        s.run(31, 26.8f);
        const bool holds = care && vpd == kHigh && dehu == AireDehu::OFF;
        CHECK_NEAR(s.setpoint, holds ? 25 : 24, 0.01);
        CHECK_EQ(std::string(to_string(s.ctl.why())), std::string(holds ? "vpd_alto" : "control"));
        if (holds)
          CHECK_EQ(s.ctl.last_text(), std::string("Canopy 26,8 °C de media en 15 min contra 26 °C: VPD alto (1,40 kPa) "
                                                  "con el deshumidificador al 0 %, no baja de 25 °C."));
      }
}

TEST_CASE("aire vpd: retiene desde el 90 % de la ventana, no antes") {
  // La revisión de los 30 min ve 29 muestras: 27 prendidas son el 93 %, 26 el 89,7 %.
  for (const int off_ticks : {2, 3}) {
    Sim s(config(true), 23);
    s.vpd = kLow;
    s.dehu = AireDehu::ON;
    s.run(20, 25.2f);
    s.dehu = AireDehu::OFF;
    s.run(off_ticks * 0.5f, 25.2f);
    s.dehu = AireDehu::ON;
    s.run(11.0f - off_ticks * 0.5f, 25.2f);
    CHECK_NEAR(s.setpoint, off_ticks == 2 ? 23 : 24, 0.01);
  }
}

TEST_CASE("aire vpd: fuera de la banda sana manda la temperatura") {
  struct Caso { float healthy_c, temp, vpd; AireDehu dehu; float before, after; };
  for (const Caso &c : {Caso{1.0f, 24.8f, kLow, AireDehu::ON, 23, 24}, Caso{1.5f, 24.8f, kLow, AireDehu::ON, 23, 23},
                        Caso{1.0f, 27.2f, kHigh, AireDehu::OFF, 25, 24}, Caso{1.5f, 27.2f, kHigh, AireDehu::OFF, 25, 25}}) {
    auto cfg = config(true);
    cfg.healthy_c = c.healthy_c;
    Sim s(cfg, c.before);
    s.vpd = c.vpd;
    s.dehu = c.dehu;
    s.run(31, c.temp);
    CHECK_NEAR(s.setpoint, c.after, 0.01);
  }
}

TEST_CASE("aire vpd: si falta el VPD, el estado del deshu o la hora real, controla como sin la opción") {
  const std::vector<std::function<void(Sim &)>> fallas = {
      [](Sim &s) { s.vpd = NAN; }, [](Sim &s) { s.dehu = AireDehu::UNKNOWN; }, [](Sim &s) { s.clock = false; }};
  for (const auto &falla : fallas) {
    Sim s(config(true), 23);
    s.vpd = kLow;
    s.dehu = AireDehu::ON;
    s.run(30, 25.2f);  // se cae justo en la revisión: 14 de los 15 min tienen dato
    falla(s);
    s.run(1, 25.2f);
    CHECK_NEAR(s.setpoint, 24, 0.01);
  }
  // Un dato que recién vuelve tampoco alcanza: pide el 60 % de la ventana.
  for (const bool sin_vpd : {true, false}) {
    Sim s(config(true), 23);
    s.vpd = sin_vpd ? NAN : kLow;
    s.dehu = sin_vpd ? AireDehu::ON : AireDehu::UNKNOWN;
    s.run(23, 25.2f);
    s.vpd = kLow;
    s.dehu = AireDehu::ON;
    s.run(8, 25.2f);
    CHECK_NEAR(s.setpoint, 24, 0.01);
  }
}

TEST_CASE("aire vpd: los minutos sin estado del deshu no cuentan como saturado") {
  Sim s(config(true), 23);
  s.vpd = kLow;
  s.dehu = AireDehu::UNKNOWN;
  s.run(19, 25.2f);
  s.dehu = AireDehu::ON;  // 12 de los 15 min de la ventana, todos prendido: no alcanza al 90 %
  s.run(12, 25.2f);
  CHECK_NEAR(s.setpoint, 24, 0.01);
}

TEST_CASE("aire vpd: lo que mide con la puerta abierta no cuenta") {
  auto cfg = config(true);
  cfg.door_settle_min = 0;
  Sim s(cfg, 23);
  s.vpd = 1.15f;  // en banda: no retiene
  s.dehu = AireDehu::ON;
  s.run(17, 25.2f);
  s.door = true;
  s.vpd = 0.3f;
  s.run(4, 25.2f);
  s.door = false;
  s.vpd = 1.15f;
  s.run(10, 25.2f);
  CHECK_NEAR(s.setpoint, 24, 0.01);
}

TEST_CASE("aire vpd: la consigna retenida se aprende como cualquier otra") {
  Sim con(config(true), 23), sin(config(false), 23);
  for (Sim *s : {&con, &sin}) {
    s->vpd = kLow;
    s->dehu = AireDehu::ON;
    s->run(61, 25.2f);  // la primera revisión que aprende es la de los 60 min (franja_settle_min + window_min)
  }
  CHECK_NEAR(con.setpoint, 23, 0.01);
  CHECK_EQ(con.ctl.learned_errors().size(), 1U);
  if (con.ctl.learned_errors().empty()) return;
  CHECK_NEAR(con.ctl.learned_errors().at(0).setpoint_c, 23, 0.01);
  CHECK_NEAR(con.ctl.learned_errors().at(0).error_c, -0.8f, 0.01);
  CHECK_NEAR(con.ctl.best(AireFranja::DAY), 23, 0.01);
  CHECK_NEAR(sin.setpoint, 25, 0.01);
}

TEST_CASE("aire vpd: el salto de franja se retiene en la banda sana, y con pausa, puerta o lejos salta igual") {
  struct Caso {
    const char *nombre;
    bool care;
    float target, temp, vpd;
    AireDehu dehu;
    bool pausa, puerta;
    float after;
    const char *why;
  };
  // De día 26 con consigna 24; el objetivo nuevo corre la consigna lo mismo que cambia.
  for (const Caso &c : {
           Caso{"baja, retiene", true, 25, 25.8f, kHigh, AireDehu::OFF, false, false, 24, "vpd_alto"},
           Caso{"baja, sin la opción", false, 25, 25.8f, kHigh, AireDehu::OFF, false, false, 23, "franja"},
           Caso{"baja, deshu prendido", true, 25, 25.8f, kHigh, AireDehu::ON, false, false, 23, "franja"},
           Caso{"baja, VPD bajo", true, 25, 25.8f, kLow, AireDehu::OFF, false, false, 23, "franja"},
           Caso{"sube, retiene", true, 27, 26.2f, kLow, AireDehu::ON, false, false, 24, "vpd_bajo"},
           Caso{"sube, sin la opción", false, 27, 26.2f, kLow, AireDehu::ON, false, false, 25, "franja"},
           Caso{"sube, deshu apagado", true, 27, 26.2f, kLow, AireDehu::OFF, false, false, 25, "franja"},
           Caso{"sube, VPD alto", true, 27, 26.2f, kHigh, AireDehu::ON, false, false, 25, "franja"},
           Caso{"lejos del objetivo nuevo", true, 28, 26, kLow, AireDehu::ON, false, false, 26, "franja"},
           Caso{"tras una pausa", true, 27, 26.2f, kLow, AireDehu::ON, true, false, 25, "franja"},
           Caso{"con la puerta abierta", true, 27, 26.2f, kLow, AireDehu::ON, false, true, 25, "franja"},
       }) {
    Sim s(config(c.care), 24);
    s.vpd = c.vpd;
    s.dehu = c.dehu;
    s.run(20, c.temp);
    if (c.pausa) s.ctl.idle(AireIdle::NO_CONTACT, s.now);
    s.door = c.puerta;
    s.franja = AireFranja::NIGHT;
    s.target = c.target;
    s.tick(c.temp);
    if (std::fabs(s.setpoint - c.after) > 0.01f) std::printf("      caso: %s\n", c.nombre);
    CHECK_NEAR(s.setpoint, c.after, 0.01);
    CHECK_EQ(std::string(to_string(s.ctl.why())), std::string(c.why));
    CHECK_EQ(s.events.size(), 1U);
  }
}

TEST_CASE("aire vpd: la retención de una franja no queda explicando la siguiente ni otro modo") {
  for (const int caso : {0, 1, 2}) {
    Sim s(config(true), 23);
    s.vpd = kLow;
    s.dehu = AireDehu::ON;
    s.run(31, 25.2f);
    CHECK(s.ctl.why() == AireWhy::VPD_LOW);
    if (caso == 0) s.franja = AireFranja::NIGHT;  // mismo objetivo: no hay salto
    if (caso == 1) s.ctl.set_config(config(false));
    if (caso == 2) {
      auto manual = config(true);
      manual.enabled = false;
      manual.mode = AireMode::MANUAL;
      s.ctl.set_config(manual);
    }
    s.tick(25.2f);
    CHECK(s.ctl.why() == AireWhy::NONE);
    CHECK(s.ctl.last_text().empty());
  }
}

TEST_CASE("aire vpd: si el deshu cicla, promedia ciclos enteros y no la punta del pulso") {
  for (const bool care : {false, true}) {
    auto cfg = config(care);
    cfg.step_min = 60;
    Sim s(cfg, 24);
    // Ciclo de 20 min con 10 prendido que suma 1,5 °C: la media real es 26,3 (en banda), pero los últimos 15 min de la
    // revisión de los 60 agarran los 10 prendidos y dan 26,5.
    s.run_pulse(61, 25.55f, 1.5f, 20, 10, 8);
    CHECK_NEAR(s.setpoint, care ? 24 : 23, 0.01);
    if (care) CHECK(s.ctl.last_text().find("Canopy 26,3 °C de media en 20 min") == 0);
  }
}

TEST_CASE("aire vpd: la ventana de ciclos no cruza la última consigna ni el cambio de franja") {
  // Ciclo de 40 min: a los 60 hay uno entero, pero la consigna o la franja cambiaron a los 30.
  for (const bool cambia_franja : {false, true}) {
    std::vector<Sim> sims{Sim(config(false), 24), Sim(config(true), 24)};
    for (auto &s : sims) {
      s.run_pulse(30, cambia_franja ? 25.9f : 25.2f, 0.0f, 40, 10, 8);
      if (cambia_franja) s.franja = AireFranja::NIGHT;
      s.run_pulse(31, 25.9f, 1.0f, 40, 10, 8);
      CHECK_EQ(s.sent.size(), cambia_franja ? 1U : 2U);
      if (!s.sent_min.empty()) CHECK_NEAR(s.sent_min.back(), 60, 0.01);
    }
    CHECK(sims[0].sent == sims[1].sent);
  }
}

TEST_CASE("aire vpd: sin ciclos del deshu la ventana es la de siempre") {
  for (const AireDehu dehu : {AireDehu::ON, AireDehu::OFF}) {
    Sim con(config(true), 24), sin(config(false), 24);
    for (Sim *s : {&con, &sin}) {
      s->dehu = dehu;
      s->run(45, 26.0f);
      s->run(16, 26.6f);
    }
    CHECK_EQ(con.sent.size(), 1U);
    CHECK(con.sent == sin.sent);
    CHECK(con.ctl.last_text() == sin.ctl.last_text());
  }
}

TEST_CASE("aire vpd: un deshu prendido que se calla un minuto y vuelve no empieza un ciclo") {
  struct Tramo { float minutos, temp; AireDehu dehu; };
  Sim con(config(true), 24), sin(config(false), 24);
  for (Sim *s : {&con, &sin}) {
    for (const Tramo &t : {Tramo{20, 26.0f, AireDehu::ON}, Tramo{1, 26.0f, AireDehu::UNKNOWN}, Tramo{24, 26.0f, AireDehu::ON},
                           Tramo{6, 26.6f, AireDehu::ON}, Tramo{1, 26.6f, AireDehu::UNKNOWN}, Tramo{9, 26.6f, AireDehu::ON}}) {
      s->dehu = t.dehu;
      s->run(t.minutos, t.temp);
    }
  }
  CHECK_EQ(con.sent.size(), 1U);
  CHECK(con.sent == sin.sent);
}

TEST_CASE("aire vpd: la vuelta de millis() no inventa ciclos ni pierde la retención") {
  const uint32_t antes = 0U - 20U * kMin;  // la vuelta cae a los 20 min; la revisión, a los 30
  Sim hold(config(true), 23);
  hold.start = hold.now = antes;
  hold.vpd = kLow;
  hold.dehu = AireDehu::ON;
  hold.run(31, 25.2f);
  CHECK(hold.now < antes);
  CHECK(hold.ctl.why() == AireWhy::VPD_LOW);
  CHECK_NEAR(hold.setpoint, 23, 0.01);

  std::vector<Sim> sims{Sim(config(false), 24), Sim(config(true), 24)};
  for (auto &s : sims) {
    s.start = s.now = antes;
    s.run_pulse(31, 25.55f, 1.5f, 20, 10, 8);
  }
  CHECK(sims[0].sent == sims[1].sent);
  CHECK(sims[0].ctl.last_text() == sims[1].ctl.last_text());
}

TEST_CASE("aire vpd: la emergencia, la fija y el tope no cambian con la opción") {
  for (const bool care : {false, true}) {
    Sim emergencia(config(care), 25);
    emergencia.vpd = kHigh;
    emergencia.run(12, 30.5f);
    CHECK_NEAR(emergencia.setpoint, 17, 0.01);
    CHECK(emergencia.ctl.emergency());

    auto cfg = config(care);
    cfg.mode = AireMode::FIXED;
    cfg.fixed_day_c = cfg.fixed_night_c = 26.0f;
    Sim fija(cfg, 23);
    fija.vpd = kLow;
    fija.dehu = AireDehu::ON;
    fija.run(31, 25.2f);
    CHECK_NEAR(fija.setpoint, 26, 0.01);
    CHECK(fija.ctl.why() == AireWhy::FIXED);

    Sim tope(config(care), 27);
    tope.vpd = kLow;
    tope.dehu = AireDehu::ON;
    tope.run(31, 25.2f);
    CHECK_NEAR(tope.setpoint, 27, 0.01);
    CHECK(tope.ctl.last_text().find("ya está en el tope") != std::string::npos);
  }
}

TEST_CASE("aire T44: con 1,1 °C por paso, ± 0,4 va y viene entre 25 y 26 y ± 0,7 queda quieto") {
  // Ningún escalón cae en ± 0,4: 25 deja el canopy 0,55 abajo y 26, 0,55 arriba. Sin hora real no hay memoria de cada
  // consigna; con ella el control se queda en una de las dos.
  struct Caso { float band_c; bool clock; size_t orders; };
  for (const Caso &c : {Caso{0.4f, false, 8}, Caso{0.7f, false, 0}, Caso{0.7f, true, 0}, Caso{0.4f, true, 2}}) {
    auto cfg = config(false);
    cfg.band_c = c.band_c;
    Sim s(cfg, 25);
    s.clock = c.clock;
    for (int i = 0; i < 4 * 120 + 2; i++) s.run(0.5f, 25.45f + 1.1f * (s.setpoint - 25.0f));
    CHECK_EQ(s.sent.size(), c.orders);
    for (size_t i = 0; i < s.sent.size(); i++) CHECK_NEAR(s.sent[i], i % 2 == 0 ? 26 : 25, 0.01);
  }
}
