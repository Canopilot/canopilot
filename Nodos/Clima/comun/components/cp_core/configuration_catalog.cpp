#include "configuration_catalog.h"
#include <algorithm>
#include "rules.h"

namespace cp { namespace detail {
namespace {
bool starts(const std::string &text, const char *prefix) { return text.rfind(prefix, 0) == 0; }
bool binary_sensor(const Device &d, const EntityLink &l) {
  if (d.driver == DriverKind::ESPHOME)
    return starts(l.entity, "binary_sensor/") || starts(l.entity, "binary_sensor-");
  if (d.driver == DriverKind::ZIGBEE2MQTT)
    for (const auto &e : d.zigbee_entities)
      if (e.property == l.entity) return !e.output && !e.value_on.empty();
  return false;
}
bool sensor(const Device &d, const EntityLink &l, const DeviceGateway &gateway) {
  bool climate = false;
  if (gateway.output_link(d, l, climate)) return false;
  if (d.driver == DriverKind::ESPHOME)
    return starts(l.entity, "sensor/") || starts(l.entity, "sensor-") || binary_sensor(d, l);
  if (d.driver == DriverKind::ZIGBEE2MQTT)
    return std::any_of(d.zigbee_entities.begin(), d.zigbee_entities.end(),
                       [&](const ZigbeeEntity &e) { return e.property == l.entity && !e.output; });
  return true;  // los drivers Shelly/Tasmota publican sus enlaces numéricos no actuadores
}
bool sensor_role(const std::string &role) {
  size_t count = 0;
  const char *const *roles = sensor_role_names(count);
  return std::any_of(roles, roles + count, [&](const char *known) { return role == known; });
}
}

const char *const *sensor_role_names(size_t &count) {
  static constexpr const char *roles[] = {"puerta", "falla", "flujo", "luz_sensor"};
  count = sizeof(roles) / sizeof(roles[0]);
  return roles;
}

bool ConfigurationCatalog::supports(const std::string &point, Variable variable) const {
  const auto it = points.find(point);
  return it != points.end() && it->second.count(variable) != 0;
}

const std::vector<std::string> *ConfigurationCatalog::rule_options(const std::string &output,
                                                                   const std::string &entity) const {
  const auto found = rule_settings.find(output);
  if (found == rule_settings.end()) return nullptr;
  const auto setting = found->second.find(entity);
  return setting == found->second.end() ? nullptr : &setting->second;
}

bool sensor_role_allowed(const Device &d, const EntityLink &l, const DeviceGateway &gateway) {
  if (l.role.empty()) return true;
  bool climate = false;
  if (gateway.output_link(d, l, climate)) return !sensor_role(l.role);
  if (!sensor(d, l, gateway)) return false;
  if (binary_sensor(d, l)) return l.role == "puerta" || l.role == "falla" || l.role == "flujo";
  if (l.role != "luz_sensor") return false;
  std::string unit;
  const auto observed = d.entity_units.find(l.entity);
  if (observed != d.entity_units.end()) unit = observed->second;
  if (d.driver == DriverKind::ZIGBEE2MQTT)
    for (const auto &e : d.zigbee_entities) if (e.property == l.entity) unit = e.unit;
  if (!unit.empty()) return unit == "lx" || unit == "lux";
  std::string point; Variable variable;
  return split_signal_key(l.key, point, variable) && variable == Variable::LUX;
}

ConfigurationCatalog configuration_catalog(const DeviceRegistry &devices, const DeviceGateway &gateway,
    const std::vector<VirtualSensor> &virtuals, const std::string &room) {
  ConfigurationCatalog out;
  for (const auto &d : devices.devices()) {
    if (d.status != DeviceStatus::CONFIRMED || d.room != room) continue;
    for (const auto &l : d.links) {
      bool climate = false;
      if (gateway.output_link(d, l, climate)) {
        if (!link_present(d, l)) continue;
        out.outputs.insert(l.key);
        if (!l.role.empty()) out.role_outputs[l.role].insert(l.key);
        if (l.role == "otro" && !l.label.empty()) out.output_groups[l.label].push_back(l.key);
        out.sensors.insert(l.key + "_duty");
        if (climate) out.climate_outputs.insert(l.key);
        if (d.driver == DriverKind::ESPHOME && starts(l.entity, "light/") && l.dimmable)
          out.dimmable_outputs.insert(l.key);
        for (const auto &allowed : kRuleSettings) {
          if (d.driver != DriverKind::ESPHOME || l.entity != allowed.output) continue;
          const auto *setting = gateway.setting_of(d.id, allowed.entity);
          out.rule_settings[l.key][allowed.entity] = setting ? setting->options : std::vector<std::string>{};
        }
      } else if (sensor(d, l, gateway)) {
        out.sensors.insert(l.key);
        std::string point; Variable variable;
        // Las claves de magnitud son el contrato de point_value; una clave libre no inventa una magnitud.
        if (!binary_sensor(d, l) && split_signal_key(l.key, point, variable)) out.points[point].insert(variable);
      }
    }
  }
  for (auto &point : out.points) {
    if (point.second.count(Variable::TEMP) && point.second.count(Variable::RH)) {
      point.second.insert(Variable::VPD);
      out.sensors.insert(signal_key(point.first, Variable::VPD));
    }
  }
  for (const size_t index : virtual_eval_order(virtuals)) {
    const auto &v = virtuals[index];
    for (const Variable variable : {Variable::TEMP, Variable::RH, Variable::CO2, Variable::LUX, Variable::VPD}) {
      size_t count = 0;
      for (const auto &p : v.source.points) if (out.supports(p, variable)) ++count;
      bool available = v.source.op == SourceOp::DIFF ? count == 2 && v.source.points.size() == 2 : count > 0;
      if (variable == Variable::VPD && v.source.op == SourceOp::AVERAGE)
        available = out.supports(v.id, Variable::TEMP) && out.supports(v.id, Variable::RH);
      if (available) {
        out.points[v.id].insert(variable);
        out.sensors.insert(signal_key(v.id, variable));
      }
    }
  }
  out.irrigation_outputs = riego_outputs(devices, room);
  return out;
}
} }  // namespace cp::detail
