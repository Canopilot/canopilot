#include "room.h"
#include "room_internal.h"

#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace cp {

using namespace room_detail;

bool Room::shortcut_target_(const std::string &target, const std::string &output) const {
  if (target == "co2") return this->is_co2_output(output);
  if (target == "riego") {
    if (this->output_has_role_(output, "bomba") || output == this->irrigation_.config().pump ||
        this->irrigation_.controls_output(output)) return true;
    for (int i = 1; i <= kProgramZones; i++) if (this->output_has_role_(output, "zona" + std::to_string(i))) return true;
    for (const auto &valve : this->irrigation_.interlock_valves()) if (output == valve) return true;
    return false;
  }
  return this->output_has_role_(output, target);
}

const ShortcutAction *Room::shortcut_action_(const std::string &output) const {
  const ShortcutAction *found = nullptr;
  for (const auto &action : this->shortcut_actions_) {
    if (!this->shortcut_target_(action.target, output) ||
        (action.action != "off" && this->restricted_on_(output)) ||
        (action.action == "level" && this->config_.dimmable_outputs.count(output) == 0)) continue;
    if (action.action == "off") return &action;  // destinos superpuestos: apagar prevalece
    if (found == nullptr || action.action == "on") found = &action;
  }
  return found;
}

bool Room::restricted_on_(const std::string &output) const {
  return this->is_co2_output(output) || this->shortcut_target_("riego", output);
}

bool Room::output_paused(const std::string &output) const {
  const auto *action = this->shortcut_action_(output);
  return action != nullptr && action->action == "off";
}

bool Room::output_forced_on(const std::string &output) const {
  const auto *action = this->shortcut_action_(output);
  return action != nullptr && action->action == "on";
}

bool Room::command_allowed(const Command &command, const char **reason) const {
  if (reason != nullptr) *reason = nullptr;
  const auto blocked_by_shortcut = [reason]() {
    if (reason != nullptr) *reason = "orden bloqueada por atajo";
    return false;
  };
  const bool on = command_turns_on(command);
  if (on && this->output_waiting_protection(command.output)) {
    if (reason != nullptr) *reason = this->protection_wait_reason(command.output);
    return false;
  }
  if (on && this->config_.unavailable_outputs.count(command.output)) return blocked_by_shortcut();
  if (on && this->co2_guard_.blocked() && this->is_co2_output(command.output)) return blocked_by_shortcut();
  // Sin hora confiable el horario no reenciende: sólo pasa un ON si la franja en curso sigue y la luz ya está prendida.
  if (this->light().waiting_for_time() &&
      (this->light_blocked_(command.output) || this->config_.dimmable_outputs.count(command.output)) &&
      this->lighting_.blocks_on(this->shortcut_light_on_(command.output))) {
    if (!on) return true;
    if (reason != nullptr) *reason = "orden de luz bloqueada sin hora";
    return false;
  }
  const bool auxiliary = command.shortcut != nullptr || command.cause == "ventilación" ||
      command.cause == "reafirma ventilación" || command.cause == "fin de atajo";
  if (on && auxiliary && this->restricted_on_(command.output)) return blocked_by_shortcut();
  // El corte de mantenimiento le gana a cualquier atajo: la luz se corta para meter mano.
  if (!on && this->lighting_.maintenance() && this->light_blocked_(command.output)) return true;
  const auto *action = this->shortcut_action_(command.output);
  if (action == nullptr) return true;
  if (action->action == "off") return !on || blocked_by_shortcut();
  if (action->action == "on" && !shortcut_sets_level(*action)) return on || blocked_by_shortcut();
  // Nivel fijo: sólo entra el DIM del atajo, y un `on` con porcentaje no deja apagar la luz desde afuera.
  const bool allowed = command.kind != CommandKind::DIM ||
      (command.shortcut && command.shortcut == this->shortcut_ &&
       std::fabs(command.level_pct - action->percent) < 0.0001f);
  const bool keeps_on = action->action != "on" || on;
  return (allowed && keeps_on) || blocked_by_shortcut();
}

// La API lo usa antes de activar. Una acción sobre un destino sin salidas no hace nada y el resto se aplica;
// sólo traba pedir nivel a una luz de relé.
std::set<std::string> Room::shortcut_outputs_() const {
  std::set<std::string> outputs;
  for (const auto &o : this->config_.output_sources) outputs.insert(o.first);
  for (const auto &role : this->config_.roles) for (const auto &o : role.second) outputs.insert(o);
  if (!this->config_.irrigation.pump.empty()) outputs.insert(this->config_.irrigation.pump);
  for (const auto &o : this->irrigation_.interlock_valves()) outputs.insert(o);
  for (const auto &o : this->arbiter_.outputs()) outputs.insert(o);
  return outputs;
}

bool Room::shortcut_target_exists(const std::string &target) const {
  for (const auto &o : this->shortcut_outputs_()) if (this->shortcut_target_(target, o)) return true;
  return false;
}

std::string Room::shortcut_problem(const std::vector<ShortcutAction> &actions) const {
  const std::set<std::string> outputs = this->shortcut_outputs_();
  for (const auto &action : actions) {
    bool linked = false, dimmable = false;
    for (const auto &o : outputs) if (this->shortcut_target_(action.target, o)) {
      linked = true;
      if (this->config_.dimmable_outputs.count(o) != 0) dimmable = true;
    }
    if (linked && shortcut_sets_level(action) && !dimmable) return "el nivel necesita una luz regulable";
  }
  return "";
}

