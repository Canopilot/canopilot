#include "room.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "tod.h"
#include "devices.h"
#include "room_internal.h"

namespace cp {

using namespace room_detail;

std::string Room::expand_text(const std::string &text, const WallTime &wall, uint32_t now_ms) const {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    const size_t close = text[i] == '{' ? text.find('}', i + 1) : std::string::npos;
    const std::string name = close == std::string::npos ? "" : text.substr(i + 1, close - i - 1);
    if (name.empty() || name.find_first_of(" {") != std::string::npos) {
      out += text[i];
      continue;
    }
    if (name == "hora") {
      char buf[8];
      snprintf(buf, sizeof(buf), "%02d:%02d", wall.sec_of_day / 3600, wall.sec_of_day / 60 % 60);
      out += wall.valid ? buf : "—";
    } else {
      float value = NAN;
      out += this->signals_.get(name, now_ms, value) && std::isfinite(value) ? reading_text(name, value) : "—";
    }
    i = close;
  }
  return out;
}

Room::Room(DeviceIo *io, Notifier *notifier, DataLog *log) : io_(io), log_sink_(log), alerts_(notifier) {
  this->lighting_.set_schedule(schedule_of(this->phases_.active()));
}

void Room::watch_sensor(const std::string &key, const SensorSource &source, uint32_t now_ms) {
  const bool binary = source.entity.rfind("binary_sensor", 0) == 0;
  this->sensor_minutes_.set_binary(key, binary);
  const auto it = this->sensors_.find(key);
  if (it != this->sensors_.end() && it->second.source.device == source.device &&
      it->second.source.entity == source.entity) {
    it->second.source.name = source.name;
    return;
  }
  this->alerts_.clear("sin-lectura:" + key, now_ms);
  this->sensors_[key] = SensorWatch{source, now_ms, false, binary, false, now_ms};
}

void Room::configure_sensors(const std::map<std::string, SensorSource> &sources, uint32_t now_ms) {
  for (auto it = this->sensors_.begin(); it != this->sensors_.end();) {
    if (!sources.count(it->first)) {
      this->alerts_.clear("sin-lectura:" + it->first, now_ms);
      it = this->sensors_.erase(it);
    } else {
      ++it;
    }
  }
  for (const auto &entry : sources) this->watch_sensor(entry.first, entry.second, now_ms);
}

// Las lecturas salen igual con las dos configs: mismos virtuales y mismos offsets de hoja y de sensor.
static bool same_measurement(const RoomConfig &a, const RoomConfig &b) {
  return a.leaf_offset_c == b.leaf_offset_c && a.sensor_offsets == b.sensor_offsets &&
         std::equal(a.virtuals.begin(), a.virtuals.end(), b.virtuals.begin(), b.virtuals.end(),
                    [](const VirtualSensor &x, const VirtualSensor &y) {
                      return x.id == y.id && x.source.op == y.source.op && x.source.points == y.source.points;
                    });
}

void Room::configure(const RoomConfig &config) {
  const bool same = same_measurement(this->config_, config);
  const std::string previous_program = this->program_selection_();
  const auto previous_fans = this->config_.roles.find("ventilador");
  const std::vector<std::string> old_fans = previous_fans == this->config_.roles.end() ?
      std::vector<std::string>{} : previous_fans->second;
  this->drop_reassigned_outputs_(config);
  this->drop_removed_virtuals_(config);
  this->config_ = config;
  this->cancel_changed_program_(previous_program);
  this->release_removed_fans_(old_fans);
  this->virtual_order_ = virtual_eval_order(this->config_.virtuals);
  // La tabla necesita las definiciones para dar el VPD de cada miembro de un min, máx o diff.
  std::vector<VirtualDef> virtual_defs;
  for (const auto &virtual_sensor : this->config_.virtuals)
    virtual_defs.push_back(VirtualDef{virtual_sensor.id, virtual_sensor.source.op, virtual_sensor.source.points});
  this->signals_.set_virtuals(std::move(virtual_defs));
  this->lighting_.configure(LightingSetup{config.light_mode, config.light_thresholds, config.light_sensor_key});
  this->lighting_.set_schedule(schedule_of(this->phases_.active()));
  this->rules_.set_rules(config.rules, config.unavailable_rules);
  this->irrigation_.reconfigure(config.irrigation);
  this->rebuild_controllers_(config, same);
  // Un sensor que dejó de ser fuente del CO2 no sigue bloqueando por congelado.
  this->co2_guard_.retain([this](const std::string &key) { return this->co2_source_key_(key); });
}

