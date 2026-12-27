#include "room.h"
#include "room_internal.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace cp {

using namespace room_detail;

LightState Room::effective_light_(uint32_t now_ms) const {
  const Light &light = this->light();
  // En la gracia de arranque el CO₂ queda inhibido aun con reloj estimado.
  if (light.boot_time_grace()) return LightState::UNKNOWN;
  if (light.waiting_for_time()) {
    // El corte de luces diurno no habilita CO₂ nocturno. Conserva el permiso nocturno con reloj estimado.
    return light.scheduled_state(this->telemetry_wall_) == LightState::OFF ? LightState::OFF : LightState::UNKNOWN;
  }
  const LightState state = light.state();
  if (state != LightState::ON) return state;
  const auto role = this->config_.roles.find(kLightRole);
  if (role == this->config_.roles.end() || role->second.empty())
    return this->config_.light_mode == LightMode::SENSOR ? LightState::ON : LightState::UNKNOWN;
  for (const auto &out : role->second) {
    if (this->output_paused(out)) return LightState::OFF;
    if (this->pending_off_.count(out) != 0)
      return LightState::OFF;
    const Resolution resolved = this->arbiter_.resolve(out);
    bool on = false;
    if (resolved.known && !resolved.on)
      return LightState::OFF;
    if ((this->config_.light_mode == LightMode::SCHEDULE && !resolved.known) ||
        !this->observed_fresh_(out, now_ms, on) || !on)
      return LightState::UNKNOWN;
  }
  return LightState::ON;
}

bool Room::light_blocked_(const std::string &output) const {
  if (output.empty()) return false;
  if (!this->config_.light_power_key.empty() && output == this->config_.light_power_key) return true;
  const auto role = this->config_.roles.find(kLightRole);
  return role != this->config_.roles.end() &&
         std::find(role->second.begin(), role->second.end(), output) != role->second.end();
}

void Room::forget_light_sent_() {
  if (!this->config_.light_power_key.empty()) this->forget_sent(this->config_.light_power_key);
  for (const auto &dim : this->config_.dimmable_outputs) this->forget_sent(dim);
  const auto role = this->config_.roles.find(kLightRole);
  if (role != this->config_.roles.end())
    for (const auto &out : role->second) this->forget_sent(out);
}

void Room::release_light_off_manual_() {
  std::vector<std::string> outs;
  if (!this->config_.light_power_key.empty()) outs.push_back(this->config_.light_power_key);
  const auto role = this->config_.roles.find(kLightRole);
  if (role != this->config_.roles.end())
    for (const auto &out : role->second) outs.push_back(out);
  for (const auto &out : outs) {
    const Resolution r = this->arbiter_.resolve(out);
    if (r.known && !r.on && r.owner == Owner::MANUAL && r.claimant == kManualClaimant)
      this->manual_release(out);
  }
}

void Room::set_light_maintenance(bool on) {
  this->config_.light_maintenance = on;
  if (!this->lighting_.set_maintenance(on)) return;
  this->forget_light_sent_();
  if (!on) {
    this->release_light_off_manual_();
    // El OFF del corte queda en pending_off hasta ver el eco. Sin eco, el ON de reanudar no sale.
    if (!this->config_.light_power_key.empty()) this->pending_off_.erase(this->config_.light_power_key);
    for (const auto &out : this->config_.dimmable_outputs) this->pending_off_.erase(out);
    const auto role = this->config_.roles.find(kLightRole);
    if (role != this->config_.roles.end())
      for (const auto &out : role->second) this->pending_off_.erase(out);
  }
}

void Room::note_power_stream(uint32_t connection, const WallTime &wall, uint32_t now_ms) {
  const auto source = this->config_.output_sources.find(this->config_.light_power_key);
  const bool lamps = source != this->config_.output_sources.end() && source->second.entity == "switch/Lámparas";
  if (this->lighting_.note_power_stream(connection, wall, now_ms, lamps)) this->forget_light_sent_();
}

bool Room::note_power_uptime(float up_s) {
  if (!this->lighting_.note_power_uptime(up_s)) return false;
  this->config_.light_maintenance = true;
  this->forget_light_sent_();
  return true;
}

