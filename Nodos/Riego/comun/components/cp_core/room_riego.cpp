#include "room.h"
#include "room_internal.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace cp {

using namespace room_detail;

const char *Room::program_source() const {
  if (!this->config_.programs_by_phase) return "general";
  return this->config_.phase_programs.count(this->phases_.active().name) != 0 ? "phase" : "general_fallback";
}

const std::vector<ZoneProgram> &Room::effective_programs() const {
  if (std::string(this->program_source()) == "phase")
    return this->config_.phase_programs.at(this->phases_.active().name);
  return this->config_.programs;
}

std::string Room::program_selection_() const {
  const auto &phase = this->phases_.active();
  return std::string(this->config_.programs_by_phase ? "1" : "0") +
      write_programs(this->effective_programs(), {}) + ":" + std::to_string(phase.lights_on_minute) +
      ":" + std::to_string(phase.light_minutes);
}

void Room::cancel_changed_program_(const std::string &previous) {
  if (previous[0] == '0' && !this->config_.programs_by_phase) return;  // conducta general histórica
  if (previous.substr(1) == this->program_selection_().substr(1)) return;
  // Los pendientes todavía no arrancaron: el programa nuevo puede volver a proponer ese mismo
  // slot con otra duración. Los activos y sus marcas de admisión conservan su identidad del día.
  for (const auto &slot : this->irrigation_.cancel_program_queue()) {
    this->program_state_.erase(slot);
    this->program_state_.erase(slot + ":ayer");
  }
}

// Prueba de riego: reclama la válvula de la zona, o la bomba sola, por duration_ms. El reclamo del árbitro vence
// solo (apaga la salida en el tick del vencimiento); stop_irrigation_test lo suelta antes.
bool Room::start_irrigation_test(int zone, bool pump, uint32_t duration_ms, uint32_t now_ms) {
  std::string output;
  if (pump) output = this->config_.irrigation.pump;
  else if (zone >= 1 && zone <= static_cast<int>(this->config_.irrigation.zone_valves.size()))
    output = this->config_.irrigation.zone_valves[static_cast<size_t>(zone - 1)];
  if (output.empty()) return false;
  this->stop_irrigation_test();
  this->test_.active = true;
  this->test_.pump = pump;
  this->test_.zone = pump ? 0 : zone;
  this->test_.start_ms = now_ms;
  this->test_.duration_ms = duration_ms;
  this->test_.output = output;
  this->arbiter_.claim(output, Owner::MANUAL, kTestClaimant, true, pump ? "prueba de bomba" : "prueba de zona", now_ms,
                       duration_ms);
  return true;
}

void Room::stop_irrigation_test() {
  if (!this->test_.active) return;
  this->arbiter_.release(this->test_.output, Owner::MANUAL, kTestClaimant);
  this->test_ = IrrigationTest();
}

bool Room::irrigate_manual(int zone, uint32_t duration_ms) {
  if (this->irrigation_paused()) return false;
  return this->irrigation_.request(zone, duration_ms, Owner::MANUAL, "manual");
}

bool Room::irrigation_paused() const {
  for (const auto &action : this->shortcut_actions_)
    if (action.target == "riego" && action.action == "off") return true;
  return false;
}

// Programa de riego (luz horaria). Dedupe en dos capas: program_state_ en RAM por día, y tras un reinicio el
// admit_irrigation del arranque (store "riego_run"), que no deja correr un turno ya corrido.
std::string Room::program_zone_state_(int zone) const {
  // La prueba ocupa su zona; la de bomba (bomba compartida) ocupa todas.
  if (this->test_.active && (this->test_.pump || this->test_.zone == zone)) return "en prueba";
  if (this->irrigation_.running() && this->irrigation_.current_zone() == zone) return "en curso";
  for (const auto &job : this->irrigation_.queue_views())
    if (job.zone == zone) return "en cola";
  return "";
}

