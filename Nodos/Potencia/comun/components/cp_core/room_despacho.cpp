#include "room.h"
#include "room_internal.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace cp {

using namespace room_detail;

uint32_t Room::hardware_max_s_(const std::string &output, const Resolution &r, uint32_t now_ms) const {
  const bool gas = this->is_co2_output(output);
  const bool riego = !gas && this->shortcut_target_("riego", output);
  if (!gas && !riego) return 0;
  uint64_t left_ms = 0;
  bool known = true;
  if (this->irrigation_recovery_ && this->irrigation_recovery_->valves.count(output) != 0) {
    // Un cierre en espera de la bomba que se reabre: el plazo cubre lo que falta de esa espera.
    left_ms = this->recovery_wait_left_ms_(now_ms);
  } else if (r.claimant == kIrrigationClaimant) {
    left_ms = this->irrigation_.waiting_for_pump() && !this->is_co2_output(output)
                  ? this->irrigation_.pump_stop_wait_ms(
                        now_ms, this->pump_timer_left_ms_(this->irrigation_.running_pump(), now_ms))
                  : this->irrigation_.hardware_remaining_ms(now_ms);
  } else if (r.duration_ms > 0) {
    const uint32_t elapsed = ms_since(r.since_ms, now_ms);
    left_ms = elapsed >= r.duration_ms ? 0 : r.duration_ms - elapsed;
  } else if (gas && r.owner == Owner::CONTROLLER && r.claimant.rfind("controlador:", 0) == 0) {
    known = false;
    for (const auto &ctrl : this->controllers_) {
      if ("controlador:" + ctrl.config().id != r.claimant) continue;
      left_ms = ctrl.co2_pulse_left_ms(now_ms);
      known = left_ms > 0;
    }
  } else {
    known = false;
  }
  if (!known) return gas ? (kCo2PulseCapMs + 999U) / 1000U : 0U;  // CO2 sin duración: el pulso máximo que ya existe
  return static_cast<uint32_t>((left_ms + 999U) / 1000U) + (gas ? kHwMarginCo2S : kHwMarginRiegoS);
}

bool Room::send_(const Command &pedido, const WallTime &wall, uint32_t now_ms) {
  Command command = pedido;
  // Sin observar la alimentación al arrancar, tampoco se cambia el nivel del dimmer.
  // Mientras se prepara o está cortada, el SWITCH de esa espera ya salió.
  if (command.kind == CommandKind::DIM && this->config_.dimmable_outputs.count(command.output) != 0 &&
      this->lighting_.dims_held())
    return false;
  if (command.kind == CommandKind::DIM && this->config_.on_off_lights.count(command.output)) {
    command.kind = CommandKind::SWITCH;
    command.on = command.level_pct > 0;
  }
  if (command.kind == CommandKind::DIM && !command.shortcut &&
      std::isfinite(command.level_pct) && command.level_pct >= 0 && command.level_pct <= 100)
    this->normal_levels_[command.output] = command.level_pct;
  const char *block_reason = nullptr;
  if (!this->command_allowed(command, &block_reason)) {
    this->log_(LogKind::EVENT, command.output, block_reason, command.cause, wall, now_ms);
    return false;
  }
  cancel_held_direct(this->direct_, command.output);
  std::string reason;
  if (this->io_ != nullptr && !this->io_->send(command, reason)) {
    // No va como acción: el equipo nunca la recibió.
    const std::string text = "orden no enviada: " + this->alerts_.display_name(command.output) + " " + reason;
    this->log_(LogKind::EVENT, command.output, text, command.cause, wall, now_ms);
    this->alerts_.raise("no-enviada:" + command.output, text, now_ms);
    return false;
  }
  auto &status = this->output_status_[command.output];
  if (!status.has_command || command.cause.compare(0, 9, "reafirma ") != 0)
    status.command_at_ms = now_ms;
  status.command = command; status.has_command = true;
  status.expected = this->io_ != nullptr ? this->io_->expected_report(command) : OutputReport{};
  // Plazo de la bomba: sólo si el equipo lo aplica de verdad (Shelly toggle_after, Tasmota PulseTime). Un ON sin plazo
  // real borra el anterior: la parada espera entonces el plazo de respaldo, no un temporizador inexistente o viejo.
  if (command.kind == CommandKind::SWITCH && command.on && command.output == this->config_.irrigation.pump) {
    if (command.hw_max_s > 0 && status.expected.hw_timer)
      status.pump_timer = OutputStatus::PumpTimer{now_ms, command.hw_max_s * 1000U};
    else
      status.pump_timer.reset();
  }
  if (command.kind == CommandKind::DIM && command.shortcut)
    this->shortcut_echo_levels_[command.output] = status.expected.has_level ? status.expected.level : command.level_pct;
  if (command.kind == CommandKind::SWITCH) this->shortcut_level_applied_.erase(command.output);
  this->alerts_.clear("no-enviada:" + command.output, now_ms);
  this->note_sent_(command, now_ms);
  std::string value;
  switch (command.kind) {
    case CommandKind::SWITCH:
      value = command.on ? "on" : "off";
      break;
    case CommandKind::DIM:
      value = "dim " + number(command.level_pct) + "% rampa " + std::to_string(command.ramp_ms / 1000) + " s";
      break;
    case CommandKind::IR:
      value = "ir " + command.ir_mode + (std::isfinite(command.ir_temp_c) ? " " + number(command.ir_temp_c) : "");
      break;
  }
  this->log_(LogKind::ACTION, command.output, value, command.cause, wall, now_ms);
  return true;
}

