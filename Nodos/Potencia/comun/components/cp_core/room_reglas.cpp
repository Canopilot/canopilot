#include "room.h"
#include "room_internal.h"
#include "tod.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace cp {

using namespace room_detail;

bool Room::manual_blocks_(const Rule &rule, const std::string &output, const WallTime &wall, uint32_t now_ms) {
  // El manual de la web le gana a todo: una orden directa de regla (dim, IR) no se manda.
  if (!this->arbiter_.has_claim(output, Owner::MANUAL, kManualClaimant))
    return false;
  this->log_(LogKind::EVENT, output, "regla " + rule.id + " no aplicó: " + output + " en manual", "regla:" + rule.id,
             wall, now_ms);
  return true;
}

void Room::run_actions_(const Rule &rule, const WallTime &wall, uint32_t now_ms) {
  const std::string cause = "regla:" + rule.id;
  for (const Action &a : rule.actions) {
    if (!a.group.empty()) {
      this->run_group_action_(rule, a, wall, now_ms);
      continue;
    }
    const uint32_t seq = ++this->action_seq_;
    switch (a.kind) {
      case ActionKind::SWITCH:
        this->run_switch_action_(a, cause, seq, wall, now_ms);
        break;
      case ActionKind::SET_TARGET:
        this->run_set_target_action_(a, cause, wall, now_ms);
        break;
      case ActionKind::DIM:
        this->run_dim_action_(rule, a, cause, seq, wall, now_ms);
        break;
      case ActionKind::IR:
        this->run_ir_action_(rule, a, cause, seq, wall, now_ms);
        break;
      case ActionKind::NOTIFY:
        this->run_notify_action_(a, cause, wall, now_ms);
        break;
      case ActionKind::ENABLE_RULE:
        if ((!a.on || !this->config_.unavailable_rules.count(a.rule)) && this->rules_.set_enabled(a.rule, a.on))
          this->log_(LogKind::ACTION, "regla:" + a.rule, a.on ? "activada" : "desactivada", cause, wall, now_ms);
        break;
      case ActionKind::SET_SETTING:
        if (this->io_ != nullptr && !this->manual_blocks_(rule, a.output, wall, now_ms))
          this->io_->set_setting(a.output, a.entity, a.value, cause);
        break;
    }
  }
}

void Room::run_group_action_(const Rule &rule, const Action &a, const WallTime &wall, uint32_t now_ms) {
  const auto group = this->config_.output_groups.find(a.group);
  if (a.kind != ActionKind::SWITCH || group == this->config_.output_groups.end()) return;
  Rule expanded;
  expanded.id = rule.id;
  for (const auto &output : group->second) {
    Action member = a;
    member.group.clear(); member.output = output;
    expanded.actions.push_back(std::move(member));
  }
  this->run_actions_(expanded, wall, now_ms);
}

void Room::run_switch_action_(const Action &a, const std::string &cause, uint32_t seq,
                              const WallTime &wall, uint32_t now_ms) {
  if (a.on && this->is_co2_output(a.output) && (a.duration_ms == 0 || a.duration_ms > kGasMaxOnMs)) {
    this->log_(LogKind::EVENT, a.output, "regla ignorada: CO2 sin plazo o más de 5 min", cause, wall, now_ms);
    return;
  }
  if (!a.on && a.duration_ms == 0) {
    const auto fans = this->config_.roles.find("ventilador");
    if (fans != this->config_.roles.end() &&
        std::find(fans->second.begin(), fans->second.end(), a.output) != fans->second.end()) {
      this->log_(LogKind::EVENT, a.output, "apagado de ventilador ignorado: requiere duración", cause, wall, now_ms);
      return;
    }
  }
  if ((a.on && this->output_paused(a.output)) || (!a.on && this->output_forced_on(a.output))) {
    this->log_(LogKind::EVENT, a.output, "orden bloqueada por atajo", cause, wall, now_ms); return;
  }
  if (a.duration_ms > 0) {
    cancel_held_direct(this->direct_, a.output);
    this->switch_seq_[a.output] = seq;
    this->arbiter_.claim(a.output, Owner::RULE, cause, a.on, cause, now_ms, a.duration_ms);
  } else {
    const Resolution current = this->arbiter_.resolve(a.output);
    if (current.known && current.owner != Owner::BASE) {
      // Orden puntual con un dueño mayor (manual, regla con duración, controlador): no se impone ni queda guardada.
      this->log_(LogKind::EVENT, a.output,
                 std::string("orden puntual ignorada: la gobierna ") + to_string(current.owner), cause, wall,
                 now_ms);
    } else {
      cancel_held_direct(this->direct_, a.output);
      this->switch_seq_[a.output] = seq;
      this->arbiter_.set_base(a.output, a.on, cause, now_ms);
      this->one_shot_.insert(a.output);
    }
  }
}

