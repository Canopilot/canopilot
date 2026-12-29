// Controladores de clima y CO2: objetivo y banda, día y noche, por fase.
// Un controlador mira una variable (T, HR, VPD o CO2) de una fuente elegida y pide prender o
// apagar salidas por rol. Quién manda de verdad sobre cada salida lo decide el árbitro.
#pragma once
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "light.h"
#include "phase.h"
#include "signal_table.h"

namespace cp {

// De dónde sale el valor: un punto explícito, o una cuenta entre los puntos elegidos.
// FIRST: el primer punto con dato vigente, en orden (principal con respaldo).
enum class SourceOp : uint8_t { SINGLE, AVERAGE, MIN, MAX, DIFF, FIRST };

struct Source {
  SourceOp op{SourceOp::AVERAGE};
  std::vector<std::string> points;  // SINGLE usa el primero; DIFF es points[0] - points[1]
};

// Valor de la fuente. AVERAGE/MIN/MAX usan los puntos con dato vigente (alcanza con uno); FIRST, el primero vigente;
// SINGLE y DIFF necesitan todos los suyos. false = fuente vencida.
bool source_value(const SignalTable &signals, const Source &source, Variable variable, uint32_t now_ms,
                  float &out, float leaf_offset_c = 0.0f, bool unclamped = false);
// unclamped: VPD de hoja sin recorte a 0 (conteo de hoja mojada). Default = el valor de control.
// Miembros vigentes para telemetría: usa exactamente point_value, sin modificar source_value ni el control.
std::vector<std::string> source_members(const SignalTable &signals, const Source &source, Variable variable,
                                        uint32_t now_ms, float leaf_offset_c = 0.0f);

// Qué le hace la salida a la variable: el deshumidificador BAJA la HR, el humidificador la SUBE.
enum class Direction : uint8_t { LOWERS, RAISES };

struct ControllerOutput {
  std::string role;  // "deshumidificador", "humidificador", "aire", "extractor", "co2_valvula"...
  Direction direction{Direction::LOWERS};
  // Ausente = todas las salidas del rol (comportamiento de siempre). Presente = sólo esas claves del rol: las demás
  // no las reclama este controlador, así un aire que se da de alta después no entra solo.
  // {} explícito: sin él, -Wextra (-Werror) avisa en cada init de dos campos que ya existe.
  std::optional<std::vector<std::string>> keys{};
};

// Qué le hace cada rol a cada variable. LOWERS/RAISES: el
// sentido sale de acá y pisa el que traiga la config. CHOOSE: lo elige el usuario porque depende de algo que el master
// no sabe: el modo del aire por IR (frío baja, calor sube), el aire de afuera (extractor) o un rol que el master no
// conoce. NONE: ese rol no regula esa variable y no puede ser salida de un ambiente que la mira.
enum class RoleEffect : uint8_t { NONE, LOWERS, RAISES, CHOOSE };
RoleEffect role_effect(const std::string &role, Variable variable);
// Los roles que mueven alguna variable, en el orden en que la web los ofrece.
const std::vector<std::string> &controller_roles();
// "la temperatura", "la humedad", "el VPD", "el CO2": para los mensajes.
const char *variable_phrase(Variable variable);

struct DayNight {
  float day{NAN};
  float night{NAN};
};

struct PhaseTarget {
  std::string phase;
  DayNight target;
};

// Piso de histéresis por variable. La banda es la histéresis (bordes target ± band/2): más angosta que esto, el
// compresor atrás de un relé prende y apaga con el ruido del sensor. Al leer la config, una banda menor se sube a este.
constexpr float kBandFloorTempC = 2.0f;
constexpr float kBandFloorRhPct = 5.0f;
constexpr float kBandFloorVpdKpa = 0.2f;
constexpr float kBandFloorCo2Ppm = 100.0f;
inline float band_floor(Variable v) {
  switch (v) {
    case Variable::TEMP: return kBandFloorTempC;
    case Variable::RH: return kBandFloorRhPct;
    case Variable::VPD: return kBandFloorVpdKpa;
    case Variable::CO2: return kBandFloorCo2Ppm;
    default: return 0.0f;
  }
}

struct ControllerConfig {
  std::string id;
  std::string name;  // opcional; vacío = la web deriva el nombre
  Variable variable{Variable::RH};
  Source source;
  // Objetivo por fase. Si la fase activa no figura, T toma el de la fase; HR y VPD lo toman sólo si la franja
  // activa fija esa humedad (si fija la otra quedan inactivos: PHASE_BY_VPD / PHASE_BY_RH); CO2 queda
  // inactivo hasta que el usuario le ponga objetivo.
  std::vector<PhaseTarget> targets;
  // Ancho total centrado en el objetivo: bordes target ± band/2, incluidos para el conteo en banda.
  // RAISES arranca en el inferior y para en el superior; LOWERS hace el recorrido inverso.
  // Dentro mantiene el estado. CO2 inicia el ciclo de pulsos en el borde inferior.
  // Al leer la config nunca queda debajo de band_floor(variable). Con banda 0 el controlador no actúa (BAD_BAND):
  // eso sólo pasa si la banda se pone directo en la struct, no por la config.
  float band{0.0f};
  // Tildado si la banda guardada era menor que band_floor y al leer se subió al piso. Sólo informa (/controllers).
  bool band_piso{false};
  std::vector<ControllerOutput> outputs;
  bool enabled{true};
  // Offset de hoja de antes, por controlador: se lee para migrar una config vieja a la sala (RoomSettings) y no se
  // usa ni se escribe. El que vale es ControllerContext::leaf_offset_c.
  float leaf_offset_c{0.0f};
  // CO2: la válvula abre `pulse_ms` y espera `wait_ms` a que se mezcle antes de volver a mirar.
  // Por defecto, editable: 5 s y 120 s (dependen del regulador y de la sala).
  uint32_t pulse_ms{5000};
  uint32_t wait_ms{120000};
  // CO2 proporcional: con `pulse_max_ms` > `pulse_ms`, el pulso crece con la distancia al
  // objetivo. Cerca del objetivo es `pulse_ms` (el mínimo); en el aire de afuera (kCo2AmbientPpm) o más abajo, el
  // máximo. 0 o no mayor que `pulse_ms` = pulso fijo de `pulse_ms`.
  uint32_t pulse_max_ms{0};
  // CO2 de noche: por defecto no inyecta con las luces apagadas (las plantas no lo usan y de noche la sala suele
  // tener de sobra). Tildado, inyecta igual; de noche rige el objetivo de noche y, si está vacío, el de día.
  bool co2_night{false};
  // Promedio de la medición: 0 = la lectura cruda (como siempre). Mayor = el control usa el promedio de los últimos
  // avg_ms. Atrasa la reacción unos avg_ms/2: para ruido o un ciclo lento, no para controles rápidos.
  uint32_t avg_ms{0};
  // Ciclo fijo: 0 = histéresis (como siempre). Mayor = cada cycle_ms las salidas andan una fracción del ciclo (duty),
  // en una sola tanda. Todas empujan para el mismo lado; con sentidos mezclados, o en CO2, rige lo de siempre.
  uint32_t cycle_ms{0};
};

// Ciclo fijo. Cada ciclo, el duty sale de un PI sobre el error medio del ciclo anterior, en bandas:
//   integral += Ki * error;  duty = integral + Kp * error;  los tres con tope (error ±1, integral y duty de 0 a 1).
// Prendido a pleno, un equipo mueve la sala s bandas/min: en un ciclo, b = s * ciclo. El lazo depende de Kp * b, así que
// las dos ganancias van divididas por el largo del ciclo (kCycleGainRefMs / cycle_ms) y el margen es el mismo en todos.
// Con salas de τ 10 a 90 min y 5 min de retardo es estable hasta s = 0,46 (ciclo de 15 min) y 0,37 (10 min); un
// deshumidificador medido da 0,2. Más arriba el vaivén de cada tanda ya pasa de la banda y manda «lejos».
constexpr float kCycleKp = 0.15f;
constexpr float kCycleKi = 0.05f;
constexpr uint32_t kCycleGainRefMs = 900000;
// Lejos: a más de una banda del objetivo, prendido o apagado fijo; el PI vuelve al llegar a media banda.
constexpr float kCycleFarBands = 1.0f;
constexpr float kCycleNearBands = 0.5f;
// Tanda y pausa mínimas del ciclo fijo si el equipo no publica unas mayores.
constexpr uint32_t kCycleMinMs = 180000;

// Un equipo de una salida del controlador, con sus mínimos («Salida N min prendido» y «min apagado» del nodo).
struct CycleEquipment {
  std::string key;
  uint32_t min_run_ms{0};
  uint32_t min_rest_ms{0};
};

// Piso del CO2 de una sala: el aire de afuera. Más abajo sólo se llega con un sensor mal calibrado.
constexpr float kCo2AmbientPpm = 400.0f;
// Espera continua con la fuente inválida antes de apagar y avisar; también al arrancar sin lectura.
constexpr uint32_t kDefaultControllerNoDataGraceMs = 60000;
// Muestreo del promedio de la medición: una muestra cada 10 s; el promedio es de las que caen en los últimos avg_ms.
constexpr uint32_t kAvgSamplePeriodMs = 10000;
// Rol fijo del extractor: su estado prendido bloquea la inyección de CO2 (no es configurable por controlador).
constexpr const char *kExhaustRole = "extractor";
// Largo del pulso de CO2 con `value` ppm y objetivo `target`: lineal entre pulse_ms (en el objetivo) y
// pulse_max_ms (en kCo2AmbientPpm o menos). Pulso fijo si pulse_max_ms <= pulse_ms.
uint32_t co2_pulse_ms(const ControllerConfig &config, float value, float target);

struct ControllerContext {
  const SignalTable *signals{nullptr};
  uint32_t now_ms{0};
  const Phase *phase{nullptr};
  LightState light{LightState::UNKNOWN};
  bool exhaust_on{false};  // el extractor (rol fijo) está prendido: bloquea la inyección de CO2
  // VPD de hoja: el offset de la sala con las luces prendidas; a oscuras (o sin saber), 0 = VPD del aire.
  float leaf_offset_c{0.0f};
  // Reloj de pared: día (contador de días) y segundo del día. -1 = sin hora válida: no hay conteo del día.
  int32_t wall_day{-1};
  int32_t sec_of_day{-1};
  int32_t ramp_day{0};
  // Ciclo fijo: los equipos que toma cada salida de la config, en su orden (vacía: ninguno). Sin esto, cada
  // salida cuenta como un equipo.
  std::vector<std::vector<CycleEquipment>> equipment;
};

// BAD_BAND: banda <= 0; sin banda dos salidas opuestas prenderían juntas y conmutarían cada tick.
// PHASE_BY_VPD / PHASE_BY_RH: sin objetivo propio, y la fase controla la humedad de esta franja por la otra
// variable ("la fase controla por VPD" / "por HR").
enum class ControllerWhy : uint8_t {
  DISABLED,
  NO_TARGET,
  PHASE_BY_VPD,
  PHASE_BY_RH,
  BAD_BAND,
  NO_DATA,
  IN_BAND,
  DEMAND,
  CO2_LIGHTS_OFF,
  CO2_EXHAUST,
  CO2_WAIT,
  // Nada lo empuja (ninguna salida pide, o no tiene salidas) y está a más de media banda del objetivo.
  OUT_OF_BAND
};

const char *to_string(ControllerWhy why);

struct OutputDemand {
  std::string role;
  bool on;
  std::string key{};  // vacío = todas las del rol; el ciclo fijo pide por equipo, para desfasarlos
};

struct ControllerStep {
  bool active{false};   // tiene objetivo y dato: está gobernando
  bool no_data{false};  // fuente inválida durante todo el plazo: apaga sus salidas y hay que avisar
  // Espera su primera lectura dentro del plazo (sólo el CO2 llega acá con no_data): las salidas van apagadas, pero
  // todavía no es una falla. Al arrancar, el dato llega un par de segundos después.
  bool first_wait{false};
  float value{NAN};
  float reading{NAN};    // la lectura de la fuente antes del promedio (avg_s): lo que vive la planta
  float raw_value{NAN};  // sólo VPD: el de hoja sin recorte a 0; <= 0 = hoja mojada. NaN sin dato.
  float target{NAN};
  ControllerWhy why{ControllerWhy::DISABLED};
  std::vector<OutputDemand> demands;  // una por salida; vacío durante la espera sin dato (conserva el estado)
  // Ciclo fijo: fracción del ciclo que anda (1 o 0 si está lejos) y lo que falta del ciclo en curso (0 si está lejos).
  // duty NaN = no rige el ciclo fijo.
  float duty{NAN};
  uint32_t cycle_left_ms{0};
};

// Conteo del día de un controlador: minutos con dato, en banda (in) y en total. Día = luces prendidas; el resto, noche.
// Minutos mínimos de una franja en curso para mostrarla en vez de la anterior (la web usa el mismo piso).
constexpr uint32_t kMinBandMinutes = 60;
struct DayCount {
  uint32_t in{0};
  uint32_t total{0};
};
// Conteo por franja de luz: `day`/`night` es la franja en curso o la última; `last_*`, la anterior de esa misma franja.
// Así siempre hay un día y una noche para mostrar, también al arrancar una franja nueva.
struct DayCounts {
  DayCount day;
  DayCount night;
  DayCount last_day;
  DayCount last_night;
};

class Controller;
// Conteo por franja de todos los controladores, para el Store ("band_counts"). `saved_at`: epoch de pared.
std::string band_counts_to_json(const std::vector<Controller> &controllers, int64_t saved_at);
// Restaura por id. Más de 12 h guardado: la franja guardada ya volvió a empezar, así que lo guardado pasa a la
// anterior (last_*) y la en curso arranca de cero. Más de 36 h, o con hora inválida: no restaura nada.
void band_counts_restore(std::vector<Controller> &controllers, const std::string &raw, int64_t now_epoch);

class Controller {
 public:
  explicit Controller(ControllerConfig config, uint32_t no_data_grace_ms = kDefaultControllerNoDataGraceMs);
  // Conteo por franja. El master lo guarda cada 10 min y lo restaura al arrancar; una franja vuelve a cero cuando
  // empieza de nuevo.
  const DayCounts &today() const { return this->today_; }
  int8_t counted_slot() const { return this->counted_slot_; }
  // Conteo guardado: `slot` es la franja del último minuto contado (1 día, 0 noche, -1 ninguna).
  void restore_counts(const DayCounts &counts, int8_t slot) {
    this->today_ = counts;
    this->counted_slot_ = slot;
  }