void Room::flush_direct_(uint32_t before_seq, const WallTime &wall, uint32_t now_ms) {
  // send_ puede cancelar una orden retenida de la misma salida: recorrer un lote separado evita invalidar el recorrido.
  auto pending = std::move(this->direct_);
  this->direct_.clear();
  for (const auto &entry : pending) {
    if (entry.first >= before_seq) {
      this->direct_.push_back(entry);
      continue;
    }
    const auto &command = entry.second;
    if (command_turns_on(command) && this->output_waiting_protection(command.output)) {
      cancel_held_direct(this->direct_, command.output);
      this->direct_.emplace_back(0, command);  // secuencia 0: retenida de un tick anterior
      if (this->protection_noted_.insert(command.output).second)
        this->log_(LogKind::EVENT, command.output, this->protection_wait_reason(command.output), command.cause, wall, now_ms);
    } else {
      const auto sent = this->sent_.find(command.output);
      const bool turning_on = command_turns_on(command) && (sent == this->sent_.end() || !sent->second);
      if (turning_on) {
        uint32_t left = 0;
        if (this->stagger_on_deferred_(command.output, now_ms, left)) {
          this->stagger_left_ms_[command.output] = left;
          cancel_held_direct(this->direct_, command.output);
          this->direct_.emplace_back(0, command);
          continue;
        }
      } else {
        this->stagger_left_ms_.erase(command.output);
      }
      if (this->send_(command, wall, now_ms) && turning_on) this->stagger_note_on_(command.output, now_ms);
    }
  }
}

void Room::dispatch_(const WallTime &wall, uint32_t now_ms, TickPlan &plan) {
  this->stagger_begin_tick_();
  std::vector<std::string> order = this->dispatch_order_(plan);
  // Luz 3/4: la alimentación entra al despacho (preparar, esperar su reporte, mantenimiento) y, abajo,
  // light_output_ ajusta cada orden de luz.
  this->plan_light_power_(wall, now_ms, order);
  for (const auto &out : order) {
    Dispatch d;
    if (!this->resolve_output_(out, plan, d, wall, now_ms)) continue;
    if (!this->build_command_(out, plan, d, wall, now_ms)) continue;
    this->deliver_command_(out, plan, d, wall, now_ms);
  }

  if (this->irrigation_recovery_ && plan.recovery_ready) this->irrigation_recovery_.reset();
  this->flush_direct_(UINT32_MAX, wall, now_ms);

  // Luz 4/4: niveles del dimmer, con lo que el despacho ya prendió o apagó.
  this->apply_light_levels_(wall, now_ms);
}