void Room::drop_reassigned_outputs_(const RoomConfig &config) {
  // El aviso de luz apagada cuenta para una salida: si cambia, empieza de cero.
  if (light_feed(config) != light_feed(this->config_)) this->light_off_ms_.reset();
  // La observación detallada y las órdenes no se trasladan a otra entidad que reutilice la clave.
  for (const auto &old : this->config_.output_sources) {
    const auto next = config.output_sources.find(old.first);
    if (next == config.output_sources.end() || old.second.device != next->second.device ||
        old.second.entity != next->second.entity) {
      if (old.first == light_feed(config)) this->light_off_ms_.reset();
      this->output_status_.erase(old.first);
      this->normal_levels_.erase(old.first);
      this->shortcut_level_applied_.erase(old.first);
      this->restore_levels_.erase(old.first);
      this->shortcut_echo_levels_.erase(old.first);
      this->manual_levels_pending_.erase(old.first);
    }
  }
  // Una clave reasignada no hereda las 24 h del equipo/entidad anterior.
  for (auto it = this->duties_.begin(); it != this->duties_.end();) {
    const auto old = this->config_.output_sources.find(it->first);
    const auto next = config.output_sources.find(it->first);
    if (next == config.output_sources.end() || old == this->config_.output_sources.end() ||
        old->second.device != next->second.device || old->second.entity != next->second.entity) {
      this->signals_.erase(it->first + "_duty");
      it = this->duties_.erase(it);
    } else {
      ++it;
    }
  }
  for (const auto &entry : config.output_sources) {
    if (this->duties_.emplace(entry.first, OutputDuty{}).second)
      this->signals_.set(entry.first + "_duty", NAN, 0);
  }
}

void Room::drop_removed_virtuals_(const RoomConfig &config) {
  // Un virtual que ya no está deja de figurar en la sala: se borran sus señales en vez de dejarlas colgadas.
  for (const auto &old : this->config_.virtuals) {
    bool kept = false;
    for (const auto &v : config.virtuals)
      kept = kept || v.id == old.id;
    if (kept)
      continue;
    for (const Variable variable : kVirtualVariables)
      this->signals_.erase(signal_key(old.id, variable));
    this->signals_.erase(old.id + "/vpd");
  }
}

void Room::release_removed_fans_(const std::vector<std::string> &old_fans) {
  const auto next_fans = this->config_.roles.find("ventilador");
  for (const auto &output : old_fans) {
    const bool kept = next_fans != this->config_.roles.end() &&
        std::find(next_fans->second.begin(), next_fans->second.end(), output) != next_fans->second.end();
    if (!kept || this->restricted_on_(output))
      this->arbiter_.set_base(output, false, "fin de ventilación", this->telemetry_ms_);
  }
}

void Room::rebuild_controllers_(const RoomConfig &config, bool same_measurement) {
  // Los controladores nuevos reclaman en el próximo tick; lo de los viejos (y el horario de luz, que
  // también reclama como controlador) se suelta acá para que nada quede prendido sin dueño.
  this->arbiter_.release_owner(Owner::CONTROLLER);
  for (const auto &old : this->controllers_) {
    bool kept = false;
    for (const auto &c : config.controllers) kept = kept || c.id == old.config().id;
    if (!kept) {
      this->alerts_.clear("sin-dato:" + old.config().id, 0);
    }
  }
  // Reconfigurar no reinicia los controladores: el que sigue con el mismo id y la misma variable conserva su estado.
  std::vector<Controller> previous = std::move(this->controllers_);
  this->controllers_.clear();
  for (const auto &c : config.controllers) {
    this->controllers_.emplace_back(c);
    for (const auto &old : previous) {
      if (old.config().id == c.id) {
        this->controllers_.back().inherit_state(old, same_measurement);
        break;
      }
    }
  }
  this->steps_.assign(this->controllers_.size(), ControllerStep{});
}

bool Room::rename_phase(const std::string &from, const std::string &to) {
  if (!this->phases_.rename(from, to)) return false;
  // El programa elegido sigue siendo el mismo: así la próxima configure no lo toma por otro y no corta la cola.
  auto program = this->config_.phase_programs.extract(from);
  if (!program.empty()) {
    program.key() = to;
    this->config_.phase_programs.insert(std::move(program));
  }
  for (auto &controller : this->controllers_) controller.rename_phase(from, to);
  this->lighting_.rename_phase(from, to);
  return true;
}

bool Room::set_phase(const std::string &name, const WallTime &wall, uint32_t now_ms, const std::string &cause) {
  if (this->phases_.find(name) == nullptr) return false;
  const std::string previous_program = this->program_selection_();
  for (auto &entry : this->duties_)
    this->advance_duty_(entry.first, entry.second, wall, now_ms);
  const std::string before = this->phases_.active().name;
  if (!this->phases_.activate(name))
    return false;
  this->cancel_changed_program_(previous_program);
  // Un objetivo de regla dura lo que dura la fase activa: al cambiarla vuelven los guardados.
  if (this->phases_.active().name != before) {
    for (auto &c : this->controllers_) c.clear_rule_targets();
    this->set_phase_light_override(-1);
  }
  this->lighting_.set_schedule(schedule_of(this->phases_.active()));
  for (auto &entry : this->duties_)
    this->advance_duty_(entry.first, entry.second, wall, now_ms);
  this->log_(LogKind::EVENT, "fase", name,
             !cause.empty() ? cause : this->phases_.scheduled_name() == name ? "programada" : "manual", wall, now_ms);
  return true;
}