void Room::run_program_(const WallTime &wall, uint32_t now_ms) {
  if (!wall.valid) return;
  if (wall.day != this->program_day_) {
    this->program_day_ = wall.day;
    this->program_state_.clear();
  }
  if (this->config_.light_mode != LightMode::SCHEDULE) {
    this->mark_sensor_program_(wall, now_ms);
    return;
  }
  const auto &schedule = this->lighting_.light().schedule();
  size_t zones = this->effective_programs().size();
  if (zones > static_cast<size_t>(kProgramZones)) zones = static_cast<size_t>(kProgramZones);
  const uint32_t sec = static_cast<uint32_t>(wall.sec_of_day);
  for (size_t index = 0; index < zones; ++index) {
    const ZoneProgram &p = this->effective_programs()[index];
    if (!p.enabled) continue;
    const int zone = static_cast<int>(index) + 1;
    std::vector<Shot> pending;
    for (const Shot &shot : shots_of_day(p, static_cast<uint32_t>(schedule.on_minute), static_cast<uint32_t>(schedule.minutes_on)))
      if (!this->program_state_.count(program_state_key(zone, shot.minute, sec))) pending.push_back(shot);
    // Un turno por vez: due_shot devuelve el más reciente dentro de la gracia; se consume aunque no se pida.
    for (int i = due_shot(pending, sec, this->config_.program_grace_s); i >= 0;
         i = due_shot(pending, sec, this->config_.program_grace_s)) {
      const Shot shot = pending[static_cast<size_t>(i)];
      pending.erase(pending.begin() + i);
      const std::string slot = program_slot(zone, shot.minute);
      const std::string key = program_state_key(zone, shot.minute, sec);
      const std::string cause = "programa:zona " + std::to_string(zone);
      if (this->irrigation_paused()) {
        this->program_state_[key] = "salteado";
        this->log_(LogKind::EVENT, "riego", "riego programado salteado por atajo", cause, wall, now_ms);
        continue;
      }
      // Con el riego en pausa el turno que vence se saltea: no queda en cola para correr al reanudar.
      if (this->irrigation_.pausing_or_paused()) {
        this->program_state_[key] = "salteado: pausa";
        this->log_(LogKind::EVENT, "riego", "riego programado salteado por pausa", cause, wall, now_ms);
        continue;
      }
      // irrigation no encadena un pedido de la misma zona (lo descarta o reemplaza): se espera a que la zona
      // quede libre y se reintenta mientras el turno siga dentro de la gracia.
      if (!this->program_zone_state_(zone).empty()) continue;
      // Un turno de ayer que cae en la gracia de hoy se pide con su día de ayer: su marca ya está en el registro y
      // no se vuelve a correr (la RAM del programa se vacía al cambiar de día).
      const int32_t shot_day = shot.minute * 60U > sec ? wall.day - 1 : wall.day;
      if (!this->irrigation_.request(zone, shot.ms, Owner::RULE, cause, slot, shot_day)) {
        this->program_state_[key] = "rechazado";
        this->log_(LogKind::EVENT, "riego",
                   this->irrigation_.queue_full() ? "cola de riego llena" : "zona " + std::to_string(zone) + " no existe o sin duración",
                   cause, wall, now_ms);
        continue;
      }
      this->program_state_[key] = "pedido";
    }
  }
}

std::vector<Room::ProgramShotView> Room::program_today() const {
  std::vector<ProgramShotView> out;
  if (!this->telemetry_wall_.valid || this->config_.light_mode != LightMode::SCHEDULE) return out;
  const auto &schedule = this->lighting_.light().schedule();
  const uint32_t sec = static_cast<uint32_t>(this->telemetry_wall_.sec_of_day);
  size_t zones = this->effective_programs().size();
  if (zones > static_cast<size_t>(kProgramZones)) zones = static_cast<size_t>(kProgramZones);
  for (size_t index = 0; index < zones; ++index) {
    const ZoneProgram &p = this->effective_programs()[index];
    if (!p.enabled) continue;
    const int zone = static_cast<int>(index) + 1;
    for (const Shot &shot : shots_of_day(p, static_cast<uint32_t>(schedule.on_minute), static_cast<uint32_t>(schedule.minutes_on))) {
      const auto it = this->program_state_.find(program_slot(zone, shot.minute));
      std::string state;
      if (it == this->program_state_.end()) {
        state = sec >= shot.minute * 60 + this->config_.program_grace_s ? "vencido" : "pendiente";
      } else if (it->second == "pedido") {
        const std::string zone_state = this->program_zone_state_(zone);
        if (!zone_state.empty()) state = zone_state;
        else state = this->irrigation_.slot_completed(it->first) ? "hecho" : "parado";
      } else {
        state = it->second;
      }
      out.push_back(ProgramShotView{zone, shot.minute, shot.ms, state});
    }
  }
  std::sort(out.begin(), out.end(), [](const ProgramShotView &a, const ProgramShotView &b) {
    return a.minute != b.minute ? a.minute < b.minute : a.zone < b.zone;
  });
  return out;
}

