// Iluminación de la sala: estado de la luz (horario o sensor), alimentación de las lámparas y nivel automático del
// dimmer. Decide con lo que Room le pasa; Room reclama, despacha y manda las órdenes.
#pragma once
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "arbiter.h"
#include "clock.h"
#include "light.h"
#include "phase.h"

namespace cp {

// Espera inicial por el estado real de la alimentación antes de preparar los dimmers.
constexpr uint32_t kLightPowerObservationWaitMs = 60000;
// Corte nocturno de la alimentación: la rampa del dimmer (la de fábrica si el nodo no la mostró) y un margen.
constexpr uint32_t kLightRampDefaultS = 60;
constexpr uint32_t kLightPowerCutMarginMs = 10000;
// Hueco entre dos conexiones con el nodo de la alimentación. Se decide dentro de kPowerGapWaitMs desde la conexión
// nueva (el nodo publica su uptime cada 60 s). Para dar por seguro que no se reinició, tiene que haber arrancado
// kPowerGapBootMarginS antes del hueco: cubre el salto de reloj que se tolera, kPowerGapClockSlackS.
constexpr uint32_t kPowerGapWaitMs = 90000;
constexpr int64_t kPowerGapBootMarginS = 120;
constexpr int64_t kPowerGapClockSlackS = 60;

struct LightingSetup {
  LightMode mode{LightMode::SCHEDULE};
  LightThresholds thresholds;
  std::string sensor_key;  // modo sensor: "luz1/lux"
};

// La alimentación de las lámparas en este tick.
struct LightPowerView {
  bool listed{false};      // es una salida confirmada
  bool has_dimmer{false};  // hay al menos una luz regulable
  bool blocked{false};     // la regla de fábrica sigue habilitada: no se prepara
  bool watched{false};     // un sensor de luz en la sala vería una lámpara prendida de noche
  bool known{false};       // informó su estado
  bool on{false};
};

// Qué es una salida para la iluminación, al despacharla.
struct LightOutput {
  bool power{false};    // la alimentación
  bool dimmer{false};   // luz regulable
  bool blocked{false};  // la corta el mantenimiento: la alimentación o una salida del rol luz
  bool already_on{false};
};

// Qué agrega la alimentación al despacho de este tick.
struct LightPowerStep {
  bool dispatch_power{false};   // la alimentación entra aunque nadie la reclame
  bool dispatch_lights{false};  // el rol luz y los dimmers entran (mantenimiento)
  bool prepared{false};         // terminó «Preparando luces»: el dimmer prende en este tick
};

// Nivel automático: el de la última regla DIM o, con la luz prendida por horario, el de la fase.
struct LightLevel {
  int pct{-1};
  const char *source{nullptr};  // "regla" | "fase"
};

class Lighting {
 public:
  // Modo, umbrales y sensor. Cambiar de modo o de sensor olvida el último lux.
  void configure(const LightingSetup &setup);
  void set_schedule(const LightSchedule &schedule);
  void set_ramp_s(uint32_t ramp_s) { this->ramp_s_ = ramp_s; }
  uint32_t ramp_s() const { return this->ramp_s_; }
  void set_advance(bool known, double seconds) {
    this->advance_known_ = known;
    this->advance_s_ = seconds;
  }

  const Light &light() const { return this->light_; }
  const LightingSetup &setup() const { return this->setup_; }

  // Estado del tick, antes de las reglas. El primer tick arranca la espera de la alimentación. Un encendido o un
  // cambio de fase o de nivel de la fase pide reaplicar el nivel. `lux` sólo cuenta en modo sensor.
  LightEvent sense(const WallTime &wall, uint32_t now_ms, float lux, const Phase &active);
  // Día de la rampa de clima: por la hora en modo horario, por el último amanecer del lux en modo sensor.
  int32_t ramp_day(const Phase &phase, const WallTime &wall);

