#include "gateway.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

#include "proto_shelly_tasmota.h"
#include <ArduinoJson.h>
#include "room.h"

namespace cp {

namespace {

// "switch/Bomba" -> domain "switch", device "", name "Bomba"; "light/Garage/Main" -> device "Garage".
bool split_esphome_entity(const std::string &entity, std::string &domain, std::string &device, std::string &name) {
  const size_t a = entity.find('/');
  if (a == std::string::npos)
    return false;
  domain = entity.substr(0, a);
  const std::string rest = entity.substr(a + 1);
  const size_t b = rest.find('/');
  if (b == std::string::npos) {
    device.clear();
    name = rest;
  } else {
    device = rest.substr(0, b);
    name = rest.substr(b + 1);
  }
  return !domain.empty() && !name.empty();
}

// Clima's fixed catalog is a contract with Nodos/Clima. It adds observed
// signals, never roles or controllers. Other ESPHome nodes retain manual mapping.
template <size_t N>
bool en_lista(const std::string &slot, const char *const (&lista)[N]) {
  return std::find(std::begin(lista), std::end(lista), slot) != std::end(lista);
}

std::string clima_signal(const EsphomeState &st, std::string &unit) {
  if (st.domain != "sensor" || !st.device.empty()) return "";
  std::string catalogo;
  const std::string key = climate_discovery_key("sensor/" + st.name, st.unit, &catalogo);
  if (key.empty()) return "";
  unit = catalogo;
  return key;
}

std::string ir_mode_for_esphome(const std::string &mode) {
  if (mode == "fan")
    return "FAN_ONLY";
  if (mode == "auto")
    return "HEAT_COOL";  // climate_ir no soporta AUTO: lo descarta y el aire no cambia de modo
  std::string up;
  for (char c : mode)
    up.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
  return up;
}

bool entity_is_output(const std::string &domain) { return domain == "switch" || domain == "light" || domain == "fan"; }

float to_celsius_if_needed(const std::string &key, float value, const std::string &unit) {
  if (unit != "F")
    return value;
  const bool temperature = key.find("Temperature") != std::string::npos || key.find("DewPoint") != std::string::npos;
  return temperature ? (value - 32.0f) * 5.0f / 9.0f : value;
}

}  // namespace

std::string climate_discovery_key(const std::string &entity, const std::string &observed_unit, std::string *catalog_unit) {
  std::string domain, device, name;
  if (!split_esphome_entity(entity, domain, device, name) || domain != "sensor" || !device.empty()) return "";
  struct Channel { const char *prefix; const char *suffix; const char *unit; };
  static const Channel channels[] = {{"Temperatura clima_", "temp", "°C"},
      {"Humedad clima_", "rh", "%"}, {"Presion clima_", "pressure", "hPa"}, {"Luz clima_", "lux", "lx"},
      {"CO2 clima_", "co2", "ppm"}};
  static const char *const ambiente[] = {"sht3x_44", "sht3x_45", "sht4x_44", "sht4x_45", "sht4x_46",
      "ahtx_38", "ht21_40", "bme280_76", "bme280_77", "dht_1", "dht_2", "dht_3"};
  static const char *const bmp280[] = {"bmp280_76", "bmp280_77"};
  static const char *const presion[] = {"bme280_76", "bme280_77", "bmp280_76", "bmp280_77"};
  static const char *const luz[] = {"bh1750_23", "bh1750_5c"};
  static const char *const co2[] = {"scd4x_62", "scd30_61", "mhz19_uart", "s8_uart"};
  for (const auto &c : channels) {
    const std::string prefix(c.prefix);
    if (name.compare(0, prefix.size(), prefix) != 0) continue;
    const std::string slot = name.substr(prefix.size());
    const std::string suffix(c.suffix);
    const bool ok = suffix == "temp" ? (en_lista(slot, ambiente) || en_lista(slot, bmp280))
        : suffix == "rh" ? en_lista(slot, ambiente)
        : suffix == "pressure" ? en_lista(slot, presion)
        : suffix == "lux" ? en_lista(slot, luz)
        : en_lista(slot, co2);
    if (!ok || (!observed_unit.empty() && observed_unit != c.unit)) return "";
    if (catalog_unit != nullptr) *catalog_unit = c.unit;
    return slot + "/" + c.suffix;
  }
  return "";
}

bool role_is_compressor(const std::string &role) { return role == "deshumidificador" || role == "aire"; }

bool link_is_compressor(const Device &device, const EntityLink &link) {
  return role_is_compressor(link.role) && (link.role != "aire" || aire_output(device, link.entity));
}

bool is_floor_entity(const std::string &entity) {
  return entity.size() >= 12 && entity.compare(entity.size() - 12, 12, "piso apagado") == 0;
}

std::vector<RoleProtection> role_protections(const std::string &role) {
  if (role_is_compressor(role))
    return {{"min prendido", 300}, {"min apagado", 300}, {"max prendido", 0}, {"descanso", 900}};
  return {};
}

HttpRequest DeviceGateway::base_request_(const Device &device) const {
  HttpRequest r;
  r.device = device.id;
  r.host = device.host;
  r.port = device.port;
  r.user = device.user;
  r.password = device.password;
  r.digest = device.driver == DriverKind::SHELLY;
  return r;
}

void DeviceGateway::set_irhvac_vendor(const std::string &device_id, const std::string &vendor) {
  if (vendor.empty()) this->irhvac_vendor_.erase(device_id);
  else this->irhvac_vendor_[device_id] = vendor;
}

void DeviceGateway::climate_limits(const std::string &device_id, const std::string &entity, float &min_c, float &max_c,
                                   float &step_c) const {
  const auto it = this->climate_traits_.find(device_id + "|" + entity);
  const ClimateTraits traits = it == this->climate_traits_.end() ? ClimateTraits{} : it->second;
  min_c = traits.min_c;
  max_c = traits.max_c;
  step_c = traits.step_c;
}

std::string DeviceGateway::climate_target_(const Device &device, const std::string &entity, float target_c) const {
  ClimateTraits traits;
  const auto it = this->climate_traits_.find(device.id + "|" + entity);
  if (it != this->climate_traits_.end())
    traits = it->second;
  // Al paso del equipo (1 °C si no lo informó) y dentro de sus límites.
  const float step = std::isfinite(traits.step_c) && traits.step_c > 0.0f ? traits.step_c : 1.0f;
  float t = std::round(target_c / step) * step;
  if (std::isfinite(traits.max_c) && t > traits.max_c)
    t = std::floor(traits.max_c / step) * step;
  if (std::isfinite(traits.min_c) && t < traits.min_c)
    t = std::ceil(traits.min_c / step) * step;
  char buf[24];
  snprintf(buf, sizeof(buf), "%g", static_cast<double>(t));
  return buf;
}

bool DeviceGateway::build_command(const Command &command, HttpRequest &out, std::string *reason) const {
  const auto fail = [reason](const char *why) {
    if (reason != nullptr)
      *reason = why;
    return false;
  };
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (this->registry_ == nullptr || !this->registry_->link_for_key(command.output, device, link))
    return fail("(no es de un equipo confirmado)");
  const bool energizes = command.kind == CommandKind::SWITCH ? command.on :
                         (command.kind == CommandKind::DIM ? command.level_pct > 0 : command.ir_mode != "off");
  // Apagar pasa siempre: las guardas de inventario sólo frenan órdenes que prenden.
  if (energizes) {
    if (link->no_use) return fail("(la salida está marcada No la uso)");
    if (device->inventory_known && !link_reported(*device, *link))
      return fail("(la entidad está ausente del inventario del equipo)");
    if ((device->inventory_collecting || device->inventory_truncated) && device->inventory_previous_known)
      return fail("(esperando el inventario del equipo reconectado)");
  }
  out = this->base_request_(*device);
  out.output = command.output;
  out.command = command;
  out.energizes = energizes;
  out.purpose = HttpRequest::Purpose::COMMAND;
  out.expected.has_on = true;
  out.expected.on = out.energizes;
  out.output = command.output;

  switch (device->driver) {
    case DriverKind::ESPHOME: {
      if (this->co2_shadowed_(*device, *link))
        return fail("(la válvula de CO2 la maneja la salida con el rol)");
      std::string wire = this->wire_entity(*device, *link);
      Co2Route route;
      if (this->co2_route_(*device, route) && !route.active) {
        // Puerto sin confirmar: nada abre la válvula (ni la salida común ni el switch aparte). Cerrar va por
        // switch/Valvula CO2, que maneja la válvula en el puerto que el nodo tiene ahora.
        if (route.link == link || link->entity == kCo2ValveEntity) {
          if (energizes) return fail("(falta confirmar el borne de la válvula)");
          wire = kCo2ValveEntity;
        }
      }
      std::string domain, sub, name;
      if (!split_esphome_entity(wire, domain, sub, name))
        return fail("(entidad de ESPHome mal escrita)");
      out.method = "POST";
      if (command.kind == CommandKind::SWITCH && entity_is_output(domain)) {
        out.path = esphome_action_url(domain, name, command.on ? "turn_on" : "turn_off", sub);
        // Una light también acepta rampa al prender y apagar; sin ella usa la suya (la del horario).
        const std::string transition = domain == "light" ? esphome_transition_param(static_cast<float>(command.ramp_ms) / 1000.0f) : "";
        if (!transition.empty()) out.path += "?" + transition;
        return true;
      }
      if (command.kind == CommandKind::SWITCH && domain == "climate") {
        // Aire por IR manejado como on/off: prende en frío o calor con el objetivo, apaga con OFF.
        out.path = esphome_action_url(domain, name, "set", sub);
        if (!command.on) {
          out.path += "?mode=OFF";
          out.expected.has_mode = true; out.expected.mode = "off";
          return true;
        }
        if (command.ir_mode != "cool" && command.ir_mode != "heat")
          return fail("(un aire se prende con modo: termostato o regla IR)");
        out.path += command.ir_mode == "heat" ? "?mode=HEAT" : "?mode=COOL";
        out.expected.has_mode = true; out.expected.mode = command.ir_mode;
        if (std::isfinite(command.ir_temp_c)) {
          const std::string target = this->climate_target_(*device, link->entity, command.ir_temp_c);
          out.path += "&target_temperature=" + target;
          out.expected.has_temp = true; out.expected.temp = strtof(target.c_str(), nullptr);
        }
        return true;
      }
      if (command.kind == CommandKind::DIM && domain == "light") {
        if (command.level_pct <= 0.0f) {
          // Apagar también respeta la rampa: turn_off acepta transition.
          const std::string transition = esphome_transition_param(static_cast<float>(command.ramp_ms) / 1000.0f);
          out.path = esphome_action_url(domain, name, "turn_off", sub) + (transition.empty() ? "" : "?" + transition);
        } else {
          const int brightness = std::clamp(static_cast<int>(std::lround(command.level_pct * 255.0f / 100.0f)), 0, 255);
          out.expected.has_level = true; out.expected.level = brightness * 100.0f / 255.0f;
          out.path = esphome_light_on_url(name, brightness, static_cast<float>(command.ramp_ms) / 1000.0f);
          if (!sub.empty())
            out.path = esphome_action_url(domain, name, "turn_on", sub) + out.path.substr(out.path.find('?'));
        }
        return true;
      }
      if (command.kind == CommandKind::IR && domain == "climate") {
        const std::string mode = ir_mode_for_esphome(command.ir_mode);
        out.path = esphome_action_url(domain, name, "set", sub) + "?mode=" + mode;
        out.expected.has_mode = true; out.expected.mode = mode;
        for (char &c : out.expected.mode) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (std::isfinite(command.ir_temp_c)) {
          char buf[48];
          snprintf(buf, sizeof(buf), "%g", static_cast<double>(command.ir_temp_c));
          out.path += "&target_temperature=" + std::string(buf);
          out.expected.has_temp = true; out.expected.temp = strtof(buf, nullptr);
        }
        return true;
      }
      return fail("(la entidad no acepta esa orden)");
    }

    case DriverKind::SHELLY: {
      if (command.kind != CommandKind::SWITCH || link->entity.compare(0, 7, "switch:") != 0 ||
          link->entity.find('/') != std::string::npos)
        return fail("(la entidad no acepta esa orden)");
      int id = 0;
      if (!parse_shelly_switch_id(link->entity.substr(7), id))
        return fail("(la entidad no acepta esa orden)");
      out.path = shelly_set_url(id, command.on, command.hw_max_s);
      out.expected.hw_timer = command.on && command.hw_max_s > 0;
      return true;
    }

    case DriverKind::TASMOTA: {
      if (link->entity == kIrhvacEntity) {
        // IRHVAC de Tasmota IR: cada orden lleva todo (marca, encendido, modo, consigna) y el equipo no informa estado:
        // lo esperado queda asumido con el 200. FanSpeed siempre Auto.
        const auto vendor = this->irhvac_vendor_.find(device->id);
        if (vendor == this->irhvac_vendor_.end() || vendor->second.empty())
          return fail("(elegir la marca del aire en la página Aire)");
        const bool on = command.kind == CommandKind::SWITCH ? command.on : command.ir_mode != "off";
        if (command.kind != CommandKind::SWITCH && command.kind != CommandKind::IR)
          return fail("(la entidad no acepta esa orden)");
        if (on && command.ir_mode != "cool" && command.ir_mode != "heat")
          return fail("(un aire se prende con modo: termostato o regla IR)");
        JsonDocument doc;
        doc["Vendor"] = vendor->second;
        doc["Power"] = on ? "On" : "Off";
        doc["Mode"] = !on ? "Off" : command.ir_mode == "heat" ? "Heat" : "Cool";
        doc["FanSpeed"] = "Auto";
        out.expected.has_mode = true;
        out.expected.mode = on ? command.ir_mode : "off";
        if (on && std::isfinite(command.ir_temp_c)) {
          doc["Temp"] = command.ir_temp_c;
          out.expected.has_temp = true;
          out.expected.temp = command.ir_temp_c;
        }
        std::string json;
        serializeJson(doc, json);
        out.path = tasmota_command_url("IRHVAC " + json);
        out.energizes = on;
        out.expected.on = on;
        out.assumed = true;
        return true;
      }
      if (command.kind != CommandKind::SWITCH || link->entity.compare(0, 5, "POWER") != 0)
        return fail("(la entidad no acepta esa orden)");
      const int relay = link->entity.size() > 5 ? atoi(link->entity.c_str() + 5) : 1;
      if (relay < 1 || relay > 32) return fail("(relé Tasmota fuera de rango)");
      out.path = command.on ? tasmota_command_url("PulseTime" + std::to_string(relay)) : tasmota_power_url(relay, false);
      if (command.on) out.pulse_stage = HttpRequest::PulseStage::READ;
      out.expected.hw_timer = command.on && command.hw_max_s > 0;
      return true;
    }
    case DriverKind::ZIGBEE2MQTT:
      return fail("(esta salida usa MQTT)");
  }
  return false;
}

bool DeviceGateway::continue_tasmota_pulse(const HttpRequest &request, const std::string &body, HttpRequest &out) const {
  HttpRequest current;
  if (!this->build_command(request.command, current) || current.pulse_stage != HttpRequest::PulseStage::READ ||
      request.device != current.device || request.host != current.host || request.port != current.port ||
      request.user != current.user || request.password != current.password)
    return false;
  const std::string pulse = current.path.substr(current.path.find('=') + 1);
  // Hasta 11 s se expresa en décimas y luego en segundos + 100. El código máximo es 64900.
  const uint32_t seconds = std::min<uint32_t>(request.command.hw_max_s, 64800U);
  const unsigned expected = seconds <= 11 ? seconds * 10 : seconds + 100;
  const std::string changed_path = tasmota_command_url(pulse + " " + std::to_string(expected));
  if (request.path != (request.pulse_stage == HttpRequest::PulseStage::READ ? current.path : changed_path)) return false;
  JsonDocument doc;
  if (deserializeJson(doc, body)) return false;
  const JsonVariantConst value = doc[pulse]["Set"];
  if (!value.is<unsigned>()) return false;
  out = std::move(current);
  out.tag = request.tag;
  if (value.as<unsigned>() != expected) {
    if (request.pulse_stage == HttpRequest::PulseStage::SET) return false;
    out.path = changed_path;
    out.pulse_stage = HttpRequest::PulseStage::SET;
  } else {
    out.path = tasmota_power_url(atoi(pulse.c_str() + 9), true);
    out.pulse_stage = HttpRequest::PulseStage::NONE;
  }
  return true;
}

bool DeviceGateway::co2_route_(const Device &device, Co2Route &out) const {
  out = Co2Route{};
  if (device.driver != DriverKind::ESPHOME || device.status != DeviceStatus::CONFIRMED) return false;
  const auto *ajustes = this->settings_of(device.id);
  if (ajustes == nullptr) return false;
  for (const auto &link : device.links) {
    if (link.role != "co2_valvula" && link.role != "co2") continue;
    if (link.entity.compare(0, 14, "switch/Salida ") != 0) continue;
    const std::string numero = link.entity.substr(14);
    if (numero.empty() || numero.size() > 2 || numero.find_first_not_of("0123456789") != std::string::npos) continue;
    const std::string canal = "CH" + numero;
    for (const auto &par : *ajustes) {
      const Setting &s = par.second;
      if (!s.is_select || s.name != kCo2PortSelectName) continue;
      if (std::find(s.options.begin(), s.options.end(), canal) == s.options.end()) continue;
      out.link = &link;
      out.select_entity = s.entity;
      out.channel = canal;
      out.selected = s.selected;
      out.active = s.selected == canal;
      return true;
    }
  }
  return false;
}

std::string DeviceGateway::wire_entity(const Device &device, const EntityLink &link) const {
  Co2Route route;
  if (this->co2_route_(device, route) && route.active && route.link == &link) return kCo2ValveEntity;
  return link.entity;
}

bool DeviceGateway::co2_port_pending(const Device &device, const EntityLink &link) const {
  Co2Route route;
  return this->co2_route_(device, route) && route.link == &link && !route.active;
}

std::string DeviceGateway::co2_port_channel(const Device &device, const EntityLink &link, bool &confirmed) const {
  Co2Route route;
  confirmed = false;
  if (!this->co2_route_(device, route) || route.link != &link) return {};
  confirmed = route.active;
  return route.channel;
}

std::string DeviceGateway::co2_valve_channel(const Device &device, const EntityLink &link) const {
  if (device.driver != DriverKind::ESPHOME || !is_co2_output_role(link.role)) return {};
  if (link.entity.compare(0, 14, "switch/Salida ") == 0) return "CH" + link.entity.substr(14);
  if (link.entity != kCo2ValveEntity) return {};
  if (const auto *ajustes = this->settings_of(device.id))
    for (const auto &par : *ajustes)
      if (par.second.is_select && par.second.name == kCo2PortSelectName) return par.second.selected;
  return {};
}

bool DeviceGateway::is_co2_valve_channel(const Device &device, const std::string &channel) const {
  if (channel.empty()) return false;
  if (const auto *ajustes = this->settings_of(device.id))
    for (const auto &par : *ajustes)
      if (par.second.is_select && par.second.name == kCo2PortSelectName && par.second.selected == channel) return true;
  return std::any_of(device.links.begin(), device.links.end(),
                     [&](const EntityLink &link) { return this->co2_valve_channel(device, link) == channel; });
}

std::optional<bool> DeviceGateway::contact_nc(const std::string &device_id, const std::string &channel) const {
  const auto *ajustes = this->settings_of(device_id);
  if (ajustes == nullptr || channel.compare(0, 2, "CH") != 0) return std::nullopt;
  const auto it = ajustes->find("switch/Salida " + channel.substr(2) + " NC");
  if (it == ajustes->end() || !std::isfinite(it->second.value)) return std::nullopt;
  return it->second.value != 0.0f;
}

bool DeviceGateway::contact_refuses_valve(const std::string &device_id, const std::string &channel) const {
  const auto *ajustes = this->settings_of(device_id);
  if (ajustes == nullptr || channel.compare(0, 2, "CH") != 0) return false;
  const auto it = ajustes->find("switch/Salida " + channel.substr(2) + " NC");
  if (it != ajustes->end()) return !(it->second.value == 0.0f);  // NaN = sin dato: tampoco
  // Al reconectar los ajustes llegan de a uno: hasta que termina el volcado, que falte no dice que el nodo no lo publique.
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  return device != nullptr && device->inventory_collecting;
}

bool DeviceGateway::co2_shadowed_(const Device &device, const EntityLink &link) const {
  if (link.entity != kCo2ValveEntity) return false;
  Co2Route route;
  return this->co2_route_(device, route) && route.active && route.link != &link;
}

const EntityLink *DeviceGateway::link_for_wire_entity(const Device &device, const std::string &entity) const {
  Co2Route route;
  if (this->co2_route_(device, route) && route.active) {
    if (entity == kCo2ValveEntity) return route.link;
    if (entity == route.link->entity) return nullptr;  // reservada: el nodo la informa OFF y no es la válvula
  }
  return this->registry_ == nullptr ? nullptr : this->registry_->link_for_entity(device, entity);
}

bool DeviceGateway::output_link(const Device &device, const EntityLink &link, bool &climate) const {
  climate = false;
  switch (device.driver) {
    case DriverKind::ESPHOME: {
      std::string domain, sub, name;
      if (!split_esphome_entity(link.entity, domain, sub, name))
        return false;
      climate = domain == "climate";
      if (domain == "switch" && this->is_config_switch(device.id, link.entity))
        return false;  // un switch de configuración es un ajuste, no una salida
      return climate || entity_is_output(domain);
    }
    case DriverKind::SHELLY: {
      if (link.entity.compare(0, 7, "switch:") != 0 || link.entity.find('/') != std::string::npos)
        return false;
      int id = 0;
      return parse_shelly_switch_id(link.entity.substr(7), id);
    }
    case DriverKind::TASMOTA:
      climate = link.entity == kIrhvacEntity;  // el aire de un Tasmota IR: se prende con modo y consigna
      return climate || link.entity.compare(0, 5, "POWER") == 0;
    case DriverKind::ZIGBEE2MQTT:
      for (const auto &e : device.zigbee_entities)
        if (e.property == link.entity) return e.output;
      return false;
  }
  return false;
}

void DeviceGateway::begin_inventory(const std::string &device_id, uint32_t connection, uint32_t now_ms) {
  if (this->registry_ == nullptr || connection == 0) return;
  Device *device = this->registry_->find(device_id);
  if (device == nullptr || device->inventory_connection == connection) return;
  if (device->inventory_known) device->inventory_previous_entities = device->seen_entities;
  device->inventory_connection = connection;
  device->inventory_started_ms = now_ms;
  device->inventory_collecting = true;
  device->inventory_previous_known = device->inventory_previous_known || device->inventory_known;
  device->inventory_known = false;
  device->inventory_has_state = false;
  device->inventory_truncated = false;
  device->seen_entities.clear();
  device->entity_units.clear();
  device->update_seen = device->update_failed = false;
  device->update_state.clear();
  device->update_latest.clear();
  device->update_current.clear();
  this->settings_.erase(device_id);
  this->diagnostics_.erase(device_id);
  const std::string prefix = device_id + "|";
  for (auto it = this->climate_traits_.begin(); it != this->climate_traits_.end();) {
    if (it->first.compare(0, prefix.size(), prefix) == 0) it = this->climate_traits_.erase(it);
    else ++it;
  }
}

void DeviceGateway::on_esphome_event(const std::string &device_id, const SseEvent &event, Room &room,
                                     const WallTime &wall, uint32_t now_ms) {
  if (this->registry_ == nullptr)
    return;
  Device *device = this->registry_->find(device_id);
  if (device == nullptr)
    return;
  device->seen(now_ms, wall.valid ? wall.epoch_s : 0);
  if (device->status == DeviceStatus::CONFIRMED)
    room.on_device_seen(device_id, now_ms);
  if (event.event != "state")
    return;

  const EsphomeState st = parse_esphome_state(event.data);
  if (!st.ok)
    return;
  device->inventory_has_state = true;
  std::string entity = st.legacy_id;
  if (!st.name.empty())
    entity = st.domain + "/" + (st.device.empty() ? st.name : st.device + "/" + st.name);
  const bool config_switch = st.domain == "switch" && !st.name.empty() &&
                             (st.entity_category == 1 || this->is_config_switch(device_id, entity));
  // Un button de configuración es un ajuste: un press sin estado (sólo sale en el volcado), nunca se ofrece para atar.
  const bool config_button = st.domain == "button" && !st.name.empty() && st.entity_category == 1;
  // Los ajustes tienen su propio inventario (96 entradas); no deben desplazar a las señales del catálogo de 64.
  // Un update (el firmware) tampoco es una señal ni una salida: va en el Device.
  if (!config_switch && !config_button && st.domain != "number" && st.domain != "select" && st.domain != "update")
    this->registry_->saw_entity(device_id, entity, st.unit);
  if (st.domain == "update" && st.device.empty() && st.name == kFirmwareUpdateName) {
    // De INSTALLING a UPDATE AVAILABLE en el mismo stream: la instalación falló (un md5 viejo porque se republicó el sitio,
    // por ejemplo) y el nodo sigue con la que tenía. Termina la actualización en curso.
    if (device->update_state == "INSTALLING" && st.state == "UPDATE AVAILABLE") {
      device->update_failed = true;
      device->update_target.clear();
    }
    device->update_seen = true;
    device->update_state = st.state;
    device->update_latest = st.value_text;
    if (!st.current_version.empty()) device->update_current = st.current_version;
    // current_version llega sólo en el volcado y vacía hasta que el nodo consulta el sitio; después, «NO UPDATE» con la
    // versión del sitio dice que es la instalada.
    if (st.state == "NO UPDATE" && !st.value_text.empty()) device->update_current = st.value_text;
    firmware_update_done(*device, device->update_current);
  }
  if (st.domain == "sensor" && st.has_value) this->registry_->saw_value(device_id, entity, st.value);
  if (entity == kCo2ValveHourEntity) {
    device->co2_valve_hour_s = st.has_value && std::isfinite(st.value) ? st.value : NAN;
    device->co2_valve_hour_ms = now_ms;
  }
  const bool wifi = st.domain == "sensor" && (st.name == "WiFi senal" || st.name == "WiFi señal" ||
      st.name == "WiFi Signal" || st.name == "WiFi RSSI" || st.legacy_id == "sensor-wifi_senal");
  if (wifi) {
    device->rssi_dbm = st.has_value && std::isfinite(st.value) && st.value >= -127 && st.value <= 0 ? st.value : NAN;
    device->rssi_seen = true; device->rssi_ms = now_ms;
    if (device->status == DeviceStatus::CONFIRMED && this->registry_->link_for_entity(*device, entity) == nullptr) {
      const std::string key = device->id + "/rssi";
      bool available = valid_device_key(key);
      for (const auto &d : this->registry_->devices())
        for (const auto &l : d.links) available = available && l.key != key;
      if (available) {
        device->links.push_back(EntityLink{entity, key, ""});
        room.watch_sensor(key, SensorSource{device->id, entity, st.name}, now_ms);
      }
    }
  }
  // Lo que también va al CSV como sensor, igual que el RSSI: un equipo confirmado lo enlaza solo a <id>/<sufijo>.
  const auto link_to_csv = [&](const char *suffix) {
    if (device->status != DeviceStatus::CONFIRMED || this->registry_->link_for_entity(*device, entity) != nullptr) return;
    const std::string key = device->id + "/" + suffix;
    bool available = valid_device_key(key);
    for (const auto &d : this->registry_->devices())
      for (const auto &l : d.links) available = available && l.key != key;
    if (available) {
      device->links.push_back(EntityLink{entity, key, ""});
      room.watch_sensor(key, SensorSource{device->id, entity, st.name}, now_ms);
    }
  };
  // Reinicios: el uptime (Prendido) vuelve para atrás respecto de lo esperado. El motivo llega aparte (text_sensor).
  if (st.domain == "sensor" && (st.name == "Prendido" || st.name == "Uptime") && st.has_value &&
      std::isfinite(st.value) && st.value >= 0.0f) {
    link_to_csv("uptime");
    uint32_t read_ms = now_ms;
    if (std::isfinite(device->uptime_s)) {
      const float elapsed = static_cast<float>(ms_since(device->uptime_ms, now_ms)) / 1000.0f;
      const float expected = device->uptime_s + elapsed;
      // Reiniciado desde el reporte anterior, no puede llevar prendido más que lo que pasó: un uptime grande que llega
      // atrasado (el master estuvo trabado) no es un reinicio.
      // Sin reiniciar, el uptime nunca baja: si bajó, arrancó de nuevo aunque quede dentro del margen (dos cortes seguidos).
      if ((st.value < device->uptime_s || st.value < expected - kRestartSlackS) && st.value <= elapsed + kRestartSlackS) {
        NodeRestart r;
        const uint32_t up_ms = static_cast<uint32_t>(st.value * 1000.0f);
        r.boot_ms = now_ms - up_ms;
        r.seen_ms = now_ms;
        r.epoch = wall.valid ? wall.epoch_s - static_cast<int64_t>(st.value) : 0;
        // El motivo pudo llegar justo antes, en el mismo volcado del stream.
        if (!device->reset_reason.empty() && ms_since(device->reset_reason_ms, now_ms) <= 10000U)
          r.reason = device->reset_reason;
        device->restarts.push_back(r);
        while (device->restarts.size() > kMaxRestartsKept) device->restarts.pop_front();
        if (device->status == DeviceStatus::CONFIRMED) room.note_node_restart(device->id, device->cp_node, r.boot_ms, now_ms);
      } else if (st.value >= device->uptime_s && st.value < expected - kRestartSlackS) {
        // La lectura atrasada vale para su hora, no para ahora: si no, taparía un reinicio que venga detrás.
        read_ms = device->uptime_ms + static_cast<uint32_t>((st.value - device->uptime_s) * 1000.0f);
      }
    }
    device->uptime_s = st.value;
    device->uptime_ms = read_ms;
  }
  if (st.domain == "sensor" && st.name == "Temperatura chip") {
    device->chip_temp_c = st.has_value && std::isfinite(st.value) ? st.value : NAN;
    device->chip_temp_ms = now_ms;
  }
  if (entity == "sensor/Salida del aire") {
    device->aire_outlet_c = st.has_value ? st.value : NAN;
    device->aire_outlet_ms = now_ms;
    // Sin sonda el sensor queda sin dato: sólo la primera lectura válida lo enlaza (no hay «sin lectura» de algo que nunca hubo).
    if (st.has_value && outlet_reading_valid(st.value)) link_to_csv("salida_aire");
  }
  if (st.domain == "text_sensor" && st.name == "Motivo reinicio" && !st.state.empty()) {
    device->reset_reason = st.state;
    device->reset_reason_ms = now_ms;
    if (!device->restarts.empty() && device->restarts.back().reason.empty() &&
        ms_since(device->restarts.back().seen_ms, now_ms) <= kRestartReasonWaitMs)
      device->restarts.back().reason = st.state;
  }
  // cp-clima llega por mDNS. Un alta por IP no trae nombre: el catálogo lo identifica,
  // salvo que ya tenga otra familia (Potencia, Riego, Aire).
  const bool nombre_clima = device->name == "cp-clima" || device->name.compare(0, 9, "cp-clima-") == 0;
  const bool alta_ip = device->name.empty() && (device->kind.empty() || device->kind == "clima");
  if (device->driver == DriverKind::ESPHOME && device->cp_node && (nombre_clima || alta_ip)) {
    std::string unit;
    const std::string signal = clima_signal(st,unit);
    if (!signal.empty()) {
      this->registry_->saw_entity(device_id,entity,unit);
      if (device->kind.empty()) device->kind = "clima";
      // «No usar» del alta manda sobre el catálogo: esa señal se ve, pero no se enlaza sola.
      const bool unused = std::find(device->unused_entities.begin(), device->unused_entities.end(), entity) !=
                          device->unused_entities.end();
      if (device->status == DeviceStatus::CONFIRMED && !unused && st.has_value && std::isfinite(st.value) &&
          this->registry_->link_for_entity(*device,entity) == nullptr) {
        const std::string key = device->id + "/" + signal;
        bool available = valid_device_key(key);
        for (const auto &d : this->registry_->devices())
          for (const auto &l : d.links) available = available && l.key != key;
        if (available) {
          device->links.push_back(EntityLink{entity,key,""});
          room.watch_sensor(key,SensorSource{device->id,entity,st.name},now_ms);
        }
      }
    }
  }
  if (st.domain == "climate" &&
      (std::isfinite(st.min_temp) || std::isfinite(st.max_temp) || std::isfinite(st.temp_step)))
    this->climate_traits_[device_id + "|" + entity] = ClimateTraits{st.min_temp, st.max_temp, st.temp_step};
  if (((st.domain == "number" || st.domain == "select") && !st.name.empty()) || config_switch || config_button) {
    auto &all = this->settings_[device_id];
    if (all.count(entity) != 0 || all.size() < kMaxSettingsPerDevice) {
      const bool known = all.count(entity) != 0;
      Setting &s = all[entity];
      const std::string before_selected = s.selected;
      const float before_value = s.value;
      s.entity = entity;
      s.name = st.name;
      s.device = st.device;
      if (st.domain == "select") {
        s.is_select = true;
        s.selected = st.state;
        if (st.options_present) s.options = st.options;
      } else if (config_switch) {
        s.is_switch = true;
        s.value = st.state == "ON" ? 1.0f : st.state == "OFF" ? 0.0f : NAN;
      } else if (config_button) {
        s.is_button = true;
        s.value = NAN;
      } else {
        s.value = st.has_value ? st.value : NAN;
        if (s.value == s.pending_zone_value)
          s.pending_zone_value = s.pending_zone_bound = NAN;
      }
      if (std::isfinite(st.min_value) || std::isfinite(st.max_value)) {
        s.min = st.min_value;
        s.max = st.max_value;
        s.step = st.temp_step;
      }
      if (!st.unit.empty())
        s.unit = st.unit;
      if (st.entity_category >= 0)
        s.category = st.entity_category;
      // Lo vigente en el equipo, lo cambie quien lo cambie (web, control remoto, el propio master): sin esto,
      // si nadie lo toca, el log no dice en qué está. El primer reporte tras conectar va con from null.
      const bool same = s.is_select ? known && before_selected == s.selected
                                    : known && (before_value == s.value || (std::isnan(before_value) && std::isnan(s.value)));
      if (!same && !config_button && device->status == DeviceStatus::CONFIRMED) {
        JsonDocument change;
        change["device"] = device_id;
        change["entity"] = entity;
        if (s.is_select) {
          if (known && !before_selected.empty()) change["from"] = before_selected; else change["from"] = nullptr;
          change["to"] = s.selected;
        } else {
          if (known && std::isfinite(before_value)) change["from"] = before_value; else change["from"] = nullptr;
          if (std::isfinite(s.value)) change["to"] = s.value; else change["to"] = nullptr;
        }
        std::string body;
        serializeJson(change, body);
        room.log_event("ajuste-nodo", body, "nodo", wall, now_ms);
      }
    }
  }
  // text_sensor con entity_category diagnostico (2) es un diagnostico del equipo. Un estado posterior sin categoria
  // cambia su valor si ya es conocido; uno nuevo sin categoria no entra.
  if (st.domain == "text_sensor" && !st.name.empty()) {
    auto &all = this->diagnostics_[device_id];
    const bool known = all.count(entity) != 0;
    if (st.entity_category == 2 || (known && st.entity_category <= 0)) {
      if (known || all.size() < kMaxDiagnosticsPerDevice) {
        Diagnostic &d = all[entity];
        d.entity = entity;
        d.name = st.name;
        d.value = st.state;
      }
    }
  }

  const EntityLink *link = this->link_for_wire_entity(*device, entity);
  if (link == nullptr)
    return;  // equipo nuevo o entidad sin atar: se ve, no se usa
  if (st.domain == "climate") {
    // Volcado inicial (trae límites): el stream se acaba de abrir y el nodo pudo haber reiniciado.
    if (std::isfinite(st.min_temp) || std::isfinite(st.max_temp) || std::isfinite(st.temp_step))
      room.forget_sent(link->key);
    if (st.mode == "OFF" || st.mode == "COOL" || st.mode == "HEAT" || st.mode == "HEAT_COOL" ||
        st.mode == "AUTO" || st.mode == "DRY" || st.mode == "FAN_ONLY") {
      OutputReport report;
      report.has_on = true; report.on = st.mode != "OFF" && (st.mode != "FAN_ONLY" || !role_is_compressor(link->role));
      report.has_mode = true; report.mode = st.mode;
      for (char &c : report.mode) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
      report.has_temp = st.target_present; report.temp = st.target_temperature;
      room.on_device_report(link->key, report, wall, now_ms);  // modo reportado, no consumo del compresor
    } else {
      room.on_device_unknown(link->key, wall, now_ms, "esphome: estado desconocido");
    }
  } else if (entity_is_output(st.domain)) {
    if (st.state == "ON" || st.state == "OFF" || (st.has_value && std::isfinite(st.value))) {
      const bool on = st.state == "ON" || (st.has_value && st.value > 0.5f);
      OutputReport report;
      report.has_on = true; report.on = on;
      if (st.domain == "light" && st.brightness_present) {
        report.has_level = true;
        if (st.has_brightness && st.brightness >= 0 && st.brightness <= 255)
          report.level = st.brightness * 100.0f / 255.0f;
      }
      room.on_device_report(link->key, report, wall, now_ms);
    } else {
      room.on_device_unknown(link->key, wall, now_ms, "esphome: estado desconocido");
    }
  } else if (st.domain == "binary_sensor") {
    if (st.state == "ON" || st.state == "OFF" || (st.has_value && std::isfinite(st.value))) {
      room.on_sensor(link->key, st.state == "ON" || (st.has_value && st.value > 0.5f) ? 1.0f : 0.0f, now_ms, wall);
    } else {
      room.on_sensor_unknown(link->key, now_ms);
    }
  } else if (st.domain == "sensor") {
    float value = wifi ? device->rssi_dbm : (st.has_value ? st.value : NAN);
    if (entity == "sensor/Salida del aire" && !outlet_reading_valid(value)) value = NAN;  // los 85 °C de arranque no se miden
    room.on_sensor(link->key, value, now_ms, wall);
  }
}

void DeviceGateway::forget_setting(const std::string &device_id, const std::string &entity) {
  const auto found = this->settings_.find(device_id);
  if (found != this->settings_.end()) found->second.erase(entity);
}

const std::map<std::string, DeviceGateway::Setting> *DeviceGateway::settings_of(const std::string &device_id) const {
  const auto it = this->settings_.find(device_id);
  return it == this->settings_.end() ? nullptr : &it->second;
}

const DeviceGateway::Setting *DeviceGateway::setting_of(const std::string &device_id, const std::string &entity) const {
  const auto *settings = this->settings_of(device_id);
  if (settings == nullptr) return nullptr;
  const auto it = settings->find(entity);
  return it == settings->end() ? nullptr : &it->second;
}

namespace {
constexpr char kZoneMin[] = "number/Zona min abierta";
constexpr char kZoneMax[] = "number/Zona max abierta";

float zone_bound(const DeviceGateway::Setting &setting, bool maximum) {
  if (!std::isfinite(setting.pending_zone_bound)) return setting.value;
  if (!std::isfinite(setting.value)) return setting.pending_zone_bound;
  return maximum ? std::min(setting.value, setting.pending_zone_bound) : std::max(setting.value, setting.pending_zone_bound);
}
}  // namespace

float DeviceGateway::zone_open_max_seconds(const std::string &device_id) const {
  const auto *settings = this->settings_of(device_id);
  if (settings == nullptr) return NAN;
  const auto setting = settings->find(kZoneMax);
  if (setting == settings->end()) return NAN;
  return std::floor(zone_bound(setting->second, true));
}

bool DeviceGateway::accept_zone_setting(const std::string &device_id, const std::string &entity,
                                        double value, std::string &error) {
  const bool maximum = entity == kZoneMax;
  if (!maximum && entity != kZoneMin) return true;
  auto &settings = this->settings_.at(device_id);
  const auto other = settings.find(maximum ? kZoneMin : kZoneMax);
  const float opposite = other == settings.end() ? NAN : zone_bound(other->second, !maximum);
  // El firmware mantiene un piso de 30 s aun cuando un nodo viejo no publica el mínimo.
  if (maximum && value < (std::isfinite(opposite) ? std::max(30.0f, opposite) : 30.0f)) {
    error = "El máximo de la zona debe alcanzar el mínimo de apertura";
    return false;
  }
  if (!maximum && (!std::isfinite(opposite) || value > opposite)) {
    error = "El mínimo de la zona requiere un máximo confirmado y no puede superarlo";
    return false;
  }
  auto &setting = settings.at(entity);
  const float requested = static_cast<float>(value);
  if (requested == setting.value && !std::isfinite(setting.pending_zone_bound)) return true;
  // Con escrituras en vuelo, conservar el límite más exigente hasta que llegue el último valor pedido.
  const float previous = std::isfinite(setting.pending_zone_bound) ? setting.pending_zone_bound : requested;
  setting.pending_zone_bound = maximum ? std::min(previous, requested) : std::max(previous, requested);
  setting.pending_zone_value = requested;
  return true;
}

const std::map<std::string, DeviceGateway::Diagnostic> *DeviceGateway::diagnostics_of(const std::string &device_id) const {
  const auto it = this->diagnostics_.find(device_id);
  return it == this->diagnostics_.end() ? nullptr : &it->second;
}

void DeviceGateway::rename_device_id(const std::string &old_id, const std::string &new_id) {
  if (old_id.empty() || new_id.empty() || old_id == new_id)
    return;

  const auto settings = this->settings_.find(old_id);
  if (settings != this->settings_.end()) {
    this->settings_[new_id] = std::move(settings->second);
    this->settings_.erase(settings);
  }

  const auto diagnostics = this->diagnostics_.find(old_id);
  if (diagnostics != this->diagnostics_.end()) {
    this->diagnostics_[new_id] = std::move(diagnostics->second);
    this->diagnostics_.erase(diagnostics);
  }

  const std::string old_prefix = old_id + "|";
  const std::string new_prefix = new_id + "|";
  for (auto it = this->climate_traits_.begin(); it != this->climate_traits_.end();) {
    if (it->first.compare(0, old_prefix.size(), old_prefix) != 0) {
      ++it;
      continue;
    }
    const std::string renamed = new_prefix + it->first.substr(old_prefix.size());
    this->climate_traits_[renamed] = it->second;
    it = this->climate_traits_.erase(it);
  }
}

bool DeviceGateway::is_config_switch(const std::string &device_id, const std::string &entity) const {
  const auto *known = this->settings_of(device_id);
  if (known == nullptr)
    return false;
  const auto it = known->find(entity);
  return it != known->end() && it->second.is_switch;
}

int DeviceGateway::build_setting(const std::string &device_id, const std::string &entity, const std::string &value,
                                 HttpRequest &out, std::string &error) const {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr) { error = "equipo desconocido"; return 404; }
  if (device->driver != DriverKind::ESPHOME) { error = "sólo los nodos ESPHome tienen ajustes"; return 400; }
  if (device->status != DeviceStatus::CONFIRMED) { error = "el equipo no está confirmado"; return 409; }
  std::string domain, sub, name;
  if (!split_esphome_entity(entity, domain, sub, name) || domain != "select") {
    error = "la entidad no es un select"; return 400;
  }
  const auto *known = this->settings_of(device_id);
  const auto it = known != nullptr ? known->find(entity) : std::map<std::string, Setting>::const_iterator{};
  if (known == nullptr || it == known->end() || !it->second.is_select) {
    error = "el equipo no mostró ese ajuste"; return 404;
  }
  const auto &options = it->second.options;
  if (std::find(options.begin(), options.end(), value) == options.end()) {
    error = "opción no disponible en el equipo"; return 400;
  }
  out = this->base_request_(*device);
  out.method = "POST";
  out.purpose = HttpRequest::Purpose::COMMAND;
  out.energizes = false;
  out.path = esphome_action_url("select", name, "set", sub) + "?option=" + url_encode_segment(value);
  return 0;
}

