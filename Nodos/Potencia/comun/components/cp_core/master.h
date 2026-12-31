// El master sin hardware: registro de dispositivos, drivers, sala, config
// persistida por secciones, API JSON de la web, datalog y Telegram. cp_master lo envuelve con la red,
// la SD y NVS de verdad; el simulador lo usa tal cual en la PC.
#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "api_response.h"
#include "config_json.h"
#include "datalog.h"
#include "devices.h"
#include "gateway.h"
#include "history_query.h"
#include "io.h"
#include "notification_delivery.h"
#include "room.h"
#include "zigbee2mqtt.h"

namespace cp {

namespace detail { struct ConfigurationResult; }

struct SavedTask {
  std::string id;
  std::string name;
  std::string path;
  std::string body_json;
  bool review{false};
  std::string icon{};
};

struct SavedShortcut {
  std::string id;
  std::string name;
  int minutes{1};
  std::vector<ShortcutAction> actions;
  std::string icon{};
};

// Secciones de config (NVS en target): devices, phases, controllers, virtuals, rules, room, settings, tasks, shortcuts.
enum class StoreRead : uint8_t { FOUND, ABSENT, READ_FAILED };

class Store {
 public:
  virtual ~Store() = default;
  virtual bool load(const std::string &section, std::string &data) = 0;
  // Compatibilidad de almacenes/fakes anteriores. Los backends reales distinguen ausencia de falla.
  virtual StoreRead read_status(const std::string &section, std::string &data) {
    return this->load(section, data) ? StoreRead::FOUND : StoreRead::ABSENT;
  }
  virtual bool save(const std::string &section, const std::string &data) = 0;
};

// Pone en hora el reloj del master con la hora del celular (sólo si no hay hora válida).
class ClockSetter {
 public:
  virtual ~ClockSetter() = default;
  virtual void set_epoch(int64_t epoch_s) = 0;
};

// Guarda la red WiFi del master. En target: save_wifi_sta de ESPHome y reinicio a los 2 s, así la red
// nueva se prueba enseguida (si ya está conectado, save_wifi_sta no reconecta). Si no conecta, el master
// levanta su AP de rescate con clave (receta master).
class WifiSaver {
 public:
  virtual ~WifiSaver() = default;
  virtual void save_wifi(const std::string &ssid, const std::string &password) = 0;
};

// Lo que api_ arma para sus areas (master_api_<area>.cpp): la peticion ya leida y dos errores compartidos.
// Las referencias apuntan a locales de api_: el ApiCtx vive sólo durante la llamada.
struct ApiCtx {
  bool get;
  bool post;
  const std::string &path;
  const std::string &query;
  const WallTime &wall;
  uint32_t now_ms;
  JsonObjectConst req;
  std::string &error;
  std::string &save_error;
};

class Master {
 public:
  Master(Store *store, DataLog *datalog, ClockSetter *clock_setter);

  // Carga la config guardada; lo que falta o no se puede leer queda de fábrica.
  void begin();
  // Recupera de los CSV de dos días antes a dos después el último seq de cada analysis_context (los empates de un
  // mismo segundo tras reiniciar). La PC la llama antes de arrancar sus hilos, fuera del mutex del tick; si nadie la
  // llama, lo hace sola la primera vez que emite un contexto con hora válida. Después vive en memoria.
  void preload_analysis_context(const WallTime &wall);
  void set_wifi_saver(WifiSaver *saver) { this->wifi_saver_ = saver; }

  void tick(const WallTime &wall, uint32_t now_ms);
  // Antes de reponer de a uno los segundos que pasaron sin tick (ver Alerts::note_stall).
  void note_stall(uint32_t from_ms, uint32_t to_ms) { this->room_.alerts().note_stall(from_ms, to_ms); }

  // ---- entradas de la red ----
  void on_discovered(DriverKind driver, const std::string &host, const std::string &name, bool cp_node,
                     uint32_t now_ms, uint16_t port = 80);
  // Un resultado de mDNS. esphome_txt: la TXT del _http trae config_hash (ESPHome sin api:).
  // _esphomelib anuncia el puerto de la API nativa (6053): el equipo se registra en el puerto de su
  // _http._tcp si apareció, o en 80.
  enum class MdnsService : uint8_t { ESPHOMELIB, HTTP, SHELLY };
  void on_mdns(MdnsService service, const std::string &host, const std::string &name, uint16_t port,
               bool esphome_txt, uint32_t now_ms);
  // Lo que el host sabe del descubrimiento: apagado, buscando (todavía sin pasada) o una pasada terminada.
  // Sin ningún aviso, Equipos dice «sin información».
  enum class MdnsReport : uint8_t { OFF, SEARCHING, PASS };
  void on_mdns_report(MdnsReport report, uint32_t now_ms);
  // endpoint_revision: la del equipo cuando se abrió el stream. Si el equipo ya cambió de host o puerto, el evento se descarta.
  void on_esphome_event(const std::string &device_id, const SseEvent &event, const WallTime &wall, uint32_t now_ms,
                        uint32_t sse_connection = 0, std::optional<uint32_t> endpoint_revision = std::nullopt);
  // Respuesta a un pedido de take_outbox (status < 0: no hubo respuesta).
  void on_response(const HttpRequest &request, int status, const std::string &body, const WallTime &wall,
                   uint32_t now_ms);

