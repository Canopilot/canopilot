// Una sala: une luz, fases, reglas, riego, controladores, árbitro y alertas en un tick de 1 s.
// Todo lo que sale hacia un equipo pasa por acá, con su causa, y queda en el DataLog.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "alerts.h"
#include "arbiter.h"
#include "co2_guard.h"
#include "co2_usage.h"
#include "controller.h"
#include "io.h"
#include "irrigation.h"
#include "irrigation_program.h"
#include "light.h"
#include "lighting.h"
#include "output_duty.h"
#include "phase.h"
#include "rules.h"
#include "signal_table.h"
#include "sensor_minutes.h"
#include "virtual_sensor.h"

namespace cp {

struct ManualCommand {
  bool on{false};
  std::string mode;
  float temp{NAN};
  float level{NAN};
  bool has_mode{false};
  // De dónde vino el manual (/state manual_by). Hoy la única fuente es POST /manual: "web".
  std::string by;
};

enum class ManualExtend { OK, NO_TIMED_MANUAL, PAUSED, TOO_LONG, GAS_LIMIT };
// CO2 encendida sólo con plazo: 0 < plazo <= kGasMaxOnMs.
constexpr uint32_t kGasMaxOnMs = 5U * 60U * 1000U;

struct ShortcutAction {
  std::string target;
  std::string action;
  int percent{0};
};

// Nivel fijo del atajo: `level`, o `on` con porcentaje (en un dimmer; en un relé `on` se prende plano).
inline bool shortcut_sets_level(const ShortcutAction &action) {
  return action.action == "level" || (action.action == "on" && action.percent != 0);
}

// Una salida vista desde la web: qué se mandó, quién manda y desde cuándo.
struct OutputView {
  std::string key;
  bool on{false};            // último estado mandado
  std::string owner;         // manual, regla, riego, controlador, respaldo, base
  std::string cause;
  uint32_t since_s{0};
  bool manual{false};
  ManualCommand manual_cmd;
  int64_t manual_remaining_ms{-1};  // -1 = no timed manual claim
  bool observed_known{false};
  bool observed_on{false};
  // Segundos que faltan para mandar el ON, si otra salida de la misma función arrancó hace menos que el
  // escalonado. 0 = no espera (también con el escalonado apagado).
  uint32_t starts_in_s{0};
};

// Origen confirmado de una lectura; la clave puede no llevar el id del equipo.
struct SensorSource {
  std::string device;
  std::string entity;
  std::string name;
};

// Sensor sin lectura: aviso tras este tiempo (Ajustes, Avisos; de fábrica 10 min).
constexpr uint32_t kDefaultSensorNoReadingMs = 10U * 60U * 1000U;
// Puerta abierta: aviso tras este tiempo (Ajustes, Avisos). De fábrica 0 = sin aviso: la puerta no hace nada que el
// dueño no pida. Falla: encendida este tiempo seguido.
constexpr uint32_t kDefaultDoorOpenMs = 0U;
// Luz en la noche: aviso si, con las luces por horario, hay luz prendida o lux de día durante la noche programada
// este tiempo seguido (Ajustes, Avisos). 0 = sin aviso.
constexpr uint32_t kDefaultLightNightMs = 10U * 60U * 1000U;
constexpr uint32_t kFaultOnMs = 60U * 1000U;
// Temperatura de la sala: aviso si algún sensor pasa del límite alto o baja del bajo (Ajustes, Avisos). Una
// instalación nueva arranca en kFactoryTempHighC/LowC (master_internal.h); una vieja y un campo ausente, en 0 = sin
// aviso. Se suelta este margen adentro del límite, sostenido este tiempo: la temperatura de la sala oscila más que el
// margen con cada ciclo de un equipo, y sin la espera un solo episodio avisa una vez por ciclo.
constexpr float kTempAlertHysteresisC = 0.5f;
constexpr uint32_t kTempAlertSettleMs = 15U * 60U * 1000U;
// Humedad alta (Ajustes, Avisos): se suelta este margen de HR adentro del límite, igual que la temperatura.
constexpr float kRhAlertHysteresisPct = 2.0f;
// Principal con respaldo: el par discrepa si difiere más que esto, sostenido este tiempo (Ajustes, Avisos). Base:
// ±0,2 °C y ±2 % HR típicos de cada SHT3x (Sensirion, 2022): dos sanos difieren hasta ~0,4 °C y ~4 % HR.
constexpr float kDefaultPairTempC = 0.6f;
constexpr float kDefaultPairRhPct = 5.0f;
constexpr uint32_t kDefaultPairSustainMs = 15U * 60U * 1000U;

struct RoomConfig {
  struct OutputSource {
    std::string device;
    std::string entity;
  };
  std::string id{kFactoryRoomId};
  LightMode light_mode{LightMode::SCHEDULE};
  LightThresholds light_thresholds;
  std::string light_sensor_key;                           // modo sensor: "luz1/lux"
  // rol -> salidas ("deshumidificador" -> {"potencia1/deshumidificador"}). En modo horario, las del rol "luz" las
  // manda el horario de la fase.
  std::map<std::string, std::vector<std::string>> roles;
  std::map<std::string, std::vector<std::string>> output_groups;  // título -> salidas Otro de la sala
  std::vector<ControllerConfig> controllers;
  // Sensores virtuales: cada tick publican `<id>/temp|rh|co2|lux` en la tabla de señales.
  std::vector<VirtualSensor> virtuals;
  std::vector<Rule> rules;
  std::set<std::string> unavailable_rules;  // catálogo inválido: tampoco habilitar desde otra regla
  IrrigationConfig irrigation;
  // Gracia de un turno del programa vencido (s); ver RoomSettings::grace_s.
  uint32_t program_grace_s{kProgramGraceS};
  // Programa de riego por zona (índice = zona-1). Vacío o caudal 0 no riega por programa.
  std::vector<ZoneProgram> programs;
  bool programs_by_phase{false};
  PhasePrograms phase_programs;
  // Todas las salidas confirmadas, incluso sin rol. Permite claves que no llevan el id del equipo.
  std::map<std::string, OutputSource> output_sources;
  std::set<std::string> unavailable_outputs;  // absent or explicitly unused; OFF remains allowed
  // Entidades light que aceptan DIM; las demás salidas del rol luz sólo aceptan apagar.
  std::set<std::string> dimmable_outputs;
  // Salidas con la tilde Regulable sacada: un DIM (regla o controlador) se manda como prender/apagar.
  std::set<std::string> on_off_lights;
  // Salidas con apagar_sin_dueno=false: observadas ON sin dueño y nunca mandadas por el master, se dejan como están.
  std::set<std::string> sin_apagado_sin_dueno;
  // Corrección por señal de sensor (EntityLink::offset), sumada a cada lectura en Room::on_sensor.
  std::map<std::string, float> sensor_offsets;
  // Offset de hoja de la sala (RoomSettings::leaf_offset_c). Ver Room::leaf_offset_now().
  float leaf_offset_c{0.0f};
  // Alimentación de las lámparas. Vacía = no hay. blocked: la regla de fábrica sigue habilitada y no se prepara.
  std::string light_power_key;
  bool light_maintenance{false};
  bool light_power_blocked{false};
  // Un sensor de luz en la sala (un <punto>/lux confirmado): con él y un dimmer, de noche la alimentación no se corta.
  bool light_power_watched{false};
  // Las lámparas, las alimente la luz (light_power_key) o la regla «Lámparas antes del día». Vacía = no hay.
  // Tras un reinicio de su nodo arrancan OFF: Room::note_node_restart.
  std::string light_lamps_key;
};

class Room {
 public:
  Room(DeviceIo *io, Notifier *notifier, DataLog *log);

