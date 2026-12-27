#include "room.h"
#include "room_internal.h"
#include "devices.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>

namespace cp {

using namespace room_detail;

namespace {
// Salidas de gas de la sala: las que mira la guardia y sobre las que actúan sus controles (interventions).
std::set<std::string> gas_outputs(const Room &room) {
  std::set<std::string> gas;
  for (const auto &role : room.config().roles)
    for (const auto &out : role.second)
      if (room.is_co2_output(out)) gas.insert(out);
  return gas;
}
}  // namespace

void Room::set_co2_rise_ppm_min(float ppm_min) {
  Co2GuardConfig config = this->co2_guard_.config();
  config.rise_ppm_min = ppm_min;
  this->co2_guard_.set_config(config);
}

void Room::set_co2_max_ppm(float max_ppm) {
  Co2GuardConfig config = this->co2_guard_.config();
  config.max_ppm = max_ppm < kCo2HardMaxPpm ? max_ppm : kCo2HardMaxPpm;  // NaN también queda en el tope duro
  this->co2_guard_.set_config(config);
}

void Room::set_co2_door_min_ms(uint32_t ms) {
  Co2GuardConfig config = this->co2_guard_.config();
  config.door_min_ms = ms;
  this->co2_guard_.set_config(config);
}

uint32_t Room::co2_door_open_ms_(uint32_t now_ms) const {
  uint32_t open_ms = 0;
  for (const auto &entry : this->binary_watch_) {
    const BinaryWatch &watch = entry.second;
    if (!watch.on || watch.role != "puerta") continue;
    const uint32_t ms = ms_since(watch.on_since_ms, now_ms);
    if (ms > open_ms) open_ms = ms;
  }
  return open_ms;
}

std::string Room::binary_unknown_(const char *role, uint32_t now_ms) const {
  const auto doors = this->config_.roles.find(role);
  if (doors == this->config_.roles.end()) return "";
  for (const auto &key : doors->second) {
    const auto watch = this->binary_watch_.find(key);
    if (watch == this->binary_watch_.end() || watch->second.unknown) return key;
    const auto sensor = this->sensors_.find(key);
    const std::string device = sensor == this->sensors_.end() ? device_of(key) : sensor->second.source.device;
    if (this->alerts_.device_silent(device, now_ms)) return key;
  }
  return "";
}

bool Room::co2_source_key_(const std::string &key) const {
  for (const auto &ctrl : this->controllers_) {
    if (ctrl.config().variable != Variable::CO2) continue;
    for (const auto &point : ctrl.config().source.points)
      if (signal_key(point, Variable::CO2) == key) return true;
    return false;
  }
  return co2_key(key);
}

bool Room::co2_guarded_() const {
  for (const auto &ctrl : this->controllers_)
    if (ctrl.config().variable == Variable::CO2) return true;
  for (const auto &role : this->config_.roles)
    for (const auto &out : role.second)
      if (this->is_co2_output(out)) return true;
  return false;
}

bool Room::co2_reading(uint32_t now_ms, float &ppm) const {
  for (const auto &ctrl : this->controllers_) {
    if (ctrl.config().variable != Variable::CO2) continue;
    return source_value(this->signals_, ctrl.config().source, Variable::CO2, now_ms, ppm) && std::isfinite(ppm);
  }
  // Sin ambiente de CO2 decide el sensor que más marca: el tope se mira del lado seguro.
  bool any = false;
  this->signals_.for_each(now_ms, [&](const std::string &key, float value, uint32_t, bool fresh) {
    if (!fresh || !std::isfinite(value) || !co2_key(key)) return;
    if (!any || value > ppm) ppm = value;
    any = true;
  });
  return any;
}

std::string Room::co2_reading_block(uint32_t now_ms) const {
  float ppm = NAN;
  if (this->co2_reading(now_ms, ppm)) {
    const float max_ppm = this->co2_guard_.config().max_ppm;
    if (ppm >= max_ppm) return "CO2 en el tope de " + std::to_string(static_cast<long>(std::lround(max_ppm))) + " ppm";
    return "";
  }
  bool sensor = false;
  for (const auto &ctrl : this->controllers_) sensor = sensor || ctrl.config().variable == Variable::CO2;
  this->signals_.for_each(now_ms, [&](const std::string &key, float, uint32_t, bool) { sensor = sensor || co2_key(key); });
  return sensor ? "sin lectura de CO2" : "sin sensor de CO2";
}

// El guardián lee el sensor de CO2 siempre (aunque el ambiente esté apagado, sin objetivo o con las luces apagadas)
// y mira todas las salidas de gas.
void Room::step_co2_guard_(const WallTime &wall, uint32_t now_ms) {
  if (!this->co2_guarded_()) return;
  size_t idx = this->controllers_.size();
  for (size_t i = 0; i < this->controllers_.size(); i++) {
    if (this->controllers_[i].config().variable == Variable::CO2) {
      idx = i;
      break;
    }
  }
  Co2GuardInput in;
  in.now_ms = now_ms;
  in.lights_on = this->effective_light_(now_ms) == LightState::ON;
  float ppm = NAN;
  in.have_ppm = this->co2_reading(now_ms, ppm);
  in.ppm = in.have_ppm ? ppm : 0.0f;
  if (idx < this->controllers_.size()) {
    const ControllerStep &step = this->steps_[idx];
    in.mix_wait_ms = this->controllers_[idx].config().wait_ms;
    in.demand = step.why == ControllerWhy::DEMAND || step.why == ControllerWhy::CO2_WAIT;
    if (std::isfinite(step.target)) in.target_ppm = step.target;
  }
  in.exhaust_on = !this->exhaust_safe_(now_ms);
  for (const auto &out : gas_outputs(*this)) {
    const auto sent = this->sent_.find(out);
    bool observed_on = false;
    if ((sent != this->sent_.end() && sent->second) || (this->observed(out, observed_on) && observed_on))
      in.valve_open = true;
  }
  in.door_open_ms = this->co2_door_open_ms_(now_ms);
  const std::string door_unknown = this->co2_door_unknown_(now_ms);
  in.door_unknown = !door_unknown.empty();
  this->co2_guard_.step(in);
  this->co2_usage_.step(now_ms, in.valve_open, wall.day, wall.valid && !wall.est);

  // Cada bloqueo tiene su aviso mientras dura; al soltarse se anota y se avisa una vez que se desbloqueó.
  uint8_t blocks = this->co2_guard_.blocks();
  // Al arrancar, la puerta tarda un par de segundos en dar su primera lectura: el gas espera cortado, pero no se
  // anota un bloqueo que se suelta solo. Si vencido el plazo sigue sin informar, se anota.
  constexpr uint8_t door_unknown_bit = static_cast<uint8_t>(Co2Block::DOOR_UNKNOWN);
  if (this->door_first_wait_)
    this->door_first_wait_ = (blocks & door_unknown_bit) != 0 && this->boot_seen_ &&
                             ms_since(this->boot_ms_, now_ms) < kDefaultControllerNoDataGraceMs;
  if (this->door_first_wait_) blocks &= static_cast<uint8_t>(~door_unknown_bit);
  for (Co2Block block : kCo2Blocks) {
    const uint8_t bit = static_cast<uint8_t>(block);
    const std::string key = std::string("co2-") + to_string(block);
    const bool now_on = (blocks & bit) != 0;
    const bool was_on = (this->co2_prev_blocks_ & bit) != 0;
    std::string ref;
    if (block == Co2Block::HIGH) ref = "ajustes\navisos\nco2_max_ppm";
    else if (block == Co2Block::RISES_CLOSED) ref = "ajustes\navisos\nco2_rise_ppm_min";
    else if (block == Co2Block::DOOR) ref = "ajustes\navisos\nco2_door_min";
    else if (block == Co2Block::DOOR_UNKNOWN) ref = door_unknown.empty() ? "ajustes\navisos\nco2_door_min" : "senal\n" + door_unknown;
    else {
      const std::string sensor = this->co2_guard_.cause_key(block);
      if (!sensor.empty()) ref = "senal\n" + sensor;
    }
    // La puerta es un corte buscado, no una falla: se anota y se ve en la portada, pero no avisa (el que trabaja en
    // la sala con la puerta abierta recibiría dos avisos por vuelta). El aviso de puerta abierta es door_open_min.
    // La puerta sin lectura tampoco: su equipo callado ya avisa «Sin señal» y un unknown sostenido, «Sin lectura».
    const bool notify = block != Co2Block::DOOR && block != Co2Block::DOOR_UNKNOWN;
    if (now_on != was_on)
      (notify ? this->co2_guard_last_ : this->door_cut_last_) = GuardAction{true, now_on, to_string(block), now_ms};
    if (now_on) {
      if (!was_on) this->log_(LogKind::EVENT, "co2-bloqueo", to_string(block), this->co2_guard_.text(block), wall, now_ms);
      if (notify) this->alerts_.raise(key, this->co2_guard_.text(block), now_ms, ref);
    } else if (was_on && !notify) {
      this->log_(LogKind::EVENT, "co2-desbloqueo", to_string(block), this->co2_guard_.release_text(block), wall, now_ms);
    } else if (was_on) {
      this->log_(LogKind::EVENT, "co2-desbloqueo", to_string(block), this->co2_guard_.release_text(block), wall, now_ms);
      this->alerts_.clear(key, now_ms);
      this->alerts_.raise(key + ":suelto", this->co2_guard_.release_text(block), now_ms, ref);
      this->alerts_.clear(key + ":suelto", now_ms);
    }
  }
  this->co2_prev_blocks_ = blocks;
  if (this->co2_guard_.weak()) {
    const auto valves = this->config_.roles.find("co2_valvula");
    const std::string ref = valves != this->config_.roles.end() && valves->second.size() == 1 ? "salida\n" + valves->second[0] : "";
    const long low = std::lround(this->co2_guard_.low_by_ppm());
    const std::string text =
        this->co2_guard_.empty()
            ? "El CO2 está en " + std::to_string(std::lround(in.ppm)) +
                  " ppm con la válvula pulsando: ¿garrafa vacía o llave cerrada?"
            : (low > 0 ? "El CO2 está " + std::to_string(low) + " ppm bajo su objetivo hace más de 1 h con la "
                         "válvula pidiendo"
                       : std::string("El CO2 no sube con los pulsos hace 1 h")) +
                  ": ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde?";
    this->alerts_.raise("co2-no-sube", text, now_ms, ref);
  }
  else
    this->alerts_.clear("co2-no-sube", now_ms);
}

std::vector<Room::Intervention> Room::interventions(uint32_t now_ms) const {
  std::vector<Intervention> out;
  if (!this->co2_guarded_()) return out;
  const std::set<std::string> gas = gas_outputs(*this);
  const std::vector<std::string> outputs(gas.begin(), gas.end());
  const auto add = [&](const char *id, bool armed, const GuardAction &last) {
    out.push_back({id, armed, outputs, last.set, last.blocked, last.cause, last.at_ms});
  };
  float ppm = NAN;
  add("co2_guard", this->co2_reading(now_ms, ppm), this->co2_guard_last_);
  const auto doors = this->config_.roles.find("puerta");
  const bool door_sensor = doors != this->config_.roles.end() && !doors->second.empty();
  const bool door_min = this->co2_guard_.config().door_min_ms != 0;
  if (door_min || door_sensor)
    add("door_cut", door_min && door_sensor && this->binary_unknown_("puerta", now_ms).empty(), this->door_cut_last_);
  return out;
}

bool Room::output_has_role_(const std::string &output, const std::string &role) const {
  const auto it = this->config_.roles.find(role);
  return it != this->config_.roles.end() && std::find(it->second.begin(), it->second.end(), output) != it->second.end();
}

bool Room::co2_controller_raises_(const ControllerConfig &controller, const std::string &output) const {
  if (controller.variable != Variable::CO2) return false;
  for (const auto &demand : controller.outputs)
    if (demand.direction == Direction::RAISES && this->output_has_role_(output, demand.role)) return true;
  return false;
}

bool Room::is_co2_output(const std::string &output) const {
  if (output.size() >= 4 && output.compare(output.size() - 4, 4, "/co2") == 0) return true;
  for (const auto &[role, outputs] : this->config_.roles)
    if (is_co2_output_role(role) && std::find(outputs.begin(), outputs.end(), output) != outputs.end()) return true;
  for (const auto &controller : this->config_.controllers)
    if (this->co2_controller_raises_(controller, output)) return true;
  return false;
}

bool Room::gas_safe_(const std::string &output, uint32_t now_ms) const {
  if (!this->is_co2_output(output)) return true;
  if (this->co2_guard_.blocked() || !this->co2_reading_block(now_ms).empty() || !this->exhaust_safe_(now_ms))
    return false;
  const LightState light = this->effective_light_(now_ms);
  if (light == LightState::ON) return true;
  if (light == LightState::OFF)
    for (const auto &controller : this->config_.controllers)
      if (controller.co2_night && this->co2_controller_raises_(controller, output)) return true;
  return false;
}

}  // namespace cp
