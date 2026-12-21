#include "room.h"
#include "room_internal.h"

#include <algorithm>
#include <set>
#include <string>

namespace cp {

using namespace room_detail;

void Room::step_controllers_(const WallTime &wall, uint32_t now_ms, int32_t climate_day, TickPlan &plan) {
  // Hoja mojada: el primer controlador VPD habilitado, con el offset de la sala. Sin ninguno, el conteo queda en 0.
  size_t leaf_idx = this->controllers_.size();
  for (size_t i = 0; i < this->controllers_.size(); i++) {
    if (this->controllers_[i].config().variable == Variable::VPD && this->controllers_[i].config().enabled) {
      leaf_idx = i;
      break;
    }
  }
  this->roll_leaf_wet_(wall);
  // CO2 se evalúa después de todas las demandas de luz/extracción de este tick.
  for (int pass = 0; pass < 2; ++pass) {
    for (size_t i = 0; i < this->controllers_.size(); i++) {
      const ControllerConfig &cc = this->controllers_[i].config();
      if ((cc.variable == Variable::CO2) != (pass == 1))
        continue;
      this->step_controller_(i, leaf_idx, climate_day, wall, now_ms, plan);
    }
  }
}

void Room::step_controller_(size_t i, size_t leaf_idx, int32_t climate_day, const WallTime &wall, uint32_t now_ms,
                            TickPlan &plan) {
  Controller &ctrl = this->controllers_[i];
  const ControllerConfig &cc = ctrl.config();
  ControllerContext ctx;
  ctx.signals = &this->signals_;
  ctx.now_ms = now_ms;
  ctx.wall_day = wall.valid ? wall.day : -1;
  ctx.sec_of_day = wall.valid ? wall.sec_of_day : -1;
  const Phase climate = this->phases_.climate_phase(this->phases_.active(), this->config_.leaf_offset_c);
  ctx.phase = &climate;
  ctx.ramp_day = climate_day;
  ctx.light = cc.variable == Variable::CO2 ? this->effective_light_(now_ms) : this->light().state();
  ctx.leaf_offset_c = this->leaf_offset_now();
  if (cc.variable == Variable::CO2)
    ctx.exhaust_on = !this->exhaust_safe_(now_ms);
  const auto exhaust = this->config_.roles.find(kExhaustRole);
  if (exhaust != this->config_.roles.end()) {
    for (const auto &out : exhaust->second)
      ctx.exhaust_on = ctx.exhaust_on || this->output_on_(out);
  }
  if (cc.cycle_ms > 0) {
    std::set<std::string> listed;
    for (const auto &o : cc.outputs) {
      auto &equipment = ctx.equipment.emplace_back();
      const auto role = this->config_.roles.find(o.role);
      if (role == this->config_.roles.end()) continue;
      for (const auto &out : role->second) {
        if (!this->takes_output_(cc, o.role, out) || !toma_salida({o}, o.role, out) || !listed.insert(out).second) continue;
        const auto minimums = this->equipment_minimums_.find(out);
        equipment.push_back(minimums != this->equipment_minimums_.end() ? minimums->second : CycleEquipment{out});
      }
    }
  }
  const ControllerStep step = ctrl.step(ctx);
  this->steps_[i] = step;
  if (i == leaf_idx)
    this->count_leaf_wet_(wall, step.raw_value);

  const bool release = step.why == ControllerWhy::DISABLED || step.why == ControllerWhy::NO_TARGET ||
                       step.why == ControllerWhy::PHASE_BY_VPD || step.why == ControllerWhy::PHASE_BY_RH ||
                       step.why == ControllerWhy::BAD_BAND;
  const std::string claimant = "controlador:" + cc.id;
  if (step.why == ControllerWhy::NO_DATA && !step.no_data) {
    for (const auto &output : cc.outputs) {
      const auto role = this->config_.roles.find(output.role);
      if (role != this->config_.roles.end())
        for (const auto &out : role->second)
          if (this->takes_output_(cc, output.role, out)) plan.no_data_holds[out].insert(claimant);
    }
  }
  const std::string cause = claimant + " (" + to_string(step.why) + ")" +
                            (cc.name.empty() ? "" : " " + cc.name);
  for (const auto &d : step.demands) {
    const auto role = this->config_.roles.find(d.role);
    if (role == this->config_.roles.end())
      continue;
    // Si la salida es un aire por IR, prende en frío o calor según baje o suba, con el objetivo.
    ControllerHint hint;
    for (const auto &o : cc.outputs) {
      if (o.role == d.role)
        hint.ir_mode = o.direction == Direction::RAISES ? "heat" : "cool";
    }
    if (cc.variable == Variable::TEMP)
      hint.ir_temp_c = step.target;
    for (const auto &out : role->second) {
      const bool takes = this->takes_output_(cc, d.role, out);
      if (takes && !d.key.empty() && d.key != out) continue;  // el pedido es de otro equipo del mismo rol
      if (release || !takes) {
        this->arbiter_.release(out, Owner::CONTROLLER, claimant);
      } else {
        this->arbiter_.claim(out, Owner::CONTROLLER, claimant, d.on, cause, now_ms);
        this->controller_hints_[out][claimant] = hint;
      }
    }
  }
  const std::string who = "Controlador " + this->controller_label_(cc);
  if (!step.no_data)
    this->alerts_.recover("sin-dato:" + cc.id, now_ms);
  else if (!step.first_wait)
    this->alerts_.raise("sin-dato:" + cc.id,
                        who + (cc.outputs.empty() ? " sin dato válido" : " sin dato válido: apagó sus salidas"), now_ms,
                        "", "", who + (cc.outputs.empty() ? ": volvió el dato" : ": volvió el dato, retoma el control"));
}

bool Room::takes_output_(const ControllerConfig &cc, const std::string &role, const std::string &out) const {
  // El aire lo maneja la página Aire, no un ambiente: una salida Aire guardada en un ambiente viejo no tiene efecto.
  return role != "aire" && out != this->aire_modulo_ && toma_salida(cc.outputs, role, out);
}

std::vector<std::pair<std::string, std::vector<std::string>>> Room::outputs_taken(const ControllerConfig &cc) const {
  std::vector<std::pair<std::string, std::vector<std::string>>> taken;
  for (const auto &o : cc.outputs) {
    // El aire no es salida de un ambiente (lo maneja la página Aire): un rol aire guardado antes no publica toma.
    if (o.role.empty() || o.role == "aire" || std::any_of(taken.begin(), taken.end(), [&](const auto &t) { return t.first == o.role; })) continue;
    auto &keys = taken.emplace_back(o.role, std::vector<std::string>{}).second;
    const auto role = this->config_.roles.find(o.role);
    if (role == this->config_.roles.end()) continue;
    for (const auto &out : role->second)
      if (this->takes_output_(cc, o.role, out)) keys.push_back(out);
  }
  return taken;
}

}  // namespace cp