  // Aplica una config nueva en caliente. Las fases no se tocan.
  // Ajustes (Avisos): tiempos en caliente de alertas, sensores sin lectura y edad de señal.
  void set_alert_timing(uint32_t repeat_ms, uint32_t device_silent_ms, uint32_t sensor_no_reading_ms,
                        uint32_t signal_max_age_ms);
  // Ajustes (Avisos): tiempo que una puerta puede quedar abierta antes de avisar.
  void set_door_open_ms(uint32_t door_open_ms) { this->door_open_ms_ = door_open_ms; }
  void set_light_night_ms(uint32_t light_night_ms) { this->light_night_ms_ = light_night_ms; }
  // Ajustes (Avisos): límites de temperatura de la sala en °C; 0 = sin ese aviso.
  void set_relative_alerts(float temp_c, float rh_pct, uint32_t co2_ppm, uint32_t sustain_ms) {
    if (temp_c != this->relative_temp_c_ || rh_pct != this->relative_rh_pct_ ||
        co2_ppm != this->relative_co2_ppm_ || sustain_ms != this->relative_sustain_ms_)
      this->relative_since_.clear();
    this->relative_temp_c_ = temp_c;
    this->relative_rh_pct_ = rh_pct;
    this->relative_co2_ppm_ = co2_ppm;
    this->relative_sustain_ms_ = sustain_ms;
  }
  void set_temp_alerts(float high_c, float low_c) { this->temp_high_c_ = high_c; this->temp_low_c_ = low_c; }
  // Ajustes (Avisos): humedad alta absoluta en % HR; 0 = sin aviso. Cambiar el límite reinicia la espera.
  void set_rh_alert(float high_pct) {
    if (high_pct != this->rh_high_pct_) this->rh_high_seen_ = false;
    this->rh_high_pct_ = high_pct;
  }
  // Altura de la lámpara y su límite en cm (0 = sin medir / sin aviso): avisa si la distancia pasa del límite.
  void set_lamp_height_alert(float cm, float max_cm) { this->lamp_cm_ = cm; this->lamp_max_cm_ = max_cm; }
  // Ajustes (Avisos): equipo a tope, en % del día local; 0 = sin aviso. Vale desde el próximo resumen.
  void set_duty_high_pct(uint32_t pct) { this->duty_high_pct_ = pct; }
  void set_lamp_drop_pct(uint32_t pct) { this->lamp_drop_pct_ = pct; }
  // Ajustes (Avisos): cuánto pueden diferir el principal y el respaldo de una fuente FIRST, y por cuánto tiempo.
  // Nombres visibles de los puntos (Estado › Más mediciones): los avisos los usan en lugar de la clave.
  void set_point_names(const std::map<std::string, std::string> &names) { this->point_names_ = names; }
  void set_point_labels(std::map<std::string, std::string> labels) { this->point_labels_ = std::move(labels); }
  const std::map<std::string, std::string> &point_labels() const { return this->point_labels_; }
  std::string point_name(const std::string &point, const std::string &key = {}) const;
  void set_pair_check(float temp_c, float rh_pct, uint32_t sustain_ms) {
    this->pair_temp_c_ = temp_c;
    this->pair_rh_pct_ = rh_pct;
    this->pair_sustain_ms_ = sustain_ms;
  }
  // Rampa luces del nodo de la luz regulable, en s (0 = no se sabe). El master la pasa en cada tick: la usan
  // los sostenidos "rampa de luces + 1 min" de las reglas.
  void set_light_ramp_s(uint32_t ramp_s) { this->lighting_.set_ramp_s(ramp_s); }
  // Anticipo de la alimentación, en segundos. known=false: no hay número (falta el ajuste, o no hay dimmer que esperar).
  void set_light_advance(bool known, double seconds) { this->lighting_.set_advance(known, seconds); }
  void set_light_maintenance(bool on);
  bool light_maintenance() const { return this->lighting_.maintenance(); }
  // connection 0 no se sigue (sondeo). Un id nuevo es reconexión: el primer OFF no es un corte, salvo
  // que note_power_uptime pruebe que nadie más pudo hacerlo.
  void note_power_stream(uint32_t connection, const WallTime &wall, uint32_t now_ms);
  // true si este OFF corta la alimentación: en la conexión que vio ON, o al volver de un hueco con el uptime ya visto.
  bool note_power_report(bool on, const WallTime &wall);
  // Uptime de su nodo. true: con él, el OFF encontrado al volver de un hueco es un corte en el equipo.
  bool note_power_uptime(float up_s);
  // El nodo se reinició (su uptime volvió para atrás) y arrancó con Lámparas OFF, aunque el master la dé por prendida.
  // wait_heartbeat: un nodo Canopilot descarta un ON antes del primer latido con hora real de este arranque
  // (note_node_heartbeat). boot_ms: cuándo arrancó; si antes alguien cortó Lámparas en el equipo, no se repone.
  void note_node_restart(const std::string &device, bool wait_heartbeat, uint32_t boot_ms, uint32_t now_ms);
  // sent_epoch: la hora que llevaba ese latido.
  void note_node_heartbeat(const std::string &device, bool real_time, int64_t sent_epoch, const WallTime &wall,
                           uint32_t now_ms);
  // Respuesta del equipo a una orden con confirm: sin un 200, el ON a Lámparas o el nivel tras el reinicio se repiten.
  void note_command_answer(const Command &command, bool ok, uint32_t now_ms);
  int light_level_pct() const { return this->lighting_.shown_level().pct; }
  const char *light_level_source() const { return this->lighting_.shown_level().source; }
  bool light_preparing() const { return this->lighting_.preparing(); }
  void set_phase_light_override(int pct, int64_t until_s = 0) { this->lighting_.set_phase_override(pct, until_s); }
  int phase_light_override() const { return this->lighting_.phase_override(); }
  int64_t phase_light_override_until() const { return this->lighting_.phase_override_until(); }
  int64_t next_light_schedule_off(const WallTime &wall) const { return this->lighting_.next_schedule_off(wall); }
  int take_ended_light_override() { return this->lighting_.take_ended_override(); }
  void configure(const RoomConfig &config);
  const RoomConfig &config() const { return this->config_; }

