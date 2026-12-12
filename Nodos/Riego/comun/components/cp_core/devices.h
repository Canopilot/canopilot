// Registro de dispositivos del master.
// Lo que aparece en la red queda "nuevo"; sólo lo que el usuario confirma recibe órdenes.
#pragma once
#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cmath>

namespace cp {

// Un reinicio de un nodo, visto porque su uptime (sensor Prendido) volvió para atrás.
struct NodeRestart {
  int64_t epoch{0};        // cuándo arrancó, en epoch UTC (0 = sin hora)
  uint32_t boot_ms{0};     // cuándo arrancó, en el reloj del master
  uint32_t seen_ms{0};     // cuándo lo vio el master
  std::string reason;      // Motivo reinicio del nodo; vacío mientras no llega
  bool logged{false};      // ya está en el historial
};
constexpr size_t kMaxRestartsKept = 20;
// Un uptime que queda más de esto por debajo del esperado (el anterior más lo que pasó) es un reinicio: cubre el
// intervalo del sensor (60 s) y la demora del stream.
constexpr float kRestartSlackS = 120.0f;
// Si el motivo no llega en este tiempo, el reinicio entra al historial «sin motivo».
constexpr uint32_t kRestartReasonWaitMs = 60000;
// Salida del aire (DS18B20 de la rejilla): fuera de este rango, o con los 85 °C que da al encender sin haber medido,
// la lectura no vale. Las usan el control del Aire y el CSV.
constexpr float kOutletMinC = -55.0f;
constexpr float kOutletMaxC = 125.0f;
constexpr float kOutletPowerOnC = 85.0f;
inline bool outlet_reading_valid(float c) {
  return std::isfinite(c) && c >= kOutletMinC && c <= kOutletMaxC && c != kOutletPowerOnC;
}

enum class DriverKind : uint8_t { ESPHOME, SHELLY, TASMOTA, ZIGBEE2MQTT };
enum class DeviceStatus : uint8_t { NEW, CONFIRMED };

const char *to_string(DriverKind driver);
bool driver_from_string(const std::string &text, DriverKind &out);

enum class CompressorGuard : uint8_t { NONE, FLOOR, LEGACY };

// Una entidad del equipo atada a algo de la sala.
// entity: ESPHome "switch/Bomba" o "sensor/Temperatura"; Shelly "switch:0", "switch:0/apower",
//         "switch:0/energy"; Tasmota "POWER1" o la clave de sensor "SHT3X.Temperature".
// key:    "<dispositivo>/<nombre>" para la sala: salida ("riego1/bomba") o señal ("clima1/temp").
// role:   rol de la salida para controladores y riego ("deshumidificador", "bomba", "zona1"), o vacío.
// apagar_sin_dueno: false deja una salida observada ON sin dueño como está. Lámparas (alimentación,
// sin rol) lo lleva en false; el resto, en true.
// dimmable: la tilde "Regulable" de la web. Una luz ESPHome light/ recibe DIM sólo con true; en otra
// entidad no hace nada. Config sin el campo: true.
// offset: corrección de un sensor, en su unidad (°C, % de HR, ppm), sumada a cada lectura antes del recorte
// de HR y del rango plausible. En una salida no hace nada. Config sin el campo: 0.
// compressor_guard: de dónde sabe el master que un compresor tiene protección de apagado en el nodo. FLOOR: el nodo
// publicó "piso apagado"; LEGACY: sólo "min apagado" (firmware anterior). Config sin el campo: NONE.
// protection: sólo cuenta en una salida compresora (role_is_compressor). Prendida de fábrica: con guarda en el nodo, el
// ON espera a verla publicada; sin guarda (NONE), el master mismo retiene el ON hasta kCompressorMinOffS desde el último
// OFF. Sacada, no retiene nada y a un nodo con «piso apagado» le pide 0. Config sin el campo: true.
struct EntityLink {
  std::string entity;
  std::string key;
  std::string role;
  bool apagar_sin_dueno{true};
  bool dimmable{true};
  std::string label{};  // rótulo opcional; nunca forma parte de key ni de entity
  float offset{0.0f};
  bool no_use{false};  // Decisión explícita del instalador; vacío histórico no equivale a descartado.
  CompressorGuard compressor_guard{CompressorGuard::NONE};
  bool protection{true};
};

// Valores JSON para conservar strings, booleanos y números de exposes sin convertirlos.
struct ZigbeeEntity {
  std::string property;
  bool output{false};
  std::string unit;
  std::string value_on;
  std::string value_off;
};

struct Device {
  std::string id;  // identidad técnica estable; el rótulo y el nombre de red son independientes
  DriverKind driver{DriverKind::ESPHOME};
  std::string host;  // IP o nombre .local
  uint16_t port{80};
  uint32_t endpoint_revision{0};  // sube con cada cambio de host o puerto; una lectura de un endpoint anterior no vale
  std::string name;  // nombre anunciado por mDNS
  std::string label{};  // nombre visible opcional, independiente de id y de mDNS
  bool cp_node{false};  // lleva nuestro componente: recibe latido
  DeviceStatus status{DeviceStatus::NEW};
  std::string room;
  std::string kind;  // qué es: "clima", "riego", "potencia", "deshumidificador", "aire"...
  std::vector<EntityLink> links;
  // «No usar» del alta: el catálogo de Clima no las enlaza solo. Persiste; enlazarla a mano la saca de la lista.
  std::vector<std::string> unused_entities;
  std::vector<std::string> seen_entities;  // lo que el equipo mostró (para armar los links en el alta)
  // Catálogo volátil de una conexión SSE; nunca inferir ausencia de un catálogo todavía incompleto.
  uint32_t inventory_connection{0};
  uint32_t inventory_started_ms{0};
  bool inventory_collecting{false};
  bool inventory_known{false};
  bool inventory_previous_known{false};
  bool inventory_has_state{false};
  bool inventory_truncated{false};
  std::vector<std::string> inventory_previous_entities;
  // Tasmota: si el firmware es el IR (Status 2 con «(ir)»): -1 sin saber, 0 no, 1 sí. Volátil: se pregunta al arrancar.
  int8_t tasmota_ir{-1};
  std::map<std::string, std::string> entity_units;  // unidades observadas, hasta 64 entidades
  // Última lectura de cada sensor mientras el equipo es nuevo: el alta la muestra para reconocerlo. Volátil.
  std::map<std::string, float> entity_values;
  // «CO2 valvula ultima hora» (s) y cuándo llegó, también confirmado: Equipos lo muestra en la válvula. Volátil.
  float co2_valve_hour_s{NAN};
  uint32_t co2_valve_hour_ms{0};
  std::string user;
  std::string password;
  // Avisos pausados (Equipos, «Pausar avisos»): epoch UTC de fin; -1 hasta reactivar; 0 sin pausa. Persiste.
  int64_t watch_pause_until{0};
  // Máximo de zona (Zona max abierta, s) que se le pidió al equipo; NaN = nunca se pidió. Persiste: el nodo puede perderlo
  // (corte antes de que escriba su flash) y el master lo reenvía cuando reaparece con otro valor.
  float zone_max_configured_s{NAN};
  std::vector<ZigbeeEntity> zigbee_entities;
  bool zigbee_offline{false};  // volátil: disponibilidad o transporte perdido
  bool zigbee_availability_offline{false};  // offline explícito prevalece sobre un estado retained
  bool zigbee_availability_known{false};
  // Telemetría volátil; no se guarda como configuración.
  // Reinicios (sensor Prendido y text_sensor Motivo reinicio del paquete base). Volátil.
  float uptime_s{NAN};
  uint32_t uptime_ms{0};
  float chip_temp_c{NAN};
  uint32_t chip_temp_ms{0};
  float aire_outlet_c{NAN};
  uint32_t aire_outlet_ms{0};
  std::string reset_reason;  // último Motivo reinicio que mostró el nodo
  uint32_t reset_reason_ms{0};
  std::deque<NodeRestart> restarts;  // de viejo a nuevo, hasta kMaxRestartsKept
  bool seen_once{false};
  uint32_t last_seen_ms{0};
  int64_t last_seen_epoch{0};
  float rssi_dbm{NAN};
  uint32_t rssi_ms{0};
  bool rssi_seen{false};
  // Firmware que un cp_node cuenta al contestar el latido; vacío hasta la primera respuesta.
  bool fw_seen{false};
  std::string fw_project, fw_version, fw_esphome;
  int64_t fw_built{0};  // epoch UTC de compilación; 0 = no lo dijo
  // Proyecto de firmware con que se conoció al equipo (primera respuesta del latido tras confirmarlo, o el de hoy al
  // volver a confirmarlo). Persiste. Si fw_project difiere, lo reflashearon con otro tipo en la misma IP.
  std::string fw_known_project;
  // Entidad update «Firmware» del firmware de fábrica: estado («UPDATE AVAILABLE»...), versión del sitio y la instalada.
  // Se borran con cada stream nuevo (begin_inventory): el volcado las vuelve a poner si el nodo sigue teniendo la entidad.
  // update_failed: pasó de INSTALLING a UPDATE AVAILABLE sin reconectarse (la instalación falló).
  // update_target: la versión pedida desde Equipos (vacío si no hay una en curso), desde cuándo y por qué stream se pidió.
  // Volátil.
  bool update_seen{false}, update_failed{false};
  std::string update_state, update_latest, update_current;
  std::string update_target;
  uint32_t update_since_ms{0}, update_connection{0};
  bool contact_failed{false};
  // Sonda del alta (devices/probe): fuera de la lista y del guardado hasta el primer contacto válido; ahí pasa a nueva.
  bool probe{false};
  uint32_t probe_deadline_ms{0};
  int probe_status{0};  // la última respuesta de su sondeo: >0 contestó otro protocolo, <0 sin conexión
  // Alta sin nombre escrito: al pasar a nueva toma el nombre de su tipo (Potencia 1). El tipo sale del «project» de
  // GET /cp/node (firmware que lo dice) o, sin él, de lo que ya sabe el catálogo (un Clima por sus señales).
  bool probe_auto_name{false};
  bool probe_node_done{false};  // GET /cp/node ya contestó o falló
  std::string probe_project;
  // «Corregir dirección» (devices/probe con replace): el equipo que se muda acá si contesta. Vacío en un alta.
  std::string probe_replace;
  void seen(uint32_t ms, int64_t epoch = 0) {
    seen_once = true; contact_failed = false; last_seen_ms = ms; last_seen_epoch = epoch;
  }
};

// Una ausencia sólo se confirma con un catálogo completo. No la uso es explícito y no migra enlaces viejos.
// link_present: el link sigue en la sala. Un inventario que se vuelve a juntar tras reconectar, o que quedó trunco,
// no saca nada por sí: con eso no se infiere ausencia, y decide el último inventario completo (lo que ese dio por ausente
// sigue ausente). Arma roles, catálogo y fuentes de la sala.
// link_available: además se puede prender ya; mientras ese inventario no cierra, no.
bool link_present(const Device &device, const EntityLink &link);
bool link_available(const Device &device, const EntityLink &link);
bool link_reported(const Device &device, const EntityLink &link);

// Default: como mucho 64 dispositivos y 8 altas nuevas por minuto (límite de tasa).
constexpr size_t kMaxDevices = 64;
// Largo máximo de un id de dispositivo o de una clave (lo mismo que acepta la config al arrancar).
constexpr size_t kMaxKeyLength = 64;
constexpr size_t kMaxLabelLength = 128;  // bytes UTF-8, no restringe la identidad
constexpr size_t kMaxUnusedEntities = 64;  // Device::unused_entities: lo mismo que las unidades observadas
constexpr float kMaxSensorOffset = 1000.0f;  // |EntityLink::offset|: alcanza para ppm de CO2

bool valid_device_key(const std::string &key);
bool is_co2_output_role(const std::string &role);
// Vocabulario de salidas de fábrica, en el orden que se publica. Un rol personalizado también puede existir.
const char *const *output_role_names(size_t &count);
bool known_output_role(const std::string &role);
// Única regla de qué salida admite el rol aire: la que maneja el aire por IR, con modo y consigna
// (switch/Aire del nodo Aire, un climate/ de ESPHome o el IRHVAC de un Tasmota IR). Nunca un relé ni un enchufe. No depende del kind.
bool aire_output(const Device &device, const std::string &entity);
// La entidad del aire de un Tasmota IR: no la publica el equipo, la agrega el master (orden IRHVAC).
constexpr const char *kIrhvacEntity = "IRHVAC";
// Nombre visible: el rótulo no vacío gana; si no, se deriva del ID. No cambia ID, keys ni entity.
std::string display_name(const Device &d);
constexpr size_t kMaxNewPerMinute = 8;
// Un nombre ya usado por otro host no se fusiona mientras ese equipo respondió hace menos de esto.
constexpr uint32_t kNameClashWindowMs = 180U * 1000U;

class DeviceRegistry {
 public:
  // Algo apareció en la red. Si ya está (mismo driver y host), sólo se actualiza; si es nuevo
  // se agrega como NEW, salvo que se pase el límite de tasa o el tope. true si se agregó.
  // Un equipo es driver + host + puerto: dos nodos en la misma IP con distinto puerto son dos equipos.
  bool discovered(DriverKind driver, const std::string &host, const std::string &name, bool cp_node, uint32_t now_ms,
                  uint16_t port = 80);

