// Lo puro de los drivers: órdenes de la sala -> pedidos HTTP a cada equipo,
// y lo que responden los equipos -> entradas de la sala. La red de verdad la hace cp_master.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "clock.h"
#include "devices.h"
#include "io.h"
#include "proto_esphome.h"

namespace cp {

class Room;

struct HttpRequest {
  std::string device;
  std::string output;  // COMMAND: cancelar al inhibir; POLL ESPHome: validar el link de la respuesta
  bool energizes{false};
  OutputReport expected;  // misma consigna/modo/brillo que lleva la petición, no el pedido sin normalizar
  std::string method{"GET"};
  bool https{false};
  std::string host;
  uint16_t port{80};
  std::string path;  // con query string
  std::string body;  // POST con cuerpo: JSON
  std::string user;
  std::string password;
  bool digest{false};  // Shelly con auth pide digest SHA-256; ESPHome y Tasmota, basic
  // PROBE: GET /cp/node a un ESPHome recién descubierto, para saber si lleva cp_node.
  // TELEGRAM_CHATS: getUpdates o deleteWebhook del bot, para buscar el chat al configurar Telegram.
  // PROTECTION: ajuste de protección de una salida que el master espera ver publicado por el nodo (tag la identifica).
  enum class Purpose : uint8_t { COMMAND, POLL, HEARTBEAT, TELEGRAM, PROBE, TELEGRAM_CHATS, PROTECTION } purpose{Purpose::COMMAND};
  // Etiqueta para correlacionar cada aviso Telegram y su respuesta; 0 = ninguna.
  uint32_t tag{0};
  Command command;  // COMMAND original: permite descartar órdenes contrarias al atajo, incluidos DIM.
  // El OFF de la válvula de CO2 que ya salió del motor se despacha aunque su atajo haya terminado: el transporte
  // no descartaba ese OFF antes de este lote y la válvula de CO2 no cambia (regla del dueño). Excepción deliberada.
  bool co2_off{false};
  bool shortcut_current(uint32_t now_ms) const { return co2_off || command.current(now_ms); }
  enum class PulseStage : uint8_t { NONE, READ, SET } pulse_stage{PulseStage::NONE};
  // COMMAND sin estado que leer (IRHVAC de un Tasmota IR): con el 200 del equipo, lo esperado queda como estado asumido.
  bool assumed{false};
};

// Por defecto: latido cada 30 s; sondeo de Shelly y Tasmota cada 10 s.
constexpr uint32_t kHeartbeatEveryMs = 30000;
constexpr uint32_t kPollEveryMs = 10000;
constexpr uint32_t kFirmwareAskEveryMs = 60000;  // Status 2 de un Tasmota, hasta que diga su firmware
// SSE publica flancos: reconfirmar salidas quietas antes de que venza su observacion de 180 s.
constexpr uint32_t kEsphomeOutputPollEveryMs = 60000;
// Un equipo que no contestó el último sondeo se vuelve a sondear cada 60 s, y nunca con un sondeo
// todavía en curso (salvo que lleve más de 60 s sin volver: se da por perdido). Default nuestro.
constexpr uint32_t kPollRetryMs = 60000;
// Un Shelly o Tasmota nuevo (sin alta) se lee en sólo lectura para mostrar sus entidades en el alta:
// como mucho cada 60 s y después de los confirmados. Nunca órdenes ni latido.
constexpr uint32_t kNewPollEveryMs = 60000;
// Tope de ajustes que se recuerdan por equipo (memoria del ESP32). El Potencia publica 6 por salida (12 salidas) más
// los suyos: con 48 se perdían, entre otros, el puerto de la válvula de CO2.
constexpr size_t kMaxSettingsPerDevice = 96;
// Válvula de CO2 del Potencia y su select de puerto (Nodos/Potencia/potencia.yaml).
constexpr const char *kCo2ValveEntity = "switch/Valvula CO2";
constexpr const char *kCo2PortSelectName = "Puerto de la válvula CO2";
// Segundos que la válvula estuvo abierta en la última hora: Equipos lo muestra en la fila de la válvula.
constexpr const char *kCo2ValveHourEntity = "sensor/CO2 valvula ultima hora";
// Cada cuánto se repite el pedido de puerto mientras el nodo no lo confirma.
constexpr uint32_t kCo2PortFixEveryMs = 60000;
constexpr size_t kMaxDiagnosticsPerDevice = 8;
// Entidad update del firmware de fábrica (web_server: POST /update/Firmware/install). Desde que el master la manda, el nodo
// tiene 5 min para volver con la versión nueva: hasta entonces Equipos dice «Actualizando…» y su «sin señal» calla.
constexpr const char *kFirmwareUpdateName = "Firmware";
constexpr uint32_t kFirmwareUpdateHoldMs = 5U * 60U * 1000U;
// Una actualización pedida desde Equipos que todavía no volvió ni venció.
bool firmware_update_pending(const Device &device, uint32_t now_ms);
// El nodo dice tener version (entidad update o latido): si es la pedida, la actualización terminó.
void firmware_update_done(Device &device, const std::string &version);

// Salidas genéricas: tiempos restaurables y "Salida N piso apagado" (180 aplica compresor, 0 quita el perfil).
// Un compresor (deshumidificador, aire) no rearranca antes de 180 s: menos es error en el master y en la web.
constexpr float kCompressorMinOffS = 180.0f;
struct RoleProtection {
  const char *suffix;
  float value;
};
// Clave slot/sufijo del catálogo de Clima para sensor/Nombre, sin subdispositivo.
// Unidad observada vacía acepta la del catálogo. Una distinta no propone clave y no escribe catalog_unit.
std::string climate_discovery_key(const std::string &entity, const std::string &observed_unit,
                                  std::string *catalog_unit = nullptr);
bool role_is_compressor(const std::string &role);
// Un compresor que el control usa: un Aire fuera de un equipo Aire por IR (aire_output) no controla, así que no lleva
// bloqueo de compresor.
bool link_is_compressor(const Device &device, const EntityLink &link);
// Entidad del piso apagado ("number/<salida> piso apagado"): sólo cuenta el sufijo exacto.
bool is_floor_entity(const std::string &entity);
// Protecciones que el master propone al asignar el rol a una salida; vacio si el rol no lleva ninguna.
std::vector<RoleProtection> role_protections(const std::string &role);

class DeviceGateway {
 public:
  explicit DeviceGateway(DeviceRegistry *registry) : registry_(registry) {}