  bool blocks_on(bool already_on) const {
    return this->light_.waiting_for_time() && (this->light_.state() == LightState::OFF || !already_on);
  }

  // Alimentación, antes del despacho: adelantarla, esperar su primer reporte o preparar los dimmers.
  LightPowerStep plan_power(const LightPowerView &power, const WallTime &wall, uint32_t now_ms);
  // Ajusta lo que se le manda a una salida en el despacho. false: este tick no se le manda nada.
  bool shape(const LightOutput &output, bool pending_off, Resolution &r) const;
  // Con un OFF pedido, el ON que se había visto deja de contar: su aviso puede llegar después de «Reanudar».
  void power_sent(bool on) {
    this->power_cmd_off_ = !on;
    this->power_master_off_ = !on;
    if (!on) this->power_cut_by_node();
  }
  // La luz pide energía ahora: horario con hora, sin mantenimiento, y de día o dentro del anticipo. Es lo que adelanta la
  // alimentación y lo que deja volver a mandarla tras un reinicio de su nodo (no un ON viejo de regla, de noche).
  bool power_wanted_now(const WallTime &wall, uint32_t now_ms) const;
  // Un DIM al dimmer no sale: mantenimiento, preparando o esperando el reporte de la alimentación.
  bool dims_held() const { return this->maintenance_ || this->preparing_ || this->power_waiting_; }
  bool preparing() const { return this->preparing_; }
  // El horario lleva prendido al menos `seconds` sin interrupción hasta `wall`.
  bool lit_for(const WallTime &wall, int64_t seconds) const;

  // Mantenimiento: false si ya estaba así. Al salir pide reaplicar el nivel.
  bool set_maintenance(bool on);
  bool maintenance() const { return this->maintenance_; }
  // Un evento cualquiera del nodo de la alimentación, antes de mirar qué trae. lamps: la alimentación es «Lámparas», que
  // sin master sigue el horario; una salida común la puede apagar el respaldo por su perfil, y su hueco no se decide.
  // true: una conexión nueva con mantenimiento; olvidar lo mandado a las luces.
  bool note_power_stream(uint32_t connection, const WallTime &wall = {}, uint32_t now_ms = 0, bool lamps = true);
  // true: este OFF corta la alimentación y entra en mantenimiento. Es el que sigue a un ON de la misma conexión sin
  // pedirlo el master, o el que se encuentra al volver de un hueco que sólo se explica con un corte en el equipo.
  bool note_power_report(bool has_power, bool on);
  // Uptime del nodo de la alimentación, en segundos. true: con él, el OFF ya informado al volver del hueco es un corte.
  bool note_power_uptime(float up_s);
  // El nodo se reinició: lo que se encuentre al volver del hueco no lo hizo nadie en el equipo.
  void power_node_restarted() { this->power_gap_.open = false; }
  // Ese OFF lo hizo el nodo solo (sin master): no es un corte en el equipo, tampoco cuando se repita.
  void power_cut_by_node() {
    this->power_seen_on_ = false;
    this->power_gap_.open = false;
  }