bool Room::node_cut_itself_(const std::string &output, const WallTime &wall) const {
  const auto source = this->config_.output_sources.find(output);
  if (source == this->config_.output_sources.end() || !wall.valid || wall.est) return false;
  const auto it = this->node_contact_.find(source->second.device);
  if (it == this->node_contact_.end()) return false;
  const NodeContact &contact = it->second;
  int64_t from = contact.ok_epoch;
  if (wall.epoch_s - contact.ok_epoch < kNodeAloneS) {
    if (contact.gap_end == 0 || wall.epoch_s - contact.gap_end >= kNodeAloneSettleS) return false;
    from = contact.gap_from;
  }
  return !this->lighting_.lit_for(wall, wall.epoch_s - from);
}

bool Room::note_power_report(bool on, const WallTime &wall) {
  if (!on && this->node_cut_itself_(this->config_.light_power_key, wall)) {
    this->lighting_.power_cut_by_node();
    return false;
  }
  if (!this->lighting_.note_power_report(!this->config_.light_power_key.empty(), on)) return false;
  this->config_.light_maintenance = true;
  this->forget_light_sent_();
  return true;
}

bool Room::lamps_restart_node_(const std::string &device) const {
  const auto source = this->config_.output_sources.find(this->config_.light_lamps_key);
  return !this->config_.light_lamps_key.empty() && source != this->config_.output_sources.end() &&
         source->second.device == device;
}

void Room::note_node_restart(const std::string &device, bool wait_heartbeat, uint32_t boot_ms, uint32_t now_ms) {
  if (this->output_device_(this->config_.light_power_key) == device) this->lighting_.power_node_restarted();
  if (!this->lamps_restart_node_(device)) return;
  // Cortada en el equipo antes del arranque: el reinicio no apagó nada que haya que reponer.
  const bool cut_before = this->lamps_cut_ms_ != 0 && ms_since(this->lamps_cut_ms_, now_ms) > ms_since(boot_ms, now_ms);
  this->lamps_cut_ms_ = 0;
  this->lamps_level_pending_ = 0;
  this->lamps_restart_fails_ = 0;
  this->lamps_restart_sent_ms_ = 0;
  if (cut_before) {
    this->lamps_restart_ = LampsRestart::NONE;
    return;
  }
  this->lamps_restart_ = wait_heartbeat ? LampsRestart::WAITING_HEARTBEAT : LampsRestart::READY;
  this->lamps_restart_ms_ = now_ms;
  this->lamps_restart_step_ms_ = now_ms;
}

uint32_t Room::lamps_retry_wait_ms_() const {
  uint32_t wait = kResendEveryMs;
  for (uint32_t i = 1; i < this->lamps_restart_fails_ && wait < kLampsRetryMaxMs; ++i) wait *= 2;
  return wait < kLampsRetryMaxMs ? wait : kLampsRetryMaxMs;
}

void Room::note_node_heartbeat(const std::string &device, bool real_time, int64_t sent_epoch, const WallTime &wall,
                               uint32_t now_ms) {
  if (real_time && wall.valid && !wall.est) {
    NodeContact &contact = this->node_contact_[device];
    if (contact.ok_epoch != 0 && wall.epoch_s - contact.ok_epoch >= kNodeAloneS) {
      contact.gap_from = contact.ok_epoch;
      contact.gap_end = wall.epoch_s;
    }
    contact.ok_epoch = sent_epoch;
  }
  // Sin hora real el nodo tampoco prende sus luces: hace falta un latido que la lleve.
  if (!real_time || this->lamps_restart_ != LampsRestart::WAITING_HEARTBEAT || !this->lamps_restart_node_(device))
    return;
  this->lamps_restart_ = LampsRestart::READY;
  this->lamps_restart_step_ms_ = now_ms;
}