  // false si la salida no es de un equipo confirmado (un equipo nuevo no recibe órdenes) o la
  // entidad no sabe hacer esa orden; en `reason`, el motivo.
  bool build_command(const Command &command, HttpRequest &out, std::string *reason = nullptr) const;
  bool continue_tasmota_pulse(const HttpRequest &request, const std::string &body, HttpRequest &out) const;
  void heartbeat(const Device &device, uint32_t now_ms, std::vector<HttpRequest> &out);

  // true si el link es una salida que acepta prender y apagar; climate: es un aire por IR.
  bool output_link(const Device &device, const EntityLink &link, bool &climate) const;

  // La válvula de CO2 sigue al rol. Un Potencia con el select «Puerto de la válvula CO2» y el rol co2_valvula en
  // switch/Salida N maneja la válvula por switch/Valvula CO2 (tope por hora, reserva en flash, puerta) cuando el puerto
  // es CHN; si no, por la Salida N común, y due() le pide al nodo el puerto CHN. Sin el select, la Salida N como siempre.
  // Entidad del nodo por la que se manda y se lee el link.
  std::string wire_entity(const Device &device, const EntityLink &link) const;
  // Link al que va el estado de una entidad del nodo (link_for_entity con la válvula ruteada).
  const EntityLink *link_for_wire_entity(const Device &device, const std::string &entity) const;
  // La salida con el rol de la válvula espera que el nodo confirme su puerto (o el dato del puerto): no se abre por la
  // salida común ni por un switch/Valvula CO2 aparte; cerrar sale por switch/Valvula CO2, donde esté la válvula.
  bool co2_port_pending(const Device &device, const EntityLink &link) const;
  // El CH que el master le pide al nodo para la válvula de este enlace («CH7»), o vacío si el enlace no va por el select
  // «Puerto de la válvula CO2». confirmed: el nodo ya informa ese CH. /state lo publica por salida (valve_port).
  std::string co2_port_channel(const Device &device, const EntityLink &link, bool &confirmed) const;
  // La válvula de CO2 va en NA: en NC, un relé sin corriente la deja abierta. El borne («CH7») de un enlace con su función:
  // el de la Salida N o, por switch/Valvula CO2, el puerto que informa el nodo. Vacío si no es la válvula o no se sabe.
  std::string co2_valve_channel(const Device &device, const EntityLink &link) const;
  // Ese borne es la válvula de CO2: por la función guardada o porque el nodo la tiene ahí.
  bool is_co2_valve_channel(const Device &device, const std::string &channel) const;
  // El contacto que informa el nodo en switch/Salida N NC: true = NC. Sin valor si todavía no lo informó.
  std::optional<bool> contact_nc(const std::string &device_id, const std::string &channel) const;
  // El borne no recibe la válvula de CO2: está en NC, o el nodo publica el contacto y todavía no dijo cómo está.
  // Un nodo que no lo publica no se frena: no tiene cómo ponerlo en NC.
  bool contact_refuses_valve(const std::string &device_id, const std::string &channel) const;

