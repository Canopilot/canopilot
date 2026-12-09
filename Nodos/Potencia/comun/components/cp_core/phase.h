// Fases de la sala: horario de luz y objetivos de clima de día y de noche.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "clock.h"
#include <vector>

namespace cp {

// Nombre de la sala de fábrica, que también es su id: los equipos apuntan a él. Hasta la 0.9.1 era «cuarto».
inline constexpr char kFactoryRoomId[] = "Sala";

// Hora de prendido de fábrica: la misma en todas las fases.
constexpr int32_t kDefaultLightsOnMinute = 6 * 60;

// Qué humedad fija una franja. T y HR determinan el VPD: fijar las tres sobredetermina, así que cada franja
// fija la temperatura y UNA de las dos; la otra se deriva (setpoint_rh / setpoint_vpd) y no se edita.
enum class HumidityBy : uint8_t { RH, VPD };

struct ClimateSetpoint {
  float temp_c{0.0f};
  HumidityBy by{HumidityBy::RH};
  float rh_pct{0.0f};  // el objetivo si by == RH; si no, no se usa (NaN)
  float vpd_kpa{NAN};  // el objetivo, del aire, si by == VPD; si no, no se usa (NaN)
};

ClimateSetpoint setpoint_by_rh(float temp_c, float rh_pct);
ClimateSetpoint setpoint_by_vpd(float temp_c, float vpd_kpa);
// La HR y el VPD (de aire) de la franja: el que fija, tal cual; el otro, derivado a su temperatura objetivo.
float setpoint_rh(const ClimateSetpoint &sp);
float setpoint_vpd(const ClimateSetpoint &sp);

struct RampAnchor {
  int32_t day;
  float value;
};

struct RampValue {
  std::optional<float> final;
  std::optional<RampAnchor> anchor;
};

struct ClimateRamp {
  RampValue temp;
  RampValue humidity;
};

struct Phase {
  std::string name;
  int32_t lights_on_minute{kDefaultLightsOnMinute};  // minuto del día en que prenden, [0, 1440)
  int32_t light_minutes{0};                          // minutos prendidas: 0 = apagadas, 1440 = siempre
  ClimateSetpoint day;
  ClimateSetpoint night;
  std::string started_on;  // fecha local AAAA-MM-DD, vacía = desconocida
  int light_pct{-1};       // 1-100, o -1 si la fase no fija el nivel del dimmer
  int32_t duration_days{0};  // 0 = sin duración
  std::string next;  // fase siguiente del plan; vacía = termina aquí y conserva esta fase
  ClimateRamp day_ramp;
  ClimateRamp night_ramp;
};

bool parse_phase_date(const std::string &date, int32_t &day);
std::string phase_date(int32_t day);
// Hora HH:MM estricta. Sólo escribe minute si es válida.
bool parse_phase_time(const std::string &hhmm, int32_t &minute);
// Minuto del día en que arranca la transición programada: su hora, o la de encendido de la fase nueva si no tiene.
int32_t scheduled_minute(const std::string &at, int32_t lights_on_minute);

bool phase_is_valid(const Phase &phase, bool effective_targets = false);
int32_t phase_ramp_day(const Phase &phase, const WallTime &wall);
ClimateSetpoint phase_setpoint(const Phase &phase, bool day, int32_t ramp_day);
void anchor_phase_edit(const Phase &old, Phase &next, int32_t ramp_day);
void clear_phase_anchors(Phase &phase);

// vege 18/6, flora 12/12, secado apagada; vege y flora por VPD, secado por HR. PLACEHOLDER: no es agronomía validada.
std::vector<Phase> default_phases();

// Una pasada del ciclo: la fase que estuvo activa y desde cuándo (fecha local AAAA-MM-DD, vacía = desconocida).
struct CycleEntry {
  std::string phase;
  std::string started_on;
};

// Largo máximo del nombre de una fase (bytes), el mismo que el de cualquier clave de la config.
constexpr size_t kPhaseNameMax = 64;

// Tope del historial de pasadas: al entrar la 33 se descarta la más vieja.
constexpr size_t kMaxCycleEntries = 32;

class PhaseTable {
 public:
  PhaseTable();
  bool advanced() const { return this->advanced_; }
  void set_advanced(bool advanced) { this->advanced_ = advanced; }

  bool automatic() const { return this->automatic_; }
  void set_automatic(bool automatic) { this->automatic_ = automatic; }
  bool gradient() const { return this->gradient_; }
  void set_gradient(bool gradient) { this->gradient_ = gradient; }
  // Copia de clima: nunca persiste los finales derivados del plan ni cambia luz/CO2.
  Phase climate_phase(const Phase &phase, float leaf_offset_c = 0.0f) const;
  // Nivel diario derivado del plan; independiente de las rampas manuales de clima.
  int light_pct(const Phase &phase, int32_t ramp_day) const;

  const std::vector<Phase> &phases() const { return this->phases_; }
  // Historial de pasadas, de la más vieja a la más nueva.
  const std::vector<CycleEntry> &cycle() const { return this->cycle_; }
  // Agrega una pasada al final del historial, respetando el tope.
  void add_cycle_entry(const CycleEntry &entry);
  // Reemplaza el historial entero. El llamador valida (tamaño, fechas, última = activa).
  void replace_cycle(const std::vector<CycleEntry> &entries) { this->cycle_ = entries; }
  const Phase &active() const { return this->phases_[this->active_]; }
  const Phase *find(const std::string &name) const;

  // Cambia la fase activa. false si no existe.
  bool activate(const std::string &name);
  // Edita la fase con ese nombre o la agrega. false si la fase no es válida.
  bool upsert(const Phase &phase);
  // Ubica el preset después de Flora, o al final si no hay Flora.
  void position_late_flora();
  // Borra una fase. No se puede borrar la activa ni la última.
  bool remove(const std::string &name);
  // Cambia el nombre de una fase y lo que la nombra dentro de la tabla: `next` de las otras, la transición
  // programada y las pasadas del ciclo en curso. La activa sigue activa. false si `from` no existe o `to` no sirve.
  bool rename(const std::string &from, const std::string &to);
  // Ordena la tabla según `names`, que tiene que traer cada fase una sola vez. La activa sigue activa.
  bool reorder(const std::vector<std::string> &names);
  // at vacío = sin hora: la transición arranca a la hora de encendido de la fase nueva.
  bool schedule(const std::string &name, const std::string &on, const std::string &at = "");
  void cancel_schedule() { scheduled_name_.clear(); scheduled_on_.clear(); scheduled_at_.clear(); }
  const std::string &scheduled_name() const { return scheduled_name_; }
  const std::string &scheduled_on() const { return scheduled_on_; }
  const std::string &scheduled_at() const { return scheduled_at_; }

 private:
  int index_of_(const std::string &name) const;

  std::vector<Phase> phases_;
  size_t active_{0};
  bool advanced_{false};
  bool automatic_{false};
  bool gradient_{false};
  std::string scheduled_name_;
  std::string scheduled_on_;
  std::string scheduled_at_;
  std::vector<CycleEntry> cycle_;
};

}  // namespace cp