std::vector<std::string> Room::dispatch_order_(const TickPlan &plan) {
  const std::string &pump = this->config_.irrigation.pump;
  // Al iniciar, bomba última: la válvula abre antes y el interlock mira lo mandado.
  // Durante la pausa de riego, bomba primera: apagar antes de cerrar válvulas.
  std::vector<std::string> order = this->arbiter_.outputs();
  for (const auto &o : this->config_.output_sources)
    if ((this->output_paused(o.first) || this->output_forced_on(o.first)) &&
        std::find(order.begin(), order.end(), o.first) == order.end()) order.push_back(o.first);
  for (const auto &role : this->config_.roles) for (const auto &out : role.second)
    if ((this->output_paused(out) || this->output_forced_on(out)) &&
        std::find(order.begin(), order.end(), out) == order.end()) order.push_back(out);
  // Un reinicio no restaura trabajos: las salidas de riego observadas ON quedan bajo corte.
  for (const auto &out : this->config_.irrigation.zone_valves) {
    bool on = false;
    if (this->observed(out, on) && on && std::find(order.begin(), order.end(), out) == order.end())
      order.push_back(out);
  }
  bool pump_on = false;
  if (!pump.empty() && this->observed(pump, pump_on) && pump_on &&
      std::find(order.begin(), order.end(), pump) == order.end())
    order.push_back(pump);
  // Salida observada ON sin dueño, al arrancar o después, se apaga desde el master.
  for (const auto &entry : this->observed_) {
    if (entry.second && std::find(order.begin(), order.end(), entry.first) == order.end())
      order.push_back(entry.first);
  }
  for (const auto &out : this->pending_off_) {
    if (std::find(order.begin(), order.end(), out) == order.end())
      order.push_back(out);
  }
  // Una válvula que espera a la bomba para cerrar se vigila aunque ya no tenga dueño: si se cierra sola, se reabre. Sólo
  // una que este master mandó abrir; la que se vio abierta tras un reinicio sin que el master la mande, y se cierra sola,
  // queda cerrada (el aviso de cierre sin confirmar sigue hasta ver la bomba OFF).
  if (this->irrigation_recovery_)
    for (const auto &valve : this->irrigation_recovery_->valves)
      if (std::find(order.begin(), order.end(), valve) == order.end()) order.push_back(valve);
  const auto pump_it = std::find(order.begin(), order.end(), pump);
  if (!pump.empty() && pump_it != order.end()) {
    order.erase(pump_it);
    if (this->irrigation_paused() || this->irrigation_.waiting_for_pump() || plan.irrigation_stop_requested ||
        this->irrigation_recovery_)
      order.insert(order.begin(), pump);
    else order.push_back(pump);
  }
  // Lo que mandaron las reglas sale en el orden de sus acciones; el resto de las posiciones (bomba, cortes) no se mueve.
  {
    std::vector<size_t> slots;
    for (size_t i = 0; i < order.size(); i++)
      if (order[i] != pump && this->switch_seq_.count(order[i])) slots.push_back(i);
    std::vector<std::string> ruled;
    for (size_t i : slots) ruled.push_back(order[i]);
    std::stable_sort(ruled.begin(), ruled.end(), [this](const std::string &a, const std::string &b) {
      return this->switch_seq_.at(a) < this->switch_seq_.at(b);
    });
    for (size_t k = 0; k < slots.size(); k++) order[slots[k]] = ruled[k];
  }
  return order;
}