  // Pedidos HTTP pendientes: órdenes, latidos, sondeos y avisos de Telegram.
  std::vector<HttpRequest> take_outbox();
  void on_mqtt_message(const std::string &topic, const std::string &payload, const WallTime &wall, uint32_t now_ms);
  void on_mqtt_status(bool connected, const std::string &error, uint32_t now_ms) { this->zigbee_.on_status(connected, error, now_ms); }
  void set_mqtt_supported(bool supported) { this->zigbee_.set_supported(supported); }
  // Las cámaras las atiende el master de PC; el ESP32 no tiene /cp/api/cameras. Va al estado como "cameras".
  void set_cameras_supported(bool supported) { this->cameras_supported_ = supported; }
  // Descartes de las colas de red y SSE (lo cuenta el componente); va al estado como "dropped".
  void set_transport_drops(uint32_t drops) { this->transport_drops_ = drops; }
  // Lo que no se pudo cargar de la config al arrancar; va al estado como "config_errors".
  const std::vector<std::string> &config_errors() const { return this->config_errors_; }
  // Con el reloj del transporte (monotónico, el mismo de tick): lo vencido no sale. Sin argumento, el del último tick.
  std::vector<MqttPublish> take_mqtt_outbox(uint32_t now_ms) { return this->zigbee_.take_outbox(now_ms); }
  std::vector<MqttPublish> take_mqtt_outbox() { return this->take_mqtt_outbox(this->last_now_ms_); }
  uint32_t mqtt_generation() const { return this->mqtt_generation_; }
  // Sube al restaurar un respaldo: el host reabre los streams SSE y el volcado inicial devuelve lo que los nodos
  // muestran (consignas, protocolo del aire, estados), como en un arranque. La sala restaurada empieza sin eso.
  uint32_t streams_generation() const { return this->streams_generation_; }

  // ---- web ----
  // path sin query ("/cp/api/state"), query sin "?" ("key=clima1/temp"), body JSON.
  // authorization: el header "Authorization" tal cual llegó. Con la contraseña activa, sin credencial
  // válida responde 401 (usuario "admin"); la página también la pide.
  ApiResponse api(const std::string &method, const std::string &path, const std::string &query,
                  const std::string &body, const WallTime &wall, uint32_t now_ms,
                  const std::string &authorization = "");
  bool authorized(const std::string &authorization) const;
  // Cuerpo HTML del 401 de la página: nombra al usuario y, mientras siga la de fábrica, la contraseña.
  std::string login_page(bool clave_mala = false) const;
  // Adaptador PC: llamar autorizado y bajo el mutex de Master. nullopt conserva el historial legado.
  // Sólo prepara datos propios; no lee DataLog. El llamador ejecuta query_history tras liberar el mutex.
  std::optional<HistoryQueryContext> prepare_history(const std::string &query, const WallTime &wall,
                                                    uint32_t now_ms);

  Room &room() { return this->room_; }
  DeviceRegistry &registry() { return this->registry_; }
  const DeviceGateway &gateway() const { return this->gateway_; }
  const MasterSettings &settings() const { return this->settings_; }
  const ChartRing &chart() const { return this->chart_; }

 private:
  void step_phase_plan_(const WallTime &wall, uint32_t now_ms);
  void review_inventory_(Device &device, const WallTime &wall, uint32_t now_ms);
  void review_inventory_alerts_();
  // La válvula de CO2 en un borne en NC: aviso hasta que el nodo informe NA. El master no le cambia el contacto solo.
  void review_valve_contact_();
  void apply_new_irrigation_limit_(const Device &device);
  // El equipo reporta 0 y el master tiene otro máximo pedido: aviso, y al reaparecer el equipo se lo reenvía.
  void review_irrigation_limit_(const Device &device, bool reappeared);
  std::set<std::string> new_irrigation_limits_;
  class IoAdapter : public DeviceIo {
   public:
    explicit IoAdapter(Master *m) : master_(m) {}
    bool send(const Command &command, std::string &reason) override;
    OutputReport expected_report(const Command &command) const override;
    IrrigationAdmission admit_irrigation(const std::string &slot, int32_t day) override;
    void rule_time_fired() override;
    void set_setting(const std::string &output, const std::string &entity, const std::string &value,
                     const std::string &cause) override;