void Room::note_command_answer(const Command &command, bool ok, uint32_t now_ms) {
  // El número de intento es único: una respuesta de un intento anterior (u otro reinicio) no cuenta.
  if (command.confirm == 0 || command.confirm != this->lamps_restart_try_) return;
  const bool dim = command.kind == CommandKind::DIM;
  if (this->lamps_restart_ == LampsRestart::LEVEL) {
    if (!dim) return;  // la respuesta de un ON anterior no cuenta como nivel
    if (!ok) {
      ++this->lamps_restart_fails_;
      this->lamps_level_pending_ = 0;
      this->lamps_restart_step_ms_ = now_ms;
      this->lamps_restart_wait_ms_ = this->lamps_retry_wait_ms_();
    } else if (this->lamps_level_pending_ > 0 && --this->lamps_level_pending_ == 0) {
      this->lamps_restart_ = LampsRestart::NONE;
    }
    return;
  }
  if (dim || this->lamps_restart_ != LampsRestart::SENT || command.output != this->config_.light_lamps_key) return;
  if (!ok) ++this->lamps_restart_fails_;
  this->lamps_restart_ = ok ? LampsRestart::DELIVERED : LampsRestart::READY;
  this->lamps_restart_step_ms_ = now_ms;
}

void Room::mark_sensor_program_(const WallTime &wall, uint32_t now_ms) {
  const auto &schedule = this->lighting_.light().schedule();
  size_t zones = this->effective_programs().size();
  if (zones > static_cast<size_t>(kProgramZones)) zones = static_cast<size_t>(kProgramZones);
  const uint32_t sec = static_cast<uint32_t>(wall.sec_of_day);
  for (size_t index = 0; index < zones; ++index) {
    const ZoneProgram &p = this->effective_programs()[index];
    if (!p.enabled) continue;
    const int zone = static_cast<int>(index) + 1;
    std::vector<Shot> pending;
    for (const Shot &shot : shots_of_day(p, static_cast<uint32_t>(schedule.on_minute),
                                         static_cast<uint32_t>(schedule.minutes_on)))
      if (!this->program_state_.count(program_state_key(zone, shot.minute, sec))) pending.push_back(shot);
    for (int i = due_shot(pending, sec, this->config_.program_grace_s); i >= 0;
         i = due_shot(pending, sec, this->config_.program_grace_s)) {
      const Shot shot = pending[static_cast<size_t>(i)];
      pending.erase(pending.begin() + i);
      this->program_state_[program_state_key(zone, shot.minute, sec)] = "salteado";
      this->log_(LogKind::EVENT, "riego", "riego programado salteado: luz por sensor",
                 "programa:zona " + std::to_string(zone), wall, now_ms);
    }
  }
}

LightEvent Room::sense_light_(const WallTime &wall, uint32_t now_ms) {
  float lux = NAN;
  if (this->config_.light_mode == LightMode::SENSOR && !this->config_.light_sensor_key.empty())
    this->signals_.get(this->config_.light_sensor_key, now_ms, lux);
  const LightEvent event = this->lighting_.sense(wall, now_ms, lux, this->phases_.active());
  const int pct = this->phases_.light_pct(this->phases_.active(), this->ramp_day(this->phases_.active(), wall));
  if (pct != this->phase_light_pct_seen_) {
    this->phase_light_pct_seen_ = pct;
    // El paso diario pide otro DIM sin soltar el nivel retenido por una regla.
    this->lighting_.reapply_level();
  }
  if (event != LightEvent::NONE)
    this->log_(LogKind::EVENT, "luz", event == LightEvent::TURNED_ON ? "prendida" : "apagada",
               this->config_.light_mode == LightMode::SCHEDULE ? "horario" : "sensor", wall, now_ms);
  return event;
}

void Room::claim_light_schedule_(uint32_t now_ms) {
  const auto role = this->config_.roles.find(kLightRole);
  if (role == this->config_.roles.end()) return;
  const Light &light = this->light();
  // Gracia de arranque sin hora: el horario no reclama (ni OFF «sin hora»); las salidas quedan como estén.
  if (light.boot_time_grace()) return;
  const bool on = light.state() == LightState::ON;
  const char *cause = !on && light.waiting_for_time() ? "luz:horario sin hora" : kLightClaimant;
  for (const auto &out : role->second) {
    if (light.mode() == LightMode::SCHEDULE) {
      this->arbiter_.claim(out, Owner::CONTROLLER, kLightClaimant, on, cause, now_ms);
    } else {
      this->arbiter_.release(out, Owner::CONTROLLER, kLightClaimant);
    }
  }
}