  // Un evento del stream SSE de un nodo ESPHome.
  void on_esphome_event(const std::string &device_id, const SseEvent &event, Room &room, const WallTime &wall,
                        uint32_t now_ms);
  void begin_inventory(const std::string &device_id, uint32_t connection, uint32_t now_ms);
  // Respuesta de Shelly.GetStatus (todos los switch:N) o de Switch.GetStatus?id=N de un Shelly.
  void on_shelly_status(const std::string &device_id, const std::string &json, Room &room, const WallTime &wall,
                        uint32_t now_ms);
  // Respuesta de Status 10, Status 11 o Power de un Tasmota.
  void on_tasmota_status(const std::string &device_id, const std::string &json, Room &room, const WallTime &wall,
                         uint32_t now_ms);

  // Ajuste de un equipo: un number/* de ESPHome tal como lo mostró el volcado del stream, un switch/* con
  // entity_category config (un tilde: valor 1 = ON, 0 = OFF, sin límites) o un button/* con entity_category config
  // (un press: sin valor). Los límites sólo vienen en el volcado; un estado posterior cambia el valor y conserva lo demás.
  struct Setting {
    std::string entity;  // "number/Zona max", "switch/Escalonar lámparas" o "button/Calibrar CO2"
    bool is_switch{false};
    bool is_button{false};
    bool is_select{false};
    std::vector<std::string> options;
    std::string selected;
    std::string name;
    std::string device;  // sub-dispositivo, vacío si no hay
    std::string unit;
    float value{NAN};
    float min{NAN};
    float max{NAN};
    float step{NAN};
    int category{-1};  // 1 = config, -1 = sin dato
    float pending_zone_value{NAN};
    float pending_zone_bound{NAN};
  };
  const std::map<std::string, Setting> *settings_of(const std::string &device_id) const;
  const Setting *setting_of(const std::string &device_id, const std::string &entity) const;  // nullptr = no lo publicó
  // Límites y paso de la consigna de un climate/ (NaN sin dato: el equipo todavía no mandó su volcado inicial).
  void climate_limits(const std::string &device_id, const std::string &entity, float &min_c, float &max_c,
                      float &step_c) const;
  void forget_setting(const std::string &device_id, const std::string &entity);
  // Marca del aire de un Tasmota IR (Vendor de IRHVAC, de la lista de IRremoteESP8266), elegida en la página Aire.
  // Vacía: el IRHVAC no sale (sin marca el emisor no sabe qué protocolo mandar).
  void set_irhvac_vendor(const std::string &device_id, const std::string &vendor);
  float zone_open_max_seconds(const std::string &device_id) const;
  // Valida el par de límites antes de encolar la escritura. Un pedido pendiente sólo puede hacer la validación más estricta.
  bool accept_zone_setting(const std::string &device_id, const std::string &entity, double value, std::string &error);
  // Diagnosticos del equipo: text_sensor con entity_category 2 (ej. "Calibracion CO2"). value = ultimo estado de texto.
  struct Diagnostic {
    std::string entity;  // "text_sensor/Calibracion CO2"
    std::string name;
    std::string value;
  };
  const std::map<std::string, Diagnostic> *diagnostics_of(const std::string &device_id) const;
  void rename_device_id(const std::string &old_id, const std::string &new_id);
  // true si la entidad es un switch de configuración (un ajuste): nunca es una salida para atar.
  bool is_config_switch(const std::string &device_id, const std::string &entity) const;
  // Pedido para cambiar un ajuste. 0 = listo en `out`; si no, el status HTTP y el motivo en `error`.
  int build_setting(const std::string &device_id, const std::string &entity, double value, HttpRequest &out,
                    std::string &error) const;
  int build_setting(const std::string &device_id, const std::string &entity, const std::string &value,
                    HttpRequest &out, std::string &error) const;
  // Lectura (GET, sin escribir) de un número de configuración. 0 = listo en `out`; si no, el status HTTP y el motivo en `error`.
  int build_setting_read(const std::string &device_id, const std::string &entity, HttpRequest &out,
                         std::string &error) const;
  // Actualiza la caché de un ajuste ya conocido con el valor leído del nodo. No agrega ajustes nuevos.
  void set_setting_value(const std::string &device_id, const std::string &entity, float value);
  // Pedido de reinicio para la tarjeta del equipo. 0 = listo en `out`; si no, el status HTTP y el motivo en `error`.
  int build_restart(const std::string &device_id, HttpRequest &out, std::string &error) const;
  // Pedido de instalar la versión del sitio que ofrece la entidad update «Firmware». Mismo contrato que build_restart.
  int build_firmware_update(const std::string &device_id, HttpRequest &out, std::string &error) const;