  // Una regla DIM fija el nivel hasta que su causa se libera (release_rule_level).
  void hold_rule_level(int pct, std::string cause = {}) {
    this->rule_level_hold_ = true;
    this->rule_level_cause_ = std::move(cause);
    this->rule_level_pct_ = pct;
  }
  // Suelta el nivel de regla si su causa está en `causes`, y pide reaplicar el automático.
  void release_rule_level(const std::set<std::string> &causes) {
    if (!causes.count(this->rule_level_cause_)) return;
    this->rule_level_hold_ = false;
    this->rule_level_cause_.clear();
    this->level_reapply_ = true;
  }
  void reapply_level() { this->level_reapply_ = true; }
  bool level_due() const { return this->level_reapply_; }
  void level_done() { this->level_reapply_ = false; }
  // Un nivel manual que deja de valer pide reaplicar el automático.
  void track_manual_level(bool any);
  // `until_s`: epoch del apagado por horario que lo termina; 0 = no se sabe (luz 24 h, sin hora).
  void set_phase_override(int pct, int64_t until_s = 0);
  // Renombrar la fase activa no es cambiar de fase: no reaplica el nivel ni suelta el de una regla.
  void rename_phase(const std::string &from, const std::string &to) {
    if (this->level_phase_ == from) this->level_phase_ = to;
  }
  int phase_override() const { return this->phase_override_pct_; }
  int64_t phase_override_until() const { return this->phase_override_until_s_; }
  // Epoch del próximo apagado por horario; 0 si no hay (24 h, sin luz, modo sensor) o falta hora confiable.
  int64_t next_schedule_off(const WallTime &wall) const;
  // Nivel temporal que terminó el horario desde la última consulta; -1 = ninguno.
  int take_ended_override() { return std::exchange(this->ended_override_pct_, -1); }
  LightLevel automatic_level(const Phase &active) const;

  void show_level(const LightLevel &level) { this->shown_ = level; }
  const LightLevel &shown_level() const { return this->shown_; }

 private:
  Light light_;
  LightingSetup setup_;
  uint32_t ramp_s_{0};  // rampa luces del nodo de la luz regulable; 0 = no se sabe

  // Día de rampa
  WallTime last_ramp_wall_;
  LightState last_lux_state_{LightState::UNKNOWN};
  std::optional<int32_t> last_lux_on_day_;

  // Alimentación
  bool maintenance_{false};
  bool power_force_on_{false};
  bool power_dimmer_{false};     // hay un dimmer que preparar: si no, la alimentación es la luz
  bool power_night_off_{false};  // de noche se corta: sin sensor de luz que la vea o sin dimmer que la apague
  bool off_seen_{false};
  uint32_t off_since_ms_{0};     // desde cuándo la luz está apagada
  bool preparing_{false};
  bool power_waiting_{false};
  bool power_last_on_{false};  // último reporte de la alimentación; sobrevive al silencio
  bool boot_started_{false};
  bool boot_wait_{true};
  uint32_t boot_ms_{0};
  bool advance_known_{false};
  double advance_s_{0};
  uint32_t power_conn_{0};
  bool power_seen_on_{false};
  bool power_master_off_{false};
  bool power_cmd_off_{false};     // la última orden fue OFF: explica encontrarla apagada tras un hueco
  WallTime power_event_;          // último evento de su nodo
  uint32_t power_event_ms_{0};
  bool power_steady_{false};      // desde ese evento: hora confiable y sin saltos, y el mismo modo y horario
  // Conexión nueva tras ver prendida la alimentación «Lámparas»: si vuelve OFF, falta saber quién la apagó.
  struct PowerGap {
    bool open{false};      // sin decidir
    bool off{false};       // ya informó OFF
    uint32_t since_ms{0};  // la conexión nueva
    int64_t from{0};       // el último evento antes del hueco
    int64_t boot{0};       // cuándo arrancó el nodo, por su uptime; 0 = todavía no llegó
  };
  PowerGap power_gap_;
  void track_power_gap_(const WallTime &wall, uint32_t now_ms);
  // Pasó algo que puede explicar otro estado al volver: este hueco no se decide.
  void drop_power_gap_() {
    this->power_steady_ = false;
    this->power_gap_.open = false;
  }
  bool decide_power_gap_();

  // Nivel
  bool rule_level_hold_{false};
  std::string rule_level_cause_;
  int rule_level_pct_{-1};
  bool level_reapply_{false};
  bool manual_level_was_{false};
  std::string level_phase_;
  int level_pct_seen_{-2};
  int phase_override_pct_{-1};  // Intención temporal de la fase, -1 = usar el nivel programado.
  int64_t phase_override_until_s_{0};
  int ended_override_pct_{-1};
  void step_phase_override_(LightEvent event, const WallTime &wall);
  LightLevel shown_;
};

}  // namespace cp