  // Sólo sensores vinculados a equipos confirmados; conserva plazos si el origen no cambió.
  void configure_sensors(const std::map<std::string, SensorSource> &sources, uint32_t now_ms);
  // También para un vínculo agregado automáticamente (p. ej. RSSI) antes de su primera lectura.
  void watch_sensor(const std::string &key, const SensorSource &source, uint32_t now_ms);

  PhaseTable &phases() { return this->phases_; }
  const PhaseTable &phases() const { return this->phases_; }
  // Reemplaza las fases (config guardada o editada desde la web) y re-deriva el horario de luz.
  void set_phases(const PhaseTable &phases);
  void set_phases(const PhaseTable &phases, const WallTime &wall, uint32_t now_ms);
  int32_t ramp_day(const Phase &phase, const WallTime &wall);
  std::vector<OutputView> output_views(uint32_t now_ms) const;
  // Último estado que informó el equipo de una salida; false si nunca informó.
  bool observed(const std::string &output, bool &on) const;
  const OutputDuty *output_duty(const std::string &output) const;
  OutputReport reported_state(const std::string &output, uint32_t now_ms) const;
  bool sent_command(const std::string &output, Command &command) const;
  bool command_in_grace(const std::string &output, uint32_t now_ms) const;
  bool output_sent_on(const std::string &output) const {
    const auto it = this->sent_.find(output);
    return it != this->sent_.end() && it->second;
  }
  // Una orden que mandó el master por fuera del árbitro (la consigna del aire por IR): forget_sent la olvida igual que
  // a las del árbitro (el volcado de un climate/ que reinició), y así se reenvía.
  void note_sent_outside(const std::string &output, bool on) { this->sent_[output] = on; }
  OutputReport last_reported_state(const std::string &output) const;
  OutputReport effective_command(const std::string &output) const;
  // Cambia la fase activa: el horario de luz y los objetivos cambian en el próximo tick.
  bool set_phase(const std::string &name, const WallTime &wall, uint32_t now_ms, const std::string &cause = "");
  // Renombra una fase en la tabla y en lo que corre con su nombre (programa de riego por fase, objetivos de los
  // controladores, nivel de luz). No es un cambio de fase: nada se reinicia. La config del master se reaplica aparte.
  bool rename_phase(const std::string &from, const std::string &to);

  // Entradas del mundo. Las claves y salidas son "<dispositivo>/<entidad>".
  void on_sensor(const std::string &key, float value, uint32_t now_ms);
  void on_sensor(const std::string &key, float value, uint32_t now_ms, const WallTime &wall);
  void on_device_state(const std::string &output, bool on, const WallTime &wall, uint32_t now_ms);
  void on_device_report(const std::string &output, const OutputReport &report, const WallTime &wall, uint32_t now_ms);
  void on_irrigation_pump_timer(const std::string &output, uint32_t left_ms, uint32_t now_ms);
  void on_device_seen(const std::string &device, uint32_t now_ms);
  void on_device_unknown(const std::string &output, uint32_t now_ms,
                         const char *cause = "estado desconocido");
  void on_device_unknown(const std::string &output, const WallTime &wall,
                         uint32_t now_ms, const char *cause);
  void on_sensor_unknown(const std::string &key, uint32_t now_ms);
  // Un evento del log que no nace de la sala (p. ej. lo vigente en un equipo, desde el gateway).
  void log_event(const std::string &id, const std::string &value, const std::string &cause, const WallTime &wall,
                 uint32_t now_ms) { this->log_(LogKind::EVENT, id, value, cause, wall, now_ms); }
  // El equipo pudo haber arrancado sin aplicar lo último que se le mandó (climate_ir restaura su modo
  // sin transmitir): se olvida lo mandado y el próximo tick reenvía lo vigente.
  void forget_sent(const std::string &output);

  // Control manual desde la web: gana sobre todo hasta que vence o se suelta. Para un aire por IR,
  // ir_mode ("cool" o "heat") y la consigna.
  // Devuelve el motivo si la orden no se registra, o nullptr. `wall` (opcional) es el reloj de la petición; `by`, de
  // dónde vino (ManualCommand::by).
  const char *manual(const std::string &output, bool on, uint32_t now_ms, uint32_t duration_ms = 0,
                     const std::string &ir_mode = "", float ir_temp_c = NAN, float level = NAN, bool has_mode = false,
                     const WallTime *wall = nullptr, const char *by = "web");
  ManualExtend manual_extend(const std::string &output, uint32_t now_ms, uint32_t extra_ms);
  void manual_release(const std::string &output);
  // Los manuales vigentes sin plazo, por salida.
  std::map<std::string, ManualCommand> untimed_manuals() const;
  // Un ON de luz por horario espera la hora confiable.
  bool light_order_waits_time(const std::string &output, const std::optional<WallTime> &wall) const;
  void release_reassigned_outputs(const std::set<std::string> &outputs, const std::set<std::string> &same_binding,
                                  const std::set<std::string> &causes, uint32_t now_ms);
  bool irrigate_manual(int zone, uint32_t duration_ms);
  void stop_irrigation() { this->irrigation_.stop_all(); this->stop_irrigation_test(); }  // parar y pausar cortan la prueba
  // Prueba de riego: una válvula sola (zona) o la bomba sola (sin válvula); se apaga sola al vencer.
  struct IrrigationTest {
    bool active = false;
    bool pump = false;
    int zone = 0;  // 0 si es prueba de bomba
    uint32_t start_ms = 0;
    uint32_t duration_ms = 0;
    std::string output;  // salida reclamada en el árbitro
  };
  bool start_irrigation_test(int zone, bool pump, uint32_t duration_ms, uint32_t now_ms);  // false: sin salida
  void stop_irrigation_test();
  const IrrigationTest &irrigation_test() const { return this->test_; }
  bool pause_irrigation(uint32_t now_ms) { return this->irrigation_.pause(now_ms); }
  bool resume_irrigation() { return this->irrigation_.resume(); }
  bool irrigation_controls_output(const std::string &output) const { return this->irrigation_.controls_output(output); }
  bool is_co2_output(const std::string &output) const;
  // Bomba, válvulas de zona y lo que la secuencia maneja. Un ON manual sin plazo las dejaría prendidas.
  bool is_irrigation_output(const std::string &output) const { return this->shortcut_target_("riego", output); }
  bool shortcut_targets_output(const std::string &target, const std::string &output) const {
    return this->shortcut_target_(target, output);
  }
  void block_output(const std::string &output) { this->config_.unavailable_outputs.insert(output); }
  // Vacío si el atajo se puede activar; si no, el motivo (destino sin salidas, nivel sin luz regulable).
  std::string shortcut_problem(const std::vector<ShortcutAction> &actions) const;
  // Si la sala tiene alguna salida para ese destino de atajo (co2, luz, extractor...).
  bool shortcut_target_exists(const std::string &target) const;
  // Una sola imposición temporal, superior a todos los dueños. Id vacío termina el atajo.
  // end_ms: plazo monotónico de la activación; con él, el sello de cada orden vence sin esperar al tick.
  void set_shortcut(const std::string &id, const std::string &name,
                    const std::vector<ShortcutAction> &actions, uint32_t now_ms,
                    std::optional<uint32_t> end_ms = std::nullopt);
  bool output_paused(const std::string &output) const;
  // Un compresor no prende hasta que el nodo publique su protección (el master lo calcula: Master::refresh_protection_blocks_).
  // Si el nodo no sabe proteger, el master mismo retiene el ON hasta que pasen hold_ms desde el último OFF de la salida
  // (observado o mandado). Sin dato del último OFF: prendida observada, nada; si no, cuenta desde el primer tick.
  // Un OFF nunca se retiene.
  bool output_waiting_protection(const std::string &output) const {
    return this->protection_blocks_.count(output) != 0 || this->master_holds_.count(output) != 0 ||
           this->valve_port_blocks_.count(output) != 0;
  }
  // Si la orden prende la salida (SWITCH on, DIM mayor que 0, IR en un modo que no sea off).
  static bool command_turns_on(const Command &command) {
    return command.kind == CommandKind::SWITCH ? command.on :
        (command.kind == CommandKind::DIM ? command.level_pct > 0 : command.ir_mode != "off");
  }
  // Por qué espera el ON de esta salida, o nullptr si no espera.
  const char *protection_wait_reason(const std::string &output) const;
  void set_protection_blocks(std::set<std::string> outputs);
  // Válvulas de CO2 cuyo puerto el nodo todavía no confirmó: no prenden (Master::refresh_protection_blocks_).
  void set_valve_port_blocks(std::set<std::string> outputs);
  // La salida espera que el nodo confirme su protección (no el reposo del compresor, que es pasajero).
  bool protection_pending(const std::string &output) const { return this->protection_blocks_.count(output) != 0; }
  void set_master_guard(std::set<std::string> outputs, uint32_t hold_ms, uint32_t now_ms);
  // Mínimos prendido y apagado que publica el nodo de cada salida: el ciclo fijo no planea tandas ni pausas más cortas.
  void set_equipment_minimums(std::map<std::string, CycleEquipment> minimums) {
    this->equipment_minimums_ = std::move(minimums);
  }
  // Segundos mínimos entre arranques (ON) de salidas de la misma función. 0 o ausente = sin espera.
  // Luz, CO₂ y riego no entran: se ignoran aunque vengan en el mapa.
  void set_stagger(std::map<std::string, uint32_t> seconds_by_role);
  bool output_forced_on(const std::string &output) const;
  bool command_allowed(const Command &command, const char **reason = nullptr) const;
  bool irrigation_paused() const;
  const std::map<std::string, float> &normal_levels() const { return this->normal_levels_; }
  void restore_normal_levels(const std::map<std::string, float> &levels) {
    for (const auto &entry : levels)
      if (std::isfinite(entry.second) && entry.second >= 0 && entry.second <= 100)
        this->normal_levels_[entry.first] = entry.second;
  }