void Room::set_phases(const PhaseTable &phases) {
  this->set_phases(phases, this->reception_wall_(this->telemetry_ms_), this->telemetry_ms_);
}

void Room::set_phases(const PhaseTable &phases, const WallTime &wall, uint32_t now_ms) {
  const std::string previous_program = this->program_selection_();
  for (auto &entry : this->duties_)
    this->advance_duty_(entry.first, entry.second, wall, now_ms);
  const auto &before = this->phases_.active();
  const auto &after = phases.active();
  if (before.name != after.name)
    this->set_phase_light_override(-1);
  this->phases_ = phases;
  this->cancel_changed_program_(previous_program);
  this->lighting_.set_schedule(schedule_of(this->phases_.active()));
  for (auto &entry : this->duties_)
    this->advance_duty_(entry.first, entry.second, wall, now_ms);
}

int32_t Room::ramp_day(const Phase &phase, const WallTime &wall) { return this->lighting_.ramp_day(phase, wall); }

std::vector<OutputView> Room::output_views(uint32_t now_ms) const {
  std::vector<OutputView> views;
  auto outputs = this->arbiter_.outputs();
  for (const auto &sent : this->sent_)
    if (std::find(outputs.begin(), outputs.end(), sent.first) == outputs.end())
      outputs.push_back(sent.first);
  for (const auto &out : outputs) {
    const auto sent = this->sent_.find(out);
    const Resolution r = this->arbiter_.resolve(out);
    if (!r.known && sent == this->sent_.end())
      continue;
    OutputView v;
    v.key = out;
    v.on = sent != this->sent_.end() && sent->second;
    if (r.known) {
      v.owner = r.cause.compare(0, 6, "riego:") == 0 ? "riego" : to_string(r.owner);
      v.cause = r.cause;
      v.since_s = ms_since(r.since_ms, now_ms) / 1000U;
    } else {
      v.owner = "base";
      const auto cause = this->sent_cause_.find(out);
      v.cause = cause == this->sent_cause_.end() ? "" : cause->second;
    }
    v.manual = this->arbiter_.has_claim(out, Owner::MANUAL, kManualClaimant);  // el riego manual no: tiene su "parar"
    if (v.manual) {
      const auto cmd = this->manual_hints_.find(out);
      if (cmd != this->manual_hints_.end()) v.manual_cmd = cmd->second;
    }
    if (v.manual && r.owner == Owner::MANUAL && r.claimant == kManualClaimant && r.duration_ms > 0) {
      const uint32_t elapsed = ms_since(r.since_ms, now_ms);
      v.manual_remaining_ms = elapsed >= r.duration_ms ? 0 : r.duration_ms - elapsed;
    }
    const auto observed = this->observed_.find(out);
    v.observed_known = observed != this->observed_.end();
    v.observed_on = v.observed_known && observed->second;
    const auto waiting = this->stagger_left_ms_.find(out);
    if (waiting != this->stagger_left_ms_.end() && waiting->second > 0)
      v.starts_in_s = (waiting->second + 999U) / 1000U;
    if (this->output_paused(out) || this->output_forced_on(out)) {
      v.on = this->output_forced_on(out); v.owner = "atajo"; v.cause = this->shortcut_name_;
      if (r.on != v.on) v.manual = false;
    }
    views.push_back(v);
  }
  return views;
}

bool Room::observed(const std::string &output, bool &on) const {
  const auto it = this->observed_.find(output);
  if (it == this->observed_.end())
    return false;
  on = it->second;
  return true;
}

const OutputDuty *Room::output_duty(const std::string &output) const {
  const auto it = this->duties_.find(output);
  return it == this->duties_.end() ? nullptr : &it->second;
}

OutputReport Room::last_reported_state(const std::string &output) const {
  const auto it = this->output_status_.find(output);
  return it == this->output_status_.end() ? OutputReport{} : it->second.reported;
}

OutputReport Room::reported_state(const std::string &output, uint32_t now_ms) const {
  OutputReport r = this->last_reported_state(output);
  r.on = false;
  r.on_ms = 0;
  r.has_on = this->observed_fresh_(output, now_ms, r.on);
  const auto at = this->observed_at_ms_.find(output);
  if (r.has_on && at != this->observed_at_ms_.end()) r.on_ms = at->second;
  r.has_mode = r.has_mode && ms_since(r.mode_ms, now_ms) <= this->signal_max_age_ms_;
  r.has_temp = r.has_temp && std::isfinite(r.temp) && ms_since(r.temp_ms, now_ms) <= this->signal_max_age_ms_;
  r.has_level = r.has_level && std::isfinite(r.level) && ms_since(r.level_ms, now_ms) <= this->signal_max_age_ms_;
  return r;
}

