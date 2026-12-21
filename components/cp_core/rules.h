// Reglas Cuando / Si / Hacer. Se arman desde la web: todo es dato, nada se compila.
// El motor detecta disparos por flanco; ejecutar las acciones le toca a Room.
#pragma once
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "clock.h"
#include "light.h"
#include "signal_table.h"

namespace cp {

enum class Compare : uint8_t { ABOVE, BELOW };

// ---- Cuando ---------------------------------------------------------------------------------
enum class TriggerKind : uint8_t {
  TIME_OF_DAY,  // a una hora del día
  LIGHT,        // evento de luz con offset en minutos (negativo = antes)
  SENSOR,       // un sensor cruza un umbral, opcionalmente sostenido
  DEVICE,       // un equipo cambia de estado
  INTERVAL,     // cada N minutos
};

struct Trigger {
  TriggerKind kind{TriggerKind::TIME_OF_DAY};
  int32_t minute_of_day{0};  // TIME_OF_DAY
  bool light_on{true};       // LIGHT: true = "se prenden", false = "se apagan"
  int32_t offset_min{0};     // LIGHT
  std::string key;           // SENSOR: clave de señal ("clima1/rh")
  Compare compare{Compare::ABOVE};
  float value{NAN};
  uint32_t sustain_ms{0};  // SENSOR: 0 = en cuanto cruza
  bool sustain_ramp{false};  // SENSOR: el sostenido es la rampa de luces + 1 min (ramp_sustain_ms), no sustain_ms
  float hysteresis_pct{2.0f};  // SENSOR: porcentaje absoluto del umbral para rearmar
  std::string output;      // DEVICE
  bool state_on{true};     // DEVICE: cuando pasa a prendido (true) o apagado
  uint32_t every_ms{0};    // INTERVAL
};

// Mismo "Cuando" (NaN igual a NaN): una regla editada sin tocar su disparador no se rearma.
bool same_trigger(const Trigger &a, const Trigger &b);

// Sostenido "rampa de luces + 1 min": la rampa en minutos redondeada hacia arriba, más 1, con 2 de mínimo.
// Rampa 0 (todavía no llegó el ajuste) da 2 min, como la rampa de fábrica de 60 s.
uint32_t ramp_sustain_ms(uint32_t ramp_s);

// ---- Si -------------------------------------------------------------------------------------
enum class ConditionKind : uint8_t { LIGHTS, PHASE, TIME_BETWEEN, SENSOR, DEVICE, DAY };

// DAY: qué cuenta. Día 1 = el día de inicio (inicio del ciclo o de la fase activa).
enum class DaySource : uint8_t { CYCLE, PHASE };

struct Condition {
  ConditionKind kind{ConditionKind::LIGHTS};
  bool on{true};         // LIGHTS / DEVICE
  std::string phase;     // PHASE
  int32_t from_min{0};   // TIME_BETWEEN, [from, to), cruza medianoche si from > to
  int32_t to_min{0};
  bool all_day{false};  // TIME_BETWEEN: igualdad solo vale como dia completo si se eligio explicitamente.
  std::string key;       // SENSOR
  Compare compare{Compare::ABOVE};
  float value{NAN};
  std::string output;    // DEVICE
  DaySource day_of{DaySource::CYCLE};  // DAY
  int32_t day_from{0};   // DAY: primer día del rango, 0 = sin límite
  int32_t day_to{0};     // DAY: último día del rango (incluido), 0 = sin límite
};

// ---- Hacer ----------------------------------------------------------------------------------
enum class ActionKind : uint8_t { SWITCH, SET_TARGET, DIM, IR, NOTIFY, ENABLE_RULE, SET_SETTING };

// Lo único que una regla puede escribir en un equipo: un select de operación, atado a la salida que lo tiene.
// Es la frontera de seguridad: lo que no está acá (protecciones, topes, pulsos, dimmer, CO2, puerta, tiempos,
// calibraciones, red, OTA) se rechaza al guardar y al ejecutar. Del aire tampoco van la consigna (la maneja
// aire_setpoint) ni el modo, el tipo y el protocolo: con otro modo la sala se queda sin frío.
struct RuleSetting {
  const char *output;  // entidad de la salida
  const char *entity;  // entidad del ajuste, en el mismo equipo
};
inline constexpr RuleSetting kRuleSettings[] = {{"switch/Aire", "select/Ventilador"}};
bool rule_setting_allowed(const std::string &entity);  // en alguna salida
bool rule_setting_allowed(const std::string &entity, const std::string &output_entity);

struct Action {
  ActionKind kind{ActionKind::SWITCH};
  std::string output;       // SWITCH / DIM / IR / SET_SETTING
  bool on{true};            // SWITCH / ENABLE_RULE
  uint32_t duration_ms{0};  // SWITCH (0 = orden puntual)
  std::string controller;   // SET_TARGET
  std::string phase;        // SET_TARGET: vacía = fase activa
  float day{NAN};           // SET_TARGET: NaN = no cambia
  float night{NAN};
  float level_pct{0.0f};    // DIM
  uint32_t ramp_ms{0};      // DIM
  std::string ir_mode;      // IR
  float ir_temp_c{NAN};     // IR
  std::string text;         // NOTIFY
  std::string rule;         // ENABLE_RULE
  std::string group;        // SWITCH: título de salidas role=otro; excluye output.
  std::string entity;       // SET_SETTING: ajuste del equipo de `output` (kRuleSettings)
  std::string value;        // SET_SETTING: una de las opciones que publica
};

struct Rule {
  std::string id;
  std::string name;
  bool enabled{true};
  Trigger trigger;
  std::vector<Condition> conditions;
  std::vector<Action> actions;
  bool review{false};
};

// La regla tiene una acción que pone ese ajuste en ese valor.
bool asks_setting(const Rule &rule, const std::string &output, const std::string &entity, const std::string &value);

// Lo que el motor mira en cada tick.
struct RuleContext {
  WallTime wall;
  uint32_t now_ms{0};
  const Light *light{nullptr};
  LightEvent light_event{LightEvent::NONE};  // evento de luz de este tick
  const std::string *phase{nullptr};
  const SignalTable *signals{nullptr};
  const std::map<std::string, bool> *devices{nullptr};  // estado observado de cada salida
  uint32_t light_ramp_s{0};  // Rampa luces del nodo de la luz regulable, en s; 0 = no se sabe
  int32_t cycle_day{0};  // día del ciclo (1 = inicio); 0 = sin ciclo registrado u hora inválida
  int32_t phase_day{0};  // día de la fase activa (1 = inicio); 0 = sin fecha de inicio u hora inválida
  float leaf_offset_c{0.0f};  // el de la sala con luz; 0 a oscuras o si no se sabe
};

class RulesEngine {
 public:
  // Reemplaza todas las reglas (config nueva desde la web). Una regla con el mismo id y el mismo
  // "Cuando" conserva el estado de su disparador: guardar la config no vuelve a disparar nada.
  // `disarmed` son las que quien llama apagó porque les falta algo: no es un cambio del usuario.
  void set_rules(std::vector<Rule> rules, const std::set<std::string> &disarmed = {});
  const std::vector<Rule> &rules() const { return this->rules_; }
  // La prende o la apaga otra regla: dura hasta que el usuario cambie su enabled o el master reinicie.
  bool set_enabled(const std::string &id, bool enabled);
  // El usuario eligió: vuelve a su enabled guardado.
  void release_enabled(const std::string &id);
  std::map<std::string, bool> switched() const;  // las que otra regla dejó distintas de lo guardado
  const Rule *find(const std::string &id) const;

