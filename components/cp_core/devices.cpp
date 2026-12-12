#include "devices.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "clock.h"

namespace cp {

const char *to_string(DriverKind driver) {
  switch (driver) {
    case DriverKind::ESPHOME:
      return "esphome";
    case DriverKind::SHELLY:
      return "shelly";
    case DriverKind::TASMOTA:
      return "tasmota";
    case DriverKind::ZIGBEE2MQTT:
      return "zigbee2mqtt";
  }
  return "?";
}

bool driver_from_string(const std::string &text, DriverKind &out) {
  if (text == "esphome") {
    out = DriverKind::ESPHOME;
  } else if (text == "shelly") {
    out = DriverKind::SHELLY;
  } else if (text == "tasmota") {
    out = DriverKind::TASMOTA;
  } else if (text == "zigbee2mqtt") {
    out = DriverKind::ZIGBEE2MQTT;
  } else {
    return false;
  }
  return true;
}

bool valid_device_key(const std::string &key) { return !key.empty() && key.size() <= kMaxKeyLength; }

bool is_co2_output_role(const std::string &role) { return role == "co2" || role == "co2_valvula"; }

const char *const *output_role_names(size_t &count) {
  static constexpr const char *roles[] = {"luz", "deshumidificador", "humidificador", "aire", "calefactor", "extractor",
      "ventilador", "bomba", "zona1", "zona2", "zona3", "zona4", "zona5", "zona6", "zona7", "zona8", "co2", "co2_valvula", "otro"};
  count = sizeof(roles) / sizeof(roles[0]);
  return roles;
}

bool known_output_role(const std::string &role) {
  size_t count = 0;
  const char *const *roles = output_role_names(count);
  return std::any_of(roles, roles + count, [&](const char *known) { return role == known; });
}

bool aire_output(const Device &device, const std::string &entity) {
  switch (device.driver) {
    case DriverKind::ESPHOME:
      // La salida del nodo Aire (se reconoce por la salida, no por el kind) o un climate de cualquier equipo (climate_ir).
      return entity == "switch/Aire" || (entity.size() > 8 && entity.compare(0, 8, "climate/") == 0);
    case DriverKind::TASMOTA:
      // Un Tasmota con firmware IR: el master le agrega la entidad IRHVAC al inventario (Status 2 dice «(ir)»).
      return entity == kIrhvacEntity;
    default:
      // Relés, enchufes, Shelly y switches genéricos no.
      return false;
  }
}

namespace {
struct NombreFabrica {
  const char *id;
  const char *nombre;
};
// co2 se busca entero (el dígito final no es número de instancia); el resto, sin el número final.
constexpr NombreFabrica kNombresFabrica[] = {{"clima", "Clima"}, {"potencia", "Potencia"}, {"riego", "Riego"},
    {"co2", "CO₂"}};

const char *nombre_fabrica(const std::string &id) {
  for (const auto &n : kNombresFabrica)
    if (id == n.id) return n.nombre;
  return nullptr;
}

std::string nombre_de_id(const std::string &s) {
  if (const char *n = nombre_fabrica(s)) return n;
  // «clima-co2»: el 2 es parte de CO₂, no un número de equipo.
  const size_t len = s.size();
  if (len > 4 && (s[len - 4] == '-' || s[len - 4] == '_') && s.compare(len - 3, 3, "co2") == 0)
    return nombre_de_id(s.substr(0, len - 4)) + " CO₂";
  size_t cut = s.size();
  while (cut > 0 && s[cut - 1] >= '0' && s[cut - 1] <= '9') --cut;
  std::string word = s.substr(0, cut);
  const std::string number = s.substr(cut);
  for (char &c : word)
    if (c == '-' || c == '_') c = ' ';
  while (!word.empty() && word.back() == ' ') word.pop_back();
  if (const char *n = nombre_fabrica(word)) {
    word = n;
  } else if (!word.empty() && word[0] >= 'a' && word[0] <= 'z') {
    word[0] = static_cast<char>(word[0] - 'a' + 'A');
  }
  if (!number.empty()) {
    if (!word.empty()) word += ' ';
    word += number;
  }
  return word;
}
}  // namespace

std::string display_name(const Device &d) {
  if (!d.label.empty()) return d.label;
  std::string s = d.id;
  if (s.rfind("cp-", 0) == 0 || s.rfind("cp_", 0) == 0) s.erase(0, 3);
  return nombre_de_id(s);
}

std::string DeviceRegistry::unique_id_(const std::string &base) const {
  std::string clean;
  for (char c : base) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    if (ok)
      clean.push_back(c);
    else if (c >= 'A' && c <= 'Z')
      clean.push_back(static_cast<char>(c - 'A' + 'a'));
    else if (c == '.' || c == ' ')
      clean.push_back('-');
  }
  if (clean.empty())
    clean = "equipo";
  if (clean.size() > 32)
    clean.resize(32);  // deja lugar al sufijo numérico y queda muy por debajo de kMaxKeyLength
  std::string id = clean;
  for (int n = 2; this->find(id) != nullptr; n++)
    id = clean + std::to_string(n);
  return id;
}

