// Consigna del aire (aire_setpoint.h): un aire con termostato propio y un modelo mínimo del nodo, que aplica la
// consigna que se le manda. Cada caso pisa una regla del ensayo en sala (nunca apagar, integral lenta, franja,
// emergencia).
#include <cmath>
#include <functional>

#include "aire_setpoint.h"
#include "config_json.h"
#include "harness.h"

using namespace cp;

namespace {

constexpr uint32_t kMin = 60000U;

AireSetpointConfig base_config() {
  AireSetpointConfig c;
  c.enabled = true;
  return c;
}

// Corre el controlador cada 30 s. temp(t_min) da la media del canopy; el nodo aplica cada consigna al toque.
struct Sim {
  AireSetpoint ctl;
  uint32_t now{1000};
  float setpoint{25.0f};
  AireFranja franja{AireFranja::DAY};
  float target{27.0f};
  bool door{false};
  bool apply{true};  // el nodo acepta lo que se le manda
  int ack_lag{0};     // ticks hasta que el nodo informa la consigna nueva (en la sala, segundos)
  float pending{NAN};
  int pending_ticks{0};
  int sets{0};
  int ons{0};
  std::vector<float> sent;
  std::vector<uint32_t> sent_at;
  std::string last_text;

  explicit Sim(const AireSetpointConfig &c = base_config()) { ctl.set_config(c); }

  AireSetpointActions tick(float temp) {
    if (std::isfinite(pending) && pending_ticks-- <= 0) {
      setpoint = pending;
      pending = NAN;
    }
    AireSetpointInput in;
    in.now_ms = now;
    in.epoch_s = 1795000000LL + now / 1000;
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
    const auto out = ctl.step(in);
    if (out.set) {
      sets++;
      sent.push_back(out.value);
      sent_at.push_back(now);
      last_text = out.text;
      if (apply && ack_lag > 0) {
        pending = out.value;
        pending_ticks = ack_lag - 1;
      } else if (apply) {
        setpoint = out.value;
      }
    }
    if (out.send_on) ons++;
    return out;
  }
  // Avanza `minutes` minutos de a 30 s con la temperatura fija.
  void run(float minutes, float temp) {
    const int n = static_cast<int>(minutes * 2.0f);
    for (int i = 0; i < n; i++) {
      tick(temp);
      now += 30000U;
    }
  }
  // Planta de respuesta inmediata: cada nueva consigna cambia el canopy del siguiente tick.
  void run_plant(float minutes, float offset, int rounding = 0) {
    const int n = static_cast<int>(minutes * 2.0f);
    for (int i = 0; i < n; i++) {
      const float canopy = setpoint + offset;
      // Un ULP afuera del borde representa la precision del sensor, sin cambiar la banda configurada.
      tick(rounding == 0 ? canopy : std::nextafter(canopy, rounding < 0 ? -INFINITY : INFINITY));
      now += 30000U;
    }
  }
  void trace(const char *name) const {
    std::printf("      %s", name);
    for (size_t i = 0; i < sent.size(); i++)
      std::printf(" -> %.1f@%.1fmin", sent[i], static_cast<double>(sent_at[i] - 1000U) / kMin);
    std::printf("; final %.1f, best dia %.1f/noche %.1f\n", setpoint, ctl.best(AireFranja::DAY),
                ctl.best(AireFranja::NIGHT));
  }
};

}  // namespace