int DeviceGateway::build_setting(const std::string &device_id, const std::string &entity, double value,
                                 HttpRequest &out, std::string &error) const {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr) {
    error = "equipo desconocido";
    return 404;
  }
  if (device->driver != DriverKind::ESPHOME) {
    error = "sólo los nodos ESPHome tienen ajustes";
    return 400;
  }
  if (device->status != DeviceStatus::CONFIRMED) {
    error = "el equipo no está confirmado";
    return 409;
  }
  std::string domain, sub, name;
  if (!split_esphome_entity(entity, domain, sub, name) ||
      (domain != "number" && domain != "switch" && domain != "button")) {
    error = "la entidad no es un ajuste (number, switch o button de configuración)";
    return 400;
  }
  if (domain == "button") {
    // Un botón de configuración: un press. El valor no cuenta; sólo vale si el equipo lo mostró como ajuste.
    const auto *known = this->settings_of(device_id);
    const auto it = known != nullptr ? known->find(entity) : std::map<std::string, Setting>::const_iterator{};
    if (known == nullptr || it == known->end() || !it->second.is_button) {
      error = "esa entidad no es un ajuste";
      return 400;
    }
    out = this->base_request_(*device);
    out.method = "POST";
    out.purpose = HttpRequest::Purpose::COMMAND;
    out.energizes = false;
    out.path = esphome_action_url("button", name, "press", sub);
    return 0;
  }
  if (domain == "switch") {
    // Un tilde de configuración: sólo 0 (apagar) o 1 (prender), y sólo si el equipo lo mostró como ajuste.
    if (!this->is_config_switch(device_id, entity)) {
      error = "esa entidad no es un ajuste";
      return 400;
    }
    if (value != 0.0 && value != 1.0) {
      error = "un tilde se cambia con 1 (prendido) o 0 (apagado)";
      return 400;
    }
    out = this->base_request_(*device);
    out.method = "POST";
    out.purpose = HttpRequest::Purpose::COMMAND;
    out.energizes = false;
    out.path = esphome_action_url("switch", name, value == 1.0 ? "turn_on" : "turn_off", sub);
    return 0;
  }
  const auto *known = this->settings_of(device_id);
  const auto it = known != nullptr ? known->find(entity) : std::map<std::string, Setting>::const_iterator{};
  if (known == nullptr || it == known->end()) {
    error = "el equipo no mostró ese ajuste";
    return 404;
  }
  const Setting &s = it->second;
  if (!std::isfinite(value) || (std::isfinite(s.min) && value < static_cast<double>(s.min)) ||
      (std::isfinite(s.max) && value > static_cast<double>(s.max))) {
    error = "valor fuera de los límites del equipo";
    return 400;
  }
  const std::string kMinOff = name.size() >= 13 && name.compare(name.size() - 13, 13, " piso apagado") == 0
      ? " piso apagado" : " min apagado";
  if (name.size() > kMinOff.size() && name.compare(name.size() - kMinOff.size(), kMinOff.size(), kMinOff) == 0 &&
      value < static_cast<double>(kCompressorMinOffS)) {
    const std::string output = name.substr(0, name.size() - kMinOff.size());
    for (const auto &link : device->links) {
      std::string link_domain, link_sub, link_name;
      if (split_esphome_entity(link.entity, link_domain, link_sub, link_name) && link_domain == "switch" &&
          link_sub == sub && link_name == output && role_is_compressor(link.role) && link.protection) {
        error = "un compresor (" + link.role + ") necesita al menos 180 s apagado antes de rearrancar";
        return 400;
      }
    }
  }
  out = this->base_request_(*device);
  out.method = "POST";
  out.purpose = HttpRequest::Purpose::COMMAND;
  out.energizes = false;
  out.path = esphome_number_set_url(name, static_cast<float>(value), sub);
  return 0;
}