  void tick(const WallTime &wall, uint32_t now_ms);

  // Texto de un aviso con sus valores: {hora} da HH:MM y {punto/variable} la lectura con coma decimal y unidad
  // (o "—" sin hora, sin dato o vencida). Lo que no es un nombre entre llaves queda como está.
  std::string expand_text(const std::string &text, const WallTime &wall, uint32_t now_ms) const;

  const Light &light() const { return this->lighting_.light(); }
  const Arbiter &arbiter() const { return this->arbiter_; }
  const Irrigation &irrigation() const { return this->irrigation_; }
  // Turnos del programa de hoy con su estado (pendiente, en cola, en curso, hecho, vencido, salteado, rechazado).
  // Vacío si la luz no es horaria o ninguna zona tiene programa prendido.
  struct ProgramShotView {
    int zone;
    uint32_t minute;
    uint32_t ms;
    std::string state;
  };
  std::vector<ProgramShotView> program_today() const;
  const std::vector<ZoneProgram> &effective_programs() const;
  // De dónde sale effective_programs: "general" (sin programas por fase), "phase" (el propio de la fase activa) o
  // "general_fallback" (por fase, pero la activa no tiene uno propio).
  const char *program_source() const;
  // Tras un reinicio: turnos del programa de hoy que ya arrancaron ({zona, minuto}, de las marcas persistidas).
  // Los muestra en «Hoy» y evita volver a pedirlos. Con luz por sensor no hay programa que restaurar.
  void restore_program_runs(const WallTime &wall, const std::vector<std::pair<int, uint32_t>> &started);
  void restore_manual_floor(uint32_t uid) { this->irrigation_.restore_manual_floor(uid); }
  // Por qué el programa no riega, si corresponde ("" si no hay nada que decir).
  std::string program_note() const;
  void forget_signal(const std::string &key) { this->signals_.erase(key); this->sensor_minutes_.erase(key); }
  const SignalTable &signals() const { return this->signals_; }
  bool received_sensor(const std::string &key) const { return this->sensor_minutes_.contains(key); }
  bool last_sensor_reading(const std::string &key, float &value, uint32_t &at_ms) const {
    return this->sensor_minutes_.last_valid(key, value, at_ms);
  }
  // Un binario (puerta, falla) publica sólo al cambiar: su último valor sigue vigente mientras su equipo hable y no
  // haya llegado un unknown.
  bool binary_current(const std::string &key, uint32_t now_ms) const {
    const auto sensor = this->sensors_.find(key);
    return sensor != this->sensors_.end() && sensor->second.binary && !sensor->second.unknown &&
           !this->alerts_.device_silent(sensor->second.source.device, now_ms);
  }
  RulesEngine &rules() { return this->rules_; }
  std::vector<Controller> &controllers() { return this->controllers_; }
  const std::vector<ControllerStep> &controller_steps() const { return this->steps_; }
  // Las salidas que un ambiente toma de verdad, por cada rol de sus salidas y en ese orden: las del rol que deja su
  // `keys`, sin el aire del módulo. Las mismas que reclama cada paso (takes_output_); /state las publica en `takes`.
  std::vector<std::pair<std::string, std::vector<std::string>>> outputs_taken(const ControllerConfig &cc) const;
  // El offset de hoja con el que se decide ahora: el de la sala con las luces prendidas (el estado de luz de la sala:
  // el horario de la fase o el sensor de luz); a oscuras o sin saber, 0 = VPD del aire.
  float leaf_offset_now() const {
    return this->light().state() == LightState::ON ? this->config_.leaf_offset_c : 0.0f;
  }
  // Minutos de hoy con la hoja mojada (VPD de hoja <= 0) del primer controlador VPD habilitado. 0 sin VPD.
  uint32_t leaf_wet_min() const { return this->leaf_wet_min_; }
  Alerts &alerts() { return this->alerts_; }
  const Alerts &alerts() const { return this->alerts_; }
  // Qué vigila cada aviso de la sala ahora (GET /alerts, watch): on = configurado y con lectura vigente,
  // no_source = configurado sin nada que leer, off = apagado en Ajustes, unavailable = configurado pero no se puede
  // evaluar ahora (reason: no_clock, light_mode o no_night). Lo deciden los mismos helpers que evalúan.
  struct AlertWatch {
    const char *id;
    const char *state;
    const char *reason{nullptr};
  };
  std::vector<AlertWatch> alert_watch(const WallTime &wall, uint32_t now_ms) const;
  // Controles que intervienen sobre salidas: la guardia de CO2 (co2_guard) y el corte por puerta (door_cut). Se listan
  // si hay gas que cuidar (el corte, además, si tiene minutos o sensor de puerta). armed: configurado y con lectura
  // vigente. outputs: las salidas de gas sobre las que actúa. La última acción (bloqueó o soltó, y por qué) es la de
  // este arranque: vive en RAM y no sobrevive a un reinicio.
  struct Intervention {
    const char *id;
    bool armed;
    std::vector<std::string> outputs;
    bool has_last;
    bool last_blocked;
    std::string last_cause;  // to_string(Co2Block): alto, sube_cerrada, congelado, erratico, puerta, puerta_sin_lectura
    uint32_t last_ms;
  };
  std::vector<Intervention> interventions(uint32_t now_ms) const;