TEST_CASE("aire franja 19-11: no aprende a las 18:30 y espera una ventana limpia") {
  Sim s;
  s.now = (17 * 60 + 30) * kMin;
  s.run(30, 27);
  s.franja = AireFranja::NIGHT;
  s.target = 24;
  s.setpoint = 26;  // la del día: a las 18:00 baja en el acto 3 °C como el objetivo, a 23
  s.tick(27);
  CHECK_NEAR(s.setpoint, 23, 0.01);
  s.now += 30000U;
  s.run(29.5f, 23.48f);  // 18:00-18:30: media final con error -0,52, todavía cayendo.
  s.tick(23.48f);     // revisión de las 18:30
  CHECK(!std::isfinite(s.ctl.best(AireFranja::NIGHT)));
  for (const auto &entry : s.ctl.learned_errors()) CHECK(entry.franja != AireFranja::NIGHT);
  CHECK(!s.ctl.learning_dirty());
  CHECK_NEAR(s.ctl.window_mean(s.now), 23.48f, 0.01);  // sí sirve para controlar
  CHECK_NEAR(s.setpoint, 24, 0.01);  // el frío de más sigue corrigiéndose durante la espera
  s.run(30, 24.2f);
  s.tick(24.2f);  // 19:00: la media completa de 18:45-19:00 ya está después de la espera
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 24, 0.01);
  bool learned = false;
  for (const auto &entry : s.ctl.learned_errors()) {
    if (entry.franja != AireFranja::NIGHT) continue;
    learned = true;
    CHECK_NEAR(entry.setpoint_c, 24, 0.01);
    CHECK_NEAR(entry.error_c, 0.2f, 0.01);
  }
  CHECK(learned);
}

TEST_CASE("aire franja 19-11: con espera cero aprende a las 18:30 como antes") {
  MasterSettings settings;
  JsonDocument patch;
  CHECK(!deserializeJson(patch, R"({"aire":{"enabled":true,"franja_settle_min":0}})"));
  std::string error;
  CHECK(read_master_settings(patch.as<JsonObjectConst>(), settings, error, true));
  JsonDocument saved;
  write_master_settings(saved.to<JsonObject>(), settings, false);
  CHECK(saved["aire"]["franja_settle_min"].is<unsigned>());
  CHECK_EQ(saved["aire"]["franja_settle_min"].as<unsigned>(), 0U);
  Sim s(settings.aire);
  s.now = (17 * 60 + 30) * kMin;
  s.run(30, 27);
  s.franja = AireFranja::NIGHT;
  s.target = 24;
  s.setpoint = 26;  // la del día: a las 18:00 baja en el acto 3 °C como el objetivo, a 23
  s.tick(27);
  CHECK_NEAR(s.setpoint, 23, 0.01);
  s.now += 30000U;
  s.run(29.5f, 23.48f);
  s.tick(23.48f);
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 23, 0.01);
  CHECK_NEAR(s.setpoint, 24, 0.01);
  bool learned = false;
  for (const auto &entry : s.ctl.learned_errors()) {
    if (entry.franja != AireFranja::NIGHT) continue;
    learned = true;
    CHECK_NEAR(entry.error_c, -0.52f, 0.01);
  }
  CHECK(learned);
}

TEST_CASE("aire: aprende el vecino probado y sostiene 25 durante cuatro horas") {
  AireSetpointConfig c = base_config();
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.setpoint = 24.0f;
  // 24 -> 25 -> ensayo26 -> 25. Un ULP frio deja 26,6 apenas fuera de banda (no un objetivo nuevo).
  s.run_plant(91, 1.6f, -1);
  CHECK(s.sent.size() >= 3);
  if (s.sent.size() >= 3) {
    CHECK_NEAR(s.sent[0], 25.0f, 0.01);
    CHECK_NEAR(s.sent[1], 26.0f, 0.01);
    CHECK_NEAR(s.sent[2], 25.0f, 0.01);
  }
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  const int before_hold = s.sets;
  s.run_plant(240, 1.6f, -1);
  s.trace("inicio24, +1.6 un ULP frio, cuatro horas");
  CHECK_EQ(s.sets, before_hold);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  CHECK(s.ctl.last_text().find("con 26") != std::string::npos);
  CHECK(s.ctl.last_text().find("27,6") != std::string::npos);
}

TEST_CASE("aire: aprende aunque el nodo confirme la consigna un tick después") {
  AireSetpointConfig c = base_config();
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.ack_lag = 2;  // un tick (30 s) en el que el nodo todavía informa la consigna vieja
  s.setpoint = 24.0f;
  // En la sala el nodo informa la consigna segundos después de la orden: la revisión de los 30 min igual aprende.
  s.run_plant(91, 1.6f, -1);
  const int before_hold = s.sets;
  s.run_plant(240, 1.6f, -1);
  s.trace("ack un tick tarde, +1.6 un ULP frio");
  CHECK_EQ(s.sets, before_hold);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
}