   private:
    Master *master_;
  };
  class NotifyAdapter : public Notifier {
   public:
    explicit NotifyAdapter(Master *m) : master_(m) {}
    void notify(const std::string &text) override;
    void notify_alert(const std::string &text, const std::string &key, uint32_t occurrence) override;
    bool configured() const override;

   private:
    Master *master_;
  };
  class LogAdapter : public DataLog {
   public:
    explicit LogAdapter(Master *m) : master_(m) {}
    void append(const LogRecord &record) override;
   private:
    Master *master_;
  };
  struct HistoryAction { LogRecord record; bool start; };

  class ConfigurationAdapter;
  class ClimateConfigurationAdapter;
  class RulesConfigurationAdapter;
  class TasksConfigurationAdapter;
  class ShortcutsConfigurationAdapter;
  class EquipmentConfigurationAdapter;
  class PointConfigurationAdapter;
  void apply_room_config_();
  std::string backup_json_() const;
  ApiResponse restore_(JsonObjectConst root, bool persist, const WallTime &wall = {}, uint32_t now_ms = 0);
  void persist_time_rules_();
  void restore_time_rules_();
  void load_shortcut_();
  bool save_shortcut_();
  // Manuales sin plazo que sobreviven al reinicio (master_manuales.cpp).
  void load_manuals_();
  bool read_manuals_();
  void discard_saved_manuals_();
  std::string manuals_json_() const;
  void persist_manuals_(uint32_t now_ms);
  void restore_manuals_(const WallTime &wall, uint32_t now_ms);
  void forget_saved_manual_(const std::string &output, uint32_t now_ms);
  // Valida y reclama una orden manual con el cuerpo de POST /manual.
  ApiResponse order_manual_(JsonObjectConst req, const WallTime &wall, uint32_t now_ms);
  std::map<std::string, JsonDocument> pending_manuals_;  // leídos del disco, todavía sin aplicar
  std::optional<std::string> manuals_saved_;  // lo que hay en el disco
  std::optional<uint32_t> manuals_failed_ms_;
  bool manuals_tried_{false};
  bool manuals_unread_{false};   // el disco no dejó leer el archivo
  uint32_t manuals_read_ms_{0};
  void load_views_();
  void load_notes_();
  // newest_first: la API las da de nueva a vieja; el almacén las guarda en orden de llegada.
  std::string notes_json_(bool newest_first) const;
  // GET /cp/api/irrigation/zones: preparación por zona (master_api_riego.cpp).
  std::string irrigation_zones_json_(uint32_t now_ms) const;
  void update_shortcut_(const WallTime &wall, uint32_t now_ms);
  // Consigna del aire (master_aire.cpp): junta lo que mira AireSetpoint, manda lo que pide y levanta sus avisos.
  void step_aire_(const WallTime &wall, uint32_t now_ms);
  AireIdle aire_assistant_(const Device &device) const;  // SEARCHING o SETUP mientras se elige el protocolo del nodo Aire
  void send_aire_node_(const Device &device, const AireSetpointActions &act, bool was_emergency, const WallTime &wall,
                       uint32_t now_ms);
  void send_aire_ir_(const AireSetpointActions &act, bool manual_on, bool was_emergency, const WallTime &wall,
                     uint32_t now_ms);
  void load_aire_learning_();
  void save_aire_learning_();
  // Conteo de en banda por franja: sobrevive a un reinicio o a un corte de luz.
  void step_band_counts_(const WallTime &wall, uint32_t now_ms);
  // Cuenta del gas de CO2: se guarda cada 10 min si cambió, y al instante con un tubo nuevo.
  void step_co2_usage_(uint32_t now_ms);
  bool save_co2_usage_();
  uint32_t co2_usage_saved_ms_{0};
  std::string band_counts_raw_;
  bool band_counts_restored_{false};
  uint32_t band_counts_saved_ms_{0};
  // Ajustes de un equipo que pide una regla (master_regla_ajuste.cpp): uno por salida y ajuste, hasta que el nodo confirma.
  struct RuleSettingOrder {
    std::string value, cause;
    uint32_t fired_ms{0};
    std::optional<uint32_t> sent_ms;
  };
  using RuleSettingKey = std::pair<std::string, std::string>;  // salida, ajuste
  bool rule_armed_(const Rule &rule);
  void review_rule_settings_(const WallTime &wall, uint32_t now_ms);
  void step_rule_settings_(const WallTime &wall, uint32_t now_ms);
  bool rule_setting_done_(const RuleSettingKey &key, RuleSettingOrder &order, const WallTime &wall, uint32_t now_ms);
  void forget_rule_setting_(const std::string &device, const std::string &entity);
  std::map<RuleSettingKey, RuleSettingOrder> rule_settings_;
  std::map<RuleSettingKey, std::deque<uint32_t>> rule_settings_sent_;  // envíos de la última hora, para el tope
  // Reinicios de nodos (master_reinicios.cpp): los pasa al historial con su motivo y avisa si son demasiados.
  void step_restarts_(const WallTime &wall, uint32_t now_ms);
  void step_log_unsaved_(uint32_t now_ms);
  // Tope de CO2 por hora del nodo (sólo avisa): el tope que publica el equipo y lo usado en la última hora.
  bool co2_hour_cap_(const Device &d, float &cap) const;
  bool co2_hour_used_(const Device &d, uint32_t now_ms, float &used) const;
  void step_co2_hour_(uint32_t now_ms);
  std::vector<std::string> aire_points_() const;
  float aire_canopy_(uint32_t now_ms);
  float aire_outlet_(const Device &device, uint32_t now_ms) const;
  void aire_humidity_(AireSetpointInput &in);
  // El aire del módulo: el nodo Aire, si no un climate/ de ESPHome, si no el IRHVAC de un Tasmota (en ese orden, uno
  // solo). Un nodo que todavía no contestó cuenta sólo con allow_unseen; igual les gana a los otros dos.
  const Device *aire_equipment_(std::string &output, bool allow_unseen = false, AireVia *via = nullptr) const;
  bool aire_role_linked_() const;
  std::vector<std::string> aire_role_keys_() const;  // salidas con rol aire en equipos confirmados que lo admiten
  void refresh_aire_modulo_();  // la salida del aire que la sala no apaga por «sin dueño», antes de su despacho
  void apply_aire_forced_off_(uint32_t now_ms);
  bool set_aire_forced_off_(bool forced_off, uint32_t now_ms);
  std::optional<ApiResponse> validate_aire_fixed_(JsonObjectConst req, const AireSetpointConfig &next);
  ApiResponse confirm_aire_equipment_(JsonObjectConst req, const WallTime &wall, uint32_t now_ms);
  ApiResponse save_irhvac_vendor_(const std::string &id, const std::string &vendor, const WallTime &wall);
  void write_aire_(JsonObject out, uint32_t now_ms) const;
  void write_shortcut_(JsonObject root, const WallTime &wall, uint32_t now_ms) const;
  bool shortcut_active_(const WallTime &wall, uint32_t now_ms) const;
  // La hora del master: la real, o la estimada si arrancó sin SNTP (ver effective_wall_ en master.cpp).
  WallTime effective_wall_(const WallTime &wall, uint32_t now_ms);
  void load_clock_();
  void save_clock_(uint32_t now_ms);
  std::string heartbeat_body_(const WallTime &wall, uint32_t now_ms) const;
  bool save_(const std::string &section);
  // Guarda `after` (la config completa) como una sola unidad si bundle, o sólo `section` si no.
  bool persist_config_(const std::string &section, const std::string &after, bool bundle);
  // Config de antes del offset de sala: sin el campo en la sala, toma el leaf_offset del primer controlador de VPD
  // habilitado y lo deja para guardar en el próximo tick.
  void migrate_leaf_offset_();
  // Hasta la 0.9.1 la sala de fábrica se llamaba «cuarto»: la que conserva ese nombre pasa a kFactoryRoomId con sus
  // equipos, y queda para guardar en el próximo tick. Se borra cuando ningún master conserve el nombre viejo.
  void migrate_factory_room_();
  // Guarda el ciclo que cierra en `close_on` como ciclo-N antes de reiniciarlo. Sin pasadas o de cero días no
  // guarda nada. false si el almacén falla: el llamador no reinicia.
  bool archive_cycle_(const std::vector<CycleEntry> &cycle, const std::string &close_on, const WallTime &wall);
  // GET /cp/api/cycle/archive: la lista (n, inicio, fin, dias) o, con n, el ciclo entero.
  ApiResponse cycle_archive_(const std::string &query);
  IrrigationAdmission record_irrigation_(const std::string &slot, int32_t day);
  void load_irrigation_active_();
  void persist_irrigation_active_(uint32_t now_ms);
  uint32_t irrigation_active_id_{0};
  int irrigation_active_zone_{0};
  std::string irrigation_confirmed_stage_;
  int irrigation_boot_zone_{0};
  std::string irrigation_boot_stage_;
  std::string irrigation_active_saved_;
  // Arranque: carga una sección leída del almacén; lo que no entra queda en config_errors_.
  void load_section_(const std::string &section, JsonObjectConst root);
  void report_config_(const std::string &section, const std::string &message);
  void check_controller_clashes_();
  // Arranque: avisa en config_errors las referencias de las reglas cargadas que ya no existen (no las borra).
  void check_rule_references_();
  // Salidas de equipos confirmados que el gateway reconoce: las únicas que una regla puede usar.
  std::set<std::string> confirmed_outputs_() const;
  ApiResponse api_(const std::string &method, const std::string &path, const std::string &query,
                   const std::string &body, const WallTime &wall, uint32_t now_ms);
  std::optional<ApiResponse> api_general_(ApiCtx &c);
  std::optional<ApiResponse> api_manual_(ApiCtx &c);
  std::optional<ApiResponse> api_riego_(ApiCtx &c);
  std::optional<ApiResponse> api_equipos_(ApiCtx &c);
  // Lo que una reasignación de salidas tiene que soltar en RAM (cola, arbitraje) una vez guardado el equipo.
  struct OutputReview {
    std::set<std::string> outputs, same_binding, causes;
  };
  // Qué deja en revisión cambiar las salidas de un equipo: las salidas que se sueltan y, sobre COPIAS, las reglas y tareas
  // que las usaban. Nada toca RAM hasta que quien lo aplica guarda (confirmar: junto con el equipo; el resto: review_output_changes_).
  struct OutputReviewPlan {
    OutputReview release;
    std::vector<Rule> rules;
    std::vector<SavedTask> tasks;
    size_t rules_count{0}, tasks_count{0};
  };
  OutputReviewPlan plan_output_review_(const Device &before, const std::vector<EntityLink> &after) const;
  // Para quitar, limpiar y el inventario: guarda la revisión, la instala y suelta cola y arbitraje.
  bool review_output_changes_(const Device &before, const std::vector<EntityLink> &after, ApiCtx &c,
                              size_t &rules, size_t &tasks);
  void release_reviewed_outputs_(const OutputReview &review, uint32_t now_ms);
  std::optional<ApiResponse> api_fases_(ApiCtx &c);
  std::optional<ApiResponse> api_control_(ApiCtx &c);
  std::optional<ApiResponse> api_ajustes_(ApiCtx &c);
  std::optional<ApiResponse> api_datos_(ApiCtx &c);
  // rige: si no se puede guardar, el cambio igual queda en memoria y el 500 lo dice («Aplicado, pero…»). El que lo deshace manda false.
  void api_save_(ApiCtx &c, const std::string &section, bool rige = true);
  ApiResponse api_ok_(ApiCtx &c);
  void config_event_(const std::string &before, const std::string &after, const std::string &actor,
                     const std::string &reason, const WallTime &wall, uint32_t now_ms);
  void event_(const std::string &id, const std::string &value, const std::string &cause,
              const WallTime &wall, uint32_t now_ms,
              LogKind kind = LogKind::EVENT);
  void capture_analysis_context_(const WallTime &wall, uint32_t now_ms);
  ApiResponse state_(const WallTime &wall, uint32_t now_ms);
  HistoryQueryContext history_snapshot_(const std::string &query, const WallTime &wall) const;
  ApiResponse history_data_(const std::string &query, const WallTime &wall);
  ApiResponse error_(int status, const std::string &message);
  // Con campo: la clave del dato que falló, para que la web abra su plegable y le dé el foco.
  ApiResponse error_(int status, const std::string &message, const std::string &campo);
  void probe_cp_node_(const Device &device);
  // Sondas del alta: promueve la que contestó, descarta la que falló o venció y guarda el resultado un rato.
  void review_probes_(uint32_t now_ms);
  void name_discovered_();
  // Muda el equipo a host:port de una vez (sonda con replace que contestó): guarda o deja todo como estaba.
  bool move_endpoint_(const std::string &id, DriverKind driver, const std::string &host, uint16_t port);
  // Revisión pendiente tras restaurar, mudar o reemplazar (GET views «revision»): la ven todos los navegadores hasta «Listo».
  void set_review_(const char *kind, const std::string &device, const WallTime &wall);
  bool store_views_(const std::vector<std::string> &views, const std::string &pantalla, const std::string &revision);
  void write_discovery_(JsonObject root, uint32_t now_ms) const;
  // Confirmar un equipo (master_equipment.cpp): propuesta sobre copias, guardado en una unidad, y recién ahí RAM y cola.
  // rules/tasks_to_review cuentan lo que la reasignación de salidas dejó en revisión; con un error quedan en 0.
  detail::ConfigurationResult confirm_device_(ArduinoJson::JsonObjectConst request, ApiCtx &c, size_t &rules_to_review,
                                              size_t &tasks_to_review);
  // Protección de salidas (master_protection.cpp): ajustes que el nodo tiene que publicar antes de prender un compresor.
  bool sync_output_protection_(const Device &device, const EntityLink &link, bool reset);
  void sync_confirmed_protection_(const Device &device, const EntityLink &link, bool changed, bool protection_changed);
  void queue_protection_(const Device &device, const EntityLink &link, const std::string &entity, float value, bool force);
  void on_protection_report_(const Device &device, const EsphomeState &state);
  void on_protection_response_(const HttpRequest &request, int status, const std::string &body);
  // Pedidos GET del piso apagado que cierran un pedido sin eco al vencer (no escriben).
  void queue_protection_reads_(uint32_t now_ms);
  void refresh_protection_blocks_();
  void refresh_equipment_minimums_();
  // true si la orden no puede salir (atajo o protección) y hay que descartarla. Un ON frenado por la protección ya figura
  // como enviado en el árbitro: se olvida, o al confirmarse la protección no se repetiría hasta el reafirmado.
  bool drop_blocked_command_(const HttpRequest &request);
  void write_protection_updates_(ArduinoJson::JsonObject object, const Device &device, uint32_t now_ms) const;
  void discard_protection_writes_(const std::string &device, const std::string &output = {});
  struct ProtectionWrite {
    std::string output;
    float value;
    uint32_t tag, queued_ms;
    bool failed;
    bool has_read{false};
    float read{0.0f};
    uint32_t read_ms{0};
  };
  std::map<std::pair<std::string, std::string>, ProtectionWrite> protection_writes_;
  uint32_t protection_tag_{0};
  void write_mqtt_status_(JsonObject root) const { this->zigbee_.write_status(root); }
  // Hay un sensor de CO2 en la sala: una entidad de sensor con clave <punto>/co2 en un equipo dado de alta. links
  // reemplaza los del equipo device_id (el que se está guardando, confirmado o no).
  bool co2_sensor_linked_(const std::string &device_id, const std::vector<EntityLink> &links) const;
  // Hay un sensor de luz (clave <punto>/lux, una medición) en un equipo confirmado de la sala `room`.
  bool light_sensor_linked_(const std::string &room) const;
  // La alimentación que usa el master con «Alimentación» en Automática: el único grupo «Lámparas» (switch/Lámparas sin
  // función) de un equipo confirmado de la sala. Vacía con la regla «Lámparas antes del día» activa (manda ella) o con dos
  // grupos (elige el usuario). La usa si no hay una elegida y no está «Ninguna»: la efectiva es room_.config().light_power_key.
  std::string light_power_auto_key_(const std::string &room) const;
  // El grupo Lámparas de la sala, haya o no regla «Lámparas antes del día». Vacía si no hay uno solo.
  std::string lamps_group_key_(const std::string &room) const;
  // Por qué el master no prendería esta función del equipo, o nullptr: «absent» (la salida no está en el inventario del nodo),
  // «valve_port» (el nodo no confirmó el borne de la válvula), «protection» (falta que el nodo confirme la protección) o
  // «co2_sensor» (no hay sensor de CO2 en la sala) o «aire_place» (Aire guardado fuera de un equipo Aire por IR, va antes
  // que los demás). La regla vive acá; la web sólo la muestra (links[].impediment).
  const char *link_impediment_(const Device &device, const EntityLink &link) const;
  // Buscar el chat: getUpdates (o deleteWebhook, a pedido) con el token pegado, que queda en memoria hasta elegir.
  void telegram_buscar_(const std::string &metodo, uint32_t now_ms);
  void telegram_buscar_done_(const HttpRequest &request, int status, const std::string &body);
  bool confirmed_output_(const std::string &key) const;
  // Apaga la regla de fábrica que también prende la alimentación. false si no se pudo guardar: no deja la clave.
  bool disable_duplicate_light_rule_();
  void latch_light_maintenance_();
  void clear_light_maintenance_();
  bool set_light_maintenance_(bool on, int64_t until);
  // Guarda el fin del nivel temporal de luz cuando pasa o cambia su fecha.
  void persist_light_level_(const WallTime &wall, uint32_t now_ms);
  int64_t light_level_until_saved_{0};
  const char *device_contact_(const Device &device, uint32_t now_ms) const;
  bool light_cut_output_(const std::string &output) const;
  struct LightAdvance {
    bool has_seconds{false};
    double seconds{0};
    bool unknown{false};
  };
  LightAdvance light_advance_() const;
  void note_light_power_(const std::string &device_id, const SseEvent &event, uint32_t sse_connection,
                         const WallTime &wall, uint32_t now_ms);