const Device *DeviceRegistry::name_clash(DriverKind driver, const std::string &host, const std::string &name,
                                         uint32_t now_ms) const {
  if (name.empty() || driver == DriverKind::ZIGBEE2MQTT)
    return nullptr;
  for (const auto &d : this->devices_) {
    if (d.driver == driver && d.name == name && d.host != host && d.seen_once &&
        ms_since(d.last_seen_ms, now_ms) < kNameClashWindowMs)
      return &d;
  }
  return nullptr;
}

bool DeviceRegistry::discovered(DriverKind driver, const std::string &host, const std::string &name, bool cp_node,
                                uint32_t now_ms, uint16_t port) {
  if (port == 0)
    port = 80;
  for (auto &d : this->devices_) {
    if (d.driver == driver && d.host == host && d.port == port) {
      if (driver != DriverKind::ZIGBEE2MQTT) d.seen(now_ms);
      if (!name.empty())
        d.name = name;
      d.cp_node = d.cp_node || cp_node;
      return false;
    }
  }
  if (this->name_clash(driver, host, name, now_ms) != nullptr)
    return false;  // nombre repetido: el equipo que lo tiene sigue en su host (el aviso lo saca Master)
  if (!name.empty()) {
    for (auto &d : this->devices_) {
      if (driver != DriverKind::ZIGBEE2MQTT && d.driver == driver && d.name == name) {
        d.seen(now_ms);
        if (d.host != host || d.port != port) ++d.endpoint_revision;
        d.host = host;  // el router le dio otra IP: no es un equipo nuevo
        d.port = port;
        d.cp_node = d.cp_node || cp_node;
        return false;
      }
    }
  }
  if (this->decommissioned(name))
    return false;  // dado de baja: su anuncio no lo vuelve a entrar como nuevo
  if (this->devices_.size() >= kMaxDevices)
    return false;
  if (!this->window_started_ || ms_since(this->window_start_ms_, now_ms) >= 60000U) {
    this->window_started_ = true;
    this->window_start_ms_ = now_ms;
    this->added_in_window_ = 0;
  }
  if (driver != DriverKind::ZIGBEE2MQTT && this->added_in_window_ >= kMaxNewPerMinute)
    return false;
  if (driver != DriverKind::ZIGBEE2MQTT) this->added_in_window_++;

  Device d;
  d.id = this->unique_id_(name.empty() ? host : name);
  d.driver = driver;
  d.host = host;
  d.port = port;
  d.name = name;
  d.cp_node = cp_node;
  if (driver != DriverKind::ZIGBEE2MQTT) d.seen(now_ms);
  this->devices_.push_back(std::move(d));
  return true;
}

bool DeviceRegistry::add_manual(DriverKind driver, const std::string &host, const std::string &id, uint16_t port,
                                const std::string &label, bool probe) {
  if (host.empty() || host.find(':') != std::string::npos || this->by_host(driver, host, port == 0 ? 80 : port) != nullptr ||
      this->devices_.size() >= kMaxDevices)
    return false;
  Device d;
  d.id = this->unique_id_(id.empty() ? host : id);
  d.label = label;
  d.driver = driver;
  d.host = host;
  d.port = port == 0 ? 80 : port;
  d.probe = probe;
  this->devices_.push_back(std::move(d));
  if (!probe) this->decommissioned_.erase(id);  // el alta a mano de un nombre dado de baja lo saca de la lista
  return true;
}

void DeviceRegistry::promote_probe(const std::string &id, const std::string &new_id, const std::string &label) {
  Device *d = this->find(id);
  if (d == nullptr || !d->probe) return;
  d->probe = false;
  if (!new_id.empty() && new_id != id && valid_device_key(new_id) && this->find(new_id) == nullptr) {
    d->id = new_id;
    d->label = label;
  }
  this->decommissioned_.erase(d->id);  // como el alta a mano: recién ahora, con el equipo que contestó
}

bool DeviceRegistry::name_new(const std::string &id, const std::string &new_id, const std::string &label) {
  Device *d = this->find(id);
  if (d == nullptr || d->probe || d->status != DeviceStatus::NEW || new_id == id || !valid_device_key(new_id) ||
      this->find(new_id) != nullptr)
    return false;
  d->id = new_id;
  d->label = label;
  return true;
}

bool DeviceRegistry::confirm(const std::string &id, const std::string &new_id, const std::string &room,
                             const std::string &kind, const std::vector<EntityLink> &links) {
  Device *d = this->find(id);
  if (d == nullptr || d->probe)
    return false;
  const std::string target = new_id.empty() ? id : new_id;
  if (!valid_device_key(target) || (target != id && this->find(target) != nullptr))
    return false;
  for (const auto &l : links) {
    if (l.entity.empty() || !valid_device_key(l.key))
      return false;
  }
  d->id = target;
  d->room = room;
  d->kind = kind;
  d->links = links;
  d->status = DeviceStatus::CONFIRMED;
  if (!d->fw_project.empty()) d->fw_known_project = d->fw_project;  // guardar el equipo acepta el tipo que dice hoy
  d->entity_values.clear();
  return true;
}

