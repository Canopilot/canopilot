// Helpers y topes que comparten master.cpp y los master_api_<area>.cpp. No es API pública: sólo la
// incluyen los components/cp_core/master*.cpp. Las definiciones están en master.cpp y en la familia de API correspondiente.
#pragma once
#include "configuration_catalog.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "api_json.h"
#include "master.h"

// La versión del proyecto: sim/build.sh la define con tools/version.sh y, en el ESP32, cp_master con la de VERSION.
#if !defined(CP_VERSION) && __has_include("esphome/core/defines.h")
#include "esphome/core/defines.h"
#endif
#ifndef CP_VERSION
#define CP_VERSION "dev"  // tests de host
#endif

namespace cp {
namespace detail {

inline constexpr const char *kSections[] = {"devices", "phases", "controllers", "virtuals", "rules", "room", "settings", "tasks", "shortcuts"};
// Contraseña ya activa en una instalación nueva. El estado publica sólo el booleano, nunca este texto.
inline constexpr char kFactoryWebPassword[] = "canopilot";
// Avisos de temperatura con los que arranca una instalación nueva (se cambian o se apagan en Ajustes).
inline constexpr float kFactoryTempHighC = 32.0f;
inline constexpr float kFactoryTempLowC = 15.0f;
// Formato de la config guardada y del respaldo. Se sube con cada cambio que rompa lo guardado (un rol o un campo
// renombrado), y el master nuevo migra desde el anterior al cargar. Las secciones sueltas lo llevan aparte, en la
// sección "formato"; sin ella son del 1. Un master nunca carga ni pisa una config de un formato más nuevo que el suyo:
// pasa al volver al binario anterior después de actualizar.
inline constexpr int kConfigFormat = 1;

// Efectos de sala/ajustes: no expone Master, Store ni secciones arbitrarias.
// La sala conserva el primer error por sección en el adaptador HTTP; ajustes devuelve el resultado
// para avisar que sigue vigente en RAM. Aplicar es explícito y corresponde aun si persistir falla.
class ConfigurationEffects {
 public:
  virtual ~ConfigurationEffects() = default;
  virtual void persist_devices() = 0;
  virtual void persist_room() = 0;
  virtual bool persist_settings() = 0;
  virtual void apply() = 0;
  virtual void mqtt_changed() = 0;
};

bool validate_room_update(JsonObjectConst request, const RoomSettings &current, RoomSettings &next, std::string &error);
bool validate_settings_update(JsonObjectConst request, const MasterSettings &current, MasterSettings &next,
                              std::string &error);
// Reciben candidatos validados. Mutan RAM antes de guardar: sin rollback ni transacción entre secciones.
void persist_room_update(const RoomSettings &next, RoomSettings &current, DeviceRegistry &devices,
                         ConfigurationEffects &effects);
bool persist_settings_update(const MasterSettings &next, MasterSettings &current, ConfigurationEffects &effects);

// Operaciones de fases/controladores: entradas de dominio y resultado explícito, sin HTTP ni Store.
// Persistir registra el primer fallo en el adaptador y continúa; aplicar corresponde aun con fallo.
struct ConfigurationResult {
  int status{200};
  std::string error;
};
// Restauración completa: candidatos nuevos, nunca una mezcla con el estado vigente.
// No usa las operaciones de edición: sus reglas de merge, referencias y persistencia son distintas.
struct PreparedRestore {
  std::vector<Device> devices;
  std::set<std::string> decommissioned;
  std::vector<Device> archived_outputs;
  PhaseTable phases;
  std::vector<ControllerConfig> controllers;
  std::vector<VirtualSensor> virtuals;
  std::vector<Rule> rules;
  std::vector<SavedTask> tasks;
  std::vector<SavedShortcut> shortcuts;
  RoomSettings room;
  MasterSettings settings;
  bool factory_rules{false};
  bool leaf_offset_present{false};
  std::vector<std::string> irrigate_rules;
};
// Vista de sólo lectura para serializar sin acoplar el respaldo a Master ni a Store.
struct BackupConfiguration {
  const DeviceRegistry &registry;
  const std::map<std::string, std::string> &unknown_devices;
  const PhaseTable &phases;
  const std::vector<ControllerConfig> &controllers;
  const std::vector<VirtualSensor> &virtuals;
  const std::vector<Rule> &rules;
  bool factory_rules;
  const std::vector<SavedTask> &tasks;
  const std::vector<SavedShortcut> &shortcuts;
  const RoomSettings &room;
  const MasterSettings &settings;
};
// Con error deja out intacto. No aplica, no guarda y no reescribe el JSON recibido.
ConfigurationResult prepare_restore(JsonObjectConst root, PreparedRestore &out);
std::string write_backup(const BackupConfiguration &state);
std::vector<SavedShortcut> default_shortcuts();
std::set<std::string> read_decommissioned(JsonObjectConst obj);
std::vector<Device> read_archived_outputs(JsonObjectConst obj);
void write_archived_outputs(JsonObject obj, const std::vector<Device> &devices);
std::string formato_mas_nuevo(const char *que, int formato);

class ClimateConfigurationEffects {
 public:
  virtual ~ClimateConfigurationEffects() = default;
  virtual void persist_phases() = 0;
  virtual void persist_controllers() = 0;
  virtual void apply() = 0;
  virtual bool archive_cycle(const std::vector<CycleEntry> &cycle, const std::string &close_on,
                             const WallTime &wall) = 0;
};
ConfigurationResult update_phases(JsonObjectConst request, Room &room, std::vector<ControllerConfig> &controllers,
                                  const std::vector<Rule> &rules, const WallTime &wall, uint32_t now_ms,
                                  ClimateConfigurationEffects &effects);
ConfigurationResult activate_phase(JsonObjectConst request, Room &room, const WallTime &wall, uint32_t now_ms,
                                   ClimateConfigurationEffects &effects);
ConfigurationResult schedule_phase(JsonObjectConst request, PhaseTable &phases, const WallTime &wall,
                                   ClimateConfigurationEffects &effects);
ConfigurationResult update_cycle(JsonObjectConst request, PhaseTable &phases, const WallTime &wall,
                                 ClimateConfigurationEffects &effects);
ConfigurationResult update_controllers(JsonObjectConst request, std::vector<ControllerConfig> &controllers,
                                       const PhaseTable &phases, const std::vector<Rule> &rules, bool co2_sensor_linked,
                                       const ConfigurationCatalog &catalog, ClimateConfigurationEffects &effects);

// Políticas separadas: reglas aplican aun con fallo; tareas revierten RAM;
// atajos sólo cambian definiciones, nunca la copia/registro de ejecución activo.
class RulesConfigurationEffects {
 public:
  virtual ~RulesConfigurationEffects() = default;
  virtual void persist_rules() = 0;
  virtual void apply() = 0;
};
class TasksConfigurationEffects {
 public:
  virtual ~TasksConfigurationEffects() = default;
  virtual bool persist_tasks() = 0;
};
class ShortcutsConfigurationEffects {
 public:
  virtual ~ShortcutsConfigurationEffects() = default;
  virtual void persist_shortcuts() = 0;
};
ConfigurationResult update_rules(JsonObjectConst request, std::vector<Rule> &rules, bool &factory_rules,
    const std::vector<ControllerConfig> &controllers, const PhaseTable &phases,
    const ConfigurationCatalog &catalog, RulesConfigurationEffects &effects);
ConfigurationResult enable_rule(JsonObjectConst request, std::vector<Rule> &rules,
    const std::vector<ControllerConfig> &controllers, const PhaseTable &phases,
    const ConfigurationCatalog &catalog, RulesConfigurationEffects &effects);
ConfigurationResult update_tasks(JsonObjectConst request, std::vector<SavedTask> &tasks, TasksConfigurationEffects &effects);
// «keep» son las plantillas ocultas: no viajaron por la web y se conservan mientras quepan.
ConfigurationResult update_shortcuts(JsonObjectConst request, std::vector<SavedShortcut> &shortcuts,
                                     ShortcutsConfigurationEffects &effects, const std::vector<SavedShortcut> &keep = {});
constexpr size_t kMaxShortcuts = 4;

// Plantillas de fábrica ocultas: sin tocar y mientras falte algo que usan (una salida o el sensor de luz; un destino
// de atajo sin salidas). No salen por la API; guardar el resto las conserva, y aparecen solas al existir lo que usan.
bool hidden_factory_rule(const Rule &rule, const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                         const PhaseTable &phases, const ConfigurationCatalog &catalog);
std::vector<Rule> visible_rules(const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                                const PhaseTable &phases, const ConfigurationCatalog &catalog);
std::vector<SavedShortcut> hidden_shortcuts(const std::vector<SavedShortcut> &shortcuts, const Room &room);
std::vector<SavedShortcut> visible_shortcuts(const std::vector<SavedShortcut> &shortcuts, const Room &room);

// Configuración de equipos: estado explícito y efectos acotados, sin acceso a Master/Store.
// Confirmar un equipo no usa efectos: arma una propuesta sobre copias y el master la guarda en una sola unidad.
struct EquipmentConfigurationState {
  DeviceRegistry &devices;
  RoomSettings &room;
  std::vector<Rule> &rules;
  std::vector<ControllerConfig> &controllers;
  std::vector<VirtualSensor> &virtuals;
};
// Lo que deja la confirmación de un equipo: el estado nuevo completo, sin haber tocado el vigente.
struct EquipmentConfirmation {
  DeviceRegistry devices;
  RoomSettings room;
  std::vector<Rule> rules;
  std::vector<ControllerConfig> controllers;
  std::vector<VirtualSensor> virtuals;
  std::string previous_id, id;
  std::vector<EntityLink> previous_links;
  std::vector<std::string> forget_signals;
  bool references_changed{false};
};
class EquipmentConfigurationEffects {
 public:
  virtual ~EquipmentConfigurationEffects() = default;
  virtual void persist_rules() = 0;
  virtual void persist_controllers() = 0;
  virtual void persist_virtuals() = 0;
  virtual void apply() = 0;
  virtual void forget_signal(const std::string &key) = 0;
  virtual void probe_device(const Device &device) = 0;
};
// probe: sonda del alta (devices/probe); la misma dirección con una sonda en curso no es un error.
ConfigurationResult add_device(JsonObjectConst request, DeviceRegistry &devices, EquipmentConfigurationEffects &effects,
                               bool probe = false);
ConfigurationResult prepare_device_confirmation(JsonObjectConst request, const EquipmentConfigurationState &state,
                                                const DeviceGateway &gateway, EquipmentConfirmation &next);
ConfigurationResult update_virtuals(JsonObjectConst request, EquipmentConfigurationState state,
                                    EquipmentConfigurationEffects &effects);
// Por qué la válvula de CO2 no puede ir a ese borne: está en NC, o el nodo no dijo cómo está (known = false).
std::string valve_contact_error(const std::string &channel, bool known = true);
bool co2_sensor_linked(const DeviceRegistry &devices, const DeviceGateway &gateway,
                       const std::string &device_id, const std::vector<EntityLink> &links);
// Nombres/slots conservan su política distinta: rollback de RAM si room no se guarda.
class PointConfigurationEffects {
 public:
  virtual ~PointConfigurationEffects() = default;
  virtual bool persist_room() = 0;
  virtual void apply_names(const std::map<std::string, std::string> &names) = 0;
};
ConfigurationResult assign_point_slots(const DeviceRegistry &devices, RoomSettings &room, PointConfigurationEffects &effects);
ConfigurationResult update_point_name(JsonObjectConst request, RoomSettings &room, PointConfigurationEffects &effects);

constexpr int kAtajoMinMinutos = 1, kAtajoMaxMinutos = 1440;  // minutos de un atajo
constexpr float kPruebaBombaMaxS = 10.0f;                      // prueba de bomba manual
constexpr float kPruebaRiegoMaxS = 300.0f;                     // prueba de riego manual
constexpr uint32_t kTelegramEsperaMs = NotificationDelivery::kWaitMs;                  // espera de la prueba de Telegram
constexpr size_t kMaxSenalesGrafico = 16;                      // señales por consulta de historial (la web las recorta)
constexpr int kFaseNuevaLightMinutes = 720, kFaseNuevaDiaTempC = 24, kFaseNuevaNocheTempC = 20, kFaseNuevaRh = 60;
constexpr size_t kMaxViews = 10, kMaxViewBytes = 1024;

bool read_saved_tasks(JsonVariantConst value, std::vector<SavedTask> &tasks, std::string &error);
void write_saved_tasks(JsonArray target, const std::vector<SavedTask> &tasks);
bool read_saved_views(JsonVariantConst value, std::vector<std::string> &views, std::string &error);
bool read_saved_screen(JsonVariantConst value, std::string &screen, std::string &error);
void write_saved_views(JsonArray target, const std::vector<std::string> &views);
void write_decommissioned(JsonObject obj, const std::set<std::string> &names);
void write_shortcuts(JsonObject root, const std::vector<SavedShortcut> &shortcuts);
bool read_shortcuts(JsonObjectConst root, std::vector<SavedShortcut> &shortcuts, std::string &error);
void record_pass(PhaseTable &phases, const std::string &previous, const Phase &p);
bool rule_references_valid(const std::vector<Rule> &rules, std::string &error);
// Validación por catálogo al guardar/habilitar, sin exigir lecturas. selected vacío valida el lote;
// con id valida sólo esa regla y las que pueda habilitar, conservando las referencias contra el lote completo.
std::vector<std::string> rule_problems(const std::vector<Rule> &rules, const std::vector<ControllerConfig> &controllers,
                                       const PhaseTable &phases, const ConfigurationCatalog &catalog,
                                       const std::string &selected = "");
// 409 al quitar un controlador o una fase: el aviso con el nombre de la primera regla que la usa; "" si ninguna.
std::string rule_using_controller(const std::vector<Rule> &rules, const std::string &controller);
std::string rule_using_phase(const std::vector<Rule> &rules, const std::string &phase);
// Renombrar una fase: las condiciones «fase» y las acciones «cambiar objetivo» pasan al nombre nuevo. true si tocó alguna.
bool rename_phase_in_rules(std::vector<Rule> &rules, const std::string &from, const std::string &to);
std::vector<std::string> rules_with_irrigate(JsonObjectConst root);
bool sobre_riego(const Action &a, const std::vector<std::string> &outputs);

}  // namespace detail
}  // namespace cp