  Store *store_;
  DataLog *datalog_;
  std::optional<uint32_t> log_unsaved_ms_;  // desde cuándo hay filas del historial sin guardar
  std::optional<uint32_t> log_lost_ms_;  // desde cuándo avisa filas perdidas con la cola vacía
  size_t log_lost_before_{0};  // las perdidas en fallas anteriores, ya avisadas
  ClockSetter *clock_setter_;
  WifiSaver *wifi_saver_{nullptr};
  NotificationDelivery delivery_;
  std::vector<HttpRequest> outbox_;  // dispositivos y búsqueda de chat: sin política de entrega de avisos
  uint32_t tasmota_pulse_tag_{0};
  std::map<std::string, uint32_t> tasmota_pulse_pending_;
  // Buscar el chat (Ajustes › Avisos): el token pegado vive acá hasta que se elige un chat, y nunca sale por la API
  // ni al log. error: token, webhook, sin_mensajes, sin_conexion o telegram (con detalle, sin el token).
  struct TelegramChat {
    std::string id, nombre, tipo;
  };
  enum class TgBusqueda : uint8_t { NADA, BUSCANDO, LISTO, ERROR };
  TgBusqueda tg_busqueda_{TgBusqueda::NADA};
  std::string tg_busqueda_token_;
  std::string tg_busqueda_error_;
  std::string tg_busqueda_detalle_;
  std::vector<TelegramChat> tg_busqueda_chats_;
  uint32_t tg_busqueda_tag_{0};
  uint32_t tg_busqueda_ms_{0};
  IoAdapter io_adapter_{this};
  NotifyAdapter notify_adapter_{this};
  LogAdapter log_adapter_{this};