int DeviceGateway::build_setting_read(const std::string &device_id, const std::string &entity, HttpRequest &out,
                                      std::string &error) const {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr) {
    error = "equipo desconocido";
    return 404;
  }
  if (device->driver != DriverKind::ESPHOME) {
    error = "sólo los nodos ESPHome tienen ajustes";
    return 400;
  }
  if (device->status != DeviceStatus::CONFIRMED) {
    error = "el equipo no está confirmado";
    return 409;
  }
  std::string domain, sub, name;
  if (!split_esphome_entity(entity, domain, sub, name) || domain != "number") {
    error = "la entidad no es un número de configuración";
    return 400;
  }
  out = this->base_request_(*device);
  out.method = "GET";
  out.purpose = HttpRequest::Purpose::PROTECTION;
  out.path = esphome_action_url("number", name, "", sub);
  return 0;
}

void DeviceGateway::set_setting_value(const std::string &device_id, const std::string &entity, float value) {
  const auto found = this->settings_.find(device_id);
  if (found == this->settings_.end()) return;
  const auto it = found->second.find(entity);
  if (it != found->second.end()) it->second.value = value;
}

int DeviceGateway::build_restart(const std::string &device_id, HttpRequest &out, std::string &error) const {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr) {
    error = "equipo desconocido";
    return 404;
  }
  // Zigbee va por MQTT y no tiene reinicio desde el master. Sólo lo confirmado recibe órdenes.
  if (device->driver == DriverKind::ZIGBEE2MQTT) {
    error = "un equipo Zigbee no se reinicia desde el master";
    return 400;
  }
  if (device->status != DeviceStatus::CONFIRMED) {
    error = "el equipo no está confirmado";
    return 409;
  }
  out = this->base_request_(*device);
  out.purpose = HttpRequest::Purpose::COMMAND;
  out.energizes = false;
  switch (device->driver) {
    case DriverKind::ESPHOME:
      // Botón «Reiniciar» (platform: restart) de recipes/packages/cp-node-base.yaml: un press.
      out.method = "POST";
      out.path = esphome_action_url("button", "Reiniciar", "press");
      break;
    case DriverKind::SHELLY:
      // El driver habla Shelly Gen2/Gen3 (RPC); Gen1 no tiene driver, así que no hay /reboot.
      out.path = "/rpc/Shelly.Reboot";
      break;
    case DriverKind::TASMOTA:
      out.path = tasmota_command_url("Restart 1");
      break;
    case DriverKind::ZIGBEE2MQTT:
      return 400;  // ya rechazado arriba; el switch lo cubre para el aviso del compilador
  }
  return 0;
}