void Room::restore_program_runs(const WallTime &wall, const std::vector<std::pair<int, uint32_t>> &started) {
  if (!wall.valid || this->config_.light_mode != LightMode::SCHEDULE) return;
  // Se fija el día antes del primer tick: run_program_ y el journal vacían lo suyo al ver un día distinto.
  this->program_day_ = wall.day;
  this->journal_day_ = wall.day;
  const auto &schedule = this->lighting_.light().schedule();
  for (const auto &mark : started) {
    if (mark.first < 1 || static_cast<size_t>(mark.first) > this->effective_programs().size() ||
        mark.first > kProgramZones)
      continue;
    const ZoneProgram &p = this->effective_programs()[static_cast<size_t>(mark.first) - 1];
    for (const Shot &shot : shots_of_day(p, static_cast<uint32_t>(schedule.on_minute), static_cast<uint32_t>(schedule.minutes_on))) {
      if (shot.minute != mark.second) continue;
      const std::string slot = program_slot(mark.first, shot.minute);
      char at[8];
      snprintf(at, sizeof(at), "%02u:%02u", static_cast<unsigned>(shot.minute / 60), static_cast<unsigned>(shot.minute % 60));
      this->irrigation_.restore_run(mark.first, shot.ms, slot, at, run_uid(wall.day, shot.minute, static_cast<uint32_t>(mark.first)));
    }
  }
}

std::string Room::program_note() const {
  if (this->config_.light_mode != LightMode::SENSOR) return "";
  for (const auto &p : this->effective_programs())
    if (p.enabled) return "Las luces van por sensor: el programa no riega";
  return "";
}

void Room::step_irrigation_(const WallTime &wall, uint32_t now_ms, TickPlan &plan) {
  // Riego
  const bool was_pump_stopped = this->irrigation_.waiting_for_pump();
  const bool was_valve_open = std::string(this->irrigation_.sequence_stage()) == "valve_open";
  this->adopt_open_valves_(now_ms);
  // Mientras una válvula espera el apagado de la bomba no arranca otra corrida: abriría otra zona o correría sin bomba.
  this->irrigation_.block_starts(this->irrigation_recovery_.has_value());
  // Vence los reclamos antes de resolver el OFF de la válvula que bombea.
  this->arbiter_.expire(now_ms);
  this->release_stop_claim_(now_ms);
  this->request_valve_stop_();
  this->advance_irrigation_(wall, now_ms, was_pump_stopped, was_valve_open, plan);
  this->check_irrigation_alerts_(now_ms, plan);
}

