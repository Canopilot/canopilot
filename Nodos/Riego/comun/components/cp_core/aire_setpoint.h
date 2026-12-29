// Consigna del aire: el master mueve la temperatura que se le pide a un aire por IR con termostato propio (el nodo
// Aire: switch/Aire y number/Consigna) para que el canopy quede en el objetivo de la fase.
// - Nunca lo apaga: sólo manda la consigna, y cada 30 min reenvía ON (que lleva modo, consigna y ventilador), porque
//   el aire arranca en auto 24 cuando le vuelve la corriente.
// - Día y noche: el objetivo es la temperatura de la franja activa de la fase; la medición, la media del canopy.
// - Control integral lento: cada `step_min` toma la media de los últimos `window_min` sin contar la puerta abierta
//   ni los `door_settle_min` posteriores al cierre; si
//   queda fuera de objetivo ± band_c, mueve la consigna entre 1 °C y step_max_c, entre min_c y max_c.
//   Aprende el error de cada consigna estable por franja y evita repetir una que no mejore al menos 0,2 °C.
//   Tras observar una franja nueva, aprende y reprueba sólo con toda la media posterior a `franja_settle_min`;
//   esa espera no excluye muestras del control ni de la emergencia. Con 0 conserva el aprendizaje anterior.
//   Dos revisiones con una deriva mayor a 0,3 °C hacia el vecino permiten volver a probarlo.
//   Lo aprendido es dónde quedó el canopy con cada consigna: si el objetivo cambia (gradiente, fase) se compara
//   contra el nuevo, no se descarta. Una consigna fija por franja pisa el control en esa franja.
// - Cambio de franja: la consigna salta en el acto, sin esperar `step_min`: la de menor error aprendido (corrida
//   hacia el objetivo si igual queda fuera de banda y el vecino no se probó) o, sin nada aprendido, la actual
//   corrida lo mismo que cambia el objetivo entre franjas.
// - Cuidar el VPD (vpd_care, apagado de fábrica): con la temperatura dentro de objetivo ± healthy_c manda el VPD.
//   El aire es el que más seca, así que no sube la consigna con el VPD bajo y el deshu ya al 90 % o más de la ventana,
//   ni la baja con el VPD alto y el deshu apagado ese mismo tiempo; tampoco en el salto de franja. Si el deshu cicla,
//   la media abarca ciclos enteros en vez de window_min, para no caer en la punta de calor del pulso. Afuera de esa
//   banda, o si falta el VPD, el estado del deshu o la hora real, controla como sin la opción.
// - Emergencia: media de `emergency_min` en emergency_c o más pide Frío al mínimo del nodo y reenvía ON. Al bajar
//   de emergency_c - kAireEmergencyReleaseC vuelve a la fija, a la consigna previa en Manual, o a la previa menos
//   1 °C siguiendo la fase. Con la media en alarm_c o más, alarma.
// Sin E/S: el master le pasa lo que ve, ejecuta lo que pide (AireSetpointActions) y persiste los errores aprendidos
// cuando cambian. Sólo se usan con hora real, el mismo objetivo y dentro de learn_max_age_h desde la última medición.
#pragma once
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace cp {

constexpr float kAireFloorC = 17.0f;  // piso de la consigna: lo más frío que se le pide al aire
constexpr float kAireMaxC = 30.0f;    // el tope configurable no pasa de acá
constexpr uint32_t kAireResendMs = 30U * 60U * 1000U;  // reenvío de ON
constexpr float kAireEmergencyReleaseC = 0.5f;  // la emergencia se suelta este margen debajo de emergency_c
constexpr float kAireAlarmReleaseC = 0.5f;
constexpr uint32_t kAireRetryMs = 60000;  // una orden igual no se repite antes de esto
// Tras una pausa más corta que esto y en la misma franja, retoma la consigna que tenía en vez de la de la franja.
constexpr uint32_t kAireResumeMs = 30U * 60U * 1000U;
constexpr uint32_t kAireNoResponseMaxMin = 240;
constexpr float kAireMinSetpointGapC = 1.0f;

enum class AireMode : uint8_t { LEGACY, PHASE, FIXED, MANUAL };
const char *to_string(AireMode mode);

struct AireEquipment {
  std::string device;
  std::string protocol;
  std::string type;
  int64_t tested_at{0};
};

struct AireSetpointConfig {
  bool enabled{false};         // compatibilidad: false deja la consigna de rutina en Manual
  bool forced_off{false};      // OFF sin plazo hasta Soltar, también al reiniciar
  AireMode mode{AireMode::LEGACY};  // conserva las fijas opcionales de configuraciones anteriores
  float band_c{0.4f};          // ± alrededor del objetivo (0,1-2)
  uint32_t step_min{30};       // cada cuánto puede mover la consigna (5-240)
  uint32_t window_min{15};     // media de los últimos N min, sin puerta abierta (2-60, no más que step_min)
  uint32_t door_settle_min{15}; // muestras excluidas después del cierre (0-240 min)
  uint32_t franja_settle_min{30}; // espera antes de la ventana que aprende tras cambiar de franja (0-240 min)
  uint32_t learn_max_age_h{72}; // vigencia desde la última medición real (1-8760 h)
  float step_max_c{2.0f};      // paso máximo; el mínimo es 1 °C (1-5)
  float min_c{20.0f};          // piso de rutina en Dinámico
  float max_c{27.0f};          // tope de la consigna (18-30)
  uint32_t no_response_min{90}; // ventana para comprobar si baja el canopy
  float fixed_day_c{NAN};      // consigna fija de día; NaN = la maneja el control
  float fixed_night_c{NAN};    // consigna fija de noche; NaN = la maneja el control
  bool vpd_care{false};        // Cuidar el VPD: en la banda sana de temperatura manda el VPD
  float healthy_c{1.0f};       // banda sana: ± alrededor del objetivo (0,5-3, más que band_c)
  float emergency_c{30.0f};    // emergencia: media sostenida en esto o más (25-40)
  uint32_t emergency_min{10};  // durante tantos minutos (1-60)
  float alarm_c{32.0f};        // alarma: media en esto o más (mayor que emergency_c, hasta 45)
  std::vector<std::string> points;  // puntos del canopy; vacío = los de los nodos Clima
  AireEquipment equipment;

  AireMode active_mode() const;
};

enum class AireFranja : uint8_t { UNKNOWN, DAY, NIGHT };
const char *to_string(AireFranja franja);  // "", "dia", "noche"

// Por qué el master no maneja la consigna, o NONE si la maneja.
enum class AireIdle : uint8_t {
  NONE,
  DISABLED,     // antes del primer tick
  NO_AIRE,      // no hay una salida con rol aire en un nodo con number/Consigna
  SETUP,        // el nodo público espera confirmación del equipo
  SEARCHING,    // mientras el nodo envía pruebas por distintos protocolos
  FORCED_OFF,   // orden manual OFF en la salida (Forzar apagado): no se le manda nada, ni en emergencia
  NO_RESPONSE,  // Dinámico mantiene la consigna mientras el canopy no responda
  NO_CANOPY,    // Dinámico quedó sin dato y usa la mejor consigna de la franja
  NO_CONTACT,   // hay una salida con rol aire, pero su nodo no contesta (todavía, o dejó de hablar)
};
const char *to_string(AireIdle idle);  // "", "apagado", "sin_aire", "sin_contacto", "buscando", ...

// Por dónde le llega la orden al aire del módulo: el nodo Aire (switch/Aire + number/Consigna, con su asistente), un
// climate/ de ESPHome (climate_ir) o el IRHVAC de un Tasmota con firmware IR. Los dos últimos prenden siempre en frío.
enum class AireVia : uint8_t { NONE, NODE, CLIMATE, IRHVAC };
const char *to_string(AireVia via);  // "", "nodo", "climate", "irhvac"
// Marcas que acepta IRHVAC en Tasmota IR (IRac::isProtocolSupported de IRremoteESP8266), en mayúsculas como Vendor.
const char *const *irhvac_vendors(size_t &count);
bool irhvac_vendor_known(const std::string &vendor);

// Qué dejó la consigna como está: la última orden del master.
// VPD_LOW y VPD_HIGH no son órdenes: dicen que Cuidar el VPD la dejó donde estaba.
enum class AireWhy : uint8_t { NONE, CONTROL, FRANJA, FIXED, LIMIT, EMERGENCY, EMERGENCY_EXIT, NO_RESPONSE, NO_CANOPY,
                               VPD_LOW, VPD_HIGH };
const char *to_string(AireWhy why);  // "", "control", "franja", "fija", "limite", "emergencia", "fin_emergencia"

// Los deshumidificadores de la sala juntos: ON si alguno informa prendido, OFF si todos informan apagado.
enum class AireDehu : uint8_t { UNKNOWN, OFF, ON };

struct AireSetpointInput {
  uint32_t now_ms{0};
  int64_t epoch_s{0};        // hora real UTC; 0 sin sincronizar (tampoco sirve una hora estimada)
  bool have_temp{false};
  float temp_c{NAN};          // media del canopy ahora
  float outlet_c{NAN};        // temperatura opcional en la rejilla del aire
  bool door_open{false};
  AireFranja franja{AireFranja::UNKNOWN};
  float target_c{NAN};        // objetivo de la fase en la franja; NaN = sin objetivo
  bool have_setpoint{false};
  float setpoint_c{NAN};      // consigna que reporta el nodo
  float device_min_c{NAN};    // límites y paso del number del nodo (NaN = sin dato)
  float device_max_c{NAN};
  float device_step_c{NAN};
  bool can_send_on{true};     // nadie lo tiene apagado a propósito (manual o regla)
  bool observed_off{false};   // el nodo reporta el aire apagado
  float vpd_kpa{NAN};         // VPD del controlador que gobierna la humedad; NaN = sin controlador activo o sin dato
  float vpd_target_kpa{NAN};  // su objetivo en la franja
  float vpd_band_kpa{NAN};    // su banda, ancho total
  AireDehu dehu{AireDehu::UNKNOWN};
};

struct AireSetpointActions {
  bool set{false};
  float value{NAN};
  bool send_on{false};
  std::string text;  // qué hizo y por qué, para el historial
};

struct AireSetpointRange {
  float min_c;
  float max_c;
  float step_c;

  bool accepts(float value) const;
  float nearest(float value) const;
};

AireSetpointRange aire_setpoint_range(float min_c, float max_c, float step_c);

class AireSetpoint {
 public:
  struct LearnedError {
    AireFranja franja;
    float setpoint_c;
    float error_c;
    float target_c;
    int64_t measured_at;
  };
  const std::vector<LearnedError> &learned_errors() const { return this->learned_errors_; }
  void restore_learning(std::vector<LearnedError> entries);
  // El master valida ambas franjas, incluso la inactiva y cuando el aire está en idle.
  void validate_learning(AireFranja franja, float target_c, int64_t epoch_s);
  bool learning_dirty() const { return this->learning_dirty_; }
  void learning_saved() { this->learning_dirty_ = false; }
  void set_config(const AireSetpointConfig &config);
  const AireSetpointConfig &config() const { return this->config_; }

  // El master no puede manejar la consigna ahora: olvida el reloj de pasos y la emergencia, conserva la mejor
  // consigna de cada franja. Recuerda la consigna y la franja del comienzo de la pausa (ver kAireResumeMs).
  void idle(AireIdle why, uint32_t now_ms);
  // Mientras no maneja la consigna: suma la muestra del canopy y evalúa la alarma (con su histéresis).
  void watch_alarm(const AireSetpointInput &in);
  // El nodo arrancó de nuevo o el ON no pudo salir: el próximo paso lo reenvía sin esperar los 30 min.
  void resend_on() { this->resent_once_ = false; }
  AireSetpointActions step(const AireSetpointInput &in);

  AireIdle idle_reason() const { return this->idle_; }
  AireWhy why() const { return this->why_; }
  AireFranja franja() const { return this->franja_; }
  bool emergency() const { return this->emergency_; }
  bool alarm() const { return this->alarm_; }
  float best(AireFranja franja) const;
  float fixed(AireFranja franja) const;
  float last_value() const { return this->last_value_; }  // última consigna mandada (NaN = ninguna)
  // Media de la ventana de control (sin puerta) y de la ventana de emergencia; NaN si no alcanzan los datos.
  float window_mean(uint32_t now_ms) const;
  float emergency_mean(uint32_t now_ms) const;
  // Milisegundos hasta la próxima evaluación del control; 0 si toca ya o no hay control (fija, emergencia, sin dato).
  uint32_t next_step_ms(uint32_t now_ms) const;
  const std::string &last_text() const { return this->last_text_; }

 private:
  struct Bucket {
    uint32_t minute{0};
    double sum_all{0.0};
    uint32_t n_all{0};
    double sum_closed{0.0};
    uint32_t n_closed{0};
    // Cuidar el VPD, también sin la puerta abierta. dehu_rise: en este minuto se prendió el deshu.
    double sum_vpd{0.0};
    uint32_t n_vpd{0};
    uint32_t n_dehu{0};
    uint32_t n_dehu_on{0};
    bool dehu_rise{false};
  };
  struct ResponseSample {
    uint32_t at_ms;
    float canopy_c;
    float setpoint_c;
  };
  void sample_(const AireSetpointInput &in);
  bool mean_(uint32_t now_ms, uint32_t minutes, bool closed_only, float need, float &out) const;
  bool vpd_care_ready_(const AireSetpointInput &in) const;
  uint32_t dehu_cycles_min_(uint32_t now_ms) const;
  bool hold_for_vpd_(const AireSetpointInput &in, uint32_t minutes, float next, const std::string &head,
                     AireWhy previous, AireSetpointActions &out);
  // Suelta la explicación de una retención por VPD que ya no corre y la devuelve (NONE si no había).
  AireWhy release_vpd_hold_();
  float clamp_(float value, const AireSetpointInput &in) const;
  void reset_response_();
  bool hold_for_response_(const AireSetpointInput &in, float mean, float floor_c);
  void hold_without_canopy_(const AireSetpointInput &in, AireIdle previous, AireSetpointActions &out);
  float learned_error_(float setpoint_c) const;
  float target_(AireFranja franja) const;
  float error_now_(const LearnedError &entry) const;
  void enter_franja_(const AireSetpointInput &in, AireFranja previous, const std::string &pasa, bool vpd_care,
                     AireSetpointActions &out);
  void learn_error_(float setpoint_c, float error_c, float target_c, int64_t epoch_s);
  void update_best_();
  void reset_reprobe_();
  // Pide la consigna `value` si difiere de la del nodo, sin repetir la misma orden antes de kAireRetryMs.
  void want_(float value, AireWhy why, const std::string &text, const AireSetpointInput &in, AireSetpointActions &out);

  AireSetpointConfig config_;
  AireIdle idle_{AireIdle::DISABLED};
  AireWhy why_{AireWhy::NONE};
  AireFranja franja_{AireFranja::UNKNOWN};
  uint32_t franja_since_ms_{0};
  bool started_{false};
  uint32_t last_change_ms_{0};
  float stable_setpoint_c_{NAN};
  uint32_t stable_since_ms_{0};
  uint32_t last_canopy_ms_{0};
  bool resent_once_{false};
  uint32_t last_resend_ms_{0};
  bool emergency_{false};
  float before_emergency_c_{NAN};
  AireFranja before_emergency_franja_{AireFranja::UNKNOWN};
  bool alarm_{false};
  float best_day_c_{NAN};
  float best_night_c_{NAN};
  float target_day_c_{NAN};    // objetivo vigente de cada franja, el último que informó el master
  float target_night_c_{NAN};
  std::vector<LearnedError> learned_errors_;
  bool learning_dirty_{false};
  bool learning_clock_valid_{false};
  bool restore_pending_{false};
  bool door_was_open_{false};
  bool door_settling_{false};
  uint32_t door_closed_ms_{0};
  bool control_sample_allowed_{true};
  AireDehu dehu_last_{AireDehu::UNKNOWN};
  float reprobe_neighbor_c_{NAN};
  uint8_t reprobe_count_{0};
  float last_value_{NAN};
  uint32_t last_sent_ms_{0};
  bool paused_{false};               // en pausa desde paused_since_ms_ (idle desde fuera)
  uint32_t paused_since_ms_{0};
  float resume_c_{NAN};              // consigna del nodo al empezar la pausa
  AireFranja resume_franja_{AireFranja::UNKNOWN};
  bool resume_ok_{false};           // la pausa fue sólo corte del nodo (sin contacto o sin protocolo)
  std::string last_text_;
  std::deque<Bucket> buckets_;
  std::deque<ResponseSample> response_samples_;
  float response_hold_c_{NAN};
  bool response_lowered_{false};  // el aviso salió tras una baja de la consigna, no por estar en la mínima
};

}  // namespace cp