bool Room::resolve_output_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                           uint32_t now_ms) {
  const auto rank = this->switch_seq_.find(out);
  if (rank != this->switch_seq_.end()) {
    this->flush_direct_(rank->second, wall, now_ms);
    cancel_held_direct(this->direct_, out);
  }
  Resolution &r = d.r;
  r = this->arbiter_.resolve(out);
  const bool shortcut_decision = this->output_paused(out) || this->output_forced_on(out);
  if (shortcut_decision) {
    r.known = true; r.on = this->output_forced_on(out); r.owner = Owner::MANUAL;
    r.claimant.clear(); r.cause = this->shortcut_cause_();
  }
  const bool decided_on = r.on;  // lo que decidió el atajo; la iluminación puede reescribirlo
  d.light = this->light_output_(out);
  const LightOutput &light = d.light;
  // El OFF a mano de un dimmer pide rampa de 5 s. El corte de mantenimiento pisa el dueño,
  // pero no esa rampa: si no, el apagado manual sale instantáneo.
  d.hand_dim = light.dimmer && r.owner == Owner::MANUAL && r.claimant == kManualClaimant;
  if (!this->lighting_.shape(light, this->pending_off_.count(out) != 0, r)) return false;
  // La iluminación puede pisar la resolución del atajo con la suya (el corte de mantenimiento, sin hora, preparar):
  // cada imposición cambia el dueño (BASE o CONTROLLER) y suelta el reclamo. Esa orden es de su dueño real, aunque
  // el atajo siga vigente y pida lo mismo: sólo lleva su sello si la resolución quedó como la dejó el atajo.
  // Con el sello, Stop o el vencimiento tirarían un corte que no es suyo.
  d.from_shortcut = shortcut_decision && r.owner == Owner::MANUAL && r.claimant.empty() && r.on == decided_on;
  // En la espera sin dato no se reafirma al controlador ni se corta su salida por "sin dueño"
  // tras un reinicio/reconfiguración. Los otros dueños y los cortes pendientes siguen actuando.
  const auto hold = plan.no_data_holds.find(out);
  if (hold != plan.no_data_holds.end() &&
      ((!r.known && this->pending_off_.count(out) == 0) ||
       (r.owner == Owner::CONTROLLER && hold->second.count(r.claimant) != 0)))
    return false;
  if (!r.known) {
    // El aire del módulo no se apaga por «sin dueño»: lo prende y le mueve la consigna el módulo Aire. Soltar un
    // manual ON (AUTO) lo deja prendido; para apagarlo está Forzar apagado, que es un manual OFF.
    if (out == this->aire_modulo_ && this->pending_off_.count(out) == 0) return false;
    // Nadie la reclama y no hay orden de base: lo que había mandado se vuelve a apagar.
    const auto sent = this->sent_.find(out);
    bool on = false;
    // Una salida con apagar_sin_dueno=false, observada ON sin dueño, se deja como está. Nunca una de gas ni de riego
    // (bomba, zonas): el master ya lo filtra por rol, y acá también por función, para un rol propio que sube el CO2.
    const bool conservar = this->config_.sin_apagado_sin_dueno.count(out) != 0 && !this->is_co2_output(out) &&
                           !this->shortcut_target_("riego", out);
    if ((sent == this->sent_.end() || !sent->second) && this->pending_off_.count(out) == 0 &&
        (conservar || !(this->observed(out, on) && on)))
      return false;
    r.known = true;
    r.on = false;
    r.owner = Owner::BASE;
    r.cause = this->sent_cause_[out].empty() ? "sin dueño" : "fin de " + this->sent_cause_[out];
  }
  return true;
}