void Room::adopt_open_valves_(uint32_t now_ms) {
  const std::string &pump = this->config_.irrigation.pump;
  // Sin dueño: nadie la reclama (ni el riego, ni una orden a mano o un atajo). Un riego manual fuera de secuencia no lo es.
  const auto unowned = [&](const std::string &out) {
    return !this->arbiter_.resolve(out).known && !this->output_paused(out) && !this->output_forced_on(out);
  };
  // Antes de que arranque un riego, para que un turno del mismo tick del reinicio no la deje sin crear.
  if (!this->irrigation_.running() && !pump.empty() && !this->config_.irrigation.pressure_switch &&
      !this->is_co2_output(pump) && !this->irrigation_recovery_ && unowned(pump)) {
    // Al reiniciar la bomba puede estar en otro equipo y callada: salvo que se vea OFF, una válvula de zona abierta
    // sin dueño espera que la bomba se apague (o venza su plazo) antes de cerrar.
    bool pump_on_now = true;
    if (!(this->observed_fresh_(pump, now_ms, pump_on_now) && !pump_on_now)) {
      IrrigationRecovery recovery{now_ms, {}};
      for (const auto &valve : this->config_.irrigation.zone_valves) {
        bool valve_on = false;
        // Sólo una válvula que este master nunca mandó (reinicio, reconexión): una que soltó un riego o una prueba
        // ya tiene su orden y se cierra por el camino normal.
        if (this->sent_.count(valve) == 0 && unowned(valve) && !this->is_co2_output(valve) &&
            this->observed_fresh_(valve, now_ms, valve_on) && valve_on)
          recovery.valves.insert(valve);
      }
      if (!recovery.valves.empty()) {
        this->irrigation_recovery_ = std::move(recovery);
        // El reinicio pudo perder la última orden; exigir OFF inmediato de bomba antes de tocar válvulas.
        this->pending_off_.insert(pump);
        this->sent_.erase(pump);
      }
    }
  }
}

void Room::release_stop_claim_(uint32_t now_ms) {
  // El OFF a mano que pidió la parada se suelta al ver la válvula cerrada, así el turno siguiente de la zona abre (si no, el
  // reclamo MANUAL OFF sin vencimiento le gana al riego). Mientras la bomba espera su OFF la secuencia todavía no cerró la válvula.
  if (this->stop_claim_) {
    const std::string valve = this->stop_claim_->valve;
    const Resolution held = this->arbiter_.resolve(valve);
    bool valve_on = true;
    if (!(held.known && held.owner == Owner::MANUAL && held.claimant == kManualClaimant && !held.on &&
          held.since_ms == this->stop_claim_->since_ms)) {
      this->stop_claim_.reset();  // ya no es ese reclamo (venció, lo soltaron o lo reemplazaron)
    } else if (!(this->irrigation_.waiting_for_pump() && this->irrigation_.running_valve() == valve) &&
               this->observed_fresh_(valve, now_ms, valve_on) && !valve_on) {
      this->manual_release(valve);
      this->stop_claim_.reset();
    }
  }
}

void Room::request_valve_stop_() {
  // Un solo punto de enganche: el OFF de la válvula que bombea, lo pida quien lo pida (a mano, una regla, un atajo), es un
  // pedido de parada. Va antes del tick de la secuencia para que la bomba salga primero y la válvula espere desde este tick.
  {
    const std::string &valve = this->irrigation_.running_valve();
    if (!valve.empty() && !this->output_forced_on(valve)) {
      const Resolution off = this->arbiter_.resolve(valve);
      const bool shortcut_off = this->output_paused(valve);
      if ((shortcut_off || (off.known && !off.on && off.claimant != kIrrigationClaimant)) &&
          this->irrigation_.valve_off_requested(valve, off.cause) && !shortcut_off && off.owner == Owner::MANUAL &&
          off.claimant == kManualClaimant)
        this->stop_claim_ = StopClaim{valve, off.since_ms};
    }
  }
}

