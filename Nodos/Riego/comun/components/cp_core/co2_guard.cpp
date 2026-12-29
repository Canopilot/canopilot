#include "co2_guard.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "clock.h"
#include "signal_table.h"

namespace cp {

namespace {
std::string ppm_text(float ppm) {
  return std::to_string(static_cast<long>(std::lround(ppm)));
}
std::string min_text(uint32_t ms) {
  return std::to_string(ms / 60000U);
}
}  // namespace

const char *to_string(Co2Block block) {
  switch (block) {
    case Co2Block::HIGH:
      return "alto";
    case Co2Block::RISES_CLOSED:
      return "sube_cerrada";
    case Co2Block::FROZEN:
      return "congelado";
    case Co2Block::ERRATIC:
      return "erratico";
    case Co2Block::DOOR:
      return "puerta";
    case Co2Block::DOOR_UNKNOWN:
      return "puerta_sin_lectura";
  }
  return "";
}

std::string Co2Guard::text(Co2Block block) const {
  const Co2GuardConfig &c = this->config_;
  switch (block) {
    case Co2Block::HIGH:
      return "CO2 bloqueado: la lectura pasó los " + ppm_text(c.max_ppm) + " ppm. Se desbloquea solo cuando baje de " +
             ppm_text(c.max_ppm - c.max_hysteresis_ppm) + " ppm.";
    case Co2Block::RISES_CLOSED:
      return "CO2 bloqueado: sube con la válvula cerrada. Cerrar la llave de la garrafa y revisar la válvula y el "
             "regulador. Se desbloquea solo cuando deje de subir.";
    case Co2Block::FROZEN:
      return "CO2 bloqueado: el sensor de CO2 repite exactamente el mismo número hace " + min_text(c.frozen_ms) +
             " min; puede estar trabado. Se desbloquea solo cuando la lectura se mueva.";
    case Co2Block::ERRATIC:
      return "CO2 bloqueado: el sensor de CO2 da lecturas que saltan sin sentido (¿mojado o dañado?). Se desbloquea "
             "solo después de " +
             min_text(c.erratic_release_ms) + " min de lecturas normales.";
    case Co2Block::DOOR:
      return "CO2 bloqueado: la puerta lleva " + min_text(c.door_min_ms) +
             " min abierta, así que no entra gas. Se desbloquea solo cuando se cierre la puerta.";
    case Co2Block::DOOR_UNKNOWN:
      return "CO2 bloqueado: la puerta no informa (su equipo no da señal o el sensor no tiene lectura), así que no se "
             "sabe si está abierta y no entra gas. Se desbloquea solo cuando la puerta vuelva a informar.";
  }
  return "";
}

std::string Co2Guard::cause_key(Co2Block block) const {
  if (block == Co2Block::FROZEN) {
    for (const auto &entry : this->tracks_)
      if (entry.second.frozen) return entry.first;
  }
  if (block == Co2Block::ERRATIC) {
    for (const auto &entry : this->tracks_)
      if (entry.second.events.size() >= this->config_.erratic_events) return entry.first;
    for (const auto &entry : this->tracks_)
      if (entry.second.any_event) return entry.first;
  }
  return "";
}

std::string Co2Guard::release_text(Co2Block block) const {
  switch (block) {
    case Co2Block::HIGH:
      return "CO2 desbloqueado: la lectura bajó de " +
             ppm_text(this->config_.max_ppm - this->config_.max_hysteresis_ppm) + " ppm.";
    case Co2Block::RISES_CLOSED:
      return "CO2 desbloqueado: dejó de subir con la válvula cerrada.";
    case Co2Block::FROZEN:
      return "CO2 desbloqueado: el sensor de CO2 volvió a moverse.";
    case Co2Block::ERRATIC:
      return "CO2 desbloqueado: el sensor de CO2 da lecturas normales.";
    case Co2Block::DOOR:
      return "CO2 desbloqueado: se cerró la puerta.";
    case Co2Block::DOOR_UNKNOWN:
      return "CO2 desbloqueado: la puerta volvió a informar.";
  }
  return "";
}

void Co2Guard::set_(Co2Block block, bool on) {
  if (on)
    this->blocks_ |= static_cast<uint8_t>(block);
  else
    this->blocks_ &= static_cast<uint8_t>(~static_cast<uint8_t>(block));
}

bool Co2Guard::quiet_(uint32_t now_ms) const {
  return this->started_ && !this->open_now_ &&
         ms_since(this->closed_at_ms_, now_ms) >= this->mix_wait_ms_ + this->config_.settle_ms;
}

bool Co2Guard::closed_past_mix_(uint32_t now_ms) const {
  return this->started_ && !this->open_now_ && ms_since(this->closed_at_ms_, now_ms) >= this->mix_wait_ms_;
}

void Co2Guard::on_reading(const std::string &key, float ppm, uint32_t now_ms) {
  const Co2GuardConfig &c = this->config_;
  Track &t = this->tracks_[key];
  if (!std::isfinite(ppm)) {  // sin lectura: no acusa al sensor, pero corta las comparaciones
    t.have = false;
    return;
  }
  // Errático: una lectura imposible cuenta siempre; un salto, sólo con la válvula quieta, porque cerca de la salida
  // del gas un pulso da picos reales.
  const bool impossible = ppm < kCo2MinPpm || ppm > kCo2MaxPpm;
  bool event = impossible;
  if (!impossible && t.have) {
    const float dt_s = std::max(1.0f, static_cast<float>(ms_since(t.last_ms, now_ms)) / 1000.0f);
    const float jump = std::fabs(ppm - t.last);
    event = jump >= c.jump_ppm && jump / dt_s >= c.jump_ppm_s && this->quiet_(now_ms);
  }
  if (event) {
    t.events.push_back(now_ms);
    t.last_event_ms = now_ms;
    t.any_event = true;
  }
  while (!t.events.empty() && ms_since(t.events.front(), now_ms) > c.erratic_window_ms)
    t.events.erase(t.events.begin());
  if (t.events.size() >= c.erratic_events) this->set_(Co2Block::ERRATIC, true);
  if (impossible) return;  // una lectura imposible no es referencia de nada

  // Congelado: el mismo número exacto, lectura tras lectura.
  if (t.have && ppm == t.same) {
    if (t.same_count < 0xFFFF) t.same_count++;
  } else {
    t.same = ppm;
    t.same_since_ms = now_ms;
    t.same_count = 1;
  }
  if (t.frozen) {
    if (t.have && ppm != t.last && t.changes < 0xFFFF) t.changes++;
    t.lo = std::min(t.lo, ppm);
    t.hi = std::max(t.hi, ppm);
    if (t.changes >= c.frozen_release_changes && t.hi - t.lo >= c.frozen_release_span_ppm) t.frozen = false;
  } else if (t.same_count >= c.frozen_min_readings && ms_since(t.same_since_ms, now_ms) >= c.frozen_ms) {
    t.frozen = true;
    t.changes = 0;
    t.lo = t.hi = ppm;
  }
  t.have = true;
  t.last = ppm;
  t.last_ms = now_ms;
  this->update_frozen_();
}

void Co2Guard::update_frozen_() {
  bool frozen = false;
  for (const auto &entry : this->tracks_) frozen = frozen || entry.second.frozen;
  this->set_(Co2Block::FROZEN, frozen);
}

void Co2Guard::retain(const std::function<bool(const std::string &)> &keep) {
  for (auto it = this->tracks_.begin(); it != this->tracks_.end();)
    it = keep(it->first) ? std::next(it) : this->tracks_.erase(it);
  this->update_frozen_();
}

void Co2Guard::step(const Co2GuardInput &in) {
  const Co2GuardConfig &c = this->config_;
  if (!this->started_) {
    // Al arrancar no se sabe si recién hubo un pulso: se cuenta como recién cerrada.
    this->started_ = true;
    this->closed_at_ms_ = in.now_ms;
    this->was_open_ = in.valve_open;
  }
  const bool opened = in.valve_open && !this->was_open_;
  if (!in.valve_open && this->was_open_) this->closed_at_ms_ = in.now_ms;
  this->was_open_ = in.valve_open;
  this->open_now_ = in.valve_open;
  this->mix_wait_ms_ = in.mix_wait_ms;

  if (this->has(Co2Block::ERRATIC)) {
    bool clean = true;
    for (const auto &entry : this->tracks_)
      clean =
          clean && (!entry.second.any_event || ms_since(entry.second.last_event_ms, in.now_ms) >= c.erratic_release_ms);
    if (clean) {
      this->set_(Co2Block::ERRATIC, false);
      for (auto &entry : this->tracks_) entry.second.events.clear();
    }
  }
  // La puerta no depende de la lectura: con la puerta abierta de más, no entra gas aunque el sensor falle.
  this->set_(Co2Block::DOOR, c.door_min_ms > 0 && in.door_open_ms >= c.door_min_ms);
  // Un binario publica sólo al cambiar: una puerta que dejó de informar puede haberse abierto sin que se sepa.
  this->set_(Co2Block::DOOR_UNKNOWN, c.door_min_ms > 0 && in.door_unknown);
  // Sin lectura, o con un sensor que salta, no se juzga nada que dependa del valor.
  if (!in.have_ppm || this->has(Co2Block::ERRATIC)) {
    this->have_rate_ref_ = false;
    this->rise_count_ = 0;
    this->calm_count_ = 0;
    this->have_fast_ref_ = false;
    this->fast_count_ = 0;
    this->weak_ = this->low_ = Stall();
    this->empty_ = this->pulsed_ = false;
    return;
  }

  if (in.ppm >= c.max_ppm)
    this->set_(Co2Block::HIGH, true);
  else if (in.ppm < c.max_ppm - c.max_hysteresis_ppm)
    this->set_(Co2Block::HIGH, false);

  // De noche la respiración sube el CO2 con la válvula cerrada (unos ppm/min): el umbral sube a rise_night_factor
  // veces el de día. Una válvula pegada sigue subiendo mucho más rápido. Al cambiar la luz, la ventana arranca de cero.
  const float rise_limit = in.lights_on ? c.rise_ppm_min : c.rise_ppm_min * c.rise_night_factor;
  if (in.lights_on != this->rate_lights_on_) {
    this->rate_lights_on_ = in.lights_on;
    this->have_rate_ref_ = false;
  }
  if (this->quiet_(in.now_ms)) {
    if (!this->have_rate_ref_) {
      this->have_rate_ref_ = true;
      this->rate_ref_ms_ = in.now_ms;
      this->rate_ref_ppm_ = in.ppm;
    } else if (ms_since(this->rate_ref_ms_, in.now_ms) >= c.rise_window_ms) {
      const float minutes = static_cast<float>(ms_since(this->rate_ref_ms_, in.now_ms)) / 60000.0f;
      const float rate = (in.ppm - this->rate_ref_ppm_) / minutes;
      if (rate > rise_limit) {
        this->calm_count_ = 0;
        if (this->rise_count_ < 255) this->rise_count_++;
        if (this->rise_count_ >= c.rise_confirms) this->set_(Co2Block::RISES_CLOSED, true);
      } else {
        this->rise_count_ = 0;
        if (rate <= rise_limit / 3.0f) {
          if (this->calm_count_ < 255) this->calm_count_++;
        } else {
          this->calm_count_ = 0;
        }
        if (this->calm_count_ >= c.rise_release_windows) this->set_(Co2Block::RISES_CLOSED, false);
      }
      this->rate_ref_ms_ = in.now_ms;
      this->rate_ref_ppm_ = in.ppm;
    }
  } else {
    this->have_rate_ref_ = false;
    this->rise_count_ = 0;
    this->calm_count_ = 0;
  }

  // Disparo rápido: pasada la mezcla, sin esperar el settle. Una subida de fast_rise_factor veces rise_ppm_min en
  // fast_windows ventanas seguidas no la explica un pulso.
  if (this->closed_past_mix_(in.now_ms)) {
    if (!this->have_fast_ref_) {
      this->have_fast_ref_ = true;
      this->fast_ref_ms_ = in.now_ms;
      this->fast_ref_ppm_ = in.ppm;
    } else if (ms_since(this->fast_ref_ms_, in.now_ms) >= c.rise_window_ms) {
      const float minutes = static_cast<float>(ms_since(this->fast_ref_ms_, in.now_ms)) / 60000.0f;
      const float rate = (in.ppm - this->fast_ref_ppm_) / minutes;
      if (rate >= c.fast_rise_factor * c.rise_ppm_min) {
        if (this->fast_count_ < 255) this->fast_count_++;
        if (this->fast_count_ >= c.fast_windows) this->set_(Co2Block::RISES_CLOSED, true);
      } else {
        this->fast_count_ = 0;
      }
      this->fast_ref_ms_ = in.now_ms;
      this->fast_ref_ppm_ = in.ppm;
    }
  } else {
    this->have_fast_ref_ = false;
    this->fast_count_ = 0;
  }

  // Con la puerta abierta (o sin saber si lo está) el CO2 se va por ahí: no dice nada de la garrafa.
  const bool asking = in.demand && !in.exhaust_on && in.door_open_ms == 0 && !in.door_unknown;
  this->low_by_ppm_ = in.target_ppm - in.ppm;
  this->weak_.step(asking, opened, in.ppm, c.weak_min_rise_ppm, in.now_ms, c);
  this->low_.step(asking && this->low_by_ppm_ > c.low_deficit_ppm, opened, in.ppm, c.low_min_rise_ppm, in.now_ms, c);

  if (in.exhaust_on || in.door_open_ms > 0 || in.door_unknown) {
    this->pulsed_ = false;
  } else if (in.valve_open) {
    if (!this->pulsed_) {
      this->trend_ = Trend();
      this->trend_.since_ms = in.now_ms;
    }
    this->pulsed_ = true;
    this->last_pulse_ms_ = in.now_ms;
  }
  if (this->pulsed_ && ms_since(this->last_pulse_ms_, in.now_ms) > c.empty_pulse_ms) this->pulsed_ = false;
  // Con pulsos espaciados la ventana abarca al menos uno: si no, el promedio subiría en una y no en la otra.
  const uint32_t window_ms = std::max(c.empty_window_ms, 2 * in.mix_wait_ms);
  if (this->pulsed_)
    this->trend_.step(in.ppm, in.now_ms, window_ms,
                      c.low_min_rise_ppm * static_cast<float>(window_ms) / static_cast<float>(c.weak_window_ms));
  // «Sin subir» sólo decide la entrada: con el ruido del sensor una ventana sube y la otra no, y el aviso parpadeaba.
  this->empty_ = this->pulsed_ && in.lights_on &&
                 (this->empty_ ? in.ppm < c.empty_ppm + c.weak_min_rise_ppm
                               : in.ppm < c.empty_ppm && this->trend_.rising && !*this->trend_.rising);
}

void Co2Guard::Trend::step(float ppm, uint32_t now_ms, uint32_t window_ms, float min_rise_ppm) {
  this->sum += ppm;
  this->n++;
  if (ms_since(this->since_ms, now_ms) < window_ms) return;
  const float mean = static_cast<float>(this->sum / this->n);
  if (this->last) this->rising = mean - *this->last >= min_rise_ppm;
  this->last = mean;
  this->since_ms = now_ms;
  this->sum = 0.0;
  this->n = 0;
}

void Co2Guard::Stall::step(bool asking, bool opened, float ppm, float min_rise_ppm, uint32_t now_ms,
                           const Co2GuardConfig &c) {
  if (!asking) {
    *this = Stall();
    return;
  }
  if (!this->on) {
    this->on = true;
    this->since_ms = now_ms;
    this->min_ppm = ppm;
    this->pulses = opened ? 1 : 0;
    return;
  }
  // La subida se mide desde el mínimo de la ventana: tras una caída (la puerta, el extractor) los pulsos que lo
  // levantan sí suben, aunque no lleguen a donde estaba al empezar.
  this->min_ppm = std::min(this->min_ppm, ppm);
  if (opened && this->pulses < 255) this->pulses++;
  if (ppm - this->min_ppm >= min_rise_ppm) {
    this->stalled = false;
    this->since_ms = now_ms;
    this->min_ppm = ppm;
    this->pulses = 0;
  } else if (ms_since(this->since_ms, now_ms) >= c.weak_window_ms && this->pulses >= c.weak_min_pulses) {
    this->stalled = true;
  }
}

}  // namespace cp