  DeviceRegistry registry_;
  DeviceGateway gateway_{&registry_};
  Room room_;
  AireSetpoint aire_;
  AireSetpointInput aire_in_;  // lo último que vio, para /state
  struct AireCanopySample {
    float value{NAN};
    uint32_t at_ms{0};
  };
  std::map<std::string, AireCanopySample> aire_canopy_samples_;
  std::set<std::string> aire_canopy_outliers_;  // apartados en la última pasada, para la histéresis
  std::string aire_output_;    // salida del aire que maneja ("" = ninguna)
  std::string aire_device_;
  AireVia aire_via_{AireVia::NONE};
  std::string aire_boot_device_;  // de qué equipo es aire_boot_ms_
  uint32_t aire_boot_ms_{0};      // último reinicio del nodo ya atendido (0 = ninguno)
  bool aire_ir_held_{false};  // un manual o un apagado tenía el aire por IR: al soltarlo se repite la orden
  std::string aire_forced_output_;
  std::optional<uint32_t> aire_cancel_ms_, aire_cool_ms_;
  // Desde cuándo un aire ya confirmado no confirma su protocolo (el nodo lo perdió o tiene otro): avisa tras la gracia.
  std::optional<uint32_t> aire_lost_ms_;
  bool aire_lost_unreported_{false};  // el nodo habla pero no llegó su protocolo o su tipo
  bool aire_lost_forgot_{false};  // el nodo volvió en «Sin elegir»: lo olvidó, no lo cambiaron
  std::vector<ControllerConfig> controllers_;
  std::vector<VirtualSensor> virtuals_;
  std::vector<Rule> rules_;
  // Sólo los valores de fábrica esperan equipos; guardar reglas propias conserva la validación habitual.
  bool factory_rules_{true};
  std::vector<SavedTask> tasks_;
  std::vector<SavedShortcut> shortcuts_;
  SavedShortcut shortcut_;  // Copia de la definición al arrancar; editar config no la cambia.
  std::vector<std::string> views_;  // vistas del gráfico: el JSON de cada una, tal como lo manda la web
  std::string pantalla_;  // preferencias opacas de portada y salidas; vacía si nunca se eligieron
  std::string revision_;  // revisión pendiente (JSON); vacía sin revisión. Se guarda con las vistas, fuera del respaldo
  // Últimas notas, de vieja a nueva, para leerlas en la web sin recorrer el CSV (4 MB por día). El CSV sigue
  // siendo el registro completo; esto es la vista corta, guardada en el almacén ("notas").
  struct SavedNote {
    std::optional<int64_t> epoch;  // sin hora válida no se inventa una
    std::string text, actor, phase;
    std::optional<int32_t> phase_day, cycle_day;  // día 1 = el de inicio, como phase_progress y cycle
  };
  static constexpr size_t kNotesKept = 50;
  std::deque<SavedNote> notes_;
  RoomSettings room_settings_;
  MasterSettings settings_;
  ChartRing chart_;