void Room::run_set_target_action_(const Action &a, const std::string &cause, const WallTime &wall,
                                  uint32_t now_ms) {
  Controller *c = this->controller_(a.controller);
  if (c == nullptr)
    return;
  const std::string phase = a.phase.empty() ? this->phases_.active().name : a.phase;
  c->set_target(phase, DayNight{a.day, a.night});
  const Phase *p = this->phases_.find(phase);
  DayNight dn{a.day, a.night};
  if (p != nullptr) {
    const int32_t day = this->ramp_day(*p, wall);
    const Phase climate = this->phases_.climate_phase(*p, this->config_.leaf_offset_c);
    c->target_in(climate, true, dn.day, day);
    c->target_in(climate, false, dn.night, day);
  }
  this->log_(LogKind::ACTION, "controlador:" + a.controller,
             "objetivo " + phase + " dia " + number(dn.day) + " noche " + number(dn.night), cause, wall, now_ms);
}

void Room::run_dim_action_(const Rule &rule, const Action &a, const std::string &cause, uint32_t seq,
                          const WallTime &wall, uint32_t now_ms) {
  if (this->manual_blocks_(rule, a.output, wall, now_ms))
    return;
  cancel_held_direct(this->direct_, a.output);
  if (this->config_.dimmable_outputs.count(a.output) != 0 && a.level_pct >= 1.0f && a.level_pct <= 100.0f)
    this->lighting_.hold_rule_level(static_cast<int>(std::lround(a.level_pct)), cause);
  Command cmd;
  cmd.output = a.output;
  cmd.kind = CommandKind::DIM;
  cmd.level_pct = a.level_pct;
  cmd.ramp_ms = a.ramp_ms;
  cmd.cause = cause;
  this->direct_.emplace_back(seq, cmd);
}

void Room::run_ir_action_(const Rule &rule, const Action &a, const std::string &cause, uint32_t seq,
                         const WallTime &wall, uint32_t now_ms) {
  if (this->manual_blocks_(rule, a.output, wall, now_ms))
    return;
  cancel_held_direct(this->direct_, a.output);
  Command cmd;
  cmd.output = a.output;
  cmd.kind = CommandKind::IR;
  cmd.ir_mode = a.ir_mode;
  cmd.ir_temp_c = a.ir_temp_c;
  cmd.cause = cause;
  this->direct_.emplace_back(seq, cmd);
}

void Room::run_notify_action_(const Action &a, const std::string &cause, const WallTime &wall,
                                uint32_t now_ms) {
  // El anti-repetición cuenta el texto como lo escribió quien lo instala: un valor que cambia no lo vuelve a soltar.
  // Sin Telegram configurado (token o chat) el aviso no sale: queda marcado en el registro y en Avisos, sin reintentos.
  constexpr const char *kNoSalio = "(no salió: Telegram sin configurar)";
  const bool delivers = this->alerts_.can_send();
  const std::string text = this->expand_text(a.text, wall, now_ms);
  const std::string shown = delivers ? text : text + " " + kNoSalio;
  const std::string ref = cause.rfind("regla:", 0) == 0 ? "control\nreglas\n" + cause.substr(6) : std::string();
  const bool sent = this->alerts_.notice(cause + ":" + a.text, shown, now_ms, ref);
  this->alerts_.clear(cause + ":" + a.text, now_ms);
  const std::string label = delivers ? std::string("aviso") : std::string("aviso ") + kNoSalio;
  this->log_(LogKind::EVENT, label, sent ? text : text + " (silenciado)", cause, wall, now_ms);
}

void Room::run_rules_(LightEvent event, const WallTime &wall, uint32_t now_ms) {
  // Reglas
  // Día del ciclo y de la fase activa para las condiciones de día: 1 = día de inicio; 0 = no se sabe.
  int32_t cycle_day = 0, phase_day = 0, start_day = 0;
  if (wall.valid) {
    const auto &cycle = this->phases_.cycle();
    if (!cycle.empty() && parse_phase_date(cycle.front().started_on, start_day) && wall.day >= start_day)
      cycle_day = wall.day - start_day + 1;
    if (parse_phase_date(this->phases_.active().started_on, start_day) && wall.day >= start_day)
      phase_day = wall.day - start_day + 1;
  }
  RuleContext rc;
  rc.wall = wall;
  rc.cycle_day = cycle_day;
  rc.phase_day = phase_day;
  rc.now_ms = now_ms;
  rc.light = &this->lighting_.light();
  rc.light_event = event;
  rc.phase = &this->phases_.active().name;
  rc.signals = &this->signals_;
  rc.leaf_offset_c = this->leaf_offset_now();
  rc.devices = &this->observed_;
  rc.light_ramp_s = this->lighting_.ramp_s();
  const std::vector<size_t> fired = this->rules_.evaluate(rc);
  // Marca del día de las reglas de hora antes de correr sus acciones: un reinicio a mitad no la repite.
  for (size_t index : fired) {
    if (this->rules_.rules()[index].trigger.kind == TriggerKind::TIME_OF_DAY) {
      if (this->io_ != nullptr)
        this->io_->rule_time_fired();
      break;
    }
  }
  for (size_t index : fired) {
    const Rule rule = this->rules_.rules()[index];  // copia: una acción puede activar/desactivar reglas
    this->run_actions_(rule, wall, now_ms);
  }
}

}  // namespace cp
