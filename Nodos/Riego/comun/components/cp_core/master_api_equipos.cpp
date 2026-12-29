// Rutas de equipos de la API: devices (GET), devices/setting, devices/restart, devices/update, devices/add, devices/confirm,
// devices/remove, devices/restore, virtuals (GET y POST), point-slots y point-name.
// api_ las prueba despues de api_riego_; cada una compara metodo y path exactos.
#include "master.h"
#include "master_internal.h"

#include <algorithm>
#include <set>

namespace cp {

using namespace detail;

namespace {
bool entity_seen(const Device &device, const std::string &entity) {
  EntityLink link;
  link.entity = entity;
  return link_reported(device, link);
}
}  // namespace

const char *Master::link_impediment_(const Device &device, const EntityLink &link) const {
  if (device.status != DeviceStatus::CONFIRMED || link.role.empty()) return nullptr;
  // Un Aire guardado fuera de un equipo Aire por IR (config de antes de la regla) no controla: el motivo es el lugar, no
  // la protección del compresor ni el inventario. La regla es aire_output, la misma del confirm y de los roles de la sala.
  if (link.role == "aire" && !aire_output(device, link.entity)) return "aire_place";
  bool climate = false;
  const bool salida = this->gateway_.output_link(device, link, climate);
  // Con el inventario completo, prender una salida que el nodo no publica se rechaza (DeviceGateway::build_command).
  if (salida && device.inventory_known && !device.inventory_collecting && !entity_seen(device, link.entity)) return "absent";
  if (this->gateway_.co2_port_pending(device, link)) return "valve_port";
  if (this->room_.protection_pending(link.key)) return "protection";
  // Sin sensor de CO2 la sala no abre la válvula (Room::gas_safe_).
  if (is_co2_output_role(link.role) && !this->co2_sensor_linked_("", {})) return "co2_sensor";
  return nullptr;
}

std::string Master::light_power_auto_key_(const std::string &room) const {
  for (const auto &rule : this->rules_)
    if (rule.id == "lamparas-antes-del-dia" && rule.enabled) return "";
  return this->lamps_group_key_(room);
}

std::string Master::lamps_group_key_(const std::string &room) const {
  std::string found;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.room != room) continue;
    for (const auto &link : device.links) {
      if (link.entity != "switch/Lámparas" || !link.role.empty() || link.no_use) continue;
      if (!found.empty()) return "";
      found = link.key;
    }
  }
  return found;
}

// Un sensor de luz en la sala: un enlace con clave <punto>/lux de un equipo confirmado de la sala que sea una medición
// (no una salida ni un binario; en ESPHome, un sensor/).
bool Master::light_sensor_linked_(const std::string &room) const {
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.room != room) continue;
    for (const auto &link : device.links) {
      if (link.key.size() <= 4 || link.key.compare(link.key.size() - 4, 4, "/lux") != 0) continue;
      if (device.driver == DriverKind::ZIGBEE2MQTT) {
        for (const auto &e : device.zigbee_entities)
          if (e.property == link.entity && !e.output && e.value_on.empty()) return true;
        continue;
      }
      bool climate = false;
      if (this->gateway_.output_link(device, link, climate) || link.entity.compare(0, 13, "binary_sensor") == 0) continue;
      if (device.driver == DriverKind::ESPHOME && link.entity.compare(0, 7, "sensor/") != 0 &&
          link.entity.compare(0, 7, "sensor-") != 0)
        continue;
      return true;
    }
  }
  return false;
}

namespace {
bool inventory_linkable(const std::string &entity) {
  for (const char *prefix : {"sensor/", "sensor-", "binary_sensor/", "binary_sensor-", "switch/", "switch-",
                             "light/", "light-", "fan/", "fan-", "climate/", "climate-"})
    if (entity.compare(0, std::char_traits<char>::length(prefix), prefix) == 0) return true;
  return false;
}
bool has_irrigation_zone(const Device &device) {
  return std::any_of(device.links.begin(), device.links.end(), [](const EntityLink &link) {
    return !link.no_use && link.role.size() == 5 && link.role.compare(0, 4, "zona") == 0 &&
        link.role[4] >= '1' && link.role[4] <= '8';
  });
}
std::set<std::string> available_equipment_points(const DeviceRegistry &registry, const std::vector<VirtualSensor> &virtuals) {
  std::set<std::string> points;
  for (const auto &device : registry.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    for (const auto &link : device.links) {
      if (!link_available(device, link)) continue;
      std::string point; Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable)) points.insert(point);
    }
  }
  // Un virtual encadenado tampoco tiene todos sus puntos si uno de sus miembros quedó huérfano.
  bool changed = true;
  while (changed) {
    changed = false;
    for (const auto &v : virtuals) {
      if (points.count(v.id)) continue;
      if (std::all_of(v.source.points.begin(), v.source.points.end(), [&](const auto &p) { return points.count(p) != 0; })) {
        points.insert(v.id); changed = true;
      }
    }
  }
  return points;
}
void write_remove_impact(JsonObject output, const Device &device, const DeviceGateway &gateway,
                         const std::vector<VirtualSensor> &virtuals, const std::vector<SavedTask> &tasks,
                         const std::vector<SavedShortcut> &shortcuts, const Room &room) {
  auto signals = output["signals"].to<JsonArray>();
  auto outputs = output["outputs"].to<JsonArray>();
  auto affected = output["virtuals"].to<JsonArray>();
  std::set<std::string> points, affected_ids, keys;
  for (const auto &link : device.links) {
    bool climate = false;
    if (gateway.output_link(device, link, climate)) { outputs.add(link.key); keys.insert(link.key); }
    else {
      signals.add(link.key);
      std::string point; Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable)) points.insert(point);
    }
  }
  bool changed = true;
  while (changed) {
    changed = false;
    for (const auto &v : virtuals) {
      if (affected_ids.count(v.id)) continue;
      if (std::any_of(v.source.points.begin(), v.source.points.end(), [&](const auto &p) { return points.count(p) != 0; })) {
        affected_ids.insert(v.id); points.insert(v.id); affected.add(v.id); changed = true;
      }
    }
  }
  auto task_refs = output["tasks"].to<JsonArray>();
  for (const auto &task : tasks) {
    JsonDocument body;
    if (deserializeJson(body, task.body_json)) continue;
    bool affected_task = task.path == "manual" && keys.count(body["output"] | "");
    if (task.path == "irrigate") {
      const auto zone = "zona" + std::to_string(body["zone"] | 0);
      affected_task = std::any_of(keys.begin(), keys.end(), [&](const auto &key) {
        return room.shortcut_targets_output(zone, key) || room.shortcut_targets_output("bomba", key);
      });
    }
    if (!affected_task) continue;
    auto item = task_refs.add<JsonObject>();
    item["id"] = task.id;
    item["name"] = task.name;
  }
  auto shortcut_refs = output["shortcuts"].to<JsonArray>();
  for (const auto &shortcut : shortcuts) {
    if (std::none_of(shortcut.actions.begin(), shortcut.actions.end(), [&](const auto &action) {
      return std::any_of(keys.begin(), keys.end(), [&](const auto &key) {
        return room.shortcut_targets_output(action.target, key);
      });
    })) continue;
    auto item = shortcut_refs.add<JsonObject>();
    item["id"] = shortcut.id;
    item["name"] = shortcut.name;
  }
}
}  // namespace

