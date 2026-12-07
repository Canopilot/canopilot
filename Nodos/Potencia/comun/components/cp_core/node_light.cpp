#include "node_light.h"

#include <algorithm>

namespace cp {

namespace {
constexpr uint32_t kDayMs = static_cast<uint32_t>(kDaySeconds) * 1000U;
}

void NodeLight::age_(uint32_t now_ms) {
  if (!this->started_) {
    this->started_ = true;
    this->last_ms_ = now_ms;
    return;
  }
  // Un snapshot anterior no envejece ni mueve la base, incluso tras el wrap.
  const uint32_t lead = ms_since(now_ms, this->last_ms_);
  if (lead < 0x80000000U) return;
  const uint32_t elapsed = ms_since(this->last_ms_, now_ms);
  this->last_ms_ = now_ms;
  this->master_left_ms_ -= std::min(this->master_left_ms_, elapsed);
  this->light_left_ms_ -= std::min(this->light_left_ms_, elapsed);
  this->cycle_pos_ms_ = (this->cycle_pos_ms_ + elapsed % kDayMs) % kDayMs;
}

void NodeLight::heartbeat(const Latido &latido, uint32_t now_ms) {
  this->age_(now_ms);
  const bool real = latido.hay_epoch && !latido.est && latido.epoch_s >= 1700000000 &&
                    latido.epoch_s <= UINT32_MAX;
  this->real_seen_ = this->real_seen_ || real;
  const bool known = this->real_seen_ && latido.light_off_in_s > 0 && latido.light_off_in_s <= kMaxLightOffInS;
  this->master_left_ms_ = this->silence_ms_;
  this->continuation_valid_ = known;
  // null revoca la continuación, pero conserva el plazo anterior para el corte
  // que corresponda cuando falte el master.
  if (known) {
    this->deadline_known_ = true;
    this->light_left_ms_ = static_cast<uint32_t>(latido.light_off_in_s) * 1000U;
  }
  // El horario se renueva con cada latido; uno sin horario lo revoca.
  this->cycle_known_ = this->real_seen_ && latido.light_on_in_s >= 0 && latido.light_on_in_s < kDaySeconds &&
                       latido.light_on_s > 0 && latido.light_on_s <= kDaySeconds;
  this->cycle_edge_ = false;
  if (this->cycle_known_) {
    this->cycle_on_ms_ = static_cast<uint32_t>(latido.light_on_s) * 1000U;
    this->cycle_pos_ms_ = static_cast<uint32_t>((kDaySeconds - latido.light_on_in_s) % kDaySeconds) * 1000U;
  }
}

NodeLightAction NodeLight::action(uint32_t now_ms) {
  this->age_(now_ms);
  if (!this->real_seen_) return NodeLightAction::OFF;
  // Con master vivo, horario, manuales, atajos y rampas los decide el master.
  if (this->master_left_ms_ != 0) return NodeLightAction::MASTER;
  if (this->cycle_known_) {
    // Una franja ya empezada se termina como estaba; una que empieza sin master, la prende el nodo.
    if (this->cycle_on_ms_ < kDayMs && this->cycle_pos_ms_ >= this->cycle_on_ms_) {
      this->cycle_edge_ = true;
      return NodeLightAction::OFF;
    }
    return this->cycle_edge_ ? NodeLightAction::ON : NodeLightAction::CONTINUE;
  }
  // El plazo sólo corta después de detectar el silencio del master.
  if (this->deadline_known_ && this->light_left_ms_ == 0) {
    this->deadline_known_ = false;
    this->master_left_ms_ = 0;  // tras el corte hace falta otro latido para admitir órdenes nuevas
  }
  return this->continuation_valid_ && this->light_left_ms_ != 0 ? NodeLightAction::CONTINUE : NodeLightAction::OFF;
}

bool NodeLight::keep_on(bool currently_on, uint32_t now_ms) {
  const auto action = this->action(now_ms);
  return action == NodeLightAction::MASTER || action == NodeLightAction::ON ||
         (action == NodeLightAction::CONTINUE && currently_on);
}

float NodeLightOutput::apply(NodeLightAction action, float requested) {
  if (action == NodeLightAction::OFF || (action == NodeLightAction::CONTINUE && !this->on_)) requested = 0;
  this->on_ = requested > 0;
  return requested;
}

bool NodeLightOutput::needs_off(NodeLightAction action) const {
  return action == NodeLightAction::OFF || (action == NodeLightAction::CONTINUE && !this->on_);
}

}  // namespace cp