void Room::advance_irrigation_(const WallTime &wall, uint32_t now_ms, bool was_pump_stopped, bool was_valve_open,
                               TickPlan &plan) {
  const auto admit = [&](const std::string &slot, int32_t day) {
    const auto result = this->io_ != nullptr ? this->io_->admit_irrigation(slot, day) : IrrigationAdmission::ALLOW;
    if (result == IrrigationAdmission::ALLOW) {
      this->alerts_.clear("riego-marca", now_ms);
      return true;
    }
    const bool failed = result == IrrigationAdmission::STORE_FAILED;
    this->log_(LogKind::EVENT, "riego", "turno no iniciado",
               failed ? "no se pudo guardar una marca fiable" : "turno ya iniciado", wall, now_ms);
    if (failed)
      this->alerts_.raise("riego-marca", "No se pudo guardar la marca del turno de riego; no se inicia.", now_ms);
    return false;
  };
  const auto pump_timer = was_pump_stopped ? this->pump_timer_left_ms_(this->irrigation_.running_pump(), now_ms)
                                           : std::nullopt;
  this->irrigation_.tick(now_ms, this->arbiter_, &this->observed_, &this->observed_at_ms_, admit, pump_timer);
  this->alert_queue_aborted_(this->irrigation_.queue_aborted(), now_ms);
  // Una corrida nueva no hereda el plazo de la bomba de la anterior: lo arma su propio ON.
  if (!was_valve_open && std::string(this->irrigation_.sequence_stage()) == "valve_open") {
    const auto status = this->output_status_.find(this->irrigation_.running_pump());
    if (status != this->output_status_.end()) status->second.pump_timer.reset();
  }
  // Hora de arranque de las corridas que esta tick abrió (Irrigation no ve la hora de pared).
  char start_hhmm[8] = "--:--";
  if (wall.valid) snprintf(start_hhmm, sizeof(start_hhmm), "%02d:%02d", wall.sec_of_day / 3600, wall.sec_of_day / 60 % 60);
  this->irrigation_.stamp_runs(start_hhmm, wall.valid ? static_cast<uint32_t>(wall.day) * 1440U + static_cast<uint32_t>(wall.sec_of_day / 60) : 0U);
  plan.irrigation_stop_requested = !was_pump_stopped && this->irrigation_.waiting_for_pump();
  plan.waiting_for_pump = this->irrigation_.waiting_for_pump() &&
                          !this->is_co2_output(this->irrigation_.running_pump());
}

void Room::alert_queue_aborted_(size_t zones, uint32_t now_ms) {
  if (zones == 0) return;
  this->alerts_.raise("riego-cola-abortada",
                      "Se canceló la cola de riego (" + std::to_string(zones) + (zones == 1 ? " zona" : " zonas") +
                      "): no se confirmó el cierre de la zona anterior ni el apagado de su bomba.",
                      now_ms, "riego");
}

void Room::check_irrigation_alerts_(uint32_t now_ms, const TickPlan &plan) {
  // Sin bomba mandada, la corrida espera la confirmación de su válvula; si no llega a tiempo, avisa.
  const int unconfirmed_zone = this->irrigation_.valve_unconfirmed_zone();
  if (unconfirmed_zone > 0 && this->alerts_.active().count("riego-valvula") == 0)
    this->alerts_.raise("riego-valvula", "La válvula de la zona " + std::to_string(unconfirmed_zone) + " no confirmó", now_ms,
                        "riego\n" + std::to_string(unconfirmed_zone));
  else if (unconfirmed_zone == 0 && this->alerts_.active().count("riego-valvula") != 0)
    this->alerts_.clear("riego-valvula", now_ms);
  // Un plazo de confirmación vencido cortó la corrida: avisa; se quita cuando otra corrida vuelve a regar.
  const int timeout_zone = this->irrigation_.confirm_timeout_zone();
  if (timeout_zone > 0 && this->irrigation_.pump_stop_timed_out())
    this->alerts_.raise("riego-cierre-sin-confirmar",
                        "Venció la espera del apagado de la bomba. Se ordena cerrar la válvula sin confirmación.",
                        now_ms, "riego\n" + std::to_string(timeout_zone));
  else if (timeout_zone > 0)
    this->alerts_.raise("riego-plazo", "Riego cortado (zona " + std::to_string(timeout_zone) + "): " +
                        this->irrigation_.confirm_timeout_cause(), now_ms, "riego\n" + std::to_string(timeout_zone));
  else if (std::string(this->irrigation_.stage()) == "pumping") {
    if (this->alerts_.active().count("riego-plazo") != 0) this->alerts_.clear("riego-plazo", now_ms);
    if (this->alerts_.active().count("riego-cierre-sin-confirmar") != 0)
      this->alerts_.clear("riego-cierre-sin-confirmar", now_ms);
    this->alerts_.clear("riego-cola-abortada", now_ms);
  }
  if (!plan.waiting_for_pump) this->close_deferred_noted_.clear();
  // Pausa de riego larga: un aviso por pausa; al reanudar o parar se quita.
  if (this->irrigation_.pause_warning_due(now_ms)) {
    const int pause_zone = this->irrigation_.current_zone();
    this->alerts_.raise("riego-pausa", "Riego en pausa hace 1 h", now_ms,
                        pause_zone > 0 ? "riego\n" + std::to_string(pause_zone) : "");
  } else if (!this->irrigation_.paused()) {
    this->alerts_.clear("riego-pausa", now_ms);
    this->alerts_.clear("riego-reanudacion-cancelada", now_ms);
  }
}