  // Otro host (mismo driver) con ese nombre que respondió hace menos de kNameClashWindowMs: el anuncio nuevo se
  // bloquea en vez de fusionarse. nullptr si no hay choque.
  const Device *name_clash(DriverKind driver, const std::string &host, const std::string &name, uint32_t now_ms) const;

  // Alta manual por IP (Tasmota no se anuncia).
  // probe: sonda del alta, no toca los nombres dados de baja (promote_probe lo hace al primer contacto).
  bool add_manual(DriverKind driver, const std::string &host, const std::string &id, uint16_t port = 80,
                  const std::string &label = {}, bool probe = false);
  // new_id/label: el nombre por tipo de un alta sin nombre escrito; vacío o tomado, queda el del alta.
  void promote_probe(const std::string &id, const std::string &new_id = {}, const std::string &label = {});
  // Un equipo nuevo, sin confirmar, toma otro id y su rótulo: el nombre por tipo de un nodo descubierto.
  // false si no es nuevo, es una sonda, o el id no vale o está tomado.
  bool name_new(const std::string &id, const std::string &new_id, const std::string &label);

  // El usuario confirma: sala, qué es y qué es cada entidad. false si el id no existe o el
  // nuevo id ya lo usa otro dispositivo.
  bool confirm(const std::string &id, const std::string &new_id, const std::string &room, const std::string &kind,
               const std::vector<EntityLink> &links);
  bool remove(const std::string &id);