void Room::set_shortcut(const std::string &id, const std::string &name,
                        const std::vector<ShortcutAction> &actions, uint32_t now_ms,
                        std::optional<uint32_t> end_ms) {
  bool same = (this->shortcut_ ? id == this->shortcut_->id : id.empty()) && name == this->shortcut_name_ &&
      actions.size() == this->shortcut_actions_.size();
  for (size_t i = 0; same && i < actions.size(); ++i) {
    const auto &old = this->shortcut_actions_[i];
    same = old.target == actions[i].target && old.action == actions[i].action && old.percent == actions[i].percent;
  }
  if (!same) {
    // Stop y reemplazo invalidan lo que salió con la activación anterior, incluso si el id vuelve a ser el mismo.
    if (this->shortcut_) this->shortcut_->cancel();
    this->shortcut_ = id.empty() ? nullptr : std::make_shared<ShortcutRun>(id);
  }
  if (this->shortcut_ && end_ms) this->shortcut_->deadline(*end_ms);
  if (same) return;  // Master reafirma el registro vigente en cada tick/API.
  for (const auto &entry : this->config_.dimmable_outputs) {
    const auto *old = this->shortcut_action_(entry);
    if (old != nullptr && shortcut_sets_level(*old)) {
      this->restore_levels_.insert(entry);
      this->manual_levels_pending_.erase(entry);
      Command imposed; imposed.output = entry; imposed.kind = CommandKind::DIM; imposed.level_pct = old->percent;
      const auto expected = this->io_ != nullptr ? this->io_->expected_report(imposed) : OutputReport{};
      this->shortcut_echo_levels_[entry] = expected.has_level ? expected.level : imposed.level_pct;
    }
  }
  this->shortcut_name_ = name;
  this->shortcut_actions_.clear();
  if (!id.empty()) for (const auto &action : actions) {
    // La API valida; Room tampoco permite que un llamador directo prenda CO2 o riego.
    if ((action.target == "co2" || action.target == "riego") && action.action != "off") continue;
    if (shortcut_sets_level(action) && (action.target != "luz" || action.percent < 1 || action.percent > 100)) continue;
    if (action.action != "off" && action.action != "on" && action.action != "level") continue;
    this->shortcut_actions_.push_back(action);
  }
  this->shortcut_level_applied_.clear();
  if (id.empty()) this->lighting_.reapply_level();
  if (this->irrigation_paused()) this->stop_irrigation();
  std::set<std::string> outputs;
  for (const auto &o : this->config_.output_sources) outputs.insert(o.first);
  for (const auto &role : this->config_.roles) for (const auto &o : role.second) outputs.insert(o);
  if (!this->config_.irrigation.pump.empty()) outputs.insert(this->config_.irrigation.pump);
  for (const auto &o : this->irrigation_.interlock_valves()) outputs.insert(o);
  for (const auto &o : this->arbiter_.outputs()) outputs.insert(o);
  for (const auto &o : outputs) if (this->output_paused(o) || this->output_forced_on(o)) {
    this->arbiter_.forget(o);
    this->arbiter_.set_base(o, false, "fin de " + this->shortcut_name_, now_ms);
    this->manual_hints_.erase(o);
    this->manual_levels_pending_.erase(o);
    this->forget_sent(o);
  }
  for (auto it = this->restore_levels_.begin(); it != this->restore_levels_.end();) {
    const auto *action = this->shortcut_action_(*it);
    if (action != nullptr && shortcut_sets_level(*action)) it = this->restore_levels_.erase(it);
    else ++it;
  }
}

bool Room::shortcut_light_on_(const std::string &output) const {
  const auto sent = this->sent_.find(output);
  if (sent != this->sent_.end() && !sent->second) return false;
  return this->output_on_(output);
}

void Room::apply_shortcut_levels_(const WallTime &wall, uint32_t now_ms) {
  for (const auto &output : this->config_.dimmable_outputs) {
    if (this->restricted_on_(output)) continue;
    const auto *action = this->shortcut_action_(output);
    const bool override = action != nullptr && shortcut_sets_level(*action);
    if (!override && this->restore_levels_.count(output) == 0) continue;
    if (!this->shortcut_light_on_(output)) {
      this->shortcut_level_applied_.erase(output);
      continue;
    }
    if (override && this->shortcut_level_applied_.count(output)) continue;
    Command command;
    command.output = output; command.kind = CommandKind::DIM; command.ramp_ms = kHandRampMs;
    const LightLevel automatic = this->automatic_light_level_();
    const float restored = automatic.pct >= 1 ? static_cast<float>(automatic.pct) :
        this->normal_levels_.count(output) ? this->normal_levels_.at(output) : 100.0f;
    command.level_pct = override ? action->percent : restored;
    command.cause = override ? this->shortcut_cause_() : "fin de atajo";
    if (override) command.shortcut = this->shortcut_;
    const auto expected = this->io_ != nullptr ? this->io_->expected_report(command) : OutputReport{};
    const auto &previous = this->output_status_[output].expected;
    if (!override && previous.has_level && expected.has_level &&
        std::fabs(previous.level - expected.level) < 0.0001f) {
      this->restore_levels_.erase(output);
      this->manual_levels_pending_.erase(output);
      continue;
    }
    if (!this->send_(command, wall, now_ms)) continue;
    if (override) this->shortcut_level_applied_.insert(output);
    else {
      this->restore_levels_.erase(output);
      this->manual_levels_pending_.erase(output);
    }
  }
}

}  // namespace cp