void Master::review_inventory_alerts_() {
  auto &alerts = this->room_.alerts();
  alerts.set_time(this->last_wall_);
  const auto &devices = this->registry_.devices();
  const auto &room = this->room_settings_.id;
  const auto roles = this->registry_.roles(room);
  const bool co2_valve = std::any_of(roles.begin(), roles.end(), [](const auto &role) {
    return role.first == "co2_valvula" && !role.second.empty();
  });
  std::set<std::string> missing;
  const auto raise = [&](const Device &d, const EntityLink &l, bool output) {
    const std::string key = (output ? "inventario-salida:" : "inventario-sensor:") + l.key;
    missing.insert(key);
    const std::string name = output ? alerts.display_name(l.key) : l.entity.substr(l.entity.find('/') + 1);
    alerts.raise(key, alerts.display_device_name(d.id) +
        (output ? " perdió la salida asignada: " : " perdió el sensor configurado: ") + name,
        this->last_now_ms_, "reasignar\n" + d.id, d.id);
  };
  for (const auto &d : devices) {
    if (d.status != DeviceStatus::CONFIRMED || d.room != room || !d.inventory_known) continue;
    for (const auto &l : d.links) {
      if (l.no_use || link_reported(d, l)) continue;
      bool climate = false;
      if (this->gateway_.output_link(d, l, climate)) {
        if (!l.role.empty() || !l.label.empty() || l.key == this->room_.config().light_power_key) raise(d, l, true);
        continue;
      }
      std::string point;
      Variable variable;
      if (!split_signal_key(l.key, point, variable)) continue;
      std::set<std::string> points{point};
      for (size_t i : virtual_eval_order(this->virtuals_)) {
        const auto &v = this->virtuals_[i];
        if (std::any_of(v.source.points.begin(), v.source.points.end(), [&](const auto &p) { return points.count(p); }))
          points.insert(v.id);
      }
      const bool used = std::any_of(this->controllers_.begin(), this->controllers_.end(), [&](const auto &c) {
        const bool same_variable = c.variable == variable ||
            (c.variable == Variable::VPD && (variable == Variable::TEMP || variable == Variable::RH));
        return same_variable && (!c.outputs.empty() || !c.targets.empty()) &&
            std::any_of(c.source.points.begin(), c.source.points.end(), [&](const auto &p) { return points.count(p); });
      });
      if (used || (co2_valve && variable == Variable::CO2) ||
          (this->room_settings_.light_mode == LightMode::SENSOR && l.role == "luz_sensor")) raise(d, l, false);
    }
  }
  std::vector<std::string> repaired;
  for (const auto &entry : alerts.active()) {
    const auto &key = entry.first;
    if ((key.rfind("inventario-salida:", 0) != 0 && key.rfind("inventario-sensor:", 0) != 0) || missing.count(key))
      continue;
    const auto *d = this->registry_.find(entry.second.device);
    if (!d || !d->inventory_collecting) repaired.push_back(key);
  }
  for (const auto &key : repaired) alerts.recover(key, this->last_now_ms_);
}

void Master::review_valve_contact_() {
  const std::string prefix = "valvula-nc:";
  auto &alerts = this->room_.alerts();
  alerts.set_time(this->last_wall_);
  std::set<std::string> keep;  // en NC, o sin dato del contacto: el aviso queda como estaba
  for (const auto &d : this->registry_.devices()) {
    if (d.status != DeviceStatus::CONFIRMED || d.driver != DriverKind::ESPHOME || d.room != this->room_settings_.id) continue;
    for (const auto &l : d.links) {
      if (!is_co2_output_role(l.role)) continue;
      const std::string key = prefix + l.key, channel = this->gateway_.co2_valve_channel(d, l);
      const auto nc = this->gateway_.contact_nc(d.id, channel);
      if (nc && !*nc) continue;
      keep.insert(key);
      if (!nc || alerts.active().count(key) != 0) continue;
      alerts.raise(key, alerts.display_device_name(d.id) + ": la válvula de CO₂ (" + channel +
          ") está en NC y sin corriente en el relé queda abierta. Pasarla a NA", this->last_now_ms_,
          "dispositivos\n" + d.id + "\n" + l.entity, d.id, "La válvula de CO₂ ya no está en NC");
    }
  }
  std::vector<std::string> fixed;
  for (const auto &entry : alerts.active())
    if (entry.first.rfind(prefix, 0) == 0 && keep.count(entry.first) == 0) fixed.push_back(entry.first);
  for (const auto &key : fixed) alerts.recover(key, this->last_now_ms_);
}

void Master::apply_new_irrigation_limit_(const Device &device) {
  if (!this->new_irrigation_limits_.count(device.id)) return;
  const float maximum = this->gateway_.zone_open_max_seconds(device.id);
  if (has_irrigation_zone(device) && !std::isfinite(maximum)) return;
  if (!has_irrigation_zone(device) || maximum != 0) {
    this->new_irrigation_limits_.erase(device.id);
    return;
  }
  const auto *settings = this->gateway_.settings_of(device.id);
  const auto min = settings->find("number/Zona min abierta");
  if (device.inventory_collecting && min == settings->end()) return;
  this->new_irrigation_limits_.erase(device.id);
  const float suggested = min != settings->end() && std::isfinite(min->second.value)
      ? std::max(120.0f, min->second.value) : 120.0f;
  const std::string entity = "number/Zona max abierta";
  HttpRequest request;
  std::string reason;
  if (this->gateway_.build_setting(device.id, entity, suggested, request, reason) == 0 &&
      this->gateway_.accept_zone_setting(device.id, entity, suggested, reason)) {
    this->outbox_.push_back(std::move(request));
    if (Device *target = this->registry_.find(device.id)) {
      target->zone_max_configured_s = suggested;
      this->save_("devices");
    }
  }
}