bool Room::build_command_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                          uint32_t now_ms) {
  Resolution &r = d.r;
  const bool hand_dim = d.hand_dim;
  const std::string &pump = this->config_.irrigation.pump;
  Command &cmd = d.cmd;
  cmd.output = out;
  cmd.kind = CommandKind::SWITCH;
  cmd.on = r.on;
  cmd.cause = r.cause;
  cmd.block = nullptr;
  if (cmd.on && this->pending_off_.count(out) != 0) {
    cmd.on = false;
    cmd.cause = "corte pendiente (" + r.cause + ")";
    cmd.block = "pending_off";
  }
  if (cmd.on && !this->gas_safe_(out, now_ms)) {
    cmd.on = false;
    const bool gas = this->is_co2_output(out);
    const std::string lectura = gas ? this->co2_reading_block(now_ms) : std::string();
    cmd.cause = (this->co2_guard_.blocked() && gas ? "bloqueo CO2 (" : !lectura.empty() ? lectura + " (" :
                 "interlock CO2 (") + r.cause + ")";
    cmd.block = this->co2_guard_.blocked() && gas ? "co2_guard" : !lectura.empty() ? "co2_reading" : "co2_interlock";
  }
  if (r.owner == Owner::MANUAL || hand_dim) {
    if (this->config_.dimmable_outputs.count(out)) cmd.ramp_ms = kHandRampMs;
    const auto hint = this->manual_hints_.find(out);
    if (cmd.on && hint != this->manual_hints_.end()) {
      cmd.ir_mode = hint->second.mode;
      cmd.ir_temp_c = hint->second.temp;
    }
  } else if (r.owner == Owner::CONTROLLER) {
    const auto hints = this->controller_hints_.find(out);
    if (hints != this->controller_hints_.end()) {
      const auto hint = hints->second.find(r.claimant);
      if (hint != hints->second.end()) {
        cmd.ir_mode = hint->second.ir_mode;
        cmd.ir_temp_c = hint->second.ir_temp_c;
      }
    }
  }
  // Sin válvulas configuradas (sólo bomba) no hay interlock que aplicar. Con presostato la bomba la tiene la
  // sala y el bloqueo no la apaga: el riego sólo abre válvulas.
  // La prueba de bomba sin válvula salta el bloqueo, y sólo mientras dura.
  // Con un cierre de válvula en espera la bomba sale primero y no vuelve a prender hasta que la válvula cierre.
  if (!pump.empty() && out == pump && cmd.on && this->irrigation_recovery_) {
    cmd.on = false;
    cmd.cause = "bomba primero (" + r.cause + ")";
    cmd.block = "pump_first";
  }
  if (!pump.empty() && out == pump && cmd.on && !(this->test_.active && this->test_.pump) &&
      !this->config_.irrigation.pressure_switch &&
      !this->irrigation_.interlock_valves().empty() && !this->valve_sent_open_(now_ms)) {
    cmd.on = false;
    cmd.cause = "bomba sin válvula abierta (" + r.cause + ")";
    cmd.block = "pump_no_valve";
    this->irrigation_.interlock_cut(out, cmd.cause, now_ms, this->alerts_);
  }
  bool &reopen = d.reopen;
  if (!cmd.on && this->irrigation_recovery_ && !plan.recovery_ready &&
      this->irrigation_recovery_->valves.count(out) != 0) {
    // La válvula no recibe su OFF hasta que la bomba confirme o venza su plazo. Si se cerró sola (su propio toggle_after
    // es más corto que el de la bomba), con la bomba todavía sin confirmar, se reabre con un plazo que cubre lo que falta.
    bool valve_on = true;
    if (!(this->observed_fresh_(out, now_ms, valve_on) && !valve_on)) return false;
    cmd.on = true;
    cmd.cause = "cierre en espera de la bomba (" + r.cause + ")";
    cmd.block = nullptr;  // reabre la válvula: no es un bloqueo
    r.owner = Owner::BACKUP;  // no es una orden puntual (BASE): se reafirma si la válvula sigue cerrada
    reopen = true;  // sale en el tick en que se la ve cerrada: cada segundo cerrada es la bomba contra la válvula cerrada
  }
  // Una pausa/atajo/manual puede pedir OFF mientras esperamos el apagado de la bomba: la válvula del riego sigue abierta.
  if (!cmd.on && plan.waiting_for_pump && !out.empty() && out == this->irrigation_.running_valve()) {
    if (this->close_deferred_noted_.insert(out).second) {
      this->log_(LogKind::EVENT, out, "cierre diferido", "pedido durante el apagado de la bomba (" + cmd.cause + ")",
                 wall, now_ms);
    }
    return false;
  }
  return true;
}

