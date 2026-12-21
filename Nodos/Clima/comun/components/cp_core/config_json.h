// Config del master en JSON: lo mismo sirve para guardar en NVS (un blob por sección) y para la API
// de la web. Todo se lee con validación: un campo imposible rechaza la sección entera.
#pragma once
#include "aire_setpoint.h"
#include <map>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "controller.h"
#include "devices.h"
#include "irrigation_program.h"
#include "phase.h"
#include "rules.h"
#include "virtual_sensor.h"

namespace cp {

// Pulso de CO2 más largo que se acepta: el mismo techo que el «CO2 pulso máximo» del nodo (1-600 s, 30 de fábrica).
// El nodo corta cada apertura a su valor: un pulso mayor que ése deja al master creyendo que la válvula sigue abierta.
constexpr float kPulsoCo2MaxS = 600.0f;
// Promedio de la medición (avg_s): 0 = apagado; si no, de 2 a 30 min.
constexpr float kAvgMinS = 120.0f;
constexpr float kAvgMaxS = 1800.0f;
// Ciclo fijo (cycle_s): 0 = histéresis; si no, de 10 a 60 min.
constexpr float kCycleMinS = 600.0f;
constexpr float kCycleMaxS = 3600.0f;

// Lo de la sala que no es de fases, controladores ni reglas.
struct PointSlotAssignment {
  std::string device;
  std::string slot;
};

struct RoomSettings {
  std::string id{kFactoryRoomId};
  LightMode light_mode{LightMode::SCHEDULE};
  LightThresholds light_thresholds;
  // Cebado por zona (1..kProgramZones), en segundos: se suma a cada riego pedido de esa zona (agua para llenar el caño).
  std::vector<uint32_t> prime_s = std::vector<uint32_t>(static_cast<size_t>(kProgramZones), 0u);
  // Presostato de la bomba de riego: la sala la mantiene tomada y el riego sólo abre válvulas. De fábrica apagado.
  bool pressure_switch{false};
  // Programa de riego por zona (1..kProgramZones); de fábrica apagado. Ver irrigation_program.h.
  std::vector<ZoneProgram> programs{static_cast<size_t>(kProgramZones)};
  bool programs_by_phase{false};
  PhasePrograms phase_programs;
  // Ajustes de riego (Riego → Ajustes → Avanzado). flow_check_s: segundos con bomba prendida hasta el chequeo de flujo;
  // flow_min: umbral de la señal de flujo sí/no; grace_s: un turno vencido hace más que esto no se recupera.
  uint32_t flow_check_s{15};
  float flow_min{0.5f};
  uint32_t grace_s{kProgramGraceS};
  // Rótulos visibles por punto. Las claves de sensores siguen siendo la identidad estable.
  std::map<std::string, std::string> point_names;
  // Asignación estable de parejas T/RH confirmadas a rótulos genéricos A/B.
  std::map<std::string, PointSlotAssignment> point_slots;
  // Offset de hoja de la sala, en °C: temperatura de la hoja menos la del aire (negativo = hoja más fría). Uno solo
  // para todo lo que decide con VPD; vale sólo con las luces prendidas. 0 = VPD del aire, lo de fábrica.
  float leaf_offset_c{0.0f};
  // Alimentación de las lámparas: clave de una salida confirmada, o vacía si no hay.
  std::string light_power_key;
  // Con la clave vacía, el master usa solo el grupo «Lámparas» de la sala (Master::light_power_auto_key_). false = «Ninguna».
  bool light_power_auto{true};
  // Cortada a mano o porque la alimentación pasó de ON a OFF sola. Se persiste.
  bool light_maintenance{false};
  int64_t light_maintenance_until{0};  // Epoch UTC. Cero: mantenimiento hasta reanudar.
  // Distancia de la lámpara a la copa en cm (0 = sin medir), cuándo se midió (epoch UTC; 0 = sin fecha) y desde cuántos
  // cm avisar (0 = sin aviso). Es un registro: no cambia ningún control. Sólo POST /light/height los cambia.
  float lamp_height_cm{0.0f};
  int64_t lamp_height_at{0};
  float lamp_height_max_cm{0.0f};
};
constexpr float kMaxLampHeightCm = 500.0f;
constexpr uint32_t kMaxPrimeS = 3600;
constexpr float kMaxLeafOffsetC = 15.0f;  // el offset de hoja va de -15 a 15 °C
constexpr size_t kMaxPointNames = 64;
constexpr size_t kMaxPointSlots = 128;

// Ajustes del master. La contraseña de la web viene apagada de fábrica.
struct MasterSettings {
  std::string telegram_token;
  std::string telegram_chat;
  bool web_password_enabled{false};
  std::string web_password;
  std::string mqtt_host;  // vacío = Zigbee deshabilitado
  uint16_t mqtt_port{1883};
  std::string mqtt_user;
  std::string mqtt_password;
  std::string mqtt_base_topic{"zigbee2mqtt"};
  uint32_t alert_repeat_min{0};        // avisos: el mismo aviso sale como mucho cada N min (1-120); 0 = una sola vez
  uint32_t device_silent_min{5};       // equipo sin señal: aviso tras N min (1-60)
  uint32_t sensor_no_reading_min{10};  // sensor sin lectura: aviso tras N min (1-120)
  uint32_t door_open_min{0};           // puerta abierta: aviso tras N min seguidos (1-240); 0 = sin aviso
  uint32_t light_night_min{10};        // luz en la noche: aviso tras N min seguidos (1-240); 0 = sin aviso
  uint32_t room_down_min{0};           // «se cayó la sala»: callan 3 o más equipos en una ventana de N min (1-10); 0 = apagado, cada uno avisa solo
  float temp_high_c{0.0f};             // temperatura: aviso si algún sensor pasa de N °C (0-50); 0 = sin aviso
  float temp_low_c{0.0f};              // temperatura: aviso si algún sensor baja de N °C (0-50); 0 = sin aviso
  // Avisos relativos al objetivo: 0 desactiva ese umbral; no cambian el control.
  float relative_temp_c{5.0f};
  float relative_rh_pct{15.0f};
  uint32_t relative_co2_ppm{500};
  uint32_t relative_sustain_min{15};
  // Humedad alta absoluta: aviso si la lectura principal de HR pasa de N % (50-100) durante relative_sustain_min; 0 = sin aviso.
  float rh_high_pct{85.0f};
  // Equipo a tope: aviso al día siguiente si un equipo regulado estuvo prendido al menos N % (50-100) del día local; 0 = sin aviso.
  uint32_t duty_high_pct{90};
  // Lámpara caída: aviso si la luz medida baja N % (5-90) en todos los sensores de luz con la orden a la luz sin cambios; 0 = sin aviso.
  uint32_t lamp_drop_pct{0};
  uint32_t signal_max_age_s{180};      // edad máxima de una señal, en s (60-600)
  uint32_t co2_rise_ppm_min{30};       // CO2: subida con la válvula cerrada que bloquea el gas (5-500 ppm/min)
  uint32_t co2_max_ppm{2000};          // CO2: tope que bloquea el gas hasta bajar 100 ppm (500-2000, kCo2HardMaxPpm)
  uint32_t co2_door_min{0};            // CO2: minutos con la puerta abierta que bloquean el gas (1-60; 0 = apagado)
  float co2_flow_l_min{0.0f};          // CO2: caudal del regulador en L/min (0-100); 0 = vacío: sólo segundos, sin litros
  // Principal con respaldo: aviso si difieren más que esto (°C 0,1-5; % HR 0,5-30) durante N min (1-240).
  float pair_diff_temp_c{0.6f};
  float pair_diff_rh{5.0f};
  uint32_t pair_diff_min{15};
  uint32_t node_restarts_hour{3};      // un nodo que se reinicia más de N veces en una hora avisa (0-60; 0 = sin aviso)
  // Arranque escalonado: rol -> segundos entre ON de salidas de esa función. Vacío = apagado.
  // Sólo 0, 30, 60, 120 o 300. Luz, CO₂ y riego no se aceptan.
  std::map<std::string, uint32_t> stagger_on_s;
  // Consigna del aire (aire_setpoint.h): control, franjas y emergencia. De fábrica Manual.
  AireSetpointConfig aire;
};

// Cada sección se escribe como un objeto JSON. read_* devuelve false y un mensaje en español si
// algo no cierra; en ese caso `out` no se toca.
void write_devices(JsonObject root, const std::vector<Device> &devices, bool with_secrets);
// Un equipo con driver que no existe no entra a `out`. Con `held` (arranque) su JSON queda por id para el
// respaldo, y el error lo dice; sin `held` (la API) es un error como cualquier otro ítem roto.
bool read_devices(JsonObjectConst root, std::vector<Device> &out, std::string &error,
                  std::map<std::string, std::string> *held = nullptr);

// El offset de la sala sólo vale para la franja de día; 0 conserva las derivadas de aire.
void write_phases(JsonObject root, const PhaseTable &phases, float leaf_offset_c = 0.0f, bool include_anchors = true);
bool read_phases(JsonObjectConst root, PhaseTable &out, std::string &error, bool restore_anchors = true);
bool read_phase(JsonObjectConst obj, Phase &out, std::string &error, bool effective_targets = false);
void write_phase(JsonObject obj, const Phase &phase, float leaf_offset_c = 0.0f,
                 std::optional<int32_t> ramp_day = std::nullopt);
void write_phase_targets(JsonObject obj, const Phase &phase, int32_t ramp_day, float leaf_offset_c);

void write_controllers(JsonObject root, const std::vector<ControllerConfig> &controllers);
bool read_controllers(JsonObjectConst root, std::vector<ControllerConfig> &out, std::string &error);

// Sensores virtuales: {"virtuals":[{"id":"sobre","op":"average","points":["clima1","bajomesa"]}]}.
// read_virtuals valida la lista entera (validate_virtuals); el choque con los equipos lo mira el Master.
void write_virtuals(JsonObject root, const std::vector<VirtualSensor> &virtuals);
// El POST con renames difiere la validación hasta haber reescrito las fuentes.
bool read_virtuals(JsonObjectConst root, std::vector<VirtualSensor> &out, std::string &error, bool validate = true);

void write_rules(JsonObject root, const std::vector<Rule> &rules);
bool read_rules(JsonObjectConst root, std::vector<Rule> &out, std::string &error);

void write_room_settings(JsonObject root, const RoomSettings &settings);
bool read_room_settings(JsonObjectConst root, RoomSettings &out, std::string &error);
// Sólo flow_check_s, flow_min y grace_s: pisa los que vienen y deja el resto. Con error, `out` no se toca.
bool read_irrigation_settings(JsonObjectConst root, RoomSettings &out, std::string &error);

// with_secrets = false: el token de Telegram y la contraseña salen enmascarados (para la API).
void write_master_settings(JsonObject root, const MasterSettings &settings, bool with_secrets);
bool read_master_settings(JsonObjectConst root, MasterSettings &out, std::string &error, bool settings_patch = false);

const char *to_string(Variable variable);
const char *to_string(SourceOp op);

}  // namespace cp