bool firmware_update_pending(const Device &device, uint32_t now_ms) {
  return !device.update_target.empty() && ms_since(device.update_since_ms, now_ms) < kFirmwareUpdateHoldMs;
}

void firmware_update_done(Device &device, const std::string &version) {
  if (!version.empty() && version == device.update_target) device.update_target.clear();
}

int DeviceGateway::build_firmware_update(const std::string &device_id, HttpRequest &out, std::string &error) const {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr) {
    error = "equipo desconocido";
    return 404;
  }
  if (device->status != DeviceStatus::CONFIRMED) {
    error = "el equipo no está confirmado";
    return 409;
  }
  // Sólo el firmware de fábrica trae la entidad, y la versión la dice el nodo: el master no elige qué instalar.
  if (device->driver != DriverKind::ESPHOME || !device->update_seen || device->update_state != "UPDATE AVAILABLE" ||
      device->update_latest.empty()) {
    error = "el nodo no ofrece una actualización";
    return 409;
  }
  out = this->base_request_(*device);
  out.purpose = HttpRequest::Purpose::COMMAND;
  out.energizes = false;
  out.method = "POST";
  out.path = esphome_action_url("update", kFirmwareUpdateName, "install");
  return 0;
}

void DeviceGateway::on_shelly_status(const std::string &device_id, const std::string &json, Room &room,
                                     const WallTime &wall, uint32_t now_ms) {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr)
    return;
  std::vector<ShellySwitchStatus> switches = parse_shelly_status(json);
  if (switches.empty()) {
    const ShellySwitchStatus single = parse_shelly_switch_status(json);
    if (single.ok)
      switches.push_back(single);
  }
  if (switches.empty())
    return;
  if (device->status == DeviceStatus::CONFIRMED)
    room.on_device_seen(device_id, now_ms);
  for (const auto &st : switches) {
    const std::string base = "switch:" + std::to_string(st.id);
    if (!device->inventory_known) this->registry_->saw_entity(device_id, base);
    else if (std::find(device->seen_entities.begin(), device->seen_entities.end(), base) == device->seen_entities.end()) continue;
    if (std::isfinite(st.apower_w)) {
      this->registry_->saw_entity(device_id, base + "/apower");
      this->registry_->saw_value(device_id, base + "/apower", st.apower_w);
    }
    if (std::isfinite(st.energy_wh))
      this->registry_->saw_entity(device_id, base + "/energy");

    // link_for_entity sólo devuelve links de equipos confirmados: un nuevo se ve, no entra a la sala.
    if (const EntityLink *l = this->registry_->link_for_entity(*device, base)) {
      if (st.ok) {
        room.on_device_state(l->key, st.output, wall, now_ms);
        if (st.toggle_after_left_ms) room.on_irrigation_pump_timer(l->key, *st.toggle_after_left_ms, now_ms);
      }
      else room.on_device_unknown(l->key, wall, now_ms, "estado desconocido");
    }
    if (const EntityLink *l = this->registry_->link_for_entity(*device, base + "/apower"))
      room.on_sensor(l->key, st.apower_w, now_ms, wall);
    if (const EntityLink *l = this->registry_->link_for_entity(*device, base + "/energy"))
      room.on_sensor(l->key, st.energy_wh, now_ms, wall);
  }
}