void Room::settle_arbiter_(uint32_t now_ms, TickPlan &plan) {
  // Árbitro: vence lo cumplido y manda lo que cambió, con la causa del dueño que ganó.
  this->arbiter_.expire(now_ms);
  const std::string &pump = this->config_.irrigation.pump;
  // Presostato: la sala toma la bomba ON en cada tick (idempotente) en nivel respaldo. BASE no sirve: resolve()
  // no mira sus reclamos, y BASE es la orden puntual. Apagado el presostato, la suelta.
  if (!pump.empty()) {
    if (this->config_.irrigation.pressure_switch)
      this->arbiter_.claim(pump, Owner::BACKUP, kPressureClaimant, true, kPressureClaimant, now_ms);
    else
      this->arbiter_.release(pump, Owner::BACKUP, kPressureClaimant);
  }
  this->close_stray_valves_(now_ms);
  this->settle_recovery_(now_ms, plan);
  this->clear_confirmed_closures_(now_ms);
}

void Room::close_stray_valves_(uint32_t now_ms) {
  const std::string &pump = this->config_.irrigation.pump;
  // Cierre de una válvula de zona fuera de la secuencia de riego (un manual que vence o se apaga, un atajo, una regla):
  // como en la secuencia, la bomba sale primero y la válvula espera su OFF o su plazo. Sólo si la bomba puede seguir
  // andando y no queda otra válvula abierta que la justifique.
  if (!pump.empty() && !this->config_.irrigation.pressure_switch && !this->is_co2_output(pump)) {
    const auto wants_on = [&](const std::string &out) {
      if (this->output_forced_on(out)) return true;
      if (this->output_paused(out)) return false;
      const Resolution res = this->arbiter_.resolve(out);
      return res.known && res.on;
    };
    // Una válvula que volvió a pedirse abierta deja de esperar el cierre.
    if (this->irrigation_recovery_) {
      auto &held = this->irrigation_recovery_->valves;
      for (auto it = held.begin(); it != held.end();) it = wants_on(*it) ? held.erase(it) : std::next(it);
      if (held.empty()) this->irrigation_recovery_.reset();
    }
    bool pump_on = false;
    bool pump_last_on = false;
    const bool pump_seen_off = this->observed_fresh_(pump, now_ms, pump_on) && !pump_on;
    const auto pump_sent = this->sent_.find(pump);
    const bool pump_may_run = !pump_seen_off &&
        ((pump_sent != this->sent_.end() && pump_sent->second) || this->pending_off_.count(pump) != 0 ||
         (this->observed(pump, pump_last_on) && pump_last_on));
    if (pump_may_run) {
      std::vector<std::string> closing;
      bool other_open = false;
      for (const auto &valve : this->config_.irrigation.zone_valves) {
        if (this->is_co2_output(valve)) continue;
        if (wants_on(valve)) {
          other_open = true;
          continue;
        }
        // Mandada abierta o, si el master olvidó su orden (un atajo la borra), vista abierta.
        const auto sent = this->sent_.find(valve);
        bool valve_on = false;
        const bool maybe_open = sent != this->sent_.end() ? sent->second : (this->observed(valve, valve_on) && valve_on);
        if (!maybe_open) continue;
        // La secuencia espera sola el apagado de su bomba (y ya esperó, si soltó la válvula sin confirmar).
        if ((this->irrigation_.running() && valve == this->irrigation_.running_valve()) ||
            this->irrigation_.waiting_for_off_report(valve))
          continue;
        closing.push_back(valve);
      }
      if (!other_open && !closing.empty()) {
        if (!this->irrigation_recovery_) this->irrigation_recovery_ = IrrigationRecovery{now_ms, {}};
        this->irrigation_recovery_->valves.insert(closing.begin(), closing.end());
      }
    }
  }
}

