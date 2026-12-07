#include "config_json.h"

#include <cmath>
#include <map>
#include <set>

#include "config_codec.h"

namespace cp {

// ---- dispositivos -------------------------------------------------------------------------------

void write_devices(JsonObject root, const std::vector<Device> &devices, bool with_secrets) {
  JsonArray arr = root["devices"].to<JsonArray>();
  for (const auto &d : devices) {
    if (d.probe) continue;  // sonda del alta: no se lista ni se guarda
    JsonObject o = arr.add<JsonObject>();
    o["id"] = d.id;
    if (!d.label.empty()) o["label"] = d.label;
    o["driver"] = to_string(d.driver);
    o["host"] = d.host;
    o["port"] = d.port;
    o["name"] = d.name;
    o["cp_node"] = d.cp_node;
    o["status"] = d.status == DeviceStatus::CONFIRMED ? "confirmed" : "new";
    o["room"] = d.room;
    o["kind"] = d.kind;
    if (!d.fw_known_project.empty()) o["known_project"] = d.fw_known_project;
    if (d.watch_pause_until != 0) o["watch_pause_until"] = d.watch_pause_until;
    if (std::isfinite(d.zone_max_configured_s)) o["zone_max_s"] = d.zone_max_configured_s;
    if (d.driver == DriverKind::ZIGBEE2MQTT) {
      auto entities = o["exposes"].to<JsonArray>();
      for (const auto &e : d.zigbee_entities) {
        auto item = entities.add<JsonObject>();
        item["property"] = e.property;
        const bool binary = !e.value_on.empty();  // sólo los binary traen value_on (de mando o de sólo lectura)
        item["type"] = binary ? "binary" : "numeric";
        item["output"] = e.output;
        item["unit"] = e.unit;
        if (binary) {
          JsonDocument value;
          deserializeJson(value, e.value_on); item["value_on"] = value.as<JsonVariantConst>();
          deserializeJson(value, e.value_off); item["value_off"] = value.as<JsonVariantConst>();
        }
      }
    }
    JsonArray links = o["links"].to<JsonArray>();
    for (const auto &l : d.links) {
      JsonObject lo = links.add<JsonObject>();
      lo["entity"] = l.entity;
      lo["key"] = l.key;
      if (!l.label.empty()) lo["label"] = l.label;
      lo["role"] = l.role;
      lo["apagar_sin_dueno"] = l.apagar_sin_dueno;
      lo["dimmable"] = l.dimmable;
      lo["no_use"] = l.no_use;
      if (l.offset != 0.0f) lo["offset"] = l.offset;
      if (!l.protection) lo["protection"] = false;  // ausente = prendida
      if (with_secrets && l.compressor_guard != CompressorGuard::NONE)
        lo["compressor_guard"] = l.compressor_guard == CompressorGuard::FLOOR ? "floor" : "legacy";
    }
    if (!d.unused_entities.empty()) {
      JsonArray unused = o["unused"].to<JsonArray>();
      for (const auto &e : d.unused_entities) unused.add(e);
    }
    if (with_secrets) {
      o["user"] = d.user;
      o["password"] = d.password;
    } else {
      JsonArray seen = o["seen"].to<JsonArray>();
      for (const auto &e : d.seen_entities)
        seen.add(e);
      JsonObject units = o["units"].to<JsonObject>();
      for (const auto &entry : d.entity_units)
        units[entry.first] = entry.second;
      o["auth"] = !d.user.empty();
      o["user"] = d.user;  // el usuario no es secreto: la web lo precarga al editar
    }
  }
}

bool read_devices(JsonObjectConst root, std::vector<Device> &out, std::string &error,
                  std::map<std::string, std::string> *held) {
  if (!root["devices"].is<JsonArrayConst>()) {
    error = "falta la lista de dispositivos";
    return false;
  }
  const JsonArrayConst items = root["devices"].as<JsonArrayConst>();
  std::map<std::string, size_t> id_counts;
  for (JsonObjectConst item : items) {
    const std::string id = str(item["id"]);
    if (valid_key(id)) ++id_counts[id];
  }
  std::set<std::string> reported_duplicates;
  std::vector<Device> devices;
  for (JsonObjectConst o : items) {
    Device d;
    d.id = str(o["id"]);
    d.host = str(o["host"]);
    if (valid_key(d.id) && id_counts[d.id] > 1) {
      if (reported_duplicates.insert(d.id).second)
        error += "se aislaron todos los dispositivos con id duplicado " + d.id + "; ";
      continue;
    }
    // Un dispositivo roto se saltea y se informa; no se lleva puestos a los demás.
    const bool driver_ok = driver_from_string(str(o["driver"]), d.driver);
    if (!valid_key(d.id) || d.host.empty() || !driver_ok) {
      if (held != nullptr && valid_key(d.id) && !d.host.empty()) {
        // Driver que no existe (typo): no recibe nada, pero el equipo queda en el respaldo con su error.
        std::string raw;
        serializeJson(o, raw);
        (*held)[d.id] = raw;
        error += "dispositivo " + d.id + ": driver \"" + str(o["driver"]) + "\" no existe; no recibe órdenes; ";
      } else {
        error += "se descartó un dispositivo sin id, host o driver válido; ";
      }
      continue;
    }
    const bool has_port = !o["port"].isUnbound();
    if (has_port && (!o["port"].is<uint16_t>() || o["port"].as<uint16_t>() == 0)) {
      error += "se descartó " + d.id + " por puerto explícito inválido; ";
      continue;
    }
    d.port = has_port ? o["port"].as<uint16_t>() : 80;
    d.name = str(o["name"]);
    d.label = str(o["label"]);
    if (d.label.size() > kMaxLabelLength) d.label.clear();
    d.cp_node = o["cp_node"].as<bool>();
    if (d.driver == DriverKind::ZIGBEE2MQTT) {
      d.cp_node = false;
      for (JsonObjectConst item : o["exposes"].as<JsonArrayConst>()) {
        ZigbeeEntity e;
        e.property = str(item["property"]); e.output = item["output"].as<bool>(); e.unit = str(item["unit"]);
        if (e.property.empty() || e.property.size() > 256 || d.zigbee_entities.size() >= 64) continue;
        if (e.output || str(item["type"]) == "binary") {
          serializeJson(item["value_on"], e.value_on); serializeJson(item["value_off"], e.value_off);
        }
        d.seen_entities.push_back(e.property);
        d.zigbee_entities.push_back(std::move(e));
      }
    }
    d.status = str(o["status"]) == "confirmed" ? DeviceStatus::CONFIRMED : DeviceStatus::NEW;
    d.room = str(o["room"]);
    d.kind = str(o["kind"]);
    d.fw_known_project = str(o["known_project"]);
    // Pausa de avisos: -1 hasta reactivar, o epoch de fin > 0; cualquier otro valor se descarta.
    if (o["watch_pause_until"].is<int64_t>()) {
      const int64_t until = o["watch_pause_until"].as<int64_t>();
      d.watch_pause_until = (until == -1 || until > 0) ? until : 0;
    }
    if (o["zone_max_s"].is<float>()) {
      const float maximum = o["zone_max_s"].as<float>();
      if (std::isfinite(maximum) && maximum >= 0.0f && maximum <= 604800.0f) d.zone_max_configured_s = maximum;
    }
    d.user = str(o["user"]);
    d.password = str(o["password"]);
    bool links_ok = true;
    for (JsonObjectConst lo : o["links"].as<JsonArrayConst>()) {
      EntityLink l{str(lo["entity"]), str(lo["key"]), str(lo["role"])};
      // Config sin el campo: la salida se apaga sin dueño, como siempre.
      l.apagar_sin_dueno = !lo["apagar_sin_dueno"].is<bool>() || lo["apagar_sin_dueno"].as<bool>();
      l.dimmable = !lo["dimmable"].is<bool>() || lo["dimmable"].as<bool>();
      l.no_use = lo["no_use"].is<bool>() && lo["no_use"].as<bool>();
      l.label = str(lo["label"]);
      if (l.label.size() > kMaxLabelLength) l.label.clear();
      // Config sin el campo, o con uno inválido: sin corrección.
      if (lo["offset"].is<float>() && std::isfinite(lo["offset"].as<float>())) l.offset = lo["offset"].as<float>();
      l.protection = !lo["protection"].is<bool>() || lo["protection"].as<bool>();
      if (lo["compressor_guard"] == "floor") l.compressor_guard = CompressorGuard::FLOOR;
      else if (lo["compressor_guard"] == "legacy") l.compressor_guard = CompressorGuard::LEGACY;
      links_ok = links_ok && !l.entity.empty() && valid_key(l.key);
      d.links.push_back(l);
    }
    if (!links_ok) {
      error += "se descartó " + d.id + " por un link sin entidad o clave válida; ";
      continue;
    }
    for (JsonVariantConst e : o["unused"].as<JsonArrayConst>())
      if (e.is<const char *>() && !str(e).empty() && d.unused_entities.size() < kMaxUnusedEntities)
        d.unused_entities.push_back(str(e));
    devices.push_back(std::move(d));
  }
  out = std::move(devices);
  return true;
}

}  // namespace cp