  // Guardián del CO2 (co2_guard.h): bloquea el gas mientras dure una falla y lo suelta solo.
  const Co2Guard &co2_guard() const { return this->co2_guard_; }
  // Cuenta del gas (co2_usage.h): segundos de válvula por día y del tubo. La guarda el master.
  Co2Usage &co2_usage() { return this->co2_usage_; }
  const Co2Usage &co2_usage() const { return this->co2_usage_; }
  // Alguna puerta (rol puerta) está abierta ahora.
  bool door_open(uint32_t now_ms) const { return this->co2_door_open_ms_(now_ms) > 0; }
  // Salida que maneja el módulo Aire ("" = ninguna): ningún ambiente la prende ni la apaga. El master la fija cada paso.
  void set_aire_modulo(const std::string &key) { this->aire_modulo_ = key; }
  const std::string &aire_modulo() const { return this->aire_modulo_; }
  void set_co2_rise_ppm_min(float ppm_min);
  void set_co2_max_ppm(float max_ppm);  // recortado a kCo2HardMaxPpm
  void set_co2_door_min_ms(uint32_t ms);  // puerta abierta este tiempo corta el gas; 0 = nunca
  // La lectura de CO2 con la que se decide el gas, esté o no el ambiente de CO2 habilitado y con objetivo: la fuente
  // del primer ambiente de CO2 o, sin ambiente de CO2, la más alta de los sensores <punto>/co2. false = sin lectura.
  bool co2_reading(uint32_t now_ms, float &ppm) const;
  // Por qué la lectura no deja abrir el gas ("" = la deja): sin sensor de CO2, sin lectura o en el tope.
  std::string co2_reading_block(uint32_t now_ms) const;