  const ControllerConfig &config() const { return this->config_; }
  // Cambia sólo las franjas con un valor finito (acción de reglas "cambiar objetivo").
  void set_target(const std::string &phase, const DayNight &target);
  // Al cambiar la fase activa se borran los objetivos de regla: vuelven los de la config guardada.
  void clear_rule_targets();
  // Renombrar una fase: sus objetivos, guardados y de regla, pasan al nombre nuevo.
  void rename_phase(const std::string &from, const std::string &to);

  ControllerStep step(const ControllerContext &ctx);
  // Ms que le quedan al pulso de CO2 abierto (largo fijado al abrir menos lo corrido); 0 si no hay pulso en curso.
  uint32_t co2_pulse_left_ms(uint32_t now_ms) const;
  // Objetivo que usa step en esa fase, de día o de noche (el de target_for_). false si la fase no le da uno.
  bool target_in(const Phase &phase, bool day, float &target, int32_t ramp_day = 0) const;
  // Al reconfigurar: si `previous` tiene el mismo id y la misma variable, hereda lo que está corriendo (salidas
  // prendidas, ciclo de CO2, conteo del día y objetivos de regla), y con la misma fuente, también el promedio de la
  // medición. Las salidas se emparejan por rol y sentido; las nuevas arrancan apagadas. `same_measurement` = false: la
  // fuente se llama igual pero ya no mide lo mismo (cambió un virtual o un offset), y el promedio empieza de cero.
  void inherit_state(const Controller &previous, bool same_measurement = true);