  // Dados de baja por nombre: su anuncio no lo vuelve a entrar como nuevo hasta que quien lo instala lo vuelva a agregar.
  // El alta a mano con ese nombre lo saca de la lista. restore() devuelve true si estaba.
  void decommission(const std::string &name);
  bool restore(const std::string &name);
  bool decommissioned(const std::string &name) const { return !name.empty() && this->decommissioned_.count(name) != 0; }
  const std::set<std::string> &decommissioned_names() const { return this->decommissioned_; }
  void set_decommissioned(std::set<std::string> names) { this->decommissioned_ = std::move(names); }
  const std::vector<Device> &archived_outputs() const { return this->archived_outputs_; }
  void set_archived_outputs(std::vector<Device> devices) { this->archived_outputs_ = std::move(devices); }
  void archive_outputs(Device device) {
    if (device.links.empty()) return;
    device.user.clear(); device.password.clear();
    for (auto &old : this->archived_outputs_) {
      if (old.driver == device.driver && old.id == device.id && old.host == device.host && old.port == device.port) {
        old = std::move(device); return;
      }
    }
    if (this->archived_outputs_.size() >= kMaxDevices) this->archived_outputs_.erase(this->archived_outputs_.begin());
    this->archived_outputs_.push_back(std::move(device));
  }