void Room::plan_light_power_(const WallTime &wall, uint32_t now_ms, std::vector<std::string> &order) {
  const std::string &key = this->config_.light_power_key;
  LightPowerView power;
  power.listed = !key.empty() && this->config_.output_sources.count(key) != 0;
  power.has_dimmer = !this->config_.dimmable_outputs.empty();
  power.blocked = this->config_.light_power_blocked;
  power.watched = this->config_.light_power_watched;
  power.known = this->observed(key, power.on);
  const LightPowerStep step = this->lighting_.plan_power(power, wall, now_ms);
  // El OFF de «Preparando luces» armó pending_off. Lámparas ya está ON: el dimmer
  // tiene que prender en este tick, aunque el nodo no haya ecoeado ese OFF.
  if (step.prepared)
    for (const auto &out : this->config_.dimmable_outputs) this->pending_off_.erase(out);
  const auto push = [&](const std::string &out) {
    if (!out.empty() && std::find(order.begin(), order.end(), out) == order.end()) order.push_back(out);
  };
  if (step.dispatch_power) push(key);
  if (step.dispatch_lights) {
    const auto role = this->config_.roles.find(kLightRole);
    if (role != this->config_.roles.end())
      for (const auto &out : role->second) push(out);
    for (const auto &out : this->config_.dimmable_outputs) push(out);
  }
}

LightOutput Room::light_output_(const std::string &output) const {
  LightOutput light;
  light.power = !this->config_.light_power_key.empty() && output == this->config_.light_power_key;
  light.dimmer = this->config_.dimmable_outputs.count(output) != 0;
  light.blocked = this->light_blocked_(output);
  if (this->light().waiting_for_time() && (light.blocked || light.dimmer))
    light.already_on = this->shortcut_light_on_(output);
  return light;
}

void Room::apply_light_levels_(const WallTime &wall, uint32_t now_ms) {
  this->send_manual_levels_(wall, now_ms);
  this->track_manual_level_();
  this->apply_phase_level_(wall, now_ms);
  this->apply_shortcut_levels_(wall, now_ms);
  this->publish_light_level_();
}

// El brillo que pidió el manual sale una vez, cuando la luz ya está prendida y ningún atajo impone el suyo.
void Room::send_manual_levels_(const WallTime &wall, uint32_t now_ms) {
  for (const auto &entry : this->manual_hints_) {
    if (!entry.second.on || !std::isfinite(entry.second.level) ||
        !this->config_.dimmable_outputs.count(entry.first) || !this->manual_levels_pending_.count(entry.first) ||
        this->restore_levels_.count(entry.first) ||
        !this->arbiter_.has_claim(entry.first, Owner::MANUAL, kManualClaimant) ||
        !this->shortcut_light_on_(entry.first)) continue;
    const auto *action = this->shortcut_action_(entry.first);
    if (action != nullptr && shortcut_sets_level(*action)) continue;
    Command command;
    command.output = entry.first; command.kind = CommandKind::DIM; command.ramp_ms = kHandRampMs;
    command.level_pct = entry.second.level;
    command.cause = "manual";
    const auto expected = this->io_ != nullptr ? this->io_->expected_report(command) : OutputReport{};
    const auto &previous = this->output_status_[entry.first].expected;
    if ((previous.has_level && expected.has_level && std::fabs(previous.level - expected.level) < 0.0001f) ||
        this->send_(command, wall, now_ms)) this->manual_levels_pending_.erase(entry.first);
  }
}

void Room::track_manual_level_() {
  bool any = false;
  for (const auto &output : this->config_.dimmable_outputs) {
    const Resolution r = this->arbiter_.resolve(output);
    if (!(r.known && r.on && r.owner == Owner::MANUAL && r.claimant == kManualClaimant)) continue;
    const auto hint = this->manual_hints_.find(output);
    if (hint != this->manual_hints_.end() && std::isfinite(hint->second.level)) any = true;
  }
  this->lighting_.track_manual_level(any);
}