void Master::review_irrigation_limit_(const Device &device, bool reappeared) {
  if (device.status != DeviceStatus::CONFIRMED || !has_irrigation_zone(device)) return;
  const std::string entity = "number/Zona max abierta";
  const std::string key = "riego-limite:" + device.id;
  auto &alerts = this->room_.alerts();
  const auto *settings = this->gateway_.settings_of(device.id);
  const bool known = settings != nullptr && settings->count(entity) != 0;
  const float reported = known ? settings->at(entity).value : NAN;
  const float configured = device.zone_max_configured_s;
  const bool lost = known && reported == 0.0f && std::isfinite(configured) && configured > 0.0f;
  // Con una escritura en vuelo (zona nueva, o el reenvío) todavía no se sabe si se perdió.
  if (lost && std::isfinite(settings->at(entity).pending_zone_value)) return;
  if (!lost) {
    if (alerts.active().count(key) != 0)
      alerts.recover(key, this->last_now_ms_, "El riego recuperó su límite");
    return;
  }
  alerts.set_time(this->last_wall_);
  alerts.raise(key, "El riego perdió su límite: " + alerts.display_device_name(device.id) + " reporta 0 s y el máximo pedido era " +
      std::to_string(static_cast<uint32_t>(configured)) + " s", this->last_now_ms_, "riego", device.id);
  if (!reappeared) return;
  HttpRequest request;
  std::string reason;
  if (this->gateway_.build_setting(device.id, entity, configured, request, reason) == 0 &&
      this->gateway_.accept_zone_setting(device.id, entity, configured, reason))
    this->outbox_.push_back(std::move(request));
}

void Master::EquipmentConfigurationAdapter::persist_rules() { this->master_.api_save_(this->context_, "rules"); }
void Master::EquipmentConfigurationAdapter::persist_controllers() { this->master_.api_save_(this->context_, "controllers"); }
void Master::EquipmentConfigurationAdapter::persist_virtuals() { this->master_.api_save_(this->context_, "virtuals"); }
Master::OutputReviewPlan Master::plan_output_review_(const Device &before, const std::vector<EntityLink> &after) const {
  OutputReviewPlan plan;
  if (before.status != DeviceStatus::CONFIRMED) return plan;
  std::set<std::string> outputs, flagged, same_binding, duty_signals;
  for (const auto &old : before.links) {
    bool climate = false;
    if (!this->gateway_.output_link(before, old, climate)) continue;
    const auto same_borne = std::find_if(after.begin(), after.end(), [&](const EntityLink &link) {
      return link.entity == old.entity;
    });
    const bool key_reused = std::any_of(after.begin(), after.end(), [&](const EntityLink &link) {
      return link.key == old.key && link.entity != old.entity;
    });
    if (same_borne != after.end() && !key_reused && same_borne->role == old.role && same_borne->no_use == old.no_use &&
        (old.role != "otro" || old.label == same_borne->label)) continue;
    outputs.insert(old.key);
    if (!key_reused && same_borne != after.end() && same_borne->key == old.key)
      same_binding.insert(old.key);
    // Las reglas de fábrica nacen atadas a su clave canónica y esperan solas a que el borne vuelva: si el borne
    // desaparece del todo no hay nada que revisar (no pueden actuar). Si la clave sigue con otra función, sí.
    const bool gone = std::none_of(after.begin(), after.end(), [&](const EntityLink &link) { return link.key == old.key; });
    if (this->factory_rules_ && gone) continue;
    flagged.insert(old.key);
    duty_signals.insert(old.key + "_duty");
  }
  if (outputs.empty()) return plan;

  plan.rules = this->rules_;
  std::set<std::string> causes;
  for (auto &rule : plan.rules) {
    const bool referenced = flagged.count(rule.trigger.output) || duty_signals.count(rule.trigger.key) ||
        std::any_of(rule.conditions.begin(), rule.conditions.end(), [&](const Condition &condition) {
          return flagged.count(condition.output) || duty_signals.count(condition.key);
        }) || std::any_of(rule.actions.begin(), rule.actions.end(), [&](const Action &action) {
          return flagged.count(action.output) != 0;
        });
    if (!referenced) continue;
    causes.insert("regla:" + rule.id);
    if (!rule.review) ++plan.rules_count;
    rule.review = true;
    rule.enabled = false;
  }
  plan.tasks = this->tasks_;
  for (auto &task : plan.tasks) {
    if (task.review || task.path != "manual") continue;
    JsonDocument body;
    if (deserializeJson(body, task.body_json) || !outputs.count(body["output"] | "")) continue;
    task.review = true;
    ++plan.tasks_count;
  }
  plan.release = OutputReview{std::move(outputs), std::move(same_binding), std::move(causes)};
  return plan;
}

bool Master::review_output_changes_(const Device &before, const std::vector<EntityLink> &after, ApiCtx &c,
                                    size_t &rules, size_t &tasks) {
  OutputReviewPlan plan = this->plan_output_review_(before, after);
  if (plan.release.outputs.empty()) return true;
  rules += plan.rules_count;
  tasks += plan.tasks_count;

  // Primero persistir el bloqueo. Un corte o un error al guardar el equipo deja los bornes anteriores
  // con las referencias bloqueadas. En almacenes anteriores, cada sección tenía su propio guardado.
  if (rules) this->rules_.swap(plan.rules);
  if (tasks) this->tasks_.swap(plan.tasks);
  if (rules) this->api_save_(c, "rules", false);
  if (!c.save_error.empty()) {
    if (rules) this->rules_.swap(plan.rules);
    if (tasks) this->tasks_.swap(plan.tasks);
    return false;
  }
  if (tasks && (!rules || !this->bundle_store_)) this->api_save_(c, "tasks", false);
  if (!c.save_error.empty()) {
    this->tasks_.swap(plan.tasks);
    this->apply_room_config_();  // En el formato anterior, las reglas ya quedaron guardadas.
    return false;
  }
  this->release_reviewed_outputs_(plan.release, c.now_ms);
  return true;
}

void Master::release_reviewed_outputs_(const OutputReview &review, uint32_t now_ms) {
  const auto &outputs = review.outputs;
  const auto &same_binding = review.same_binding;
  const auto &causes = review.causes;
  if (outputs.empty()) return;
  // Apagar nunca se descarta: la purga sólo quita órdenes que prenden (mismo criterio que el gateway).
  const auto energizes = [](const Command &command) {
    return command.kind == CommandKind::SWITCH ? command.on :
           (command.kind == CommandKind::DIM ? command.level_pct > 0 : command.ir_mode != "off");
  };
  const auto stale = [&](const Command &command) {
    if (!energizes(command)) return false;
    return outputs.count(command.output) || causes.count(command.cause) ||
        (command.cause.compare(0, 9, "reafirma ") == 0 && causes.count(command.cause.substr(9)));
  };
  this->outbox_.erase(std::remove_if(this->outbox_.begin(), this->outbox_.end(), [&](const HttpRequest &request) {
    return request.purpose == HttpRequest::Purpose::COMMAND && stale(request.command);
  }), this->outbox_.end());
  this->zigbee_.discard_if(stale);
  // Un borne que deja de ser de esta función y estaba prendido recibe un OFF por su link anterior (el registro
  // todavía lo tiene) antes de soltarlo; si no, quedaría prendido sin dueño. El mismo borne lo apaga set_base.
  for (const auto &key : outputs) {
    if (same_binding.count(key) || !this->room_.output_sent_on(key)) continue;
    Command off;
    off.output = key;
    off.on = false;
    off.cause = "función reasignada";
    std::string reason;
    this->io_adapter_.send(off, reason);
  }
  this->room_.release_reassigned_outputs(outputs, same_binding, causes, now_ms);
}
void Master::EquipmentConfigurationAdapter::apply() { this->master_.apply_room_config_(); }
void Master::EquipmentConfigurationAdapter::forget_signal(const std::string &key) { this->master_.room_.forget_signal(key); }
void Master::EquipmentConfigurationAdapter::probe_device(const Device &device) { this->master_.probe_cp_node_(device); }
bool Master::PointConfigurationAdapter::persist_room() { return this->master_.save_("room"); }
void Master::PointConfigurationAdapter::apply_names(const std::map<std::string, std::string> &names) {
  this->master_.room_.set_point_names(names);
}