bool Room::sent_command(const std::string &output, Command &command) const {
  const auto it = this->output_status_.find(output);
  if (it == this->output_status_.end() || !it->second.has_command) return false;
  command = it->second.command; return true;
}

bool Room::command_in_grace(const std::string &output, uint32_t now_ms) const {
  const auto it = this->output_status_.find(output);
  return it != this->output_status_.end() && it->second.has_command &&
         ms_since(it->second.command_at_ms, now_ms) < 10000U;
}

OutputReport Room::effective_command(const std::string &output) const {
  const auto it = this->output_status_.find(output);
  return it == this->output_status_.end() ? OutputReport{} : it->second.expected;
}

WallTime Room::reception_wall_(uint32_t now_ms) const {
  WallTime w = this->telemetry_wall_;
  if (!w.valid) return w;
  const auto elapsed = ms_since(this->telemetry_ms_, now_ms) / 1000;
  w.epoch_s += elapsed;
  const int64_t local = static_cast<int64_t>(w.sec_of_day) + elapsed;
  w.day += static_cast<int32_t>(local / kSecondsPerDay); w.sec_of_day = local % kSecondsPerDay;
  return w;
}

void Room::on_sensor_unknown(const std::string &key, uint32_t now_ms) {
  this->signals_.set(key, NAN, now_ms);
  this->sensor_minutes_.receive(key, NAN, this->reception_wall_(now_ms), now_ms,
      [this](const LogRecord &r) { if (this->log_sink_) this->log_sink_->append(r); }, "unavailable");
  // Binario con estado unknown explicito: el unknown arranca acá; sólo uno sostenido levanta «Sin lectura».
  const auto sensor = this->sensors_.find(key);
  if (sensor != this->sensors_.end() && sensor->second.binary && !sensor->second.unknown) {
    sensor->second.unknown = true;
    sensor->second.unknown_since_ms = now_ms;
  }
  // Una puerta en unknown no se sabe si está abierta: el gas la trata como sin lectura (co2_door_unknown_).
  if (!binary_role_of(this->config_, key).empty() || this->binary_watch_.count(key) != 0)
    this->binary_watch_[key].unknown = true;
}

void Room::on_sensor(const std::string &key, float value, uint32_t now_ms, const WallTime &wall) {
  // La corrección del sensor (EntityLink::offset) va primero: recorte, rango plausible, control y log ven el valor corregido.
  const auto offset = this->config_.sensor_offsets.find(key);
  if (offset != this->config_.sensor_offsets.end() && std::isfinite(value)) value += offset->second;
  // El SHT4x puede dar humedad apenas arriba de 100: se recorta acá. Abajo de 0 no se recorta.
  const bool humidity = key.size() >= 3 && key.compare(key.size() - 3, 3, "/rh") == 0;
  if (humidity && std::isfinite(value) && value <= 105.0f)
    value = value > 100.0f ? 100.0f : value;
  // El guardián del CO2 ve la lectura cruda: una imposible también dice que el sensor está roto.
  if (this->co2_source_key_(key)) this->co2_guard_.on_reading(key, value, now_ms);
  // Un dato fuera del rango plausible (signal_table.h) entra como NaN: sin dato, igual que un sensor mudo.
  // Va después del recorte: un negativo y el 0 no son HR válida.
  const float received = value;
  value = plausible_reading(key, value);
  const std::string invalid_alert = "lectura-invalida:" + key;
  if (std::isfinite(received) && !std::isfinite(value)) {
    const auto sensor = this->sensors_.find(key);
    const std::string device = sensor == this->sensors_.end() ? device_of(key) : sensor->second.source.device;
    this->alerts_.raise(invalid_alert, "Lectura descartada fuera de rango: " + key + " = " + std::to_string(received),
                        now_ms, "senal\n" + key, device, "La lectura volvió al rango válido: " + key);
  } else if (std::isfinite(value)) {
    this->alerts_.recover(invalid_alert, now_ms);
  }
  // El espacio de nombres de las derivadas pertenece a las salidas.
  const bool derived = key.size() > 5 && key.compare(key.size() - 5, 5, "_duty") == 0 &&
                       this->duties_.count(key.substr(0, key.size() - 5)) != 0;
  if (!derived) {
    this->sensor_minutes_.receive(key, value, wall, now_ms,
        [this](const LogRecord &r) { if (this->log_sink_) this->log_sink_->append(r); });
    this->signals_.set(key, value, now_ms);
    const auto sensor = this->sensors_.find(key);
    if (sensor != this->sensors_.end() && std::isfinite(value)) {
      sensor->second.since_ms = now_ms;
      sensor->second.overdue = false;
      sensor->second.unknown = false;
      this->alerts_.recover("sin-lectura:" + key, now_ms);
    }
  }
  // Puerta y falla: cada apertura o encendido es una vuelta nueva (seq), así el aviso de una no tapa la siguiente.
  const std::string binary_role = binary_role_of(this->config_, key);
  if (std::isfinite(value) && (!binary_role.empty() || this->binary_watch_.count(key) != 0)) {
    BinaryWatch &watch = this->binary_watch_[key];
    if (!binary_role.empty()) watch.role = binary_role;
    watch.unknown = false;
    const bool on = value > 0.5f;
    if (on && !watch.on) {
      watch.on = true;
      watch.on_since_ms = now_ms;
      watch.seq++;
      watch.alerted = false;
    } else if (!on && watch.on) {
      watch.on = false;
      // Si la apertura nunca llegó a avisar, no hay aviso vivo y recover no hace nada.
      this->alerts_.recover(watch.role + ":" + key + "#" + std::to_string(watch.seq), now_ms);
    }
  }
  const auto sensor = this->sensors_.find(key);
  this->on_device_seen(sensor == this->sensors_.end() ? device_of(key) : sensor->second.source.device, now_ms);
}