TEST_CASE("aire: un desplazamiento sostenido reprueba el vecino del mejor conocido") {
  AireSetpointConfig c = base_config();
  c.franja_settle_min = 0;  // este ensayo necesita aprender también la consigna inicial a los 30 min
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.setpoint = 24.0f;
  s.run_plant(331, 1.6f, -1);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  const size_t before_shift = s.sent.size();
  s.run_plant(30, 2.4f, 1);  // primera revision desplazada: confirma antes de volver a ensayar.
  CHECK_EQ(s.sent.size(), before_shift);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  s.run_plant(30, 2.4f, 1);  // segunda revision consecutiva: permite ensayar la consigna vecina (24).
  CHECK_EQ(s.sent.size(), before_shift + 1);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  s.run_plant(180, 2.4f, 1);
  s.trace("inicio24, +1.6 ULP frio, luego +2.4 ULP caliente");
  bool tested_24 = false;
  for (size_t i = before_shift; i < s.sent.size(); i++)
    if (std::fabs(s.sent[i] - 24.0f) < 0.01f) tested_24 = true;
  CHECK(tested_24);
}

TEST_CASE("aire: la evidencia nueva y la guardada pesan mitad cada una por revision") {
  AireSetpointConfig c = base_config();
  c.franja_settle_min = 0;  // aísla la ponderación con el calendario de aprendizaje anterior
  c.mode = AireMode::PHASE;
  c.band_c = 2.0f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.run(31, 27.8f);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.setpoint = 26.0f;
  s.run(61, 26.7f);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 26.0f, 0.01);
  s.setpoint = 25.0f;
  s.run(31, 26.2f);  // A los 120 min la consigna externa lleva sólo 28 min: no se aprende todavía.
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 26.0f, 0.01);
  s.run(28, 26.2f);  // A los 150 min: (+0,8 - 0,8)/2 = 0, mejor que el vecino de -0,3.
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.run(30, 26.2f);  // A los 180 min: (0 - 0,8)/2 = -0,4; ahora gana el vecino de -0,3.
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 26.0f, 0.01);
  CHECK_EQ(s.sets, 0);
}

TEST_CASE("aire: una mejora vecina menor a dos decimas no justifica otra orden") {
  AireSetpointConfig c = base_config();
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.run(31, 27.5f);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  s.run(30, 27.3125f);  // vecino probado: |error|0,3125.
  s.setpoint = 25.0f;
  const int before = s.sets;
  s.run(30, 27.5f);  // |error|0,5: mejora conocida0,1875, por debajo de0,2.
  CHECK_EQ(s.sets, before);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  CHECK(s.ctl.last_text().find("vecin") != std::string::npos);
  s.trace("margen de mejora 0.1875");
}

TEST_CASE("aire: planta exacta mas1.6 desde26 conserva25 sin cambiar la banda inclusiva") {
  AireSetpointConfig c = base_config();
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.setpoint = 26.0f;
  s.run_plant(31, 1.6f);
  CHECK_EQ(s.sets, 1);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  s.run_plant(300, 1.6f);
  CHECK_EQ(s.sets, 1);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.trace("inicio26, +1.6 exacto, banda inclusiva");
}