void DeviceGateway::on_tasmota_status(const std::string &device_id, const std::string &json, Room &room,
                                      const WallTime &wall, uint32_t now_ms) {
  const Device *device = this->registry_ != nullptr ? this->registry_->find(device_id) : nullptr;
  if (device == nullptr)
    return;
  bool understood = false;

  const TasmotaSensors sns = parse_tasmota_status_sns(json);
  if (sns.ok) {
    understood = true;
    for (const auto &r : sns.readings) {
      this->registry_->saw_entity(device_id, r.key);
      this->registry_->saw_value(device_id, r.key, r.value);
      if (const EntityLink *l = this->registry_->link_for_entity(*device, r.key))
        room.on_sensor(l->key, to_celsius_if_needed(r.key, r.value, sns.temp_unit), now_ms, wall);
    }
  }

  const auto relays = parse_tasmota_outputs(json);
  if (!relays.empty()) {
    understood = true;
    for (size_t i = 0; i < relays.size(); i++) {
      const std::string entity = "POWER" + std::to_string(relays[i].relay);
      if (!device->inventory_known) this->registry_->saw_entity(device_id, entity);
      else if (std::find(device->seen_entities.begin(), device->seen_entities.end(), entity) == device->seen_entities.end()) continue;
      const auto apply = [&](const std::string &link_entity) {
        if (const EntityLink *l = this->registry_->link_for_entity(*device, link_entity)) {
          if (relays[i].known) room.on_device_state(l->key, relays[i].on, wall, now_ms);
          else room.on_device_unknown(l->key, wall, now_ms, "estado desconocido");
        }
      };
      apply(entity);
      // "POWER" sin número es también el relé 1 en la orden: su estado llega al mismo relé.
      if (relays[i].relay == 1) apply("POWER");
    }
  }
  // El IRHVAC no informa estado: mientras el Tasmota contesta, vale la última orden (estado asumido).
  if (understood)
    if (const EntityLink *l = this->registry_->link_for_entity(*device, kIrhvacEntity)) {
      const OutputReport last = room.last_reported_state(l->key);
      if (last.has_on) room.on_device_report(l->key, last, wall, now_ms);
    }
  if (understood && device->status == DeviceStatus::CONFIRMED)
    room.on_device_seen(device_id, now_ms);
}