bool DeviceRegistry::remove(const std::string &id) {
  const auto it = std::find_if(this->devices_.begin(), this->devices_.end(), [&id](const Device &d) { return d.id == id; });
  if (it == this->devices_.end())
    return false;
  this->devices_.erase(it);
  return true;
}

void DeviceRegistry::decommission(const std::string &name) {
  if (!name.empty())
    this->decommissioned_.insert(name);
}

bool DeviceRegistry::restore(const std::string &name) {
  return this->decommissioned_.erase(name) != 0;
}

void DeviceRegistry::saw_entity(const std::string &id, const std::string &entity, const std::string &unit) {
  Device *d = this->find(id);
  if (d == nullptr || entity.empty())
    return;
  if (std::find(d->seen_entities.begin(), d->seen_entities.end(), entity) == d->seen_entities.end()) {
    if (d->seen_entities.size() >= 64)
      { d->inventory_truncated = true; return; }
    d->seen_entities.push_back(entity);
  }
  if (!unit.empty() && (d->entity_units.count(entity) != 0 || d->entity_units.size() < 64))
    d->entity_units[entity] = unit;
}

void DeviceRegistry::saw_value(const std::string &id, const std::string &entity, float value) {
  Device *d = this->find(id);
  if (d == nullptr || d->status != DeviceStatus::NEW || entity.empty() || !std::isfinite(value))
    return;
  if (d->entity_values.count(entity) != 0 || d->entity_values.size() < 64)
    d->entity_values[entity] = value;
}

const Device *DeviceRegistry::find(const std::string &id) const {
  for (const auto &d : this->devices_) {
    if (d.id == id)
      return &d;
  }
  return nullptr;
}

Device *DeviceRegistry::find(const std::string &id) {
  for (auto &d : this->devices_) {
    if (d.id == id)
      return &d;
  }
  return nullptr;
}

const Device *DeviceRegistry::by_host(DriverKind driver, const std::string &host, uint16_t port) const {
  for (const auto &d : this->devices_) {
    if (d.driver == driver && d.host == host && d.port == port)
      return &d;
  }
  return nullptr;
}

bool DeviceRegistry::link_for_key(const std::string &key, const Device *&device, const EntityLink *&link) const {
  for (const auto &d : this->devices_) {
    if (d.status != DeviceStatus::CONFIRMED)
      continue;
    for (const auto &l : d.links) {
      if (l.key == key) {
        device = &d;
        link = &l;
        return true;
      }
    }
  }
  return false;
}

const EntityLink *DeviceRegistry::link_for_entity(const Device &device, const std::string &entity) const {
  if (device.status != DeviceStatus::CONFIRMED)
    return nullptr;
  for (const auto &l : device.links) {
    if (l.entity == entity)
      return &l;
  }
  return nullptr;
}

static bool link_listed(const Device &device, const EntityLink &link, const std::vector<std::string> &entities) {
  // Los sondeos de terceros verifican el inventario de relés; las lecturas auxiliares pueden variar entre sondeos.
  if (device.driver == DriverKind::SHELLY && (link.entity.rfind("switch:", 0) != 0 || link.entity.find('/') != std::string::npos)) return true;
  if (device.driver == DriverKind::TASMOTA && link.entity.rfind("POWER", 0) != 0) return true;
  const std::string key = device.driver == DriverKind::TASMOTA && link.entity == "POWER" ? "POWER1" : link.entity;
  return std::find(entities.begin(), entities.end(), key) != entities.end();
}

bool link_reported(const Device &device, const EntityLink &link) {
  return link_listed(device, link, device.seen_entities);
}

bool link_present(const Device &device, const EntityLink &link) {
  if (link.no_use) return false;
  // Inventario en curso o trunco con uno completo anterior: no se infiere ausencia del catálogo incompleto, pero lo que
  // el último completo dio por ausente sigue ausente.
  if ((device.inventory_collecting || device.inventory_truncated) && device.inventory_previous_known)
    return link_listed(device, link, device.inventory_previous_entities);
  return !device.inventory_known || link_reported(device, link);
}

bool link_available(const Device &device, const EntityLink &link) {
  return link_present(device, link) &&
      !((device.inventory_collecting || device.inventory_truncated) && device.inventory_previous_known);
}

std::vector<std::pair<std::string, std::vector<std::string>>> DeviceRegistry::roles(const std::string &room) const {
  std::vector<std::pair<std::string, std::vector<std::string>>> out;
  for (const auto &d : this->devices_) {
    if (d.status != DeviceStatus::CONFIRMED || d.room != room)
      continue;
    for (const auto &l : d.links) {
      // Un aire guardado fuera del nodo Aire (de antes de la regla) carga y se publica, pero no controla.
      if (l.role.empty() || !link_present(d, l) || (l.role == "aire" && !aire_output(d, l.entity)))
        continue;
      auto it = std::find_if(out.begin(), out.end(), [&l](const auto &p) { return p.first == l.role; });
      if (it == out.end()) {
        out.push_back({l.role, {l.key}});
      } else {
        it->second.push_back(l.key);
      }
    }
  }
  return out;
}

}  // namespace cp