TEST_CASE("aire: noche 23 deja canopy 24.2 y conserva su mejor sin pisar el dia") {
  AireSetpointConfig c = base_config();
  c.mode = AireMode::PHASE;
  c.band_c = 0.4f;
  c.step_max_c = 1.0f;
  Sim s(c);
  s.run(61, 27.0f);  // primera revisión con la ventana entera después de la espera de arranque
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.setpoint = 26.0f;  // la del nodo al terminar el día: baja en el acto 3 °C como el objetivo, a 23
  const int before_night = s.sets + 1;
  s.run_plant(300, 1.2f);
  CHECK_NEAR(s.sent[static_cast<size_t>(before_night - 1)], 23.0f, 0.01);
  CHECK_EQ(s.sets, before_night);
  CHECK_NEAR(s.setpoint, 23.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 23.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.setpoint = 22.0f;  // al faltar canopy vuelve solo al mejor de la franja activa.
  s.run(31, NAN);
  CHECK(s.ctl.idle_reason() == AireIdle::NO_CANOPY);
  CHECK_NEAR(s.setpoint, 23.0f, 0.01);
  s.franja = AireFranja::DAY;
  s.target = 27.0f;
  s.tick(NAN);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 23.0f, 0.01);
  s.trace("mejores por franja y sin canopy");
}

TEST_CASE("aire: Manual sigue evaluando la emergencia y la alarma") {
  AireSetpointConfig c = base_config();
  c.enabled = false;
  Sim s(c);
  s.run(120, 35.0f);
  CHECK_EQ(s.sets, 1);
  CHECK_EQ(s.ons, 2);
  CHECK(s.ctl.idle_reason() == AireIdle::NONE);
  CHECK(s.ctl.emergency());
  CHECK(s.ctl.alarm());
}

TEST_CASE("aire: reenvía ON al arrancar y cada 30 min, y en banda no toca la consigna") {
  Sim s;
  s.run(1, 27.0f);
  CHECK_EQ(s.ons, 1);
  s.run(29, 27.0f);
  CHECK_EQ(s.ons, 1);
  s.run(1, 27.0f);
  CHECK_EQ(s.ons, 2);
  s.run(60, 27.1f);
  CHECK_EQ(s.ons, 4);
  CHECK_EQ(s.sets, 0);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
}

TEST_CASE("aire: un manual o una regla que lo tiene apagado no recibe ON") {
  Sim s;
  AireSetpointInput in;
  in.now_ms = 1000;
  in.have_temp = true;
  in.temp_c = 27.0f;
  in.franja = AireFranja::DAY;
  in.target_c = 27.0f;
  in.have_setpoint = true;
  in.setpoint_c = 25.0f;
  in.can_send_on = false;
  CHECK(!s.ctl.step(in).send_on);
  in.now_ms += 31 * kMin;
  CHECK(!s.ctl.step(in).send_on);
  in.can_send_on = true;
  in.now_ms += 1000;
  CHECK(s.ctl.step(in).send_on);
}

TEST_CASE("aire: integral lenta, cada 30 min mueve 1 o 2 grados según el error") {
  Sim s;
  s.run(29.5f, 28.2f);  // media 28,2 contra 27: fuera de ±0,4
  CHECK_EQ(s.sets, 0);   // todavía no pasó el paso
  s.run(1, 28.2f);
  CHECK_EQ(s.sets, 1);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);  // error 1,2: un grado
  CHECK(s.ctl.why() == AireWhy::CONTROL);
  CHECK(s.last_text.find("28,2") != std::string::npos);
  s.run(29, 30.0f - 0.2f);  // 29,8: error 2,8, el paso se recorta a 2 (y no llega a la emergencia)
  s.run(1, 29.8f);
  CHECK_EQ(s.sets, 2);
  CHECK_NEAR(s.setpoint, 22.0f, 0.01);
  CHECK(!s.ctl.emergency());
}

TEST_CASE("aire: frío de más sube la consigna y no pasa el tope") {
  Sim s;
  s.setpoint = 25.0f;
  s.run(31, 25.0f);  // error -2
  CHECK_NEAR(s.setpoint, 27.0f, 0.01);
  s.run(31, 25.0f);
  CHECK_NEAR(s.setpoint, 27.0f, 0.01);  // tope 27
  CHECK_EQ(s.sets, 1);
  CHECK(s.ctl.last_text().find("tope") != std::string::npos);
  // Una consigna puesta a mano por encima del tope vuelve al tope.
  s.setpoint = 29.0f;
  s.tick(27.0f);
  CHECK_NEAR(s.setpoint, 27.0f, 0.01);
  CHECK(s.ctl.why() == AireWhy::LIMIT);
}

