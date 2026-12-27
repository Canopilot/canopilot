#include "room.h"
#include "room_internal.h"

#include <cmath>
#include <string>

namespace cp {

using namespace room_detail;

const char *Room::manual(const std::string &output, bool on, uint32_t now_ms, uint32_t duration_ms,
                         const std::string &ir_mode, float ir_temp_c, float level, bool has_mode, const WallTime *wall,
                         const char *by) {
  if (on && this->config_.unavailable_outputs.count(output)) return "salida ausente o marcada No la uso";
  if ((on && this->output_paused(output)) || (!on && this->output_forced_on(output))) return "salida pausada por atajo";
  // La válvula que cambia de borne no guarda un ON manual: al confirmarse el puerto no abriría por una orden vieja.
  if (on && this->valve_port_blocks_.count(output)) return "falta que el nodo confirme el borne de la válvula";
  // Sin hora confiable no se registra un reclamo manual de luz: al volver la hora de noche prendería fuera de franja.
  if (on && this->light_order_waits_time(output, wall ? std::optional<WallTime>(*wall) : std::nullopt))
    return "orden de luz bloqueada sin hora";
  if (on && this->config_.dimmable_outputs.count(output) && std::isfinite(level) && level >= 0 && level <= 100) {
    this->normal_levels_[output] = level;
    this->manual_levels_pending_.insert(output);
    const auto echo = this->shortcut_echo_levels_.find(output);
    if (echo != this->shortcut_echo_levels_.end() && std::fabs(echo->second - level) < 0.0001f)
      this->shortcut_echo_levels_.erase(echo);
  } else this->manual_levels_pending_.erase(output);
  cancel_held_direct(this->direct_, output);
  this->arbiter_.claim(output, Owner::MANUAL, kManualClaimant, on, "manual", now_ms, duration_ms);
  this->manual_hints_[output] = ManualCommand{on, ir_mode, ir_temp_c, level, has_mode || !ir_mode.empty(), by};
  return nullptr;
}

ManualExtend Room::manual_extend(const std::string &output, uint32_t now_ms, uint32_t extra_ms) {
  const Resolution r = this->arbiter_.resolve(output);
  const bool manual = r.known && r.owner == Owner::MANUAL && r.claimant == kManualClaimant;
  if ((this->output_paused(output) && (!manual || r.on)) ||
      (this->output_forced_on(output) && (!manual || !r.on))) return ManualExtend::PAUSED;
  if (!manual || r.duration_ms == 0 || ms_since(r.since_ms, now_ms) >= r.duration_ms)
    return ManualExtend::NO_TIMED_MANUAL;
  // CO2 ON: el plazo total no pasa de kGasMaxOnMs y extender 0 se rechaza.
  if (r.on && this->is_co2_output(output) &&
      (extra_ms == 0 || static_cast<uint64_t>(r.duration_ms - ms_since(r.since_ms, now_ms)) + extra_ms > kGasMaxOnMs))
    return ManualExtend::GAS_LIMIT;
  if (extra_ms > UINT32_MAX - r.duration_ms) return ManualExtend::TOO_LONG;
  return this->arbiter_.extend(output, Owner::MANUAL, kManualClaimant, now_ms, extra_ms)
      ? ManualExtend::OK : ManualExtend::NO_TIMED_MANUAL;
}

bool Room::light_order_waits_time(const std::string &output, const std::optional<WallTime> &wall) const {
  return (wall ? this->light().waiting_for_time(*wall) : this->light().waiting_for_time()) &&
         (this->light_blocked_(output) || this->config_.dimmable_outputs.count(output) != 0);
}

std::map<std::string, ManualCommand> Room::untimed_manuals() const {
  std::map<std::string, ManualCommand> out;
  for (const auto &entry : this->manual_hints_)
    if (this->arbiter_.has_untimed_claim(entry.first, Owner::MANUAL, kManualClaimant)) out.insert(entry);
  return out;
}

void Room::manual_release(const std::string &output) {
  this->arbiter_.release(output, Owner::MANUAL, kManualClaimant);
  this->manual_hints_.erase(output);
  this->manual_levels_pending_.erase(output);
  // Para cualquier salida, no sólo las de luz: puede ser la que alimenta un dimmer o estar cambiando de función.
  // El nivel es el vigente; repetirlo no cambia nada.
  this->lighting_.reapply_level();
}

}  // namespace cp