void Room::on_sensor(const std::string &key, float value, uint32_t now_ms) {
  this->on_sensor(key, value, now_ms, this->reception_wall_(now_ms));
}

std::string Room::output_device_(const std::string &output) const {
  const auto source = this->config_.output_sources.find(output);
  return source == this->config_.output_sources.end() ? device_of(output) : source->second.device;
}

DutyTimeContext Room::duty_context_(const WallTime &wall) const {
  DutyTimeContext context;
  context.valid = wall.valid;
  context.epoch_s = wall.epoch_s;
  if (wall.valid)
    context.utc_offset_s = static_cast<int32_t>(static_cast<int64_t>(wall.day) * kSecondsPerDay +
                                                wall.sec_of_day - wall.epoch_s);
  const Phase &phase = this->phases_.active();
  context.lights_on_minute = phase.lights_on_minute;
  context.light_minutes = phase.light_minutes;
  return context;
}

void Room::advance_duty_(const std::string &output, OutputDuty &duty, const WallTime &wall, uint32_t now_ms) {
  duty.advance(now_ms, !this->alerts_.device_silent(this->output_device_(output), now_ms),
               this->duty_context_(wall));
}

void Room::update_duty_(const std::string &output, OutputDuty &duty, const WallTime &wall, uint32_t now_ms) {
  this->advance_duty_(output, duty, wall, now_ms);
  this->signals_.set(output + "_duty", duty.percent(), now_ms);
}

void Room::on_device_seen(const std::string &device, uint32_t now_ms) {
  // Comprobar el silencio ANTES de refrescarlo: una vuelta antes del tick no tapa un hueco.
  for (auto &entry : this->duties_) {
    if (this->output_device_(entry.first) == device)
      this->update_duty_(entry.first, entry.second, this->reception_wall_(now_ms), now_ms);
  }
  this->alerts_.device_seen(device, now_ms);
}

void Room::on_device_unknown(const std::string &output, uint32_t now_ms, const char *cause) {
  this->on_device_unknown(output, this->reception_wall_(now_ms), now_ms, cause);
}

void Room::on_device_unknown(const std::string &output, const WallTime &wall,
                             uint32_t now_ms, const char *cause) {
  const auto seen = this->observed_.find(output);
  // Perdida de vista una salida prendida no se sabe cuándo paró: el OFF cuenta desde ahora.
  if (seen != this->observed_.end() && seen->second && this->master_hold_ms_ != 0) this->off_since_[output] = now_ms;
  const bool was_known = this->observed_.erase(output) != 0;
  this->observed_at_ms_.erase(output);
  this->refresh_master_holds_(now_ms);
  if (was_known) this->log_(LogKind::STATE, output, "unknown", cause, wall, now_ms);
  const auto status = this->output_status_.find(output);
  if (status != this->output_status_.end()) {
    auto &report = status->second.reported;
    report.has_mode = report.has_temp = report.has_level = false;
  }
  this->shortcut_level_applied_.erase(output);
  this->duties_[output].advance(now_ms, false, this->duty_context_(wall));
  this->signals_.set(output + "_duty", NAN, now_ms);
}

void Room::forget_sent(const std::string &output) {
  this->sent_.erase(output);
  this->shortcut_level_applied_.erase(output);
  this->output_status_[output].hint.clear();
  this->mismatch_since_ms_.erase(output);
}