  // Latidos a nodos con cp_node y sondeos a Shelly y Tasmota que tocan ahora.
  std::vector<HttpRequest> due(uint32_t now_ms);
  // Volvió (o falló) un sondeo: libera al equipo para el próximo.
  void poll_done(const std::string &device_id, bool ok);
  void forget_polls(const std::string &device_id);  // el próximo sondeo sale ya, como el de un equipo nuevo

  // Nodos ESPHome a los que hay que tener abierto /events (nuevos incluidos: así se ven sus entidades).
  // Primero los confirmados: si hay tope de streams, un equipo nuevo o ajeno no le quita el lugar a uno propio.
  std::vector<const Device *> esphome_streams() const;

 private:
  struct Co2Route {
    const EntityLink *link{nullptr};  // la switch/Salida N con el rol
    std::string select_entity;        // "select/Puerto de la válvula CO2"
    std::string channel;              // "CHN"
    std::string selected;             // lo que informa el nodo; vacío sin dato
    bool active{false};               // selected == channel
  };
  bool co2_route_(const Device &device, Co2Route &out) const;
  // Un switch/Valvula CO2 atado aparte mientras la ruta está activa: es la misma válvula, no se manda ni se lee.
  bool co2_shadowed_(const Device &device, const EntityLink &link) const;
  std::map<std::string, uint32_t> last_port_fix_ms_;
  HttpRequest base_request_(const Device &device) const;
  void poll_(const Device &device, uint32_t now_ms, uint32_t every_ms, std::vector<HttpRequest> &out);
  std::string climate_target_(const Device &device, const std::string &entity, float target_c) const;

  // Límites y paso de la consigna de cada aire, del volcado inicial del stream: "<equipo>|<entidad>".
  struct ClimateTraits {
    float min_c{NAN};
    float max_c{NAN};
    float step_c{NAN};
  };
  std::map<std::string, ClimateTraits> climate_traits_;
  std::map<std::string, std::string> irhvac_vendor_;
  std::map<std::string, std::map<std::string, Setting>> settings_;
  std::map<std::string, std::map<std::string, Diagnostic>> diagnostics_;

  DeviceRegistry *registry_;
  std::map<std::string, uint32_t> last_heartbeat_ms_;
  std::map<std::string, uint32_t> last_poll_ms_;
  std::map<std::string, int> polls_pending_;
  std::map<std::string, uint32_t> fw_asked_ms_;  // último Status 2 de un Tasmota que todavía no dijo su firmware
  std::map<std::string, bool> round_failed_;
  std::map<std::string, bool> poll_failed_;
};

}  // namespace cp
