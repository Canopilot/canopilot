// Respaldo y preparación de restauraciones completas. Sin HTTP, efectos de runtime ni Store.
#include "master_internal.h"

namespace cp {
namespace detail {

std::string formato_mas_nuevo(const char *que, int formato) {
  return std::string(que) + " es de una versión más nueva de Canopilot (formato " + std::to_string(formato) +
         "; este master lee hasta el " + std::to_string(kConfigFormat) + ")";
}

std::vector<SavedShortcut> default_shortcuts() {
  return {{"presencia", "Estoy en el cuarto", 15, {{"co2", "off", 0}}},
          {"fumigar", "Fumigar", 30, {{"co2", "off", 0}, {"extractor", "off", 0},
                                   {"ventilador", "off", 0}, {"luz", "off", 0}}}};
}

// Dados de baja: lista de nombres dentro del objeto donde viven los equipos. Sin la lista (respaldos viejos) queda vacía.
std::set<std::string> read_decommissioned(JsonObjectConst obj) {
  std::set<std::string> names;
  if (!obj["dados_de_baja"].is<JsonArrayConst>())
    return names;
  for (JsonVariantConst item : obj["dados_de_baja"].as<JsonArrayConst>()) {
    if (item.is<const char *>())
      names.insert(item.as<const char *>());
  }
  return names;
}

void write_decommissioned(JsonObject obj, const std::set<std::string> &names) {
  JsonArray list = obj["dados_de_baja"].to<JsonArray>();
  for (const auto &name : names)
    list.add(name);
}

// Es un borrador de cableado dado de baja, nunca un equipo confirmado ni credenciales restaurables.
std::vector<Device> read_archived_outputs(JsonObjectConst obj) {
  std::vector<Device> devices;
  if (!obj["archived_outputs"].is<JsonArrayConst>()) return devices;
  JsonDocument wrapper;
  wrapper["devices"] = obj["archived_outputs"];
  std::string error;
  if (!read_devices(wrapper.as<JsonObjectConst>(), devices, error)) return {};
  if (devices.size() > kMaxDevices) devices.resize(kMaxDevices);
  for (auto &device : devices) { device.user.clear(); device.password.clear(); }
  return devices;
}

void write_archived_outputs(JsonObject obj, const std::vector<Device> &devices) {
  JsonDocument wrapper;
  write_devices(wrapper.to<JsonObject>(), devices, false);
  obj["archived_outputs"] = wrapper["devices"];
}

std::string write_backup(const BackupConfiguration &state) {
  JsonDocument doc;
  doc["format"] = "canopilot-config"; doc["version"] = kConfigFormat;
  auto cfg = doc["config"].to<JsonObject>();
  auto devices = cfg["devices"].to<JsonObject>();
  write_devices(devices, state.registry.devices(), true);
  write_decommissioned(devices, state.registry.decommissioned_names());
  write_archived_outputs(devices, state.registry.archived_outputs());
  // Equipos con driver que no existe: fuera del registro, el respaldo los conserva hasta que se corrijan.
  JsonArray listed = devices["devices"].as<JsonArray>();
  for (const auto &held : state.unknown_devices) {
    bool in_registry = false;
    for (const auto &d : state.registry.devices()) in_registry = in_registry || d.id == held.first;
    JsonDocument raw;
    if (!in_registry && !deserializeJson(raw, held.second)) listed.add(raw.as<JsonObjectConst>());
  }
  write_phases(cfg["phases"].to<JsonObject>(), state.phases, state.room.leaf_offset_c);
  write_controllers(cfg["controllers"].to<JsonObject>(), state.controllers);
  write_virtuals(cfg["virtuals"].to<JsonObject>(), state.virtuals);
  write_rules(cfg["rules"].to<JsonObject>(), state.rules);
  if (state.factory_rules) cfg["rules"]["factory_defaults"] = true;
  JsonObject tasks = cfg["tasks"].to<JsonObject>();
  write_saved_tasks(tasks["tasks"].to<JsonArray>(), state.tasks);
  write_shortcuts(cfg["shortcuts"].to<JsonObject>(), state.shortcuts);
  write_room_settings(cfg["room"].to<JsonObject>(), state.room);
  write_master_settings(cfg["settings"].to<JsonObject>(), state.settings, true);
  return to_json(doc);
}

ConfigurationResult prepare_restore(JsonObjectConst root, PreparedRestore &out) {
  if (root["format"] != "canopilot-config" || !root["version"].is<int>() || root["version"].as<int>() < 1)
    return ConfigurationResult{400, "formato o versión de respaldo inválido"};
  if (root["version"].as<int>() > kConfigFormat)
    return ConfigurationResult{400, formato_mas_nuevo("el respaldo", root["version"].as<int>()) + ": actualizá el master"};
  const auto cfg = root["config"].as<JsonObjectConst>();
  for (const auto *section : kSections)
    if (std::string(section) != "tasks" && std::string(section) != "shortcuts" && !cfg[section].is<JsonObjectConst>())
      return ConfigurationResult{400, "falta sección " + std::string(section)};
  PreparedRestore next;
  next.shortcuts = default_shortcuts();
  std::string error;
  if (!cfg["shortcuts"].isUnbound() &&
      (!cfg["shortcuts"].is<JsonObjectConst>() || !read_shortcuts(cfg["shortcuts"], next.shortcuts, error)))
    return ConfigurationResult{400, error.empty() ? "sección shortcuts inválida" : error};
  if (!cfg["tasks"].isUnbound() &&
      (!cfg["tasks"].is<JsonObjectConst>() || !read_saved_tasks(cfg["tasks"]["tasks"], next.tasks, error)))
    return ConfigurationResult{400, error.empty() ? "sección tasks inválida" : error};
  if (!read_devices(cfg["devices"], next.devices, error) || !error.empty() ||
      !read_phases(cfg["phases"], next.phases, error) || !read_controllers(cfg["controllers"], next.controllers, error) ||
      !read_virtuals(cfg["virtuals"], next.virtuals, error) || !read_rules(cfg["rules"], next.rules, error) ||
      !rule_references_valid(next.rules, error) ||
      !read_room_settings(cfg["room"], next.room, error) || !read_master_settings(cfg["settings"], next.settings, error))
    return ConfigurationResult{400, error.empty() ? "configuración inválida" : error};
  std::set<std::string> ids, endpoints, keys;
  if (next.devices.size() > kMaxDevices) return ConfigurationResult{400, "demasiados dispositivos"};
  for (const auto &d : next.devices) {
    const std::string endpoint = std::string(to_string(d.driver)) + "|" + d.host + "|" + std::to_string(d.port);
    if (!ids.insert(d.id).second || !endpoints.insert(endpoint).second || d.port == 0)
      return ConfigurationResult{400, "dispositivo o endpoint repetido/inválido"};
    for (const auto &l : d.links) if (!keys.insert(l.key).second)
      return ConfigurationResult{400, "clave repetida: " + l.key};
    for (const auto &v : next.virtuals) {
      if (v.id == d.id || v.id.compare(0, d.id.size() + 1, d.id + "/") == 0)
        return ConfigurationResult{400, "virtual y dispositivo comparten espacio de nombres"};
      for (const auto &l : d.links)
        if (l.key.compare(0, v.id.size() + 1, v.id + "/") == 0)
          return ConfigurationResult{400, "virtual y clave de dispositivo comparten espacio de nombres"};
    }
  }
  // No guardar máscaras como si fueran credenciales restauradas.
  if (cfg["settings"]["telegram_token"] == "***" || cfg["settings"]["web_password"] == "***" ||
      cfg["settings"]["mqtt_password"] == "***")
    return ConfigurationResult{400, "el respaldo debe contener credenciales completas"};
  next.decommissioned = read_decommissioned(cfg["devices"]);
  next.archived_outputs = read_archived_outputs(cfg["devices"]);
  next.factory_rules = cfg["rules"]["factory_defaults"] | false;
  next.leaf_offset_present = !cfg["room"]["leaf_offset"].isNull();
  next.irrigate_rules = rules_with_irrigate(cfg["rules"]);
  out = std::move(next);
  return {};
}

}  // namespace detail
}  // namespace cp
