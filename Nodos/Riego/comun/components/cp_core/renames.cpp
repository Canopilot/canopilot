#include "renames.h"

#include <set>

#include "signal_table.h"

namespace cp {

namespace {

constexpr const char *kDutySuffix = "_duty";
constexpr size_t kDutySuffixLength = 5;

bool rename_in(const std::map<std::string, std::string> &table, std::string &name) {
  const auto it = table.find(name);
  if (it == table.end())
    return false;
  name = it->second;
  return true;
}

// Una clave de sensor: la señal derivada "<salida>_duty" sigue a su salida.
bool rename_signal(const KeyRenames &renames, std::string &key) {
  if (rename_in(renames.keys, key))
    return true;
  constexpr const char *vpd_suffix = "/vpd";
  if (key.size() > 4 && key.compare(key.size() - 4, 4, vpd_suffix) == 0) {
    const auto moved = renames.points.find(key.substr(0, key.size() - 4));
    if (moved != renames.points.end()) {
      key = signal_key(moved->second, Variable::VPD);
      return true;
    }
  }
  if (key.size() > kDutySuffixLength && key.compare(key.size() - kDutySuffixLength, kDutySuffixLength, kDutySuffix) == 0) {
    const auto it = renames.keys.find(key.substr(0, key.size() - kDutySuffixLength));
    if (it != renames.keys.end()) {
      key = it->second + kDutySuffix;
      return true;
    }
  }
  return false;
}

bool rename_points(const KeyRenames &renames, std::vector<std::string> &points) {
  bool changed = false;
  for (auto &point : points)
    changed = rename_in(renames.points, point) || changed;
  return changed;
}

}  // namespace

KeyRenames plan_renames(const std::vector<EntityLink> &before, const std::vector<EntityLink> &after,
                        const std::vector<std::string> &keys_after) {
  KeyRenames plan;
  for (const auto &old_link : before) {
    for (const auto &new_link : after) {
      if (new_link.entity != old_link.entity)
        continue;
      if (new_link.key != old_link.key && !old_link.key.empty())
        plan.keys[old_link.key] = new_link.key;
      break;
    }
  }

  // Reconstruir las claves originales: un punto entrante no retiene al que se muda en un intercambio.
  std::set<std::string> keys_before(keys_after.begin(), keys_after.end());
  for (const auto &link : after)
    keys_before.erase(link.key);
  for (const auto &link : before)
    keys_before.insert(link.key);
  std::map<std::string, std::set<std::string>> moved_to;
  for (const auto &key : keys_before) {
    std::string old_point, new_point;
    Variable old_variable = Variable::TEMP;
    Variable new_variable = Variable::TEMP;
    if (!split_signal_key(key, old_point, old_variable))
      continue;
    const auto renamed = plan.keys.find(key);
    if (renamed == plan.keys.end() || !split_signal_key(renamed->second, new_point, new_variable) ||
        old_variable != new_variable)
      new_point = old_point;
    moved_to[old_point].insert(new_point);
  }
  for (const auto &moved : moved_to) {
    // Con dos destinos distintos no hay una respuesta: el punto se queda.
    if (moved.second.size() == 1 && *moved.second.begin() != moved.first)
      plan.points[moved.first] = *moved.second.begin();
  }
  return plan;
}

RenamesApplied apply_renames(const KeyRenames &renames, std::vector<Rule> &rules,
                             std::vector<ControllerConfig> &controllers, std::vector<VirtualSensor> &virtuals) {
  RenamesApplied applied;
  if (renames.empty())
    return applied;
  for (auto &rule : rules) {
    // Cada tipo usa unos pocos campos y el resto queda vacío: renombrar todos toca sólo lo que corresponde.
    bool changed = rename_signal(renames, rule.trigger.key);
    changed = rename_in(renames.keys, rule.trigger.output) || changed;
    for (auto &condition : rule.conditions) {
      changed = rename_signal(renames, condition.key) || changed;
      changed = rename_in(renames.keys, condition.output) || changed;
    }
    for (auto &action : rule.actions)
      changed = rename_in(renames.keys, action.output) || changed;
    applied.rules = applied.rules || changed;
  }
  for (auto &controller : controllers)
    applied.controllers = rename_points(renames, controller.source.points) || applied.controllers;
  for (auto &virtual_sensor : virtuals)
    applied.virtuals = rename_points(renames, virtual_sensor.source.points) || applied.virtuals;
  return applied;
}

}  // namespace cp