TEST_CASE("aire: la media de control no cuenta el tiempo con la puerta abierta") {
  Sim s;
  s.run(25, 27.0f);
  s.door = true;  // con la puerta abierta el canopy marca 28,5: no cuenta
  s.run(5.5f, 28.5f);
  CHECK_EQ(s.sets, 0);
  CHECK_NEAR(s.ctl.window_mean(s.now), 27.0f, 0.01);
}

TEST_CASE("aire puerta 19-11: abierta 13:33-14:12 no sube a 26 a las 14:20:07") {
  Sim s;
  s.now = (13 * 3600 + 20 * 60 + 7) * 1000U;
  s.run(13, 27);  // última revisión a las 13:20:07; consigna 25
  s.door = true;
  s.run(39, 26.1f);
  s.door = false;
  s.run(8, 26.1f);
  s.tick(26.1f);  // 14:20:07: nueve casilleros parciales cuentan como 60 % de 15 min
  CHECK_EQ(s.sets, 0);
  CHECK_NEAR(s.setpoint, 25, 0.01);
  CHECK(!std::isfinite(s.ctl.window_mean(s.now)));
  s.run(7, 26.1f);  // todo el enfriamiento tras el cierre queda excluido
  s.run(10, 27);    // ya hay datos limpios suficientes: no conserva la media fría
  CHECK_NEAR(s.setpoint, 25, 0.01);
  CHECK_NEAR(s.ctl.window_mean(s.now), 27, 0.01);
}

TEST_CASE("aire puerta: el cierre sin temperatura inicia la espera y una reapertura la renueva") {
  auto c = base_config();
  c.mode = AireMode::PHASE;
  c.step_min = 5;
  c.window_min = 2;
  Sim s(c);
  s.door = true;
  s.run(1, 27);
  s.door = false;
  s.run(1, NAN);  // el flanco se ve aunque el canopy no tenga lectura
  s.run(13, 26.1f);
  CHECK_EQ(s.sets, 0);
  CHECK(!std::isfinite(s.ctl.window_mean(s.now)));
  s.run(3, 27);  // ya pasó el plazo contado desde el cierre sin lectura
  s.tick(27);
  CHECK_NEAR(s.ctl.window_mean(s.now), 27, 0.01);
  s.door = true;
  s.run(1, 27);
  s.door = false;
  s.run(14, 26.1f);
  CHECK_EQ(s.sets, 0);
  CHECK(!std::isfinite(s.ctl.window_mean(s.now)));
}

TEST_CASE("aire: sin datos suficientes en la ventana espera, no mueve") {
  Sim s;
  s.run(25, NAN);
  s.run(6, 29.0f);  // 6 de 15 min con dato: menos del 60 %
  CHECK_EQ(s.sets, 0);
  s.run(4, 29.0f);  // ya hay 10 min: evalúa
  CHECK_EQ(s.sets, 1);
}

TEST_CASE("aire: consigna fija por franja y la mejor conocida al cambiar") {
  AireSetpointConfig c = base_config();
  c.fixed_night_c = 24.0f;
  Sim s(c);
  s.run(61, 27.2f);  // de día, con ventana limpia y en banda con 25: la mejor del día es 25
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 25.0f, 0.01);
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.tick(26.0f);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  CHECK(s.ctl.why() == AireWhy::FIXED);
  s.run(90, 26.0f);  // de noche manda la fija: el control no la mueve
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  s.setpoint = 22.0f;  // alguien la cambia en el nodo
  s.tick(24.0f);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  s.franja = AireFranja::DAY;
  s.target = 27.0f;
  s.tick(24.0f);
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  CHECK(s.ctl.why() == AireWhy::FRANJA);
}

TEST_CASE("aire: al cambiar de franja con la consigna ya puesta, el texto dice la franja nueva") {
  AireSetpointConfig c = base_config();
  c.fixed_night_c = 25.0f;
  Sim s(c);
  s.run(61, 27.2f);  // de día en banda con 25: el texto habla del canopy de día
  CHECK_NEAR(s.setpoint, 25.0f, 0.01);
  const int sets = s.sets;
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.tick(26.0f);
  CHECK_EQ(s.sets, sets);  // nada que mandar: el nodo ya está en 25
  CHECK(s.ctl.why() == AireWhy::FIXED);
  CHECK(s.ctl.last_text().rfind("Pasó a noche", 0) == 0);
}