  // Evalúa un tick y devuelve los índices de las reglas que disparan, en orden.
  std::vector<size_t> evaluate(const RuleContext &ctx);

  // Último día disparado de cada regla de hora (TIME_OF_DAY) para guardarlo y restaurarlo tras un reinicio.
  // La hora de disparo viaja con la marca: si la regla cambió de hora, la marca vieja no se aplica.
  struct FiredDay {
    std::string rule;
    int32_t minute_of_day{0};
    int32_t day{0};
  };
  std::vector<FiredDay> fired_days() const;
  void restore_fired_days(const std::vector<FiredDay> &marks);

 private:
  struct TriggerState {
    bool primed{false};  // ya hubo una primera evaluación: hay "antes" contra qué comparar
    int32_t prev_sec_of_day{0};
    int64_t prev_wall_s{0};
    int32_t last_fired_day{INT32_MIN};
    bool prev_wall_valid{false};
    bool had_valid{false};           // hubo hora válida desde el arranque: un corte después no es hora tardía
    int32_t prev_light_s{-1};
    bool sensor_true{false};
    uint32_t sensor_since_ms{0};
    bool sensor_fired{false};
    bool prev_device_known{false};
    bool prev_device_on{false};
    uint32_t interval_last_ms{0};
  };

  bool triggered_(const Rule &rule, TriggerState &st, const RuleContext &ctx);
  bool conditions_hold_(const Rule &rule, const RuleContext &ctx) const;

  void rearm_(size_t i, bool enabled);

  struct Switched {
    bool configured;  // su enabled guardado cuando la cambió la otra regla
    bool enabled;
  };
  std::vector<Rule> rules_;
  std::vector<TriggerState> states_;
  std::map<std::string, Switched> switched_;
};

}  // namespace cp