std::optional<ApiResponse> Master::api_equipos_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto save = [this, &c](const std::string &section) { this->api_save_(c, section); };
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };
  // ---- dispositivos ----
  if (get && path == "/cp/api/devices") {
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    write_devices(root, this->registry_.devices(), false);
    write_decommissioned(root, this->registry_.decommissioned_names());
    this->write_discovery_(root, now_ms);
    size_t i = 0;
    for (const auto &d : this->registry_.devices()) {
      if (d.probe) continue;  // write_devices no la lista
      auto o = doc["devices"][i++].as<JsonObject>();
      auto inventory = o["inventory"].to<JsonObject>();
      inventory["known"] = d.inventory_known;
      inventory["collecting"] = d.inventory_collecting;
      inventory["truncated"] = d.inventory_truncated;
      auto added = inventory["added"].to<JsonArray>();
      auto missing = inventory["missing"].to<JsonArray>();
      auto new_outputs = inventory["new_outputs"].to<JsonArray>();
      if (d.inventory_known) {
        for (const auto &entity : d.seen_entities) {
          if (inventory_linkable(entity) && std::none_of(d.links.begin(), d.links.end(), [&](const auto &link) { return link.entity == entity; }) &&
              std::find(d.unused_entities.begin(), d.unused_entities.end(), entity) == d.unused_entities.end())
            added.add(entity);
          if ((!d.inventory_previous_known || std::find(d.inventory_previous_entities.begin(), d.inventory_previous_entities.end(), entity) ==
              d.inventory_previous_entities.end()) &&
              std::none_of(d.links.begin(), d.links.end(), [&](const auto &link) {
                return link.entity == entity || (d.driver == DriverKind::TASMOTA && entity == "POWER1" && link.entity == "POWER");
              })) {
            EntityLink candidate;
            candidate.entity = entity;
            bool climate = false;
            if (this->gateway_.output_link(d, candidate, climate)) new_outputs.add(entity);
          }
        }
      }
      size_t link_index = 0;
      for (const auto &link : d.links) {
        auto item = o["links"][link_index++].as<JsonObject>();
        if (d.inventory_known) {
          const bool present = entity_seen(d, link.entity);
          item["present"] = present;
          if (!present) missing.add(link.entity);
        } else item["present"] = nullptr;
        // Sólo cuando hay algo que decir: sin impedimento ni aviso la clave no va (10 equipos x 8 enlaces en el ESP32).
        if (const char *impediment = this->link_impediment_(d, link)) item["impediment"] = impediment;
        // Aviso que no impide: un DIM de luz sin relé de alimentación (Ajustes › Luces, «Ninguna» es válido).
        if (d.status == DeviceStatus::CONFIRMED && link.role == "luz" && this->room_.config().light_power_key.empty() &&
            this->room_.config().dimmable_outputs.count(link.key) != 0)
          item["warning"] = "no_power_relay";
      }
      write_remove_impact(o["remove_impact"].to<JsonObject>(), d, this->gateway_, this->virtuals_, this->tasks_,
                          this->shortcuts_, this->room_);
      if (d.status == DeviceStatus::NEW) {
        std::vector<Device> matches;
        for (const auto &archived : this->registry_.archived_outputs()) {
          if (archived.driver == d.driver && (archived.id == d.id ||
              (!d.host.empty() && archived.host == d.host && archived.port == d.port))) {
            // El archivo guarda todos los enlaces (para el traslado de referencias); restaurar ofrece sólo salidas.
            Device outputs = archived;
            outputs.links.clear();
            for (const auto &link : archived.links) {
              bool climate = false;
              if (this->gateway_.output_link(archived, link, climate)) outputs.links.push_back(link);
            }
            matches.push_back(std::move(outputs));
          }
        }
        JsonDocument proposals;
        write_devices(proposals.to<JsonObject>(), matches, false);
        o["restore_outputs"] = proposals["devices"];
        std::vector<Device> replacements;
        for (const auto &archived : this->registry_.archived_outputs()) {
          if (archived.driver == d.driver && !d.host.empty() && archived.host == d.host && archived.port == d.port &&
              std::any_of(archived.links.begin(), archived.links.end(), [](const EntityLink &link) {
                return link.entity.compare(0, 7, "sensor/") == 0 || link.entity.compare(0, 14, "binary_sensor/") == 0;
              })) replacements.push_back(archived);
        }
        JsonDocument replacement_proposals;
        write_devices(replacement_proposals.to<JsonObject>(), replacements, false);
        o["replace_references"] = replacement_proposals["devices"];
      }
      o["display_name"] = cp::display_name(d);
      // El alta muestra cuánto mide cada señal de un equipo nuevo, para reconocerlo antes de registrarlo.
      if (!d.entity_values.empty()) {
        auto values = o["values"].to<JsonObject>();
        for (const auto &entry : d.entity_values) values[entry.first] = entry.second;
      }
      // La lectura vence a los 3 min (el nodo la publica cada 60 s): vencida o sin dato, null.
      if (d.co2_valve_hour_ms != 0 || std::isfinite(d.co2_valve_hour_s)) {
        const bool vigente = std::isfinite(d.co2_valve_hour_s) && now_ms - d.co2_valve_hour_ms <= 180000U;
        if (vigente) o["co2_valve_hour_s"] = d.co2_valve_hour_s;
        else o["co2_valve_hour_s"] = nullptr;
        // Lo que queda de la dosis de la hora: el tope del nodo menos lo usado. Sin tope publicado o sin lectura vigente, no se dice.
        float cap = NAN;
        if (vigente && this->co2_hour_cap_(d, cap)) o["co2_valve_left_s"] = std::max(0.0f, cap - d.co2_valve_hour_s);
      }
      const std::string contact = this->device_contact_(d, now_ms);
      o["contact"] = contact;
      if (d.driver == DriverKind::ZIGBEE2MQTT) o["alive"] = contact == "responding";
      int a = -1, b = -1, c = -1, e = -1; char extra = 0;
      if (sscanf(d.host.c_str(), "%d.%d.%d.%d%c", &a, &b, &c, &e, &extra) == 4 &&
          a >= 0 && a <= 255 && b >= 0 && b <= 255 && c >= 0 && c <= 255 && e >= 0 && e <= 255)
        o["ip"] = d.host;
      else o["ip"] = nullptr;
      o["silent"] = contact == "silent";
      o["watch_paused"] = this->room_.alerts().paused(d.id);
      o["watch_pause_until"] = d.watch_pause_until;
      if (std::isfinite(d.zone_max_configured_s)) o["zone_max_configured_s"] = d.zone_max_configured_s;
      if (d.seen_once) o["last_seen_age_s"] = ms_since(d.last_seen_ms, now_ms) / 1000U;
      else o["last_seen_age_s"] = nullptr;
      if (d.last_seen_epoch != 0) o["last_seen_epoch"] = d.last_seen_epoch;
      else o["last_seen_epoch"] = nullptr;
      if (d.rssi_seen) o["rssi_age_s"] = ms_since(d.rssi_ms, now_ms) / 1000U;
      else o["rssi_age_s"] = nullptr;
      if (d.rssi_seen && std::isfinite(d.rssi_dbm) && ms_since(d.rssi_ms, now_ms) <= this->settings_.signal_max_age_s * 1000U)
        o["rssi_dbm"] = d.rssi_dbm;
      else o["rssi_dbm"] = nullptr;
      // Reinicios: cuánto lleva prendido (estimado desde la última lectura), el chip y los últimos reinicios.
      const uint32_t fresh_ms = this->settings_.signal_max_age_s * 1000U;
      if (std::isfinite(d.uptime_s) && ms_since(d.uptime_ms, now_ms) <= fresh_ms)
        o["uptime_s"] = static_cast<uint32_t>(d.uptime_s) + ms_since(d.uptime_ms, now_ms) / 1000U;
      else o["uptime_s"] = nullptr;
      if (std::isfinite(d.chip_temp_c) && ms_since(d.chip_temp_ms, now_ms) <= fresh_ms) o["chip_temp_c"] = d.chip_temp_c;
      else o["chip_temp_c"] = nullptr;
      if (d.reset_reason.empty()) o["reset_reason"] = nullptr;
      else o["reset_reason"] = d.reset_reason;
      auto restarts = o["restarts"].to<JsonArray>();
      uint32_t last_hour = 0;
      for (const auto &r : d.restarts) {
        auto item = restarts.add<JsonObject>();
        if (r.epoch != 0) item["epoch"] = r.epoch;
        else item["epoch"] = nullptr;
        item["age_s"] = ms_since(r.boot_ms, now_ms) / 1000U;
        if (r.reason.empty()) item["reason"] = nullptr;
        else item["reason"] = r.reason;
        if (ms_since(r.boot_ms, now_ms) < 3600000U) last_hour++;
      }
      o["restarts_hour"] = last_hour;
      if (d.fw_seen) {
        auto fw = o["firmware"].to<JsonObject>();
        fw["project"] = d.fw_project;
        fw["version"] = d.fw_version;
        fw["esphome"] = d.fw_esphome;
        fw["known_project"] = d.fw_known_project;
        if (d.fw_built > 0) fw["built"] = d.fw_built;
        else fw["built"] = nullptr;
      } else o["firmware"] = nullptr;
      // Entidad update del firmware de fábrica: available, la versión del sitio que se puede instalar; installing, la pedida
      // desde Equipos mientras dura la espera (5 min); current, la que dice tener; failed, la última instalación falló.
      // null sin la entidad.
      if (d.update_seen) {
        auto up = o["update"].to<JsonObject>();
        const bool pending = firmware_update_pending(d, now_ms);
        if (pending) up["installing"] = d.update_target;
        else up["installing"] = nullptr;
        if (!pending && d.update_state == "UPDATE AVAILABLE" && !d.update_latest.empty()) up["available"] = d.update_latest;
        else up["available"] = nullptr;
        if (d.update_current.empty()) up["current"] = nullptr;
        else up["current"] = d.update_current;
        up["failed"] = d.update_failed;
      } else o["update"] = nullptr;
      auto settings = o["settings"].to<JsonArray>();
      if (const auto *known = this->gateway_.settings_of(d.id)) {
        for (const auto &entry : *known) {
          const DeviceGateway::Setting &s = entry.second;
          auto item = settings.add<JsonObject>();
          item["entity"] = s.entity;
          item["name"] = s.name;
          const auto number_or_null = [&item](const char *key, float v) {
            if (std::isfinite(v)) item[key] = v;
            else item[key] = nullptr;
          };
          if (s.is_select) {
            if (s.selected.empty()) item["value"] = nullptr;
            else item["value"] = s.selected;
            auto options = item["options"].to<JsonArray>();
            for (const auto &option : s.options) options.add(option);
          } else number_or_null("value", s.value);
          if (s.unit.empty()) item["unit"] = nullptr;
          else item["unit"] = s.unit;
          number_or_null("min", s.min);
          number_or_null("max", s.max);
          number_or_null("step", s.step);
          item["config"] = s.category == 1;
          item["kind"] = s.is_select ? "select" : s.is_button ? "button" : s.is_switch ? "switch" : "number";
          // La salida por la que una regla puede cambiar este ajuste; ausente en todos los demás.
          if (d.status == DeviceStatus::CONFIRMED)
            for (const auto &link : d.links)
              if (link_present(d, link) && rule_setting_allowed(s.entity, link.entity)) item["rule_output"] = link.key;
        }
      }
      this->write_protection_updates_(o, d, now_ms);
      std::vector<std::string> entidades = d.seen_entities;
      for (const auto &link : d.links) {
        if (link.entity.empty()) continue;
        if (std::find(entidades.begin(), entidades.end(), link.entity) == entidades.end())
          entidades.push_back(link.entity);
      }
      auto admitted = o["admitted_roles"].to<JsonObject>();
      // Por qué no se puede elegir un rol en una entidad (role_reasons[entidad][rol]). La web muestra el motivo;
      // la regla vive acá. Sólo va cuando hay algo que decir. Lo que el enlace ya tiene no se traba.
      JsonObject reasons;
      const auto reason = [&](const std::string &entity, const char *role, const char *why) {
        if (reasons.isNull()) reasons = o["role_reasons"].to<JsonObject>();
        JsonObject fila = reasons[entity];
        if (fila.isNull()) fila = reasons[entity].to<JsonObject>();
        fila[role] = why;
      };
      for (const auto &entity : entidades) {
        auto fila = admitted[entity].to<JsonObject>();
        bool valvula = false;
        for (const auto &familia : admitted_roles(d, entity, this->gateway_)) {
          auto lista = fila[familia.first].to<JsonArray>();
          for (const auto &rol : familia.second) {
            lista.add(rol);
            valvula = valvula || rol == "co2_valvula";
          }
        }
        const EntityLink *actual = this->registry_.link_for_entity(d, entity);
        // La válvula de CO2 sin sensor de CO2: la sala no la abriría (Room::gas_safe_).
        if (valvula && (!actual || actual->role != "co2_valvula") && !this->co2_sensor_linked_("", {}))
          reason(entity, "co2_valvula", "co2_sensor");
      }
      auto diagnostics = o["diagnostics"].to<JsonArray>();
      if (const auto *known = this->gateway_.diagnostics_of(d.id)) {
        for (const auto &entry : *known) {
          auto item = diagnostics.add<JsonObject>();
          item["entity"] = entry.second.entity;
          item["name"] = entry.second.name;
          item["value"] = entry.second.value;
        }
      }
    }
    JsonArray retained;
    for (const auto &held : this->unknown_devices_) {
      if (held.first.empty() || held.first.size() > 64) continue;
      bool in_registry = false;
      for (const auto &d : this->registry_.devices()) in_registry = in_registry || d.id == held.first;
      if (in_registry) continue;
      JsonDocument raw;
      if (deserializeJson(raw, held.second) || !raw.is<JsonObjectConst>() ||
          !raw["id"].is<const char *>() || raw["id"].as<const char *>() != held.first)
        continue;
      if (retained.isNull()) retained = doc["retained"].to<JsonArray>();
      auto item = retained.add<JsonObject>();
      item["id"] = held.first;
      item["reason"] = "driver desconocido";
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/devices/setting") {
    const std::string device = req["device"].is<const char *>() ? req["device"].as<const char *>() : "";
    const std::string entity = req["entity"].is<const char *>() ? req["entity"].as<const char *>() : "";
    if (this->settings_.aire.forced_off && (entity == "button/Buscar" || entity == "button/¡Ese!" ||
        entity == "button/Prender" || entity == "button/Mínima" || entity == "button/Máxima" || entity == "button/Calor")) {
      std::string output;
      const Device *aire = this->aire_equipment_(output, true);
      if (aire && aire->id == device) return this->error_(409, "Quitar el apagado forzado para probar");
    }
    HttpRequest request;
    std::string reason;
    int status;
    if (req["value"].is<const char *>())
      status = this->gateway_.build_setting(device, entity, std::string(req["value"].as<const char *>()), request, reason);
    else if (req["value"].is<double>())
      status = this->gateway_.build_setting(device, entity, req["value"].as<double>(), request, reason);
    else
      return this->error_(400, "value tiene que ser un número o una opción de texto");
    if (status != 0)
      return this->error_(status, reason);
    if (req["value"].is<double>() && !this->gateway_.accept_zone_setting(device, entity, req["value"].as<double>(), reason))
      return this->error_(400, reason);
    // Una lámpara va en NA: el grupo no suma un borne en NC ni pasa a NC una lámpara (sin energía quedaría conectada).
    if (req["value"].is<double>() && req["value"].as<double>() != 0.0) {
      const auto *cached = this->gateway_.settings_of(device);
      const auto vale_uno = [cached](const std::string &e) {
        return cached != nullptr && cached->count(e) != 0 && cached->at(e).value != 0.0f;
      };
      const std::string salida = "switch/Salida ";
      const auto canal = [&](const char *sufijo) {
        const std::string fin(sufijo);
        if (entity.compare(0, salida.size(), salida) != 0 || entity.size() <= salida.size() + fin.size() ||
            entity.compare(entity.size() - fin.size(), fin.size(), fin) != 0) return std::string();
        return entity.substr(salida.size(), entity.size() - salida.size() - fin.size());
      };
      const std::string nc = canal(" NC"), grupo = canal(" en Lámparas");
      if (!nc.empty() && vale_uno(salida + nc + " en Lámparas"))
        return this->error_(409, "CH" + nc + " es una lámpara: va en NA. Quitarla de Lámparas antes de pasarla a NC");
      if (!grupo.empty() && vale_uno(salida + grupo + " NC"))
        return this->error_(409, "CH" + grupo + " está en NC: pasarla a NA antes de sumarla a Lámparas");
    }
    const auto *cached = this->gateway_.settings_of(device);
    // La válvula de CO2 también va en NA: su borne no pasa a NC, y a uno en NC no se la lleva.
    if (req["value"].is<const char *>() && cached != nullptr && cached->count(entity) != 0 &&
        cached->at(entity).name == kCo2PortSelectName) {
      const std::string channel = req["value"].as<const char *>();
      if (cached->at(entity).selected != channel && this->gateway_.contact_refuses_valve(device, channel))
        return this->error_(409, valve_contact_error(channel, this->gateway_.contact_nc(device, channel).has_value()));
    }
    if (req["value"].is<double>() && req["value"].as<double>() != 0.0 && entity.size() > 17 &&
        entity.compare(0, 14, "switch/Salida ") == 0 && entity.compare(entity.size() - 3, 3, " NC") == 0) {
      const std::string channel = "CH" + entity.substr(14, entity.size() - 17);
      const Device *target = this->registry_.find(device);
      if (target != nullptr && this->gateway_.is_co2_valve_channel(*target, channel))
        return this->error_(409, channel + " es la válvula de CO₂: va en NA. Pasar la válvula a otro borne antes de ponerlo en NC");
    }
    // Un piso que el nodo ya tiene en caché no se vuelve a escribir (el mismo criterio que la conciliación de protección).
    const bool floor_already_set = req["value"].is<double>() && cached != nullptr && cached->count(entity) != 0 &&
        is_floor_entity(entity) && cached->at(entity).value == static_cast<float>(req["value"].as<double>());
    if (!floor_already_set) {
      this->outbox_.push_back(std::move(request));
      this->forget_rule_setting_(device, entity);  // lo elegido a mano gana sobre lo que una regla dejó pendiente
      // Quién cambió qué y de cuánto a cuánto: sin esto el ajuste sólo se ve en el nodo, no en el log.
      JsonDocument change;
      change["device"] = device;
      change["entity"] = entity;
      const auto *previous = cached != nullptr && cached->count(entity) != 0 ? &cached->at(entity) : nullptr;
      if (previous != nullptr && previous->is_select && !previous->selected.empty()) change["from"] = previous->selected;
      else if (previous != nullptr && !previous->is_select && std::isfinite(previous->value)) change["from"] = previous->value;
      else change["from"] = nullptr;
      if (req["value"].is<const char *>()) change["to"] = req["value"].as<const char *>();
      else change["to"] = req["value"].as<double>();
      this->event_("ajuste", to_json(change), req["actor"] | "web", wall, now_ms);
    }
    if (entity == "number/Zona max abierta" && req["value"].is<double>())
      if (Device *target = this->registry_.find(device)) {
        target->zone_max_configured_s = static_cast<float>(req["value"].as<double>());
        save("devices");
      }
    return ok();
  }
  if (post && path == "/cp/api/devices/restart") {
    const std::string device = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
    HttpRequest request;
    std::string reason;
    const int status = this->gateway_.build_restart(device, request, reason);
    if (status != 0)
      return this->error_(status, reason);
    // Sin mirar si el equipo contesta: la orden sale igual y la web dice «orden enviada».
    this->outbox_.push_back(std::move(request));
    return ok();
  }
  if (post && path == "/cp/api/devices/update") {
    // «Actualizar a X»: el nodo baja del sitio la versión que ofrece su entidad update y se reinicia. Hasta que vuelve con
    // esa versión, falla o pasan 5 min, Equipos dice «Actualizando…» y su «sin señal» calla (Master::tick).
    const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
    Device *device = this->registry_.find(id);
    if (device != nullptr && firmware_update_pending(*device, now_ms)) return this->error_(409, "ya se está actualizando");
    HttpRequest request;
    std::string reason;
    const int status = this->gateway_.build_firmware_update(id, request, reason);
    if (status != 0) return this->error_(status, reason);
    if (std::string(this->device_contact_(*device, now_ms)) != "responding") return this->error_(409, "el equipo no responde");
    this->outbox_.push_back(std::move(request));
    device->update_target = device->update_latest;
    device->update_since_ms = now_ms;
    device->update_connection = device->inventory_connection;
    device->update_failed = false;
    return ok();
  }
  if (post && path == "/cp/api/devices/watch") {
    // «Pausar avisos»: hours 1..720 pausa por horas (necesita hora real); -1 hasta reactivar; 0 reactiva.
    const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
    Device *device = this->registry_.find(id);
    if (device == nullptr) return this->error_(404, "no existe ese dispositivo");
    const bool integer = req["hours"].is<int>();
    const int hours = integer ? req["hours"].as<int>() : 0;
    if (!integer || hours < -1 || hours > 720)
      return this->error_(400, "hours tiene que ser -1, 0 o un entero de 1 a 720");
    if (hours > 0 && !wall.valid)
      return this->error_(400, "sin hora real no se puede pausar por horas; usar -1");
    int64_t until = 0;
    if (hours == -1) until = -1;
    else if (hours > 0) until = wall.epoch_s + static_cast<int64_t>(hours) * 3600;
    device->watch_pause_until = until;
    this->room_.alerts().set_pause(id, until);
    save("devices");
    return ok();
  }
  if (post && path == "/cp/api/devices/add") {
    EquipmentConfigurationAdapter configuration(*this, c);
    const auto result = add_device(req, this->registry_, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  // El alta normal: una sonda efímera en esa dirección. Pasa a equipo nuevo sólo si contesta con su protocolo
  // (review_probes_); si no, se descarta sin tocar el registro. El resultado sale en GET devices («probes»).
  if (post && path == "/cp/api/devices/probe") {
    // replace: «Corregir dirección» de ese equipo. La sonda prueba la dirección nueva y, si contesta, el equipo se muda de una
    // vez (review_probes_); mientras tanto sigue en la suya, con todo lo que tiene.
    std::string replace;
    if (!req["replace"].isUnbound()) {
      if (!req["replace"].is<const char *>()) return this->error_(400, "replace tiene que ser el id del equipo");
      replace = req["replace"].as<std::string>();
      const Device *target = this->registry_.find(replace);
      if (target == nullptr || target->probe) return this->error_(404, "no existe ese dispositivo");
      if (target->driver == DriverKind::ZIGBEE2MQTT) return this->error_(400, "un equipo Zigbee no cambia de host ni de puerto");
      // Un equipo nuevo sin enlaces puede haberse agregado con otro tipo; uno con enlaces los tiene en las entidades de su tipo.
      if (std::string(req["driver"] | "") != to_string(target->driver) && (target->status != DeviceStatus::NEW || !target->links.empty()))
        return this->error_(400, "un equipo dado de alta se prueba con su mismo tipo");
      for (const auto &d : this->registry_.devices())
        if (d.probe && d.probe_replace == replace && (d.host != std::string(req["host"] | "") || d.port != (req["port"] | 80)))
          return this->error_(409, "ya se está probando otra dirección para ese equipo");
    }
    EquipmentConfigurationAdapter configuration(*this, c);
    const auto result = add_device(req, this->registry_, configuration, true);
    if (result.status != 200) return this->error_(result.status, result.error);
    for (const auto &d : this->registry_.devices()) {
      if (!d.probe || d.probe_deadline_ms != 0) continue;
      Device *probe = this->registry_.find(d.id);
      probe->probe_auto_name = replace.empty() && (req["auto_name"] | false);  // el nombre del alta es provisorio: va el de su tipo
      probe->probe_replace = replace;
      probe->probe_deadline_ms = now_ms + kProbeWindowMs;
      if (probe->probe_deadline_ms == 0) probe->probe_deadline_ms = 1;
      this->gateway_.forget_polls(probe->id);  // una sonda anterior con el mismo nombre no demora el primer sondeo
      this->probe_results_.erase(std::remove_if(this->probe_results_.begin(), this->probe_results_.end(),
          [&](const ProbeResult &r) { return r.host == probe->host && r.port == probe->port; }), this->probe_results_.end());
      JsonDocument out;
      out["ok"] = true;
      out["id"] = probe->id;
      return ApiResponse{200, to_json(out)};
    }
    return ok();
  }
  if (post && path == "/cp/api/devices/confirm") {
    const std::string requested_id = req["id"] | "";
    const auto *before = this->registry_.find(requested_id);
    const bool had_zone = before != nullptr && has_irrigation_zone(*before);
    // Un equipo nuevo donde había uno quitado (mismo ID o dirección: lo que ofrecen restore_outputs y replace_references) es
    // un reemplazo: al guardarlo queda la revisión pendiente, como tras restaurar.
    const bool replacement = before != nullptr && before->status == DeviceStatus::NEW &&
        std::any_of(this->registry_.archived_outputs().begin(), this->registry_.archived_outputs().end(), [&](const Device &a) {
          return a.driver == before->driver && (a.id == before->id || (!before->host.empty() && a.host == before->host && a.port == before->port));
        });
    size_t rules_to_review = 0, tasks_to_review = 0;
    const auto result = this->confirm_device_(req, c, rules_to_review, tasks_to_review);
    if (result.status != 200) return this->error_(result.status, result.error);
    const std::string new_id = req["new_id"] | "";
    const auto &confirmed_id = new_id.empty() ? requested_id : new_id;
    if (replacement) this->set_review_("replace", confirmed_id, wall);
    if (const auto *device = this->registry_.find(confirmed_id)) {
      if (!had_zone && device->driver == DriverKind::ESPHOME && has_irrigation_zone(*device)) {
        this->new_irrigation_limits_.insert(device->id);
        this->apply_new_irrigation_limit_(*device);
      }
    }
    if (!rules_to_review && !tasks_to_review) return ok();
    JsonDocument result_doc;
    result_doc["ok"] = true;
    result_doc["review"]["rules"] = rules_to_review;
    result_doc["review"]["tasks"] = tasks_to_review;
    return ApiResponse{200, to_json(result_doc)};
  }
  if (post && path == "/cp/api/devices/prune") {
    const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
    Device *device = this->registry_.find(id);
    if (device == nullptr) return this->error_(404, "no existe ese dispositivo");
    if (!device->inventory_known || device->inventory_collecting)
      return this->error_(409, "esperar el inventario completo del equipo antes de limpiar");
    std::set<std::string> selected;
    const bool explicit_selection = !req["entities"].isUnbound();
    if (explicit_selection) {
      if (!req["entities"].is<JsonArrayConst>()) return this->error_(400, "entities tiene que ser una lista");
      for (JsonVariantConst item : req["entities"].as<JsonArrayConst>()) {
        if (!item.is<const char *>() || item.as<std::string>().empty()) return this->error_(400, "cada entidad tiene que ser texto");
        selected.insert(item.as<std::string>());
      }
    }
    const auto removable = [&](const EntityLink &link) {
      // La válvula, dedicada o por puerto, se conserva para su revisión explícita de seguridad.
      return !entity_seen(*device, link.entity) && link.entity != kCo2ValveEntity &&
             link.role != "co2" && link.role != "co2_valvula";
    };
    if (explicit_selection) {
      for (const auto &entity : selected) {
        const auto found = std::find_if(device->links.begin(), device->links.end(), [&](const auto &link) { return link.entity == entity; });
        if (found == device->links.end() || !removable(*found))
          return this->error_(400, "sólo se pueden limpiar entidades ausentes; la válvula CO2 se conserva: " + entity);
      }
    }
    std::vector<EntityLink> kept, removed;
    for (const auto &link : device->links) {
      if (removable(link) && (!explicit_selection || selected.count(link.entity))) removed.push_back(link);
      else kept.push_back(link);
    }
    if (removed.empty()) return ok();
    size_t reviewed_rules = 0, reviewed_tasks = 0;
    if (!this->review_output_changes_(*device, kept, c, reviewed_rules, reviewed_tasks)) return ok();
    device->links = std::move(kept);
    for (const auto &link : removed) {
      this->room_.forget_signal(link.key);
      std::string point; Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable)) this->room_.forget_signal(point + "/vpd");
    }
    save("devices");
    this->apply_room_config_();
    auto response = ok();
    if (response.status != 200 || (reviewed_rules == 0 && reviewed_tasks == 0)) return response;
    JsonDocument result;
    result["ok"] = true;
    result["review"]["rules"] = reviewed_rules;
    result["review"]["tasks"] = reviewed_tasks;
    return ApiResponse{200, to_json(result)};
  }
  if (post && path == "/cp/api/devices/remove") {
    const std::string removed = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
    size_t reviewed_rules = 0, reviewed_tasks = 0;
    std::vector<EntityLink> removed_links;
    std::string removed_name;
    if (const Device *device = this->registry_.find(removed)) {
      if (!this->review_output_changes_(*device, {}, c, reviewed_rules, reviewed_tasks)) return ok();
      removed_links = device->links;
      removed_name = device->name;
      if (device->status == DeviceStatus::CONFIRMED) {
        Device archived;
        archived.id = device->id;
        archived.host = device->host;
        archived.port = device->port;
        archived.driver = device->driver;
        archived.kind = device->kind;
        archived.label = device->label;
        // Conservar los enlaces para ofrecer referencias al registrar un repuesto en la misma dirección.
        archived.links = device->links;
        this->registry_.archive_outputs(std::move(archived));
      }
    }
    const bool removed_known = this->registry_.remove(removed);
    // Quitado a mano = dado de baja: si el mismo nombre vuelve a anunciarse, no reaparece como nuevo.
    if (removed_known) this->registry_.decommission(removed_name);
    const auto held = this->unknown_devices_.find(removed);
    const bool removed_held = held != this->unknown_devices_.end();
    if (!removed_known && !removed_held) return this->error_(404, "no existe ese dispositivo");
    if (removed_held) this->unknown_devices_.erase(held);
    this->discard_protection_writes_(removed);
    for (const auto &link : removed_links) {
      this->room_.forget_signal(link.key);
      std::string point; Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable)) this->room_.forget_signal(point + "/vpd");
    }
    this->room_.alerts().forget_device(removed);
    save("devices");
    this->apply_room_config_();
    auto response = ok();
    if (response.status != 200 || (reviewed_rules == 0 && reviewed_tasks == 0)) return response;
    JsonDocument result;
    result["ok"] = true;
    result["review"]["rules"] = reviewed_rules;
    result["review"]["tasks"] = reviewed_tasks;
    return ApiResponse{200, to_json(result)};
  }

  if (post && path == "/cp/api/devices/restore") {
    const std::string name = req["name"].is<const char *>() ? req["name"].as<const char *>() : "";
    if (!this->registry_.restore(name))
      return this->error_(404, "ese equipo no está dado de baja");
    save("devices");
    return ok();
  }
  if (get && path == "/cp/api/virtuals") {
    JsonDocument doc;
    write_virtuals(doc.to<JsonObject>(), this->virtuals_);
    const auto available = available_equipment_points(this->registry_, this->virtuals_);
    size_t virtual_index = 0;
    for (const auto &v : this->virtuals_) {
      auto missing = doc["virtuals"][virtual_index++]["missing_points"].to<JsonArray>();
      for (const auto &point : v.source.points) if (!available.count(point)) missing.add(point);
    }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/virtuals") {
    EquipmentConfigurationAdapter configuration(*this, c);
    EquipmentConfigurationState state{this->registry_, this->room_settings_, this->rules_, this->controllers_, this->virtuals_};
    const auto result = update_virtuals(req, state, configuration);
    if (result.status != 200) return this->error_(result.status, result.error);
    return ok();
  }
  if (post && path == "/cp/api/point-slots") {
    PointConfigurationAdapter configuration(*this);
    const auto outcome = assign_point_slots(this->registry_, this->room_settings_, configuration);
    if (outcome.status != 200) return this->error_(outcome.status, outcome.error);
    JsonDocument result;
    result["ok"] = true;
    JsonObject slots = result["point_slots"].to<JsonObject>();
    for (const auto &entry : this->room_settings_.point_slots) {
      JsonObject assignment = slots[entry.first].to<JsonObject>();
      assignment["device"] = entry.second.device;
      assignment["slot"] = entry.second.slot;
    }
    return ApiResponse{200, to_json(result)};
  }
  if (post && path == "/cp/api/point-name") {
    PointConfigurationAdapter configuration(*this);
    const auto outcome = update_point_name(req, this->room_settings_, configuration);
    if (outcome.status != 200) return this->error_(outcome.status, outcome.error);
    JsonDocument result;
    result["ok"] = true;
    result["point"] = req["point"];
    const std::string point = req["point"].as<std::string>();
    const auto name = this->room_settings_.point_names.find(point);
    result["name"] = name == this->room_settings_.point_names.end() ? "" : name->second;
    return ApiResponse{200, to_json(result)};
  }
  return std::nullopt;
}

}  // namespace cp