 private:
  void cancel_changed_program_(const std::string &previous);
  std::string program_selection_() const;
  // Lo que un paso del tick le deja a los siguientes.
  struct TickPlan {
    bool irrigation_stop_requested{false};  // el riego pasó a esperar el apagado de su bomba en este tick
    bool waiting_for_pump{false};           // la corrida espera el OFF de su bomba (y no es de CO2)
    bool recovery_ready{false};             // la bomba confirmó su OFF o venció su plazo: las válvulas en espera cierran
    std::map<std::string, std::set<std::string>> no_data_holds;  // salida -> controladores sin dato que la sostienen
  };
  // Una salida en el despacho: lo que resolvieron los pasos de despachar para ella.
  struct Dispatch {
    Resolution r;
    LightOutput light;
    bool hand_dim{false};
    bool from_shortcut{false};
    bool reopen{false};
    Command cmd;
  };
  // El tick, en este orden: begin_tick_, hold_fan_base_, sense_light_, run_rules_, run_program_, step_irrigation_,
  // claim_light_schedule_, step_controllers_, step_co2_guard_, settle_arbiter_, dispatch_ y los avisos.
  void begin_tick_(const WallTime &wall, uint32_t now_ms);
  void hold_fan_base_(uint32_t now_ms);
  void run_rules_(LightEvent event, const WallTime &wall, uint32_t now_ms);
  void step_irrigation_(const WallTime &wall, uint32_t now_ms, TickPlan &plan);
  void adopt_open_valves_(uint32_t now_ms);
  void release_stop_claim_(uint32_t now_ms);
  void request_valve_stop_();
  void advance_irrigation_(const WallTime &wall, uint32_t now_ms, bool was_pump_stopped, bool was_valve_open,
                           TickPlan &plan);
  void alert_queue_aborted_(size_t zones, uint32_t now_ms);
  void check_irrigation_alerts_(uint32_t now_ms, const TickPlan &plan);
  void step_controllers_(const WallTime &wall, uint32_t now_ms, int32_t climate_day, TickPlan &plan);
  void step_controller_(size_t i, size_t leaf_idx, int32_t climate_day, const WallTime &wall, uint32_t now_ms,
                        TickPlan &plan);
  void settle_arbiter_(uint32_t now_ms, TickPlan &plan);
  void close_stray_valves_(uint32_t now_ms);
  void settle_recovery_(uint32_t now_ms, TickPlan &plan);
  void clear_confirmed_closures_(uint32_t now_ms);
  void dispatch_(const WallTime &wall, uint32_t now_ms, TickPlan &plan);
  std::vector<std::string> dispatch_order_(const TickPlan &plan);
  bool resolve_output_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                       uint32_t now_ms);
  bool build_command_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                      uint32_t now_ms);
  void deliver_command_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                        uint32_t now_ms);
  void observe_pump_flow_(uint32_t now_ms);
  void alert_long_manual_(uint32_t now_ms);
  // configure, en el orden en que corre.
  void drop_reassigned_outputs_(const RoomConfig &config);
  void drop_removed_virtuals_(const RoomConfig &config);
  void release_removed_fans_(const std::vector<std::string> &old_fans);
  void rebuild_controllers_(const RoomConfig &config, bool same_measurement);
  // El ambiente `cc` toma la salida `out` de `role`: su `keys` la deja (toma_salida) y no es el aire del módulo.
  bool takes_output_(const ControllerConfig &cc, const std::string &role, const std::string &out) const;
  // Una acción de regla por tipo.
  void run_actions_(const Rule &rule, const WallTime &wall, uint32_t now_ms);
  void run_group_action_(const Rule &rule, const Action &a, const WallTime &wall, uint32_t now_ms);
  void run_switch_action_(const Action &a, const std::string &cause, uint32_t seq, const WallTime &wall,
                          uint32_t now_ms);
  void run_set_target_action_(const Action &a, const std::string &cause, const WallTime &wall, uint32_t now_ms);
  void run_dim_action_(const Rule &rule, const Action &a, const std::string &cause, uint32_t seq,
                       const WallTime &wall, uint32_t now_ms);
  void run_ir_action_(const Rule &rule, const Action &a, const std::string &cause, uint32_t seq,
                      const WallTime &wall, uint32_t now_ms);
  void run_notify_action_(const Action &a, const std::string &cause, const WallTime &wall, uint32_t now_ms);
  void flush_direct_(uint32_t before_seq, const WallTime &wall, uint32_t now_ms);
  bool manual_blocks_(const Rule &rule, const std::string &output, const WallTime &wall, uint32_t now_ms);
  bool send_(const Command &command, const WallTime &wall, uint32_t now_ms);
  void refresh_master_holds_(uint32_t now_ms);
  void stagger_begin_tick_();
  // true: este ON espera. Deja el cupo del rol para la próxima salida del mismo tick.
  bool stagger_on_deferred_(const std::string &out, uint32_t now_ms, uint32_t &left_ms);
  void stagger_note_on_(const std::string &out, uint32_t now_ms);
  void forget_finished_protection_notes_();
  void note_sent_(const Command &command, uint32_t now_ms);
  void log_(LogKind kind, const std::string &id, const std::string &value, const std::string &cause,
            const WallTime &wall, uint32_t now_ms);
  bool output_on_(const std::string &output) const;
  bool valve_sent_open_(uint32_t now_ms) const;
  Controller *controller_(const std::string &id);
  std::string output_device_(const std::string &output) const;
  void advance_duty_(const std::string &output, OutputDuty &duty, const WallTime &wall, uint32_t now_ms);
  void update_duty_(const std::string &output, OutputDuty &duty, const WallTime &wall, uint32_t now_ms);
  DutyTimeContext duty_context_(const WallTime &wall) const;
  void publish_virtuals_(uint32_t now_ms);
  void check_readings_(const WallTime &wall, uint32_t now_ms);
  void check_binary_(uint32_t now_ms);
  void check_pairs_(const WallTime &wall, uint32_t now_ms);
  void check_temp_(const WallTime &wall, uint32_t now_ms);
  void check_rh_(const WallTime &wall, uint32_t now_ms);
  void check_lamp_height_(uint32_t now_ms);
  void check_light_night_(const WallTime &wall, uint32_t now_ms);
  void check_lamp_drop_(uint32_t now_ms);
  void lamp_drop_reset_(uint32_t now_ms);
  // Sensores de luz con lectura vigente y no pausados: los que miran «Lámpara caída».
  size_t lamp_sensors_(uint32_t now_ms, std::map<std::string, float> &out, bool &stale) const;
  void check_duty_high_(const WallTime &wall, uint32_t now_ms);
  void check_lamps_restart_(const WallTime &wall, uint32_t now_ms);
  void check_light_off_(const WallTime &wall, uint32_t now_ms);
  // Salidas que vigila el aviso «a tope», con su rol.
  std::vector<std::pair<std::string, std::string>> duty_high_outputs_() const;
  // Fuentes de los avisos, compartidas por el evaluador y alert_watch: así «tiene lectura» se decide en un lugar.
  void temp_extremes_(uint32_t now_ms, float &hottest, std::string &hot_key, float &coldest, std::string &cold_key) const;
  bool rh_alert_reading_(uint32_t now_ms, float &value, std::string &control_id) const;
  bool light_night_enabled_(const WallTime &wall) const;
  // Recorre salidas de luz y luxómetros no pausados: seen = qué se ve prendido; relay = lo visto es una salida que
  // informa prendida (no luz medida); unknown = alguna fuente sin dato fresco. Devuelve si alguna tiene dato fresco.
  bool light_night_scan_(uint32_t now_ms, std::string &seen, bool &relay, bool &unknown) const;
  void roll_leaf_wet_(const WallTime &wall);
  void count_leaf_wet_(const WallTime &wall, float raw_vpd);
  LightState effective_light_(uint32_t now_ms) const;
  bool exhaust_safe_(uint32_t now_ms) const;
  bool restricted_on_(const std::string &output) const;
  bool observed_fresh_(const std::string &output, uint32_t now_ms, bool &on) const;
  bool gas_safe_(const std::string &output, uint32_t now_ms) const;
  bool output_has_role_(const std::string &output, const std::string &role) const;
  bool co2_controller_raises_(const ControllerConfig &controller, const std::string &output) const;
  // Tope de hardware (s) de un ON a una bomba, válvula de zona o válvula de CO2: lo que le queda a quien la
  // tiene prendida, redondeado para arriba, más un margen. 0 = sin tope (salida de otro rol, o sin duración).
  uint32_t hardware_max_s_(const std::string &output, const Resolution &r, uint32_t now_ms) const;
  std::optional<uint32_t> pump_timer_left_ms_(const std::string &output, uint32_t now_ms) const;
  uint32_t recovery_wait_left_ms_(uint32_t now_ms) const;  // requiere irrigation_recovery_
  // La clave es de un sensor que el guardián sigue: la fuente del primer ambiente de CO2 ("gas/co2") o, sin ambiente
  // de CO2, cualquier <punto>/co2.
  bool co2_source_key_(const std::string &key) const;
  // Hay a quién proteger: una salida de gas o un ambiente de CO2.
  bool co2_guarded_() const;
  const char *light_night_blocker_(const WallTime &wall) const;
  uint32_t co2_door_open_ms_(uint32_t now_ms) const;  // lo que lleva abierta la puerta más tiempo; 0 = cerrada
  // La primera puerta sin lectura vigente (equipo callado, unknown o nunca informó); "" = todas informan.
  std::string co2_door_unknown_(uint32_t now_ms) const { return this->binary_unknown_("puerta", now_ms); }
  // Primer sensor del rol (puerta, falla) sin lectura: nunca informó, está en unknown o su equipo se calló. "" = todos leen.
  std::string binary_unknown_(const char *role, uint32_t now_ms) const;
  void step_co2_guard_(const WallTime &wall, uint32_t now_ms);
  bool shortcut_target_(const std::string &target, const std::string &output) const;
  std::set<std::string> shortcut_outputs_() const;
  const ShortcutAction *shortcut_action_(const std::string &output) const;
  // Texto para el CSV y la vista; el reconocimiento de lo que es del atajo va por el sello de Command::shortcut.
  std::string shortcut_cause_() const { return "atajo:" + (this->shortcut_ ? this->shortcut_->id : std::string()); }
  bool shortcut_light_on_(const std::string &output) const;
  void apply_shortcut_levels_(const WallTime &wall, uint32_t now_ms);
  // Iluminación en el tick, en este orden: sense_light_ (estado, antes de las reglas), claim_light_schedule_
  // (reclamo del horario, antes de controladores y gas), plan_light_power_ y light_output_ (alimentación y
  // forma de cada orden en el despacho) y apply_light_levels_ (niveles del dimmer, después del despacho).
  LightEvent sense_light_(const WallTime &wall, uint32_t now_ms);
  void claim_light_schedule_(uint32_t now_ms);
  void plan_light_power_(const WallTime &wall, uint32_t now_ms, std::vector<std::string> &order);
  LightOutput light_output_(const std::string &output) const;
  void apply_light_levels_(const WallTime &wall, uint32_t now_ms);
  bool light_blocked_(const std::string &output) const;
  void forget_light_sent_();
  void release_light_off_manual_();
  void send_manual_levels_(const WallTime &wall, uint32_t now_ms);
  void track_manual_level_();
  void apply_phase_level_(const WallTime &wall, uint32_t now_ms);
  void publish_light_level_();
  LightLevel automatic_light_level_();
  int phase_light_pct_seen_{-2};
  void mark_sensor_program_(const WallTime &wall, uint32_t now_ms);
  // Pide los turnos del programa que ya vencieron y no se pidieron; ver room.cpp.
  void run_program_(const WallTime &wall, uint32_t now_ms);
  std::string program_zone_state_(int zone) const;  // "en curso", "en cola" o "" si la zona está libre

  DeviceIo *io_;
  DataLog *log_sink_;
  RoomConfig config_;
  PhaseTable phases_;
  Lighting lighting_;
  SignalTable signals_;
  SensorMinutes sensor_minutes_;
  WallTime telemetry_wall_;
  uint32_t telemetry_ms_{0};
  WallTime reception_wall_(uint32_t now_ms) const;
  RulesEngine rules_;
  Irrigation irrigation_{IrrigationConfig{}};
  IrrigationTest test_;
  // Programa de riego: turno (slot) -> "pedido" | "salteado" | "rechazado", del día program_day_.
  std::map<std::string, std::string> program_state_;
  int32_t program_day_{INT32_MIN};
  int32_t journal_day_{INT32_MIN};  // día del journal de corridas de riego (Irrigation::runs)
  Arbiter arbiter_;
  Alerts alerts_;
  uint32_t sensor_no_reading_ms_{kDefaultSensorNoReadingMs};
  uint32_t signal_max_age_ms_{kDefaultSignalMaxAgeMs};
  struct SensorWatch {
    SensorSource source;
    uint32_t since_ms;  // último finito, o inicio de vigilancia si nunca hubo uno
    bool overdue;      // latcheado hasta un finito: millis no revive una lectura ausente
    bool binary;       // publica sólo al cambiar: su silencio no es falla, sólo un unknown sostenido
    bool unknown;      // binario: el último valor fue unknown (sin dato)
    uint32_t unknown_since_ms;  // inicio del unknown que sigue
  };
  std::map<std::string, SensorWatch> sensors_;
  uint32_t door_open_ms_{kDefaultDoorOpenMs};
  uint32_t light_night_ms_{kDefaultLightNightMs};
  bool light_night_seen_{false};     // hay luz en la noche programada
  uint32_t light_night_since_ms_{0};  // inicio ajustado para excluir los intervalos sin dato fresco
  bool light_night_unknown_{false};
  uint32_t light_night_unknown_since_ms_{0};
  struct RelativeWatch { uint32_t since_ms; float target; };
  float relative_temp_c_{5.0f};
  float relative_rh_pct_{15.0f};
  uint32_t relative_co2_ppm_{500};
  uint32_t relative_sustain_ms_{15U * 60000U};
  std::map<std::string, RelativeWatch> relative_since_;
  void check_relative_(const WallTime &wall, uint32_t now_ms);
  // Nombre visible del ambiente en los avisos: el propio o, sin nombre, la variable (con número si se repite). Nunca el id.
  std::string controller_label_(const ControllerConfig &cc) const;
  float temp_high_c_{0.0f};
  float temp_low_c_{0.0f};
  // Aviso de temperatura abierto: desde cuándo está sin cortes del lado bueno (kTempAlertSettleMs lo cierra).
  struct TempSettle {
    bool on{false};
    uint32_t since_ms{0};
  };
  TempSettle temp_high_settle_, temp_low_settle_;
  float rh_high_pct_{0.0f};
  float lamp_cm_{0.0f};
  float lamp_max_cm_{0.0f};
  bool rh_high_seen_{false};
  uint32_t duty_high_pct_{0};
  // Lámpara caída: por sensor, la mediana de lo normal (hasta 30 muestras de 1 min) y desde cuándo está por debajo.
  struct LampSensor {
    std::vector<float> normal;
    bool below{false};
    uint32_t below_since_ms{0};
  };
  uint32_t lamp_drop_pct_{0};
  std::map<std::string, LampSensor> lamp_sensors_state_;
  std::string lamp_signature_;
  bool lamp_regime_{false};
  uint32_t lamp_regime_since_ms_{0};
  uint32_t lamp_sample_ms_{0};
  bool lamp_sampled_{false};
  int32_t duty_high_day_{0};  // día local del último resumen «a tope»
  bool duty_high_day_known_{false};
  uint32_t rh_high_since_ms_{0};
  float pair_temp_c_{kDefaultPairTempC};
  float pair_rh_pct_{kDefaultPairRhPct};
  uint32_t pair_sustain_ms_{kDefaultPairSustainMs};
  std::map<std::string, std::string> point_names_;
  std::map<std::string, std::string> point_labels_;
  std::map<std::string, uint32_t> pair_since_;  // "discrepan:a|b" -> desde cuándo difieren de más
  // Puerta y falla (roles de binary_sensor). Cada apertura o encendido es una clave nueva (seq), así no se
  // deduplica contra el anterior. alerted: ya salió su aviso, una vez por apertura.
  struct BinaryWatch {
    std::string role;
    bool on{false};
    uint32_t on_since_ms{0};
    uint32_t seq{0};
    bool alerted{false};
    bool unknown{false};  // el último estado que llegó es unknown: no se sabe si está prendido
  };
  std::map<std::string, BinaryWatch> binary_watch_;
  std::vector<Controller> controllers_;
  std::vector<size_t> virtual_order_;  // índices de config_.virtuals, cada uno después de los que usa
  std::vector<ControllerStep> steps_;
  Co2Guard co2_guard_;
  Co2Usage co2_usage_;
  uint8_t co2_prev_blocks_{0};  // bloqueos del tick anterior: para anotar y avisar los cambios
  bool door_first_wait_{true};  // desde el arranque, la puerta todavía no dio su primera lectura
  // Última acción de cada control (interventions): la anota step_co2_guard_ en el mismo cambio que va al registro.
  struct GuardAction {
    bool set{false};
    bool blocked{false};
    std::string cause;
    uint32_t at_ms{0};
  };
  GuardAction co2_guard_last_, door_cut_last_;
  // Hoja mojada del día (RAM): se pierde al reiniciar; cambia con el día de pared.
  uint32_t leaf_wet_min_{0};
  int32_t leaf_wet_day_{-1};
  int32_t leaf_wet_minute_{-1};
  std::map<std::string, bool> observed_;  // estado real informado por cada salida
  std::map<std::string, uint32_t> observed_at_ms_;
  struct OutputStatus {
    std::string hint;
    OutputReport reported;
    Command command;
    OutputReport expected;
    bool has_command{false};
    uint32_t command_at_ms{0};
    struct PumpTimer { uint32_t since_ms{0}; uint32_t duration_ms{0}; };
    std::optional<PumpTimer> pump_timer;
  };
  struct IrrigationRecovery { uint32_t since_ms{0}; std::set<std::string> valves; };
  std::optional<IrrigationRecovery> irrigation_recovery_;
  // El OFF a mano de la válvula del riego que bombea, ya convertido en pedido de parada: se suelta al ver la válvula cerrada.
  struct StopClaim { std::string valve; uint32_t since_ms{0}; };
  std::optional<StopClaim> stop_claim_;
  std::set<std::string> pending_off_;
  std::set<std::string> close_deferred_noted_;  // OFF de válvula ya anotado en la espera de bomba en curso
  std::map<std::string, OutputDuty> duties_;
  std::map<std::string, bool> sent_;      // último estado mandado a cada salida
  std::map<std::string, std::string> sent_cause_;
  // Reafirmación: si el equipo informa otro estado que el mandado (reinició, lo tocaron) por más de
  // 5 s, se vuelve a mandar, como mucho una vez cada 30 s.
  std::map<std::string, uint32_t> mismatch_since_ms_;
  std::map<std::string, uint32_t> last_resend_ms_;
  std::set<std::string> one_shot_;        // salidas con orden puntual en este tick
  // Reinicio del nodo de las lámparas: un ON vuelve a salir aunque sent_ diga ON (READY), espera la respuesta del equipo
  // (SENT); con un 200 ya no se repite (DELIVERED: un corte en el equipo queda). Al verlas prendidas vuelve a salir el
  // nivel, también con respuesta (LEVEL). lamps_restart_ms_: el reinicio; _step_ms_: el último cambio de estado;
  // _sent_ms_: el último ON (0 = ninguno); _try_: el número del último intento. En LEVEL: _level_pending_, los DIM del
  // último intento sin respuesta; pasados _wait_ms_ desde _step_ms_ sin todos los 200, el nivel vuelve a salir.
  // _fails_: intentos seguidos sin 200 (alargan la espera). lamps_cut_ms_: cuándo se vio Lámparas pasar de ON a OFF con
  // el master mandando ON (un corte en el equipo); 0 = ninguno desde la última orden o el último ON visto.
  enum class LampsRestart : uint8_t { NONE, WAITING_HEARTBEAT, READY, SENT, DELIVERED, LEVEL };
  LampsRestart lamps_restart_{LampsRestart::NONE};
  uint32_t lamps_restart_ms_{0};
  uint32_t lamps_restart_step_ms_{0};
  uint32_t lamps_restart_sent_ms_{0};
  uint32_t lamps_restart_try_{0};
  uint32_t lamps_restart_wait_ms_{0};
  uint32_t lamps_level_pending_{0};
  uint32_t lamps_restart_fails_{0};
  uint32_t lamps_cut_ms_{0};
  uint32_t lamps_retry_wait_ms_() const;
  std::optional<uint32_t> light_off_ms_;  // desde cuándo falta la alimentación en horario de luz sin que nadie lo pidiera
  // Latidos que cada nodo contestó, en hora real: con el master trabado, los eventos llegan con el now_ms del último
  // tick y el hueco no se vería. gap_*: el último hueco de kNodeAloneS o más, desde el último latido hasta que volvió.
  struct NodeContact {
    int64_t ok_epoch{0};
    int64_t gap_from{0};
    int64_t gap_end{0};
  };
  std::map<std::string, NodeContact> node_contact_;
  // Un nodo sin latido (backup_after, de fábrica 180 s) apaga solo sus luces fuera del horario. Con un hueco así, un OFF
  // de `output` no lo hizo nadie en el equipo; si el horario estuvo prendido todo el hueco, el nodo las conserva: sí.
  bool node_cut_itself_(const std::string &output, const WallTime &wall) const;
  uint32_t next_lamps_try_() { return ++this->lamps_restart_try_ == 0 ? ++this->lamps_restart_try_ : this->lamps_restart_try_; }
  bool lamps_restart_node_(const std::string &device) const;
  // Orden de las acciones de las reglas en este tick: los switch salen según su posición y los DIM/IR se intercalan.
  uint32_t action_seq_{0};
  std::map<std::string, uint32_t> switch_seq_;
  std::vector<std::pair<uint32_t, Command>> direct_;
  // Lo que un controlador le agrega a su orden por si la salida es un aire por IR: salida -> reclamante.
  struct ControllerHint {
    std::string ir_mode;
    float ir_temp_c{NAN};
  };
  std::map<std::string, std::map<std::string, ControllerHint>> controller_hints_;
  std::string aire_modulo_;
  std::map<std::string, OutputStatus> output_status_;  // modo y objetivo con que se prendió cada salida
  std::map<std::string, ManualCommand> manual_hints_;
  std::shared_ptr<ShortcutRun> shortcut_;  // activación vigente; null sin atajo
  std::string shortcut_name_;
  std::vector<ShortcutAction> shortcut_actions_;
  std::map<std::string, float> normal_levels_;
  std::set<std::string> protection_blocks_;
  std::set<std::string> valve_port_blocks_;
  std::set<std::string> protection_noted_;  // salidas con una orden de ON retenida por protección ya anotada en el log
  std::map<std::string, CycleEquipment> equipment_minimums_;  // salida -> mínimos publicados; sin la clave = sin dato
  std::set<std::string> master_guard_;      // compresores sin guarda en el nodo y con la protección puesta
  std::set<std::string> master_holds_;      // los de arriba con el ON retenido ahora
  std::map<std::string, uint32_t> off_since_;  // último OFF de cada salida, mientras falte menos de master_hold_ms_
  std::map<std::string, uint32_t> stagger_s_;       // rol -> segundos entre arranques; sin la clave = 0
  std::map<std::string, uint32_t> stagger_on_at_;   // salida -> millis del último ON mandado
  std::map<std::string, uint32_t> stagger_left_ms_; // la que espera, en este tick
  std::map<std::string, uint32_t> stagger_cursor_;  // rol -> último cupo tomado en este tick
  uint32_t master_hold_ms_{0};
  uint32_t boot_ms_{0};
  bool boot_seen_{false};
  bool boot_hold_{true};  // el arranque cuenta como un OFF sin dato, hasta que pasa master_hold_ms_
  std::map<std::string, float> shortcut_echo_levels_;  // DIM impuesto cuyo eco aún puede estar en vuelo.
  std::set<std::string> manual_levels_pending_;  // Cada pedido de brillo se consume sólo al enviarse.
  std::set<std::string> shortcut_level_applied_;
  std::set<std::string> restore_levels_;
};

}  // namespace cp