void Room::deliver_command_(const std::string &out, const TickPlan &plan, Dispatch &d, const WallTime &wall,
                            uint32_t now_ms) {
  Command &cmd = d.cmd;
  const Resolution &r = d.r;
  const LightOutput &light = d.light;
  const bool from_shortcut = d.from_shortcut;
  const bool reopen = d.reopen;
  const std::string &pump = this->config_.irrigation.pump;
  // Los interlocks que convirtieron ON en OFF deciden el corte por cuenta propia.
  if (from_shortcut && cmd.on == r.on) cmd.shortcut = this->shortcut_;
  if (cmd.on && this->output_waiting_protection(out)) {  // sin consumir la orden: sale cuando el nodo publique o venza el mínimo
    if (this->protection_noted_.insert(out).second) {
      if (this->master_holds_.count(out) != 0)
        this->log_(LogKind::EVENT, out, this->protection_wait_reason(out), cmd.cause, wall, now_ms);
      else
        this->log_(LogKind::EVENT, out, "protección pendiente",
                   "el nodo todavía no publicó la protección del compresor (" + cmd.cause + ")", wall, now_ms);
    }
    return;
  }
  if (cmd.on) cmd.hw_max_s = this->hardware_max_s_(out, r, now_ms);
  if (light.power) this->lighting_.power_sent(cmd.on);
  // El nodo de las lámparas se reinició: arrancó con Lámparas OFF y sent_ todavía dice ON (sala T81, 2026-12-06: de día,
  // «Preparando luces» y la sala a oscuras). Vuelve a salir un ON si la luz lo pide ahora (de día o en el anticipo, no
  // un ON viejo de regla de noche); se repite sólo si el equipo no contesta 200. Contestado, un corte hecho en el
  // equipo, también durante el escalonado, queda.
  bool lamps_restart_on = false;
  if (this->lamps_restart_ != LampsRestart::NONE && out == this->config_.light_lamps_key) {
    bool on = false;
    const auto seen = this->observed_at_ms_.find(out);
    const bool on_again = this->lamps_restart_ != LampsRestart::LEVEL && this->observed(out, on) && on &&
                          seen != this->observed_at_ms_.end() &&
                          ms_since(this->lamps_restart_ms_, seen->second) <= ms_since(this->lamps_restart_ms_, now_ms);
    if (!cmd.on) {
      this->lamps_restart_ = LampsRestart::NONE;
    } else if (on_again) {
      // El dimmer arrancó con el nodo: sin «preparar» (regla de fábrica activa) nadie más le vuelve a mandar el nivel.
      this->lighting_.reapply_level();
      this->lamps_restart_ = this->config_.dimmable_outputs.empty() ? LampsRestart::NONE : LampsRestart::LEVEL;
      this->lamps_level_pending_ = 0;
      this->lamps_restart_fails_ = 0;
    } else if (this->lamps_restart_ == LampsRestart::WAITING_HEARTBEAT) {
      return;  // antes del primer latido de este arranque el nodo descarta el ON: no se gasta
    } else if (this->lamps_restart_ == LampsRestart::SENT &&
               ms_since(this->lamps_restart_step_ms_, now_ms) >= kLampsAnswerMs) {
      this->lamps_restart_ = LampsRestart::READY;  // sin respuesta: la orden se canceló o se perdió
      this->lamps_restart_step_ms_ = now_ms;
      ++this->lamps_restart_fails_;
    }
    if (this->lamps_restart_ == LampsRestart::READY)
      lamps_restart_on = this->lighting_.power_wanted_now(wall, now_ms) &&
                         (this->lamps_restart_sent_ms_ == 0
                              ? ms_since(this->lamps_restart_step_ms_, now_ms) >= kLampsAfterHeartbeatMs
                              : ms_since(this->lamps_restart_sent_ms_, now_ms) >= this->lamps_retry_wait_ms_());
  }
  const auto sent = this->sent_.find(out);
  const bool forced = r.owner == Owner::BASE && this->one_shot_.count(out) > 0;
  // Prendido por un termostato: si cambia el modo o el objetivo, el aire tiene que recibir la consigna nueva.
  const std::string hint = cmd.on && !cmd.ir_mode.empty() ? cmd.ir_mode + " " + number(cmd.ir_temp_c) : "";
  const bool hint_changed = !hint.empty() && this->output_status_[out].hint != hint;
  // El cierre de riego necesita un OFF observado después de entrar en pump_stopped,
  // incluso si el interlock ya había apagado la bomba antes de terminar el presupuesto.
  const bool reconfirm_irrigation_off = !pump.empty() && out == pump && !cmd.on &&
      plan.irrigation_stop_requested;
  if (sent == this->sent_.end() || sent->second != cmd.on || forced || hint_changed || reconfirm_irrigation_off ||
      lamps_restart_on) {
    const bool turning_on = cmd.on && (sent == this->sent_.end() || !sent->second || lamps_restart_on);
    if (turning_on) {
      uint32_t left = 0;
      if (this->stagger_on_deferred_(out, now_ms, left)) {
        this->stagger_left_ms_[out] = left;
        return;
      }
    } else {
      this->stagger_left_ms_.erase(out);
    }
    if (cmd.on)
      this->pending_off_.erase(out);
    else {
      bool on = true;
      if (reconfirm_irrigation_off || (sent != this->sent_.end() && sent->second) ||
          !this->observed_fresh_(out, now_ms, on) || on)
        this->pending_off_.insert(out);
    }
    this->output_status_[out].hint = hint;
    this->sent_[out] = cmd.on;
    this->sent_cause_[out] = cmd.cause;
    if (out == this->config_.light_lamps_key) this->lamps_cut_ms_ = 0;  // una orden nueva deja atrás un corte en el equipo
    this->mismatch_since_ms_.erase(out);
    const bool lamps_try = cmd.on && this->lamps_restart_ == LampsRestart::READY && out == this->config_.light_lamps_key;
    if (lamps_try) {
      if (this->lamps_restart_sent_ms_ != 0) cmd.cause = "reafirma " + cmd.cause;
      cmd.confirm = this->next_lamps_try_();
      this->lamps_restart_sent_ms_ = now_ms == 0 ? 1 : now_ms;
      this->lamps_restart_step_ms_ = now_ms;
    }
    const bool queued = this->send_(cmd, wall, now_ms);
    if (queued && turning_on) this->stagger_note_on_(out, now_ms);  // un ON que no salió no ocupa el turno
    if (queued && lamps_try) this->lamps_restart_ = LampsRestart::SENT;
    return;
  }
  // Reafirmar: el equipo dice otra cosa que lo que manda su dueño. Una orden puntual (base) no se
  // reafirma: si alguien la cambia en el equipo, queda como la dejó.
  const auto observed = this->observed_.find(out);
  const bool pending_off = !cmd.on && this->pending_off_.count(out) != 0;
  bool mismatch = observed != this->observed_.end() && observed->second != cmd.on;
  if (cmd.on && !cmd.ir_mode.empty() && this->io_ != nullptr) {
    const OutputReport expected = this->io_->expected_report(cmd);
    const OutputReport reported = this->reported_state(out, now_ms);
    mismatch = mismatch || (expected.has_mode && reported.has_mode && expected.mode != reported.mode) ||
        (expected.has_temp && reported.has_temp && std::fabs(expected.temp - reported.temp) > 0.0001f);
  }
  if (!pending_off && ((r.owner == Owner::BASE && r.cause != "ventilación") || !mismatch)) {
    this->mismatch_since_ms_.erase(out);
    return;
  }
  const auto since = this->mismatch_since_ms_.find(out);
  if (since == this->mismatch_since_ms_.end()) {
    this->mismatch_since_ms_[out] = now_ms;
    if (!reopen) return;
  }
  const auto last = this->last_resend_ms_.find(out);
  if ((reopen || ms_since(since->second, now_ms) >= kResendAfterMs) &&
      (last == this->last_resend_ms_.end() || ms_since(last->second, now_ms) >= kResendEveryMs)) {
    this->last_resend_ms_[out] = now_ms;
    cmd.cause = "reafirma " + cmd.cause;
    this->send_(cmd, wall, now_ms);
  }
}