 private:
  bool target_for_(const ControllerContext &ctx, float &target, ControllerWhy &why) const;
  void all_off_(ControllerStep &step, uint32_t now_ms);
  void roll_day_(const ControllerContext &ctx);
  void roll_slot_(const ControllerContext &ctx);
  void count_minute_(const ControllerContext &ctx, bool in_band);
  // Promedio de la medición: muestrea cada kAvgSamplePeriodMs, poda lo más viejo que avg_ms y devuelve la media.
  float average_(float value, uint32_t now_ms);

  // Ciclo fijo: un equipo. `anchor_ms` es el comienzo de su ciclo; anda los primeros `run_ms`.
  struct CycleUnit {
    std::string role;
    std::string key;
    uint32_t min_run_ms{kCycleMinMs};
    uint32_t min_rest_ms{kCycleMinMs};
    bool on{false};
    uint32_t since_ms{0};  // último cambio; uno recién conocido cuenta desde ahora, como si acabara de cambiar
    bool started{false};   // arrancó hace menos de un ciclo, en start_ms
    uint32_t start_ms{0};
    uint32_t anchor_ms{0};
    uint32_t run_ms{0};
    uint32_t carry_ms{0};  // tanda pedida que no llegó al mínimo: se suma a la del ciclo siguiente
  };
  bool cycling_() const;  // el modo rige: ciclo > 0, no es CO2 y todas las salidas van para el mismo lado
  void sync_units_(const ControllerContext &ctx);
  bool can_start_(const CycleUnit &unit, uint32_t now_ms) const;
  void switch_unit_(CycleUnit &unit, bool on, uint32_t now_ms);
  uint32_t plan_run_(CycleUnit &unit) const;
  void update_duty_();
  // Un paso del ciclo fijo; llena demands, duty y lo que falta. `error` y `reading_error`: valor que decide y lectura
  // cruda menos el objetivo, en bandas y con signo positivo cuando hace falta más equipo.
  bool step_cycle_(const ControllerContext &ctx, float error, float reading_error, ControllerStep &step);