void Room::apply_phase_level_(const WallTime &wall, uint32_t now_ms) {
  // Tras un reinicio del nodo de las lámparas: sin todos los 200 del dimmer a tiempo, el nivel vuelve a salir.
  if (this->lamps_restart_ == LampsRestart::LEVEL && !this->lighting_.level_due() &&
      ms_since(this->lamps_restart_step_ms_, now_ms) >= this->lamps_restart_wait_ms_)
    this->lighting_.reapply_level();
  if (!this->lighting_.level_due()) return;
  if (this->lighting_.maintenance() || this->lighting_.preparing()) return;
  if (this->config_.light_mode != LightMode::SCHEDULE) return;
  if (!this->restore_levels_.empty()) return;
  for (const auto &output : this->config_.dimmable_outputs) {
    const auto *action = this->shortcut_action_(output);
    if (action != nullptr && shortcut_sets_level(*action)) return;
    const auto hint = this->manual_hints_.find(output);
    if (hint != this->manual_hints_.end() && hint->second.on && std::isfinite(hint->second.level) &&
        this->arbiter_.has_claim(output, Owner::MANUAL, kManualClaimant))
      return;
  }
  if (this->light().state() != LightState::ON) return;
  const LightLevel level = this->automatic_light_level_();
  const bool lamps_level = this->lamps_restart_ == LampsRestart::LEVEL;
  if (level.pct < 1) {
    this->lighting_.level_done();
    if (lamps_level) this->lamps_restart_ = LampsRestart::NONE;
    return;
  }
  const uint32_t ramp = this->lighting_.ramp_s() * 1000U;
  const uint32_t confirm = lamps_level ? this->next_lamps_try_() : 0;
  uint32_t queued = 0;
  bool all = true;
  bool any = false;
  for (const auto &output : this->config_.dimmable_outputs) {
    if (this->output_paused(output)) continue;
    if (!this->shortcut_light_on_(output)) {
      all = false;
      continue;
    }
    any = true;
    Command command;
    command.output = output;
    command.kind = CommandKind::DIM;
    command.level_pct = static_cast<float>(level.pct);
    command.ramp_ms = ramp;
    command.cause = level.source;
    command.confirm = confirm;
    if (this->send_(command, wall, now_ms))
      ++queued;
    else
      all = false;
  }
  if (lamps_level) {
    this->lamps_level_pending_ = queued;
    this->lamps_restart_step_ms_ = now_ms;
    const uint32_t retry = this->lamps_retry_wait_ms_();
    this->lamps_restart_wait_ms_ = retry > kLampsAnswerMs ? retry : kLampsAnswerMs;
  }
  if (all && any) this->lighting_.level_done();
}

void Room::publish_light_level_() {
  this->lighting_.show_level(LightLevel{});
  if (this->lighting_.maintenance() || this->config_.dimmable_outputs.empty()) return;
  bool any_on = false;
  for (const auto &output : this->config_.dimmable_outputs) {
    if (this->output_paused(output)) continue;
    const auto sent = this->sent_.find(output);
    if (sent != this->sent_.end() && sent->second) any_on = true;
  }
  if (!any_on) return;
  for (const auto &output : this->config_.dimmable_outputs) {
    const Resolution r = this->arbiter_.resolve(output);
    if (!(r.known && r.on && r.owner == Owner::MANUAL && r.claimant == kManualClaimant)) continue;
    const auto hint = this->manual_hints_.find(output);
    if (hint == this->manual_hints_.end() || !std::isfinite(hint->second.level) || hint->second.level < 1.0f) continue;
    this->lighting_.show_level(LightLevel{static_cast<int>(std::lround(hint->second.level)), "manual"});
    return;
  }
  for (const auto &output : this->config_.dimmable_outputs) {
    const auto *action = this->shortcut_action_(output);
    if (action == nullptr || !shortcut_sets_level(*action)) continue;
    this->lighting_.show_level(LightLevel{action->percent, "atajo"});
    return;
  }
  this->lighting_.show_level(this->automatic_light_level_());
}

LightLevel Room::automatic_light_level_() {
  Phase phase = this->phases_.active();
  phase.light_pct = this->phases_.light_pct(phase, this->ramp_day(phase, this->telemetry_wall_));
  return this->lighting_.automatic_level(phase);
}

}  // namespace cp