namespace cp {
namespace master_detail {
void write_shortcut_definition(JsonObject out, const SavedShortcut &shortcut);
}  // namespace master_detail
}  // namespace cp

namespace cp {
// Sólo este puente conoce Master; la política recibe ConfigurationEffects.
class Master::ConfigurationAdapter final : public detail::ConfigurationEffects {
 public:
  ConfigurationAdapter(Master &master, ApiCtx &context) : master_(master), context_(context) {}
  void persist_devices() override;
  void persist_room() override;
  bool persist_settings() override;
  void apply() override;
  void mqtt_changed() override;

 private:
  Master &master_;
  ApiCtx &context_;
};
}  // namespace cp

namespace cp {
class Master::ClimateConfigurationAdapter final : public detail::ClimateConfigurationEffects {
 public:
  ClimateConfigurationAdapter(Master &master, ApiCtx &context) : master_(master), context_(context) {}
  void persist_phases() override;
  void persist_controllers() override;
  void apply() override;
  bool archive_cycle(const std::vector<CycleEntry> &cycle, const std::string &close_on,
                     const WallTime &wall) override;
 private:
  Master &master_;
  ApiCtx &context_;
};
}  // namespace cp

namespace cp {
class Master::RulesConfigurationAdapter final : public detail::RulesConfigurationEffects {
 public:
  RulesConfigurationAdapter(Master &master, ApiCtx &context) : master_(master), context_(context) {}
  void persist_rules() override;
  void apply() override;
 private:
  Master &master_;
  ApiCtx &context_;
};
class Master::TasksConfigurationAdapter final : public detail::TasksConfigurationEffects {
 public:
  explicit TasksConfigurationAdapter(Master &master) : master_(master) {}
  bool persist_tasks() override;
 private:
  Master &master_;
};
class Master::ShortcutsConfigurationAdapter final : public detail::ShortcutsConfigurationEffects {
 public:
  ShortcutsConfigurationAdapter(Master &master, ApiCtx &context) : master_(master), context_(context) {}
  void persist_shortcuts() override;
 private:
  Master &master_;
  ApiCtx &context_;
};
}  // namespace cp

namespace cp {
class Master::EquipmentConfigurationAdapter final : public detail::EquipmentConfigurationEffects {
 public:
  EquipmentConfigurationAdapter(Master &master, ApiCtx &context) : master_(master), context_(context) {}
  void persist_rules() override;
  void persist_controllers() override;
  void persist_virtuals() override;
  void apply() override;
  void forget_signal(const std::string &key) override;
  void probe_device(const Device &device) override;
 private:
  Master &master_;
  ApiCtx &context_;
};
class Master::PointConfigurationAdapter final : public detail::PointConfigurationEffects {
 public:
  explicit PointConfigurationAdapter(Master &master) : master_(master) {}
  bool persist_room() override;
  void apply_names(const std::map<std::string, std::string> &names) override;
 private:
  Master &master_;
};
}  // namespace cp

namespace cp {
namespace master_detail {

extern const char *const kNoSePisa;

}  // namespace master_detail
}  // namespace cp