void Room::settle_recovery_(uint32_t now_ms, TickPlan &plan) {
  const std::string &pump = this->config_.irrigation.pump;
  bool recovery_ready = false;
  bool recovery_timed_out = false;
  if (this->irrigation_recovery_) {
    bool pump_on_now = true;
    const bool pump_off = this->observed_fresh_(pump, now_ms, pump_on_now) && !pump_on_now;
    const uint32_t elapsed = ms_since(this->irrigation_recovery_->since_ms, now_ms);
    recovery_timed_out = !pump_off && elapsed > 0 && this->recovery_wait_left_ms_(now_ms) == 0;
    recovery_ready = pump_off || recovery_timed_out;
    // Que la lectura de la válvula haya vencido (queda como desconocida) no la deja abierta: el cierre es una orden pendiente.
    if (recovery_ready)
      for (const auto &valve : this->irrigation_recovery_->valves) this->pending_off_.insert(valve);
    if (recovery_timed_out) {
      // También con la válvula ya vista cerrada (se cerró sola): la bomba sigue sin confirmar y el aviso queda hasta verla OFF.
      for (const auto &valve : this->irrigation_recovery_->valves)
        this->alerts_.raise("riego-cierre-sin-confirmar:" + valve,
                            "Venció la espera del apagado de la bomba. Se ordena cerrar la válvula sin confirmación.",
                            now_ms, "salida\n" + valve);
      // La bomba no confirmó su OFF: una corrida que arrancara ahora correría sin ella.
      this->alert_queue_aborted_(this->irrigation_.abort_queue(), now_ms);
      // Lo mismo una reanudación pendiente: abriría la zona y completaría la corrida sin ningún ON de bomba. Sigue en pausa.
      const int paused_zone = this->irrigation_.current_zone();
      if (this->irrigation_.cancel_resume())
        this->alerts_.raise("riego-reanudacion-cancelada",
                            "Se canceló la reanudación del riego (zona " + std::to_string(paused_zone) +
                            "): no se confirmó el apagado de la bomba. La zona sigue en pausa.",
                            now_ms, "riego\n" + std::to_string(paused_zone));
    }
  }
  plan.recovery_ready = recovery_ready;
}

void Room::clear_confirmed_closures_(uint32_t now_ms) {
  // El aviso de un cierre sin confirmar se levanta cuando se ve la bomba OFF y la válvula también: la válvula sola, con la
  // bomba todavía sin confirmar, no lo resuelve.
  const std::string &pump = this->config_.irrigation.pump;
  bool pump_seen_on = true;
  if (pump.empty() || (this->observed_fresh_(pump, now_ms, pump_seen_on) && !pump_seen_on)) {
    const std::string prefix = "riego-cierre-sin-confirmar:";
    std::vector<std::string> closed;
    for (const auto &a : this->alerts_.active()) {
      bool valve_on = true;
      if (a.first.compare(0, prefix.size(), prefix) == 0 &&
          this->observed_fresh_(a.first.substr(prefix.size()), now_ms, valve_on) && !valve_on)
        closed.push_back(a.first);
    }
    for (const auto &key : closed) this->alerts_.clear(key, now_ms);
  }
}

void Room::observe_pump_flow_(uint32_t now_ms) {
  const std::string &pump = this->config_.irrigation.pump;
  // Sin bomba mandada (o con presostato, que la bomba no la manda el riego), el flujo se espera mientras la
  // válvula del riego en curso está mandada abierta.
  const bool flow_by_pump = !pump.empty() && !this->config_.irrigation.pressure_switch;
  const std::string flow_source = flow_by_pump ? pump : this->irrigation_.watering_valve();
  if (flow_by_pump || !flow_source.empty()) {
    const auto sent = this->sent_.find(flow_source);
    this->irrigation_.observe_flow(sent != this->sent_.end() && sent->second, flow_source, now_ms, this->signals_,
                                   this->alerts_);
  } else {
    this->irrigation_.observe_flow(false, "", now_ms, this->signals_, this->alerts_);
  }
}

}  // namespace cp
