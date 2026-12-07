#include "irrigation.h"

#include <algorithm>
#include <cstdio>

#include "clock.h"

namespace cp {

std::vector<std::string> Irrigation::cancel_program_queue() {
  std::vector<std::string> slots;
  this->queue_.erase(std::remove_if(this->queue_.begin(), this->queue_.end(), [&slots](const Job &job) {
    if (job.slot.rfind("prog:", 0) != 0) return false;
    slots.push_back(job.slot);
    return true;
  }), this->queue_.end());
  return slots;
}

void Irrigation::reconfigure(IrrigationConfig config) {
  this->config_ = std::move(config);
  const size_t zones = this->zones_();
  this->queue_.erase(std::remove_if(this->queue_.begin(), this->queue_.end(),
                                    [zones](const Job &job) { return static_cast<size_t>(job.zone) > zones; }),
                     this->queue_.end());
}

bool Irrigation::request(int zone, uint32_t duration_ms, Owner owner, const std::string &cause,
                         const std::string &slot, int32_t day) {
  if (zone < 1 || static_cast<size_t>(zone) > this->zones_() || duration_ms == 0 ||
      (!this->config_.zone_valves.empty() && this->valve_of_(zone).empty()))
    return false;
  const uint32_t requested_ms = duration_ms;  // sin cebado: es lo que el estado muestra como minutos de la corrida
  const size_t index = static_cast<size_t>(zone - 1);
  if (index < this->config_.prime_s.size()) {
    const uint64_t total = static_cast<uint64_t>(duration_ms) + static_cast<uint64_t>(this->config_.prime_s[index]) * 1000U;
    duration_ms = total > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(total);
  }
  // Un lugar por zona: si ya está en cola, el pedido nuevo reemplaza al encolado en su mismo lugar.
  for (Job &job : this->queue_) {
    if (job.zone == zone) {
      job.duration_ms = duration_ms;
      job.requested_ms = requested_ms;
      job.owner = owner;
      job.cause = cause;
      job.slot = slot;
      job.day = day;
      return true;
    }
  }
  // Riega sin parada pendiente: no se duplica. Si hay un pedido explícito detrás de sí misma,
  // el bloque anterior reemplaza ese turno en su lugar.
  if (this->running() && !this->stop_requested_ && this->current_.zone == zone)
    return true;
  if (this->queue_full()) return false;
  this->queue_.push_back(Job{zone, duration_ms, owner, cause, "", "", requested_ms, slot, day, 0});
  return true;
}

void Irrigation::stop_all() {
  this->queue_.clear();
  if (this->running()) {
    for (Run &run : this->runs_)
      if (run.id == this->current_.run_id && !run.completed) run.interrupted = run.stopped = true;
  }
  if (this->stage_ == Stage::PAUSED) {
    this->release_paused_claims_ = true;
    this->stage_ = Stage::IDLE;
    this->stop_requested_ = false;
    this->pause_requested_ = false;
    this->pause_stopping_ = false;
    this->resume_requested_ = false;
    this->paused_remaining_ms_ = 0;
  } else if (this->running()) {
    this->pause_requested_ = false;
    this->pause_stopping_ = false;
    this->resume_requested_ = false;
    this->paused_remaining_ms_ = 0;
    this->stop_requested_ = true;
  }
}

bool Irrigation::valve_off_requested(const std::string &valve, const std::string &cause) {
  if (this->stage_ != Stage::PUMPING || this->stop_requested_ || this->pause_requested_ || this->current_.pump.empty() ||
      valve.empty() || valve != this->current_.valve)
    return false;
  this->stop_requested_ = true;
  for (Run &run : this->runs_)
    if (run.id == this->current_.run_id) run.cut = cause;
  return true;
}

bool Irrigation::cancel_resume() {
  if (this->stage_ != Stage::PAUSED || !this->resume_requested_)
    return false;
  this->resume_requested_ = false;
  return true;
}

bool Irrigation::pause(uint32_t now_ms) {
  if (!this->running() || this->stop_requested_ || this->pause_requested_ || this->stage_ == Stage::PAUSED ||
      this->stage_ == Stage::PUMP_STOPPED || this->stage_ == Stage::VALVE_CLOSED)
    return false;
  const int64_t remaining = this->stage_ == Stage::VALVE_OPEN
                                ? this->current_.duration_ms
                                : this->remaining_ms(now_ms);
  if (remaining <= 0)
    return false;
  this->paused_remaining_ms_ = static_cast<uint32_t>(remaining);
  this->pause_requested_ = true;
  this->pause_stopping_ = false;
  return true;
}

bool Irrigation::resume() {
  if (this->stage_ != Stage::PAUSED || this->resume_requested_)
    return false;
  this->resume_requested_ = true;
  return true;
}

bool Irrigation::pause_warning_due(uint32_t now_ms) {
  if (!this->paused() || this->pause_warned_ || now_ms - this->paused_since_ms_ < kPausaAvisoMs) return false;
  this->pause_warned_ = true;
  return true;
}

bool Irrigation::controls_output(const std::string &output) const {
  if (!this->running() || output.empty())
    return false;
  if (output == this->current_.pump || output == this->current_.valve || output == this->config_.pump)
    return true;
  return std::find(this->config_.zone_valves.begin(), this->config_.zone_valves.end(), output) !=
         this->config_.zone_valves.end();
}

std::string Irrigation::cause_of_(const Job &job) const {
  return "riego:zona" + std::to_string(job.zone) + (job.cause.empty() ? "" : " " + job.cause);
}

void Irrigation::start_next_(uint32_t now_ms, Arbiter &arbiter, const StartGuard &guard) {
  if (this->starts_blocked_)
    return;
  while (!this->queue_.empty()) {
    Job job = this->queue_.front();
    this->queue_.pop_front();
    if (static_cast<size_t>(job.zone) > this->zones_())
      continue;
    // No consumir al encolar: una cola cancelada no inició. Guardar antes del primer reclamo ON.
    if (!job.slot.empty() && guard && !guard(job.slot, job.day))
      continue;
    job.run_id = ++this->run_seq_;
    this->runs_.push_back(Run{job.run_id, job.zone, job.owner, job.requested_ms, job.slot, std::string(), false, std::string()});
    job.valve = this->valve_of_(job.zone);
    // Con presostato la bomba la tiene el cuarto: el job sale sin bomba y sólo abre su válvula.
    job.pump = this->config_.pressure_switch ? std::string() : this->config_.pump;
    this->current_ = job;
    this->cutoff_unconfirmed_ = false;
    this->stop_requested_ = false;
    this->pause_requested_ = false;
    this->pause_stopping_ = false;
    this->resume_requested_ = false;
    this->paused_remaining_ms_ = 0;
    if (job.valve.empty()) {
      // Sólo bomba: no hay válvula que abrir antes; M min se cuentan desde que prende.
      arbiter.claim(job.pump, job.owner, kIrrigationClaimant, true, this->cause_of_(job), now_ms);
      this->stage_ = Stage::PUMPING;
    } else {
      arbiter.claim(job.valve, job.owner, kIrrigationClaimant, true, this->cause_of_(job), now_ms);
      this->stage_ = Stage::VALVE_OPEN;
    }
    this->stage_since_ms_ = now_ms;
    return;
  }
}

void Irrigation::tick(uint32_t now_ms, Arbiter &arbiter, const std::map<std::string, bool> *observed,
                      const std::map<std::string, uint32_t> *observed_at, const StartGuard &guard,
                      std::optional<uint32_t> pump_timer_left_ms) {
  this->valve_unconfirmed_zone_ = 0;
  this->confirm_timeout_zone_ = 0;
  this->confirm_timeout_cause_.clear();
  this->pump_stop_timed_out_ = false;
  this->queue_aborted_ = 0;
  const auto closed = [&](const std::string &output, bool after_request = true) {
    if (output.empty())
      return true;
    if (observed == nullptr || observed_at == nullptr)
      return false;
    const auto state = observed->find(output);
    const auto at = observed_at->find(output);
    return state != observed->end() && !state->second && at != observed_at->end() &&
           (!after_request || ms_since(at->second, now_ms) <= ms_since(this->stage_since_ms_, now_ms));
  };
  const auto valve_open = [&]() {
    if (observed == nullptr || observed_at == nullptr)
      return false;
    const auto state = observed->find(this->current_.valve);
    const auto at = observed_at->find(this->current_.valve);
    return state != observed->end() && state->second && at != observed_at->end() &&
           ms_since(at->second, now_ms) <= this->config_.signal_max_age_ms &&
           ms_since(at->second, now_ms) <= ms_since(this->stage_since_ms_, now_ms);
  };
  if (this->stage_ == Stage::IDLE) {
    if (this->release_paused_claims_) {
      if (!this->current_.valve.empty())
        arbiter.release(this->current_.valve, this->current_.owner, kIrrigationClaimant);
      if (!this->current_.pump.empty())
        arbiter.release(this->current_.pump, this->current_.owner, kIrrigationClaimant);
      this->current_ = Job{0, 0, Owner::RULE, "", "", "", 0, "", INT32_MIN, 0};
      this->release_paused_claims_ = false;
      this->start_next_(now_ms, arbiter, guard);
      return;
    }
    if (this->cut_hold_) {
      // Vencida la espera de la bomba sin confirmación, la cola no abre la zona siguiente hasta ver cerrada la anterior
      // y apagada su bomba. Vencida la espera sin verlo, la cola no sigue: la bomba no saldría de su corte.
      if (closed(this->current_.valve) && closed(this->current_.pump)) {
        this->cut_hold_ = false;
      } else {
        if (ms_since(this->stage_since_ms_, now_ms) >= this->config_.confirm_timeout_ms) {
          this->cut_hold_ = false;
          this->queue_aborted_ = this->abort_queue();
        }
        return;
      }
    }
    this->start_next_(now_ms, arbiter, guard);
    return;
  }
  if (this->stage_ == Stage::PAUSED) {
    if (!this->resume_requested_)
      return;
    // Con la bomba bloqueada (un cierre espera su apagado) reanudar abriría la zona sin agua y gastaría el tiempo: el pedido
    // queda pendiente hasta que se libere.
    if (this->starts_blocked_)
      return;
    this->resume_requested_ = false;
    this->current_.duration_ms = this->paused_remaining_ms_;
    this->paused_remaining_ms_ = 0;
    this->pause_requested_ = false;
    this->pause_stopping_ = false;
    this->stop_requested_ = false;
    for (Run &run : this->runs_)
      if (run.id == this->current_.run_id) run.end_confirmed = false;
    if (this->current_.duration_ms == 0) {
      // Pausada con el tiempo ya cumplido: no queda nada por correr, así que la corrida terminó.
      this->mark_completed_(this->current_.run_id);
      this->stage_ = Stage::IDLE;
      this->current_ = Job{0, 0, Owner::RULE, "", "", "", 0, "", INT32_MIN, 0};
      this->start_next_(now_ms, arbiter, guard);
    } else if (this->current_.valve.empty()) {
      arbiter.claim(this->current_.pump, this->current_.owner, kIrrigationClaimant, true,
                    this->cause_of_(this->current_), now_ms);
      this->stage_ = Stage::PUMPING;
      this->stage_since_ms_ = now_ms;
    } else {
      arbiter.claim(this->current_.valve, this->current_.owner, kIrrigationClaimant, true,
                    this->cause_of_(this->current_), now_ms);
      this->stage_ = Stage::VALVE_OPEN;
      this->stage_since_ms_ = now_ms;
    }
    return;
  }

  const Job &job = this->current_;
  const std::string cause = this->cause_of_(job);
  const uint32_t elapsed = ms_since(this->stage_since_ms_, now_ms);

  switch (this->stage_) {
    case Stage::VALVE_OPEN:
      if (job.pump.empty()) {
        // Sin bomba mandada el agua corre desde que la válvula confirma abierta: M min se cuentan desde ahí.
        if (this->stop_requested_ || this->pause_requested_) {
          arbiter.claim(job.valve, job.owner, kIrrigationClaimant, false, cause, now_ms);
          this->stage_ = Stage::VALVE_CLOSED;
          this->stage_since_ms_ = now_ms;
          this->pause_stopping_ = this->pause_requested_;
        } else if (valve_open()) {
          this->stage_ = Stage::PUMPING;
          this->stage_since_ms_ = now_ms;
        } else if (elapsed > this->config_.signal_max_age_ms) {
          // Sin confirmación en la edad máxima de señal: Room avisa; la espera sigue como en modo bomba.
          this->valve_unconfirmed_zone_ = job.zone;
        }
      } else if (this->stop_requested_ || this->pause_requested_) {
        arbiter.claim(job.pump, job.owner, kIrrigationClaimant, false, cause, now_ms);
        this->stage_ = Stage::PUMP_STOPPED;
        this->stage_since_ms_ = now_ms;
        this->pause_stopping_ = this->pause_requested_;
      } else if (elapsed >= kValveLeadMs && valve_open()) {
        arbiter.claim(job.pump, job.owner, kIrrigationClaimant, true, cause, now_ms);
        this->stage_ = Stage::PUMPING;
        this->stage_since_ms_ = now_ms;
      } else if (elapsed >= this->config_.confirm_timeout_ms) {
        // La bomba nunca se pidió: soltar la válvula no la deja contra la válvula cerrada.
        this->cut_unconfirmed_("la válvula abierta", arbiter, now_ms, this->config_.confirm_timeout_ms);
      }
      break;
    case Stage::PUMPING:
      // Último contacto del nodo con la válvula o la bomba de la corrida: si el cierre no se confirma, acota lo regado.
      if (observed != nullptr && observed_at != nullptr) {
        for (const std::string *output : {&job.valve, &job.pump}) {
          const auto at = observed_at->find(*output);
          if (output->empty() || at == observed_at->end() || observed->find(*output) == observed->end()) continue;
          const uint32_t age = ms_since(at->second, now_ms);
          const uint32_t seen = std::min(age >= elapsed ? 0U : elapsed - age, job.duration_ms);
          for (Run &run : this->runs_)
            if (run.id == job.run_id) run.contact_ms = std::max(run.contact_ms, run.effective_ms + seen);
        }
      }
      if (this->stop_requested_ || this->pause_requested_ || elapsed >= job.duration_ms) {
        for (Run &run : this->runs_) {
          if (run.id != job.run_id) continue;
          run.effective_ms = this->run_effective_ms(run, now_ms);
          if (this->stop_requested_) run.interrupted = true;
        }
      }
      // Completa sólo si el tiempo se cumplió sin parada ni pausa pedida en este tick.
      if (elapsed >= job.duration_ms && !this->stop_requested_ && !this->pause_requested_)
        this->mark_completed_(job.run_id);
      if ((this->stop_requested_ || this->pause_requested_ || elapsed >= job.duration_ms) && job.pump.empty()) {
        arbiter.claim(job.valve, job.owner, kIrrigationClaimant, false, cause, now_ms);
        this->stage_ = Stage::VALVE_CLOSED;
        this->stage_since_ms_ = now_ms;
        this->pause_stopping_ = this->pause_requested_;
      } else if (this->stop_requested_ || this->pause_requested_ || elapsed >= job.duration_ms) {
        arbiter.claim(job.pump, job.owner, kIrrigationClaimant, false, cause, now_ms);
        this->stage_ = job.valve.empty() ? Stage::VALVE_CLOSED : Stage::PUMP_STOPPED;
        this->stage_since_ms_ = now_ms;
        this->pause_stopping_ = this->pause_requested_;
      }
      break;
    case Stage::PUMP_STOPPED:
      if (elapsed >= kValveLeadMs && closed(job.pump)) {
        arbiter.claim(job.valve, job.owner, kIrrigationClaimant, false, cause, now_ms);
        this->stage_ = Stage::VALVE_CLOSED;
        this->stage_since_ms_ = now_ms;
      } else if (this->pump_stop_wait_ms(now_ms, pump_timer_left_ms) == 0) {
        // El nodo no contesta: seguir esperando trababa el riego hasta reiniciar. El agua la corta el tope del nodo.
        this->pump_stop_timed_out_ = true;
        this->cut_unconfirmed_("la bomba apagada", arbiter, now_ms, elapsed);
      }
      break;
    case Stage::VALVE_CLOSED:
      if (!closed(job.valve) || !closed(job.pump, job.valve.empty())) {
        // Soltar el reclamo sin ver el cierre sería peor: la corrida sigue cerrando, pero la cola no queda esperando
        // para siempre. Como tras cortar por la bomba: vencido el plazo, se aborta y Room avisa. Se repite cada tick
        // mientras siga sin verse: un pedido nuevo de una corrida trabada no queda en cola rancio (sin cola, no cuenta).
        if (elapsed >= this->config_.confirm_timeout_ms)
          this->queue_aborted_ = this->abort_queue();
        break;
      }
      for (Run &run : this->runs_)
        if (run.id == job.run_id) run.end_confirmed = true;
      if (this->pause_requested_ && !this->stop_requested_) {
        // Conservar los reclamos OFF durante la pausa: al liberarlos reaparecería cualquier
        // reclamo ON anterior de esta misma prioridad.
        this->stage_ = Stage::PAUSED;
        this->paused_since_ms_ = now_ms;
        this->pause_warned_ = false;
        this->pause_requested_ = false;
        this->pause_stopping_ = false;
        this->resume_requested_ = false;
        return;
      }
      if (!job.valve.empty())
        arbiter.release(job.valve, job.owner, kIrrigationClaimant);
      if (!job.pump.empty())
        arbiter.release(job.pump, job.owner, kIrrigationClaimant);
      this->stage_ = Stage::IDLE;
      this->stop_requested_ = false;
      this->pause_requested_ = false;
      this->pause_stopping_ = false;
      this->paused_remaining_ms_ = 0;
      this->start_next_(now_ms, arbiter, guard);
      break;
    case Stage::IDLE:
    case Stage::PAUSED:
      break;
  }
}

uint32_t Irrigation::pump_stop_wait_ms(uint32_t now_ms, std::optional<uint32_t> pump_timer_left_ms) const {
  if (!this->waiting_for_pump()) return 0;
  const uint32_t elapsed = ms_since(this->stage_since_ms_, now_ms);
  const uint32_t lead_left = elapsed >= kValveLeadMs ? 0 : kValveLeadMs - elapsed;
  const uint32_t fallback_left = elapsed >= this->config_.confirm_timeout_ms ? 0 : this->config_.confirm_timeout_ms - elapsed;
  return std::max(pump_timer_left_ms.value_or(fallback_left), lead_left);
}

std::vector<Irrigation::QueueView> Irrigation::queue_views() const {
  std::vector<QueueView> views;
  for (const auto &job : this->queue_) views.push_back({job.zone, job.duration_ms});
  return views;
}

void Irrigation::mark_completed_(uint32_t run_id) {
  if (run_id == 0) return;
  for (Run &run : this->runs_) {
    if (run.id == run_id) run.completed = true;
  }
}

uint32_t Irrigation::run_effective_ms(const Run &run, uint32_t now_ms) const {
  if (this->stage_ != Stage::PUMPING || run.id != this->current_.run_id) return run.effective_ms;
  return run.effective_ms + std::min(this->stage_age_ms(now_ms), this->current_.duration_ms);
}

bool Irrigation::run_uncertain(const Run &run, uint32_t now_ms) const {
  if (run.lost_contact) return true;
  // VALVE_CLOSED espera sin tope (soltar el reclamo sin ver el cierre sería peor): el control no cambia, pero lo regado ya es dudoso.
  const bool closing = this->stage_ == Stage::PUMP_STOPPED || this->stage_ == Stage::VALVE_CLOSED;
  return closing && run.id == this->current_.run_id && !run.end_confirmed && run.effective_ms > 0 &&
         this->stage_age_ms(now_ms) >= this->config_.confirm_timeout_ms;
}

void Irrigation::stamp_runs(const std::string &at, uint32_t local_minute) {
  for (Run &run : this->runs_) {
    if (!run.at.empty()) continue;
    run.at = at;
    if (local_minute == 0) continue;
    const int32_t day = static_cast<int32_t>(local_minute / 1440U);
    int zone = 0;
    unsigned minute = 0;
    const auto used = [this](uint32_t candidate) {
      return std::any_of(this->runs_.begin(), this->runs_.end(), [&](const Run &r) { return r.uid == candidate; });
    };
    // Un turno usa su minuto y su zona; el reintento del mismo turno (ese uid ya está) sigue como una corrida sin turno.
    if (sscanf(run.slot.c_str(), "prog:z%d:%u", &zone, &minute) == 2 && zone >= 1 && zone <= 8 && minute < 1440U &&
        !used(run_uid(day, minute, static_cast<uint32_t>(zone)))) {
      run.uid = run_uid(day, minute, static_cast<uint32_t>(zone));
      continue;
    }
    // Sin turno: etiquetas 9-15 del minuto de arranque. last_manual_uid_ sólo cuenta en su mismo minuto (otro minuto ya
    // no choca, y así un reloj corregido no arrastra ids de otra fecha); con las 7 etiquetas usadas pasa al minuto siguiente.
    uint32_t uid = run_uid(day, local_minute % 1440U, 9U);
    if (this->last_manual_uid_ >= uid && (this->last_manual_uid_ >> 4U) == (uid >> 4U)) uid = this->last_manual_uid_ + 1U;
    while ((uid & 15U) < 9U || used(uid)) ++uid;
    run.uid = this->last_manual_uid_ = uid;
  }
}

bool Irrigation::slot_completed(const std::string &slot) const {
  if (slot.empty()) return false;
  for (const Run &run : this->runs_) {
    if (run.completed && run.slot == slot) return true;
  }
  return false;
}

const char *Irrigation::stage() const {
  if (this->stage_ == Stage::PAUSED && this->resume_requested_)
    return "resume_requested";
  if (this->stage_ == Stage::PAUSED)
    return "paused";
  if (this->pause_requested_)
    return this->pause_stopping_ ? "pausing" : "pause_requested";
  return this->sequence_stage();
}

const char *Irrigation::sequence_stage() const {
  switch (this->stage_) {
    case Stage::IDLE: return "idle";
    case Stage::VALVE_OPEN: return "valve_open";
    case Stage::PUMPING: return "pumping";
    case Stage::PUMP_STOPPED: return "pump_stopped";
    case Stage::VALVE_CLOSED: return "valve_closed";
    case Stage::PAUSED: return "paused";
  }
  return "unknown";
}

int64_t Irrigation::remaining_ms(uint32_t now_ms) const {
  if (this->stage_ == Stage::IDLE) return 0;
  if (this->stage_ == Stage::PAUSED || this->pause_requested_) return this->paused_remaining_ms_;
  if (this->stage_ != Stage::PUMPING)
    return -1;
  if (this->stop_requested_) return 0;
  const uint32_t elapsed = ms_since(this->stage_since_ms_, now_ms);
  return elapsed >= this->current_.duration_ms ? 0 : this->current_.duration_ms - elapsed;
}

uint64_t Irrigation::hardware_remaining_ms(uint32_t now_ms) const {
  if (this->stop_requested_ || this->pause_requested_) return 0;
  if (this->stage_ == Stage::VALVE_OPEN) {
    const uint32_t elapsed = ms_since(this->stage_since_ms_, now_ms);
    const uint32_t confirmation_left = elapsed >= this->config_.confirm_timeout_ms
                                           ? 0
                                           : this->config_.confirm_timeout_ms - elapsed;
    return static_cast<uint64_t>(confirmation_left) + this->current_.duration_ms;
  }
  if (this->stage_ == Stage::PUMPING) {
    const int64_t left = this->remaining_ms(now_ms);
    return left > 0 ? static_cast<uint32_t>(left) : 0;
  }
  return 0;
}

uint64_t Irrigation::total_remaining_ms(uint32_t now_ms) const {
  uint64_t total = 0;
  for (const auto &job : this->queue_) total += job.duration_ms;
  if (!this->stop_requested_) {
    const int64_t remaining = this->remaining_ms(now_ms);
    if (remaining > 0) total += static_cast<uint64_t>(remaining);
    else if (this->stage_ == Stage::VALVE_OPEN) total += this->current_.duration_ms;
  }
  return total;
}

std::vector<std::string> Irrigation::interlock_valves() const {
  std::vector<std::string> valves = this->config_.zone_valves;
  if (this->running() && !this->current_.valve.empty() &&
      std::find(valves.begin(), valves.end(), this->current_.valve) == valves.end())
    valves.push_back(this->current_.valve);
  return valves;
}

void Irrigation::observe_flow(bool pump_on, const std::string &source, uint32_t now_ms, const SignalTable &signals,
                              Alerts &alerts) {
  if (pump_on && !this->pump_was_on_) {
    this->pump_on_since_ms_ = now_ms;
    this->flow_seen_ = false;
    this->flow_checked_ = false;
  }
  this->pump_was_on_ = pump_on;
  if (!pump_on) {
    std::vector<std::string> resolved;
    for (const auto &a : alerts.active())
      if (a.first.compare(0, 10, "sin-flujo:") == 0) resolved.push_back(a.first);
    for (const auto &key : resolved) alerts.clear(key, now_ms);
  }
  if (!pump_on || this->config_.flow_key.empty())
    return;

  float flow = 0.0f;
  uint32_t at_ms = 0;
  const uint32_t pumping_ms = ms_since(this->pump_on_since_ms_, now_ms);
  // Una muestra vieja (de antes de prender, o de la zona anterior) no dice nada de este riego.
  const bool flowing = signals.get_at(this->config_.flow_key, now_ms, flow, at_ms) &&
                       flow >= this->config_.flow_min && ms_since(this->pump_on_since_ms_, at_ms) <= pumping_ms;
  if (flowing) {
    this->flow_seen_ = true;
    this->last_flow_ms_ = now_ms;
    alerts.clear("sin-flujo:" + source, now_ms);
  }
  // A mitad de corrida: hubo flujo y después no hay durante el chequeo seguido → se corta la corrida y se avisa.
  const bool running_stage = this->stage_ == Stage::VALVE_OPEN || this->stage_ == Stage::PUMPING;
  if (this->flow_seen_ && !flowing && running_stage && !this->stop_requested_ &&
      ms_since(this->last_flow_ms_, now_ms) >= this->config_.flow_check_ms) {
    this->pause_requested_ = false;
    this->pause_stopping_ = false;
    this->stop_requested_ = true;
    alerts.raise("sin-flujo:" + source,
                 "Sin flujo a mitad de riego (zona " + std::to_string(this->current_.zone) + ")", now_ms);
  }
  if (!this->flow_checked_ && pumping_ms >= this->config_.flow_check_ms) {
    this->flow_checked_ = true;
    if (!this->flow_seen_)
      alerts.raise("sin-flujo:" + source,
                   (source == this->config_.pump ? "La bomba prendió" : "La válvula abrió") +
                       std::string(" y no hubo flujo (") + alerts.display_name(source) + ")",
                   now_ms);
  }
}

void Irrigation::cut_unconfirmed_(const std::string &what, Arbiter &arbiter, uint32_t now_ms, uint32_t waited_ms) {
  const Job &job = this->current_;
  const std::string cause =
      "el nodo no confirmó " + what + " en " + std::to_string(waited_ms / 1000) + " s";
  for (Run &run : this->runs_) {
    if (run.id == job.run_id) {
      run.cut = cause;
      run.interrupted = true;
      // Con agua corrida (la bomba ya estaba prendida) el fin sin confirmar deja lo regado en duda.
      run.lost_contact = run.effective_ms > 0;
    }
  }
  if (!job.valve.empty())
    arbiter.release(job.valve, job.owner, kIrrigationClaimant);
  if (!job.pump.empty())
    arbiter.release(job.pump, job.owner, kIrrigationClaimant);
  this->confirm_timeout_zone_ = job.zone;
  this->confirm_timeout_cause_ = cause;
  // La cola sigue en el próximo tick, con el soltar ya salido.
  this->stage_ = Stage::IDLE;
  this->stage_since_ms_ = now_ms;
  this->cutoff_unconfirmed_ = true;
  this->cut_hold_ = this->pump_stop_timed_out_;
  this->stop_requested_ = false;
  this->pause_requested_ = false;
  this->pause_stopping_ = false;
  this->paused_remaining_ms_ = 0;
}

void Irrigation::interlock_cut(const std::string &output, const std::string &cause, uint32_t now_ms, Alerts &alerts) {
  if (this->stage_ != Stage::PUMPING || this->stop_requested_ || this->current_.pump.empty() ||
      output != this->current_.pump)
    return;
  this->pause_requested_ = false;
  this->pause_stopping_ = false;
  this->paused_remaining_ms_ = 0;
  this->stop_requested_ = true;
  for (Run &run : this->runs_) {
    if (run.id == this->current_.run_id) run.cut = cause;
  }
  alerts.raise("riego-cortada", "Riego cortado (zona " + std::to_string(this->current_.zone) + "): " + cause, now_ms,
               this->current_.zone > 0 ? "riego\n" + std::to_string(this->current_.zone) : "");
}

}  // namespace cp