void Room::on_device_state(const std::string &output, bool on, const WallTime &wall, uint32_t now_ms) {
  this->on_device_seen(this->output_device_(output), now_ms);
  auto &duty = this->duties_[output];
  duty.observe(on, now_ms, this->duty_context_(wall));
  this->signals_.set(output + "_duty", duty.percent(), now_ms);
  const auto it = this->observed_.find(output);
  if (it == this->observed_.end() || it->second != on)
    this->log_(LogKind::STATE, output, on ? "on" : "off", "", wall, now_ms);
  if (on && (output == this->config_.light_lamps_key || output == this->config_.light_power_key)) {
    // Prendida después del hueco: el nodo no la apagó, y un OFF que venga ahora es de alguien.
    const auto contact = this->node_contact_.find(this->output_device_(output));
    if (contact != this->node_contact_.end()) contact->second.gap_end = 0;
  }
  if (output == this->config_.light_lamps_key) {
    if (on) {
      this->lamps_cut_ms_ = 0;
    } else if ((it == this->observed_.end() || it->second) && this->output_sent_on(output)) {
      // De ON a OFF sin que el master lo apagara: lo cortó el nodo solo (se repone como tras un reinicio) o alguien.
      if (this->node_cut_itself_(output, wall)) {
        this->note_node_restart(this->output_device_(output), true, now_ms, now_ms);
        this->log_(LogKind::EVENT, output, "corte del nodo", "sin latido del master", wall, now_ms);
      } else if (it != this->observed_.end()) {
        this->lamps_cut_ms_ = now_ms == 0 ? 1 : now_ms;
        // El ON de la recuperación ya las había prendido: no se insiste.
        if (this->lamps_restart_sent_ms_ != 0) this->lamps_restart_ = LampsRestart::NONE;
      }
    }
  }
  // Un OFF después de perder la observación cuenta desde ahora; repetir un OFF conocido no reinicia el plazo.
  if (on) this->off_since_.erase(output);
  else if ((it == this->observed_.end() || it->second) && this->master_hold_ms_ != 0) {
    this->off_since_[output] = now_ms;
    // El ON anterior ya no prueba lo que tiene esta salida: el dueño vigente debe poder reenviarlo al vencer.
    if (this->master_guard_.count(output) && this->output_sent_on(output)) this->forget_sent(output);
  }
  this->observed_[output] = on;
  this->observed_at_ms_[output] = now_ms;
  this->refresh_master_holds_(now_ms);
  auto &report = this->output_status_[output].reported;
  report.has_on = true;
  report.on = on;
  report.on_ms = now_ms;
  if (!on) {
    this->pending_off_.erase(output);
    // Apagada, la bomba ya no tiene un plazo en curso: uno viejo no vale para la próxima espera.
    this->output_status_[output].pump_timer.reset();
  }
}

void Room::on_irrigation_pump_timer(const std::string &output, uint32_t left_ms, uint32_t now_ms) {
  if (left_ms == 0 || (output != this->config_.irrigation.pump &&
      !(this->irrigation_.running() && output == this->irrigation_.running_pump()))) return;
  auto &timer = this->output_status_[output].pump_timer;
  if (!timer) timer = OutputStatus::PumpTimer{now_ms, left_ms};
}

std::optional<uint32_t> Room::pump_timer_left_ms_(const std::string &output, uint32_t now_ms) const {
  const auto it = this->output_status_.find(output);
  if (it == this->output_status_.end() || !it->second.pump_timer) return std::nullopt;
  const auto &timer = *it->second.pump_timer;
  // El equipo arma su plazo al recibir la orden, no cuando el master la manda: un margen evita cerrar la válvula antes.
  const uint32_t total = timer.duration_ms + kPumpTimerGraceMs;
  return total - std::min(total, ms_since(timer.since_ms, now_ms));
}

// Lo que falta para vencer la espera del apagado de la bomba de un cierre en espera: su plazo o, sin plazo conocido, el de respaldo.
uint32_t Room::recovery_wait_left_ms_(uint32_t now_ms) const {
  const auto timer_left = this->pump_timer_left_ms_(this->config_.irrigation.pump, now_ms);
  if (timer_left) return *timer_left;
  const uint32_t elapsed = ms_since(this->irrigation_recovery_->since_ms, now_ms);
  const uint32_t limit = this->config_.irrigation.confirm_timeout_ms;
  return elapsed >= limit ? 0 : limit - elapsed;
}

void Room::on_device_report(const std::string &output, const OutputReport &report,
                            const WallTime &wall, uint32_t now_ms) {
  if (report.has_on) this->on_device_state(output, report.on, wall, now_ms);
  auto &stored = this->output_status_[output].reported;
  if (report.has_mode) { stored.has_mode = !report.mode.empty(); stored.mode = report.mode; stored.mode_ms = now_ms; }
  if (report.has_temp) { stored.has_temp = std::isfinite(report.temp); stored.temp = report.temp; stored.temp_ms = now_ms; }
  if (report.has_level) {
    stored.has_level = std::isfinite(report.level) && report.level >= 0 && report.level <= 100;
    stored.level = report.level; stored.level_ms = now_ms;
    if (stored.has_level) {
      const auto *action = this->shortcut_action_(output);
      // El eco del DIM impuesto no reemplaza el nivel que habrá que restaurar.
      // También vale antes de la primera orden local: el nodo conserva X tras reiniciar el master.
      bool echo = false;
      if (action != nullptr && shortcut_sets_level(*action)) {
        Command imposed; imposed.output = output; imposed.kind = CommandKind::DIM;
        imposed.level_pct = action->percent;
        const auto expected = this->io_ != nullptr ? this->io_->expected_report(imposed) : OutputReport{};
        const float level = expected.has_level ? expected.level : imposed.level_pct;
        echo = std::fabs(report.level - level) < 0.0001f;
      }
      const auto previous = this->shortcut_echo_levels_.find(output);
      // Confirmar el normal no agota las respuestas anteriores que aún pueden estar en vuelo.
      echo = echo || (previous != this->shortcut_echo_levels_.end() &&
                      std::fabs(report.level - previous->second) < 0.0001f);
      if (!echo && this->config_.dimmable_outputs.count(output)) {
        this->normal_levels_[output] = report.level;
        this->shortcut_level_applied_.erase(output);
      }
    }
  }
}