  ControllerConfig config_;
  std::vector<PhaseTarget> base_targets_;  // objetivos de la config guardada
  std::vector<PhaseTarget> rule_targets_;  // objetivos puestos por reglas: config_.targets = base + estos
  std::vector<bool> on_;
  uint32_t no_data_grace_ms_;
  bool missing_data_{false};
  uint32_t no_data_since_ms_{0};
  bool had_data_{false};  // ya tuvo una lectura válida
  DayCounts today_;
  int32_t today_day_{-1};       // día de pared que cubre today_
  int32_t counted_minute_{-1};  // último minuto del día (sec_of_day / 60) ya contado
  int8_t counted_slot_{-1};     // franja del último minuto contado: 1 día, 0 noche, -1 ninguna
  // CO2: ciclo de pulso y espera.
  enum class Co2Stage : uint8_t { IDLE, PULSE, WAIT };
  Co2Stage co2_stage_{Co2Stage::IDLE};
  uint32_t co2_stage_since_ms_{0};
  uint32_t co2_pulse_len_ms_{0};  // largo del pulso en curso, fijado al abrir
  // Promedio de la medición (avg_ms > 0): muestras (instante, valor) de la ventana.
  struct AvgSample {
    uint32_t at_ms;
    float value;
  };
  std::deque<AvgSample> avg_samples_;
  // Ciclo fijo.
  std::vector<CycleUnit> units_;
  float integral_{0.5f};  // sin historia, medio ciclo
  float duty_{0.5f};
  int8_t far_{0};              // 1 lejos y prendido, -1 lejos y apagado, 0 manda el PI
  bool cycle_running_{false};  // false: el próximo paso con el PI empieza ciclos nuevos
  std::optional<uint32_t> last_begin_ms_;  // último ciclo que empezó cualquiera de los equipos
  float error_sum_{0.0f};                  // error × segundos desde el último cálculo del duty
  uint32_t error_ms_{0};
  std::optional<uint32_t> error_at_ms_;
};

// Al guardar: dos controladores opuestos sobre la misma variable que se pisan, sin importar la fuente. Uno
// tiene una salida RAISES y el otro una LOWERS. Se pisan si en alguna fase, de día o de noche, quedan prendidos a la
// vez con la histéresis de Controller::step. Devuelve "" si no se pisan, o el mensaje del 400.
std::string controllers_clash(const std::vector<ControllerConfig> &controllers, const std::vector<Phase> &phases);

}  // namespace cp