TEST_CASE("aire: al arrancar sin mejor conocida conserva la consigna del nodo") {
  Sim s;
  s.setpoint = 23.0f;
  s.tick(27.0f);
  CHECK_EQ(s.sets, 0);
  CHECK_NEAR(s.setpoint, 23.0f, 0.01);
}

TEST_CASE("aire: al cambiar de franja sin mejor conocida corre la consigna lo que cambia el objetivo") {
  Sim s;
  s.setpoint = 27.0f;
  s.tick(27.0f);
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.tick(27.0f);
  CHECK_EQ(s.sets, 1);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  CHECK(s.ctl.why() == AireWhy::FRANJA);
}

TEST_CASE("aire: emergencia a 30 sostenidos 10 min baja a 17, reenvía ON y vuelve con un grado menos") {
  Sim s;
  s.run(31, 27.0f);  // en banda con 25
  const int ons = s.ons;
  s.run(8, 30.5f);
  CHECK(!s.ctl.emergency());  // un pico corto no alcanza
  s.run(3, 30.5f);
  CHECK(s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 17.0f, 0.01);
  CHECK_EQ(s.ons, ons + 1);
  CHECK(s.ctl.why() == AireWhy::EMERGENCY);
  // Durante la emergencia ni el control ni la franja la suben.
  s.run(40, 29.8f);
  CHECK(s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 17.0f, 0.01);
  // Si alguien la sube en el nodo, vuelve a 17.
  s.setpoint = 25.0f;
  s.tick(29.8f);
  CHECK_NEAR(s.setpoint, 17.0f, 0.01);
  // Baja de 29,5: sale con la de entrada (25) menos 1 y la anota como la mejor del día.
  s.run(12, 28.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::DAY), 24.0f, 0.01);
  CHECK(s.ctl.why() == AireWhy::EMERGENCY_EXIT);
}

TEST_CASE("aire vigia V46: la emergencia que cruza a la noche sale con la mejor de la noche y no la pisa") {
  Sim s;
  s.franja = AireFranja::NIGHT;
  s.target = 22.0f;
  s.setpoint = 21.0f;
  s.run(120, 22.0f);  // aprende 21 de noche
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 21.0f, 0.01);
  s.franja = AireFranja::DAY;
  s.target = 28.0f;
  s.tick(28.0f);
  s.setpoint = 25.0f;
  s.run(5, 28.0f);
  s.run(12, 31.0f);
  CHECK(s.ctl.emergency());
  s.franja = AireFranja::NIGHT;
  s.target = 22.0f;
  s.run(12, 27.0f);
  CHECK(!s.ctl.emergency());
  CHECK(s.ctl.why() == AireWhy::EMERGENCY_EXIT);
  CHECK_NEAR(s.setpoint, 21.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 21.0f, 0.01);
}

TEST_CASE("aire vigia V46: sin nada aprendido, la emergencia que cruza de franja corre lo que cambia el objetivo") {
  Sim s;
  s.run(5, 27.0f);
  s.run(12, 31.0f);
  CHECK(s.ctl.emergency());
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.run(12, 27.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 21.0f, 0.01);  // 25 de entrada, menos 1, menos los 3 del objetivo (27 → 24)
  CHECK(!std::isfinite(s.ctl.best(AireFranja::NIGHT)));
  CHECK(!std::isfinite(s.ctl.best(AireFranja::DAY)));
}