std::vector<HttpRequest> DeviceGateway::due(uint32_t now_ms) {
  std::vector<HttpRequest> out;
  if (this->registry_ == nullptr)
    return out;
  for (const auto &d : this->registry_->devices()) {
    if (d.driver == DriverKind::ZIGBEE2MQTT) continue;  // estados y disponibilidad por MQTT; sin respaldo
    if (d.status != DeviceStatus::CONFIRMED)
      continue;  // un equipo sin confirmar no recibe órdenes ni latido (se lee más abajo, en sólo lectura)
    if (d.cp_node) {
      const auto it = this->last_heartbeat_ms_.find(d.id);
      if (it == this->last_heartbeat_ms_.end() || ms_since(it->second, now_ms) >= kHeartbeatEveryMs)
        this->heartbeat(d, now_ms, out);
    }
    if (d.driver == DriverKind::ESPHOME) {
      // El volcado inicial llega por SSE; los estados sin flancos necesitan lectura explicita.
      if (this->last_poll_ms_.count(d.id) == 0) this->last_poll_ms_[d.id] = now_ms;
      this->poll_(d, now_ms, kEsphomeOutputPollEveryMs, out);
      // La válvula de CO2 sigue al rol: si el puerto del nodo no es el canal de la salida con el rol, se lo pide.
      // El nodo cierra la válvula antes de cambiar de puerto. Mientras no coincide, se maneja la Salida N común.
      // A un borne en NC, o que todavía no dijo cómo está, no se la lleva: Master::review_valve_contact_ avisa que va en NA.
      Co2Route route;
      if (this->co2_route_(d, route) && !route.active && !route.selected.empty() &&
          !this->contact_refuses_valve(d.id, route.channel)) {
        const auto it = this->last_port_fix_ms_.find(d.id);
        if (it == this->last_port_fix_ms_.end() || ms_since(it->second, now_ms) >= kCo2PortFixEveryMs) {
          this->last_port_fix_ms_[d.id] = now_ms;
          HttpRequest r;
          std::string error;
          if (this->build_setting(d.id, route.select_entity, route.channel, r, error) == 0) out.push_back(r);
        }
      }
    } else {
      this->poll_(d, now_ms, kPollEveryMs, out);
    }
  }
  // Los nuevos, después y más espaciados: sólo lectura, para ver sus entidades en el alta.
  for (const auto &d : this->registry_->devices()) {
    if (d.status == DeviceStatus::NEW && d.driver != DriverKind::ESPHOME && d.driver != DriverKind::ZIGBEE2MQTT)
      this->poll_(d, now_ms, kNewPollEveryMs, out);
  }
  return out;
}