bool Room::observed_fresh_(const std::string &output, uint32_t now_ms, bool &on) const {
  const auto at = this->observed_at_ms_.find(output);
  return at != this->observed_at_ms_.end() && ms_since(at->second, now_ms) <= this->signal_max_age_ms_ &&
         this->observed(output, on);
}

bool Room::exhaust_safe_(uint32_t now_ms) const {
  const auto found = this->config_.roles.find(kExhaustRole);
  if (found == this->config_.roles.end() || found->second.empty())
    return true;
  for (const auto &out : found->second) {
    bool on = true;
    const Resolution resolved = this->arbiter_.resolve(out);
    if (!this->observed_fresh_(out, now_ms, on) || on || this->output_forced_on(out) ||
        (!this->output_paused(out) && resolved.known && resolved.on))
      return false;
  }
  return true;
}

void Room::release_reassigned_outputs(const std::set<std::string> &outputs, const std::set<std::string> &same_binding,
                                      const std::set<std::string> &causes, uint32_t now_ms) {
  this->arbiter_.release_rules(causes, now_ms);
  for (const auto &key : outputs) {
    // Las tareas manuales activas usan el mismo reclamo que un control manual del borne.
    const bool known = this->arbiter_.resolve(key).known || this->sent_.count(key);
    this->manual_release(key);
    this->arbiter_.forget(key);
    if (same_binding.count(key)) {
      if (known) this->arbiter_.set_base(key, false, "función reasignada", now_ms);
    } else {
      this->sent_.erase(key);
      this->sent_cause_.erase(key);
      this->pending_off_.erase(key);
      this->mismatch_since_ms_.erase(key);
      this->last_resend_ms_.erase(key);
    }
  }
  this->direct_.erase(std::remove_if(this->direct_.begin(), this->direct_.end(), [&](const auto &entry) {
    return outputs.count(entry.second.output) || causes.count(entry.second.cause);
  }), this->direct_.end());
  this->lighting_.release_rule_level(causes);
}

bool Room::output_on_(const std::string &output) const {
  const auto obs = this->observed_.find(output);
  if (obs != this->observed_.end())
    return obs->second;
  const auto sent = this->sent_.find(output);
  return sent != this->sent_.end() && sent->second;
}

bool Room::valve_sent_open_(uint32_t now_ms) const {
  for (const auto &valve : this->irrigation_.interlock_valves()) {
    const auto sent = this->sent_.find(valve);
    bool on = false;
    if (sent != this->sent_.end() && sent->second && this->observed_fresh_(valve, now_ms, on) && on)
      return true;
  }
  return false;
}

Controller *Room::controller_(const std::string &id) {
  for (auto &c : this->controllers_) {
    if (c.config().id == id)
      return &c;
  }
  return nullptr;
}

void Room::log_(LogKind kind, const std::string &id, const std::string &value, const std::string &cause,
                const WallTime &wall, uint32_t now_ms) {
  if (this->log_sink_ == nullptr)
    return;
  LogRecord r;
  r.time_valid = wall.valid;
  r.epoch_s = wall.valid ? wall.epoch_s : 0;
  r.day = wall.day;
  r.sec_of_day = wall.sec_of_day;
  r.ms = now_ms;
  r.kind = kind;
  r.id = id;
  r.value = value;
  r.cause = cause;
  this->log_sink_->append(r);
}

void Room::publish_virtuals_(uint32_t now_ms) {
  for (const size_t index : this->virtual_order_) {
    const VirtualSensor &v = this->config_.virtuals[index];
    for (const Variable variable : kVirtualVariables) {
      const std::string key = signal_key(v.id, variable);
      float value = NAN;
      if (source_value(this->signals_, v.source, variable, now_ms, value)) {
        this->signals_.set(key, value, now_ms);
      } else if (this->signals_.get(key, now_ms, value)) {
        // Sus puntos se vencieron: el virtual vence en este mismo tick. Sin esto, cada tick lo re-fecharía y
        // seguiría vivo otros 180 s con un dato que ya no existe.
        this->signals_.set(key, NAN, now_ms);
      }
    }
  }
}