  // Lo que el equipo mostró, para ofrecerlo en el alta.
  void saw_entity(const std::string &id, const std::string &entity, const std::string &unit = "");
  // Lectura de un sensor de un equipo nuevo (ver Device::entity_values); confirmado no guarda nada.
  void saw_value(const std::string &id, const std::string &entity, float value);

  const std::vector<Device> &devices() const { return this->devices_; }
  std::vector<Device> &devices_mut() { return this->devices_; }
  const Device *find(const std::string &id) const;
  Device *find(const std::string &id);
  const Device *by_host(DriverKind driver, const std::string &host, uint16_t port = 80) const;

  // Dispositivo y link de una clave de salida o señal, sólo entre los confirmados.
  bool link_for_key(const std::string &key, const Device *&device, const EntityLink *&link) const;
  // Link de una entidad de un dispositivo confirmado.
  const EntityLink *link_for_entity(const Device &device, const std::string &entity) const;

  // Roles de la sala armadas con los links confirmados: rol -> claves.
  std::vector<std::pair<std::string, std::vector<std::string>>> roles(const std::string &room) const;

  void replace_all(std::vector<Device> devices) { this->devices_ = std::move(devices); }

 private:
  std::string unique_id_(const std::string &base) const;

  std::vector<Device> devices_;
  std::set<std::string> decommissioned_;
  std::vector<Device> archived_outputs_;
  uint32_t window_start_ms_{0};
  size_t added_in_window_{0};
  bool window_started_{false};
};

}  // namespace cp