void DeviceGateway::poll_(const Device &d, uint32_t now_ms, uint32_t every_ms, std::vector<HttpRequest> &out) {
  const auto it = this->last_poll_ms_.find(d.id);
  if (it != this->last_poll_ms_.end()) {
    const uint32_t since = ms_since(it->second, now_ms);
    const bool pending = this->polls_pending_[d.id] > 0;
    const uint32_t every = pending || this->poll_failed_[d.id] ? std::max(every_ms, kPollRetryMs) : every_ms;
    if (since < every)
      return;
  }
  this->last_poll_ms_[d.id] = now_ms;
  this->polls_pending_[d.id] = 0;
  this->round_failed_[d.id] = false;
  if (d.driver == DriverKind::ESPHOME) {
    for (const auto &link : d.links) {
      bool climate = false;
      std::string domain, sub, name;
      if ((d.inventory_known && !link_reported(d, link)) ||
          !this->output_link(d, link, climate) || this->co2_shadowed_(d, link) ||
          !split_esphome_entity(this->wire_entity(d, link), domain, sub, name))
        continue;
      HttpRequest r = this->base_request_(d);
      r.path = esphome_action_url(domain, name, "", sub);
      r.output = link.key;
      r.purpose = HttpRequest::Purpose::POLL;
      out.push_back(r);
      this->polls_pending_[d.id]++;
    }
    return;
  }
  if (d.driver == DriverKind::SHELLY) {
    HttpRequest r = this->base_request_(d);
    r.path = shelly_status_url();  // todos los switch:N en un pedido
    r.purpose = HttpRequest::Purpose::POLL;
    out.push_back(r);
    this->polls_pending_[d.id]++;
    return;
  }
  // Status 2 (firmware) dice si es el Tasmota IR (IRHVAC). Va aparte del sondeo, antes del 11 para que el inventario
  // ya lo sepa, y no cuenta como sondeo: hasta saberlo, a lo sumo uno por minuto.
  if (d.tasmota_ir < 0) {
    const auto asked = this->fw_asked_ms_.find(d.id);
    if (asked == this->fw_asked_ms_.end() || now_ms - asked->second >= kFirmwareAskEveryMs) {
      HttpRequest r = this->base_request_(d);
      r.path = tasmota_command_url("Status 2");
      r.purpose = HttpRequest::Purpose::PROBE;
      out.push_back(r);
      this->fw_asked_ms_[d.id] = now_ms;
    }
  }
  for (const char *cmd : {"Status 10", "Status 11"}) {
    HttpRequest r = this->base_request_(d);
    r.path = tasmota_command_url(cmd);
    r.purpose = HttpRequest::Purpose::POLL;
    out.push_back(r);
    this->polls_pending_[d.id]++;
  }
}