TEST_CASE("aire vigia V46: sin nada aprendido, al cruzar a un objetivo más alto no sale más caliente que al entrar") {
  Sim s;
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.run(5, 24.0f);
  s.run(12, 31.0f);
  CHECK(s.ctl.emergency());
  s.franja = AireFranja::DAY;
  s.target = 28.0f;
  s.run(12, 29.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
}

TEST_CASE("aire vigia V46: sin objetivo en la franja nueva, sale con un grado menos y no queda en el piso") {
  Sim s;
  s.run(5, 27.0f);
  s.run(12, 31.0f);
  s.franja = AireFranja::NIGHT;
  s.target = NAN;
  s.run(12, 27.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
}

TEST_CASE("aire vigia V46: la emergencia que salta en el mismo tick del cambio de franja cuenta como de la anterior") {
  Sim s;
  s.franja = AireFranja::NIGHT;
  s.target = 22.0f;
  s.setpoint = 21.0f;
  s.run(120, 22.0f);
  s.franja = AireFranja::DAY;
  s.target = 28.0f;
  s.tick(28.0f);
  s.setpoint = 25.0f;
  s.run(15, 28.0f);
  while (!(s.ctl.emergency_mean(s.now) >= 29.8f)) {
    s.tick(31.0f);
    s.now += 30000U;
  }
  CHECK(!s.ctl.emergency());
  s.franja = AireFranja::NIGHT;
  s.target = 22.0f;
  s.tick(60.0f);
  CHECK(s.ctl.emergency());
  s.run(14, 27.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 21.0f, 0.01);
  CHECK_NEAR(s.ctl.best(AireFranja::NIGHT), 21.0f, 0.01);
}

TEST_CASE("aire: la emergencia sale con la fija si la franja tiene una") {
  AireSetpointConfig c = base_config();
  c.fixed_night_c = 24.0f;
  Sim s(c);
  s.franja = AireFranja::NIGHT;
  s.target = 24.0f;
  s.run(5, 24.0f);
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
  s.run(11, 31.0f);
  CHECK(s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 17.0f, 0.01);
  s.run(11, 26.0f);
  CHECK(!s.ctl.emergency());
  CHECK_NEAR(s.setpoint, 24.0f, 0.01);
}

TEST_CASE("aire: emergencia con el aire reportado apagado reenvía ON cada minuto") {
  Sim s;
  s.run(11, 31.0f);
  CHECK(s.ctl.emergency());
  const int ons = s.ons;
  AireSetpointInput in;
  in.have_temp = true;
  in.temp_c = 31.0f;
  in.franja = AireFranja::DAY;
  in.target_c = 27.0f;
  in.have_setpoint = true;
  in.setpoint_c = 17.0f;
  in.observed_off = true;
  int extra = 0;
  for (int i = 0; i < 6; i++) {
    in.now_ms = s.now + static_cast<uint32_t>(i) * 30000U;
    if (s.ctl.step(in).send_on) extra++;
  }
  CHECK(s.ons == ons);
  CHECK_EQ(extra, 3);
}

TEST_CASE("aire: alarma a 32 de media y se suelta medio grado abajo") {
  Sim s;
  s.run(11, 32.5f);
  CHECK(s.ctl.alarm());
  s.run(11, 31.8f);
  CHECK(s.ctl.alarm());
  s.run(11, 31.0f);
  CHECK(!s.ctl.alarm());
}

TEST_CASE("aire: una orden que el nodo no aplicó se repite al minuto, no en cada vuelta") {
  Sim s;
  s.tick(27.0f);
  s.now += 30000U;
  s.apply = false;
  s.setpoint = 29.0f;  // fuera del tope
  s.tick(27.0f);
  CHECK_EQ(s.sets, 1);
  s.run(0.5f, 27.0f);
  s.tick(27.0f);
  CHECK_EQ(s.sets, 1);
  s.now += kMin;
  s.tick(27.0f);
  CHECK_EQ(s.sets, 2);
}

TEST_CASE("aire: nunca pide menos de 17 ni más del tope, aunque el objetivo lo pida") {
  Sim s;
  s.target = 15.0f;
  s.setpoint = 18.0f;
  s.run(200, 27.0f);
  CHECK(s.setpoint >= 17.0f - 0.01f);
  for (float v : s.sent) CHECK(v >= 17.0f - 0.01f && v <= 27.0f + 0.01f);
}