namespace {

bool stagger_role_apart(const std::string &role) {
  if (role == "luz" || role == "luz_sensor" || role == "bomba" || role == "flujo" || role == "co2" ||
      role == "co2_valvula")
    return true;
  return role.size() == 5 && role.compare(0, 4, "zona") == 0 && role[4] >= '1' && role[4] <= '8';
}

}  // namespace

void Room::set_stagger(std::map<std::string, uint32_t> seconds_by_role) {
  this->stagger_s_.clear();
  for (const auto &entry : seconds_by_role)
    if (entry.second > 0 && !stagger_role_apart(entry.first)) this->stagger_s_.emplace(entry.first, entry.second);
}

void Room::stagger_begin_tick_() {
  this->stagger_cursor_.clear();
  this->stagger_left_ms_.clear();
}

void Room::stagger_note_on_(const std::string &out, uint32_t now_ms) {
  this->stagger_on_at_[out] = now_ms;
}

bool Room::stagger_on_deferred_(const std::string &out, uint32_t now_ms, uint32_t &left_ms) {
  left_ms = 0;
  if (this->is_co2_output(out) || this->is_irrigation_output(out) ||
      (!this->config_.light_power_key.empty() && out == this->config_.light_power_key) ||
      this->config_.dimmable_outputs.count(out) != 0)
    return false;
  const std::vector<std::string> *members = nullptr;
  std::string role;
  for (const auto &entry : this->config_.roles) {
    if (std::find(entry.second.begin(), entry.second.end(), out) == entry.second.end()) continue;
    role = entry.first;
    members = &entry.second;
    break;
  }
  if (members == nullptr || stagger_role_apart(role)) return false;
  const auto gap_it = this->stagger_s_.find(role);
  if (gap_it == this->stagger_s_.end() || gap_it->second == 0) return false;
  const uint32_t gap_ms = gap_it->second * 1000U;

  uint32_t slot = 0;
  bool have = false;
  const auto cursor = this->stagger_cursor_.find(role);
  if (cursor != this->stagger_cursor_.end()) {
    slot = cursor->second;
    have = true;
  } else {
    for (const auto &other : *members) {
      if (other == out) continue;
      const auto started = this->stagger_on_at_.find(other);
      if (started == this->stagger_on_at_.end() || ms_since(started->second, now_ms) >= gap_ms) continue;
      if (!have || static_cast<int32_t>(started->second - slot) > 0) {
        slot = started->second;
        have = true;
      }
    }
  }
  if (!have) {
    this->stagger_cursor_[role] = now_ms;
    return false;
  }
  const uint32_t eligible = slot + gap_ms;
  if (static_cast<int32_t>(now_ms - eligible) >= 0) {
    this->stagger_cursor_[role] = now_ms;
    return false;
  }
  left_ms = ms_since(now_ms, eligible);
  if (left_ms == 0) left_ms = 1;
  this->stagger_cursor_[role] = eligible;
  return true;
}

}  // namespace cp