  Zigbee2Mqtt zigbee_{registry_, gateway_, room_, settings_};
  uint32_t transport_drops_{0};
  uint32_t streams_generation_{0};
  uint32_t mqtt_generation_{0};  // detecta también cambios de broker A -> B -> A entre vueltas del host
  std::map<std::string, uint16_t> http_ports_;  // host -> puerto de su _http._tcp
  static constexpr uint32_t kProbeWindowMs = 12000;    // cuánto espera una sonda del alta su primer contacto
  static constexpr uint32_t kProbeResultKeepMs = 120000;
  struct ProbeResult {
    std::string id, driver, host;
    uint16_t port{0};
    // ok | no_response | other (contestó, pero no con ese protocolo) | different (con replace: un nodo de otro tipo)
    // | error (con replace: el equipo ya no está o no se pudo guardar)
    const char *state{"no_response"};
    std::string replace;  // con replace: el equipo que se mudó (ok) o que sigue donde estaba
    uint32_t at_ms{0};
  };
  std::vector<ProbeResult> probe_results_;
  uint8_t mdns_state_{0};  // 0 sin información, 1 apagado, 2 buscando, 3 con pasada
  uint32_t mdns_pass_ms_{0};
  bool sampled_once_{false};
  uint32_t last_sample_ms_{0};
  std::deque<HistoryAction> history_;
  std::deque<LogRecord> recent_events_;
  std::deque<LogRecord> recent_observed_;
  std::map<std::string, bool> action_on_;
  bool bundle_store_{false};
  bool store_newer_{false};  // la config guardada es de un formato más nuevo: no se carga ni se pisa
  std::set<std::string> unread_;  // secciones guardadas que no se pudieron leer al arrancar: no se pisan
  bool save_blocked_(const std::string &section, bool bundle) const;
  std::string save_error_(const std::string &section) const;  // por qué no se guardó
  bool settings_read_{false};  // los ajustes guardados entraron; si existen y no, rige la contraseña de fábrica
  void factory_password_if_unread_(bool settings_seen);
  bool room_leaf_offset_read_{false};    // la sala cargada traía leaf_offset (si no, se migra)
  bool leaf_offset_save_pending_{false};  // la migración del offset de hoja espera el próximo tick para guardarse
  bool factory_room_save_pending_{false};  // lo mismo, la de la sala de fábrica: sala y equipos
  std::vector<std::string> config_errors_;
  bool cameras_supported_{true};
  // Equipos con driver que no existe: fuera del registro (no reciben nada), con su JSON para el respaldo.
  std::map<std::string, std::string> unknown_devices_;
  bool api_saving_{false};
  uint64_t config_saves_{0};
  std::string audit_config_;
  std::map<std::string, std::vector<std::string>> members_;
  int64_t shortcut_until_{0};
  // El uptime no sobrevive al reinicio. Sin hora real se mantiene el snapshot persistido.
  uint32_t shortcut_end_ms_{0};
  bool shortcut_end_set_{false};
  std::map<std::string, float> shortcut_normal_levels_;  // Última copia persistida del brillo normal.
  bool shortcut_levels_loaded_{false};
  // Ancla de la hora: la última real (o la guardada al arrancar). offset_s = hora local - UTC.
  struct ClockAnchor {
    int64_t epoch_s{0};
    int64_t offset_s{0};
    bool set{false};
  };
  ClockAnchor anchor_;
  uint64_t estimated_uptime_ms_{0};
  uint32_t estimated_last_ms_{0};
  bool estimated_uptime_started_{false};
  bool real_seen_{false};  // hubo hora real en este arranque: sin hora real después, no se estima
  bool clock_saved_once_{false};
  uint32_t clock_saved_ms_{0};
  WallTime last_wall_;
  uint32_t last_now_ms_{0};
  bool history_restored_{false};  // ya recargó avisos y riego de hoy desde el registro/store (una vez por arranque)
  void restore_after_boot_(const WallTime &wall);
  bool alert_snapshot_loaded_{false};  // snapshot completo; el CSV queda como migración de versiones anteriores
  void load_alert_history_();
  void bind_alert_history_();
  void save_alert_history_();
  bool boot_logged_{false};  // ya escribió «master,arranque» con la primera hora válida de este arranque
  bool analysis_context_written_{false};
  int32_t analysis_context_day_{0};
  std::string analysis_context_value_;
  std::map<int64_t, uint64_t> analysis_seqs_;  // epoch -> último seq emitido o leído del CSV
  bool analysis_seqs_loaded_{false};
  int last_irrigation_zone_{0};
  float last_irrigation_seconds_{0};
};

// Para el log de un pedido: el dispositivo y la ruta, sin el token de Telegram que la ruta lleva.
std::string request_label(const HttpRequest &request);
// Si el master espera la respuesta de un pedido (Master::on_response).
bool wants_response(HttpRequest::Purpose purpose);
bool wants_response(const HttpRequest &request);

// Base64 estándar (RFC 4648), para el header de Basic auth.
std::string base64_encode(const std::string &data);

}  // namespace cp