void DeviceGateway::heartbeat(const Device &device, uint32_t now_ms, std::vector<HttpRequest> &out) {
  this->last_heartbeat_ms_[device.id] = now_ms;
  HttpRequest request = this->base_request_(device);
  request.method = "POST";
  request.path = "/cp/hb";
  request.purpose = HttpRequest::Purpose::HEARTBEAT;
  request.tag = device.inventory_connection;
  out.push_back(std::move(request));
}

void DeviceGateway::forget_polls(const std::string &device_id) {
  this->last_poll_ms_.erase(device_id);
  this->polls_pending_.erase(device_id);
  this->fw_asked_ms_.erase(device_id);
  this->poll_failed_.erase(device_id);
  this->round_failed_.erase(device_id);
}

void DeviceGateway::poll_done(const std::string &device_id, bool ok) {
  auto &pending = this->polls_pending_[device_id];
  if (pending == 0)
    return;  // de una ronda ya dada por perdida
  pending--;
  // Un Tasmota manda dos pedidos por sondeo: con que uno falle, el equipo cuenta como caído.
  if (!ok)
    this->round_failed_[device_id] = true;
  if (pending == 0)
    this->poll_failed_[device_id] = this->round_failed_[device_id];
}

std::vector<const Device *> DeviceGateway::esphome_streams() const {
  std::vector<const Device *> out;
  if (this->registry_ == nullptr)
    return out;
  for (const DeviceStatus status : {DeviceStatus::CONFIRMED, DeviceStatus::NEW}) {
    for (const auto &d : this->registry_->devices()) {
      if (d.driver == DriverKind::ESPHOME && d.status == status)
        out.push_back(&d);
    }
  }
  return out;
}

}  // namespace cp