void Room::hold_fan_base_(uint32_t now_ms) {
  // La ventilación tiene una base permanente; manuales y reglas con duración conservan prioridad.
  const auto fans = this->config_.roles.find("ventilador");
  if (fans != this->config_.roles.end()) for (const auto &out : fans->second) {
    const bool allowed = !this->restricted_on_(out);
    this->arbiter_.set_base(out, allowed, allowed ? "ventilación" : "ventilación omitida: salida CO2 o riego", now_ms);
  }
}

void Room::begin_tick_(const WallTime &wall, uint32_t now_ms) {
  if (!this->boot_seen_) { this->boot_seen_ = true; this->boot_ms_ = now_ms; }
  this->telemetry_wall_ = wall; this->telemetry_ms_ = now_ms;
  this->sensor_minutes_.tick(wall, now_ms,
      [this](const LogRecord &r) { if (this->log_sink_) this->log_sink_->append(r); });
  this->alerts_.set_time(wall);
  // La prueba de riego vence sola: el reclamo del árbitro ya apaga la salida en este tick.
  if (this->test_.active && now_ms - this->test_.start_ms >= this->test_.duration_ms) this->test_ = IrrigationTest();
  for (auto it = this->observed_at_ms_.begin(); it != this->observed_at_ms_.end();) {
    if (ms_since(it->second, now_ms) > this->signal_max_age_ms_) {
      const auto seen = this->observed_.find(it->first);
      if (seen != this->observed_.end() && seen->second && this->master_hold_ms_ != 0) this->off_since_[it->first] = now_ms;
      if (this->observed_.erase(it->first))
        this->log_(LogKind::STATE, it->first, "unknown", "silencio", wall, now_ms);
      it = this->observed_at_ms_.erase(it);
    } else {
      ++it;
    }
  }
  this->refresh_master_holds_(now_ms);
  // Caducidad latcheada: millis no revive parámetros que ya vencieron.
  for (auto &entry : this->output_status_) {
    auto &report = entry.second.reported;
    if (report.has_mode && ms_since(report.mode_ms, now_ms) > this->signal_max_age_ms_) report.has_mode = false;
    if (report.has_temp && ms_since(report.temp_ms, now_ms) > this->signal_max_age_ms_) report.has_temp = false;
    if (report.has_level && ms_since(report.level_ms, now_ms) > this->signal_max_age_ms_) report.has_level = false;
  }
  // Publicar antes de evaluar SENSOR y de que Master muestree datalog/grafico.
  for (auto &entry : this->duties_)
    this->update_duty_(entry.first, entry.second, wall, now_ms);
  this->signals_.sweep(now_ms);
  this->publish_virtuals_(now_ms);  // después del sweep, antes de reglas y controladores: los ven en este tick
  this->signals_.publish_vpd(now_ms);
  this->alerts_.sweep(now_ms);
  this->one_shot_.clear();
  this->switch_seq_.clear();
  this->action_seq_ = 0;
}

void Room::tick(const WallTime &wall, uint32_t now_ms) {
  TickPlan plan;
  this->begin_tick_(wall, now_ms);
  this->hold_fan_base_(now_ms);

  // Luz 1/4: estado de este tick (horario o sensor). Sólo decide; las reglas lo ven con su evento.
  const LightEvent event = this->sense_light_(wall, now_ms);
  const int32_t climate_day = this->ramp_day(this->phases_.active(), wall);

  this->run_rules_(event, wall, now_ms);

  // Programa de riego: pide sus turnos vencidos antes de que irrigation arranque jobs este tick.
  this->run_program_(wall, now_ms);

  // Journal de corridas de hoy: se vacía al cambiar de día, antes de que arranque el riego de este tick.
  if (wall.valid && wall.day != this->journal_day_) {
    this->irrigation_.clear_runs();
    this->journal_day_ = wall.day;
  }

  this->step_irrigation_(wall, now_ms, plan);

  // Luz 2/4: el horario reclama el rol luz antes que los controladores; el gas mira la luz ya resuelta.
  this->claim_light_schedule_(now_ms);
  this->step_controllers_(wall, now_ms, climate_day, plan);
  this->step_co2_guard_(wall, now_ms);

  this->settle_arbiter_(now_ms, plan);
  this->dispatch_(wall, now_ms, plan);

  // Flujo de la bomba y dispositivos callados
  this->observe_pump_flow_(now_ms);
  this->alerts_.check_devices(now_ms);
  this->check_readings_(wall, now_ms);
  this->check_binary_(now_ms);
  this->check_pairs_(wall, now_ms);
  this->check_relative_(wall, now_ms);
  this->check_temp_(wall, now_ms);
  this->check_rh_(wall, now_ms);
  this->check_lamp_height_(now_ms);
  this->check_light_night_(wall, now_ms);
  this->check_lamp_drop_(now_ms);
  this->check_duty_high_(wall, now_ms);
  this->check_lamps_restart_(wall, now_ms);
  this->check_light_off_(wall, now_ms);
  if (!this->lighting_.maintenance()) this->alerts_.recover("luz-mantenimiento", now_ms);
  this->alert_long_manual_(now_ms);
}

}  // namespace cp
