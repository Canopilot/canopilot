#include "alerts.h"

#include "clock.h"

#include <cstdio>

namespace cp {

void Alerts::restore_history(const std::vector<Event> &older) {
  for (auto it = older.rbegin(); it != older.rend() && history_.size() < 128; ++it) history_.push_front(*it);
}

void Alerts::record_(const Event &event) {
  history_.push_back(event);
  if (history_.size() > 128) history_.pop_front();
  if (history_changed_) history_changed_();
}

void Alerts::clear(const std::string &key, uint32_t now_ms) {
  const auto it = active_.find(key);
  if (it == active_.end()) return;
  record_(Event{key, it->second.text, now_ms, wall_.valid ? wall_.epoch_s : 0, false, it->second.ref, it->second.device, it->second.back});
  active_.erase(it);
  announced_.erase(key);
  dismissed_.erase(key);
}

void Alerts::recover(const std::string &key, uint32_t now_ms, const std::string &back) {
  const auto it = active_.find(key);
  if (it == active_.end()) return;
  const std::string text = !back.empty()               ? back
                           : !it->second.back.empty() ? it->second.back
                                                      : "Se resolvió: " + it->second.text;
  const bool announced = announced_.count(key) != 0;
  clear(key, now_ms);
  if (announced && this->notifier_ != nullptr && this->notifier_->configured())
    this->notifier_->notify("✅ " + text);
}

bool Alerts::dismiss(const std::string &key, uint32_t at_ms) {
  const auto it = active_.find(key);
  if (it == active_.end() || it->second.at_ms != at_ms) return false;
  dismissed_.insert(key);
  return true;
}

bool Alerts::can_send() const {
  return this->notifier_ == nullptr || this->notifier_->configured();
}

bool Alerts::raise_(const std::string &key, const std::string &text, uint32_t now_ms, const std::string &ref,
                    const std::string &device, const std::string &back, bool marked) {
  const bool newly_active = active_.count(key) == 0;
  Event event{key, text, now_ms, wall_.valid ? wall_.epoch_s : 0, true, ref, device, back};
  if (newly_active) { active_[key] = event; record_(event); }
  else {
    auto &cur = active_.at(key);
    cur.text = text;
    cur.back = back;
    if (!ref.empty()) cur.ref = ref;
    if (!device.empty()) cur.device = device;
    event.ref = cur.ref;
    event.device = cur.device;
  }
  // Un equipo que calló con toda la sala: queda en la lista y el historial, pero no sale suelto por Telegram.
  bool &held = active_.at(key).held;
  if (this->muted_(active_.at(key).device)) { held = true; return false; }
  const bool first = newly_active || held;  // retenido (por la caída o por la ventana) y sigue: falta su primer mensaje
  if (!first && this->repeat_ms_ == 0) return false;  // 0 = una sola vez mientras siga activo
  const auto it = this->sent_.find(key);
  const bool soon = it != this->sent_.end() && ms_since(it->second.at_ms, now_ms) < this->resend_window_ms_();
  held = first && soon;  // volvió a pasar enseguida: si sigue activo, sale al cumplirse la ventana
  if (soon) return false;
  this->sent_[key] = Sent{now_ms};
  if (!first) record_(event);
  if (this->notifier_ != nullptr) {
    // Repetido: ya salió antes y sigue activo (no es otra ocurrencia).
    const bool again = !newly_active && this->announced_.count(key) != 0;
    this->notifier_->notify_alert(!marked ? text : (again ? "⚠️ Sigue: " : "⚠️ ") + text, key, active_.at(key).at_ms);
    if (this->notifier_->configured()) this->announced_.insert(key);
  }
  return true;
}

void Alerts::device_seen(const std::string &device, uint32_t now_ms) {
  const auto prev = this->devices_.find(device);
  // Cuánto estuvo callado: desde la última vez que se lo oyó (no desde que salió el aviso).
  const uint32_t min = prev == this->devices_.end() ? 0 : ms_since(prev->second.at_ms, now_ms) / 60000U;
  this->devices_[device] = Seen{now_ms, false, true, false};
  const std::string name = this->display_device_name(device);
  recover("sin-senal:" + device, now_ms,
          min == 0 ? name + " volvió" : name + " volvió tras " + std::to_string(min) + " min sin señal");
}

void Alerts::watch_device(const std::string &device, uint32_t now_ms) {
  this->devices_.emplace(device, Seen{now_ms, false});
}

void Alerts::device_offline(const std::string &device, uint32_t now_ms) {
  this->devices_[device] = Seen{now_ms, true, false, true};
}

void Alerts::forget_device(const std::string &device) {
  clear("sin-senal:" + device, devices_.count(device) ? devices_[device].at_ms : 0);
  this->devices_.erase(device);
  this->paused_.erase(device);
}

bool Alerts::device_silent(const std::string &device, uint32_t now_ms) const {
  const auto it = this->devices_.find(device);
  return it != this->devices_.end() &&
         (it->second.silent || ms_since(it->second.at_ms, now_ms) >= this->device_silent_ms_);
}

void Alerts::check_devices(uint32_t now_ms) {
  this->note_tick_(now_ms);
  // Poniéndose al día, el silencio es del master: se juzga al alcanzar la hora.
  if (this->fall_window_ms_ != 0 && this->stall_.open && static_cast<int32_t>(this->stall_.to_ms - now_ms) > 0) return;
  for (auto &kv : this->devices_)
    if (!kv.second.silent && ms_since(kv.second.at_ms, now_ms) >= this->device_silent_ms_)
      kv.second.silent = true;  // queda marcado: la vuelta de millis no lo "revive"
  this->update_fall_(now_ms);
  for (auto &kv : this->devices_) {
    if (!kv.second.silent) continue;
    const std::string key = "sin-senal:" + kv.first;
    // Pausado o actualizándose: no hay aviso vivo ni sale.
    if (this->paused(kv.first) || this->updating(kv.first)) this->clear(key, now_ms);
    else this->raise(key, this->display_device_name(kv.first) + " sin señal", now_ms, "", kv.first);
  }
}

// Un salto grande entre dos pasadas es un master que estuvo parado: sus equipos no callaron, él no miraba.
void Alerts::note_tick_(uint32_t now_ms) {
  if (this->ticked_) this->note_stall(this->last_tick_ms_, now_ms);
  this->last_tick_ms_ = now_ms;
  this->ticked_ = true;
}

void Alerts::note_stall(uint32_t from_ms, uint32_t to_ms) {
  // Con un hueco abierto, lo que falta reponer es ese mismo hueco.
  if (this->stall_.open || ms_since(from_ms, to_ms) < kTickStallMs || ms_since(from_ms, to_ms) >= 0x80000000U) return;
  this->stall_ = Stall{true, from_ms, to_ms};
}

std::string Alerts::clock_text_(uint32_t ago_ms) const {
  char buf[40];
  if (!this->wall_.valid) {
    std::snprintf(buf, sizeof buf, "hace %u min", static_cast<unsigned>(ago_ms / 60000U));
    return buf;
  }
  const int64_t day = 86400;
  const int64_t s = ((this->wall_.sec_of_day - static_cast<int64_t>(ago_ms / 1000U)) % day + day) % day;
  std::snprintf(buf, sizeof buf, "desde las %02d:%02d", static_cast<int>(s / 3600), static_cast<int>(s % 3600 / 60));
  return buf;
}

// Si callan juntos todos los equipos que hablaban (al menos kFallMinDevices, con su última voz dentro de la ventana) sale
// UN aviso y los sueltos de esos equipos no van a Telegram. Se decide con el primero que cruza el plazo de «sin señal»,
// así ninguno sale antes. Quien habló hace menos de una ventana demuestra que la sala sigue: no hay caída.
// Si el que se paró fue el master, por una ventana o más, el aviso es ése y todos tienen kFallStragglerMs para hablar.
// Con una caída de la sala abierta también: si después no vuelve nadie, sigue la misma.
void Alerts::update_fall_(uint32_t now_ms) {
  const Stall stall = this->stall_;
  this->stall_.open = false;
  const bool stalled =
      stall.open && this->fall_window_ms_ != 0 && ms_since(stall.from_ms, stall.to_ms) >= this->fall_window_ms_;
  if (this->fall_.active) {
    Fall &fall = this->fall_;
    for (auto it = fall.members.begin(); it != fall.members.end();) {
      const auto d = this->devices_.find(*it);
      // Volvió el que habló después de la caída: los que todavía no cumplen el plazo de «sin señal» siguen adentro.
      if (d != this->devices_.end() && static_cast<int32_t>(d->second.at_ms - fall.after_ms) <= 0) { ++it; continue; }
      if (!fall.back && !fall.master) fall.back_ms = now_ms;
      fall.back = true;
      it = fall.members.erase(it);
    }
    // El tiempo que el master estuvo parado no cuenta como espera.
    const bool waited = !stalled && (fall.back || fall.master) && ms_since(fall.back_ms, now_ms) >= kFallStragglerMs;
    // Todos volvieron, o ya pasó la espera: el que falta recupera su aviso propio.
    if (fall.members.empty() || this->fall_window_ms_ == 0 || (waited && (fall.back || !this->active_.count("sala-caida")))) {
      this->close_fall_(now_ms);
    } else if (!stalled) {
      if (waited) {  // el master volvió y la sala sigue caída
        this->clear("master-parado", now_ms);
        fall.master = false;
      }
      return;
    }
  }
  if (this->fall_window_ms_ == 0) return;
  struct Voice {
    const std::string *id;
    uint32_t age;
    bool silent;
  };
  std::vector<Voice> voices;
  uint32_t newest = 0xFFFFFFFFU;
  for (const auto &kv : this->devices_) {
    if (!kv.second.heard || kv.second.offline || this->paused(kv.first) || this->updating(kv.first)) continue;
    const uint32_t age = ms_since(kv.second.at_ms, now_ms);
    voices.push_back({&kv.first, age, kv.second.silent});
    if (age < newest) newest = age;
  }
  std::set<std::string> together;
  if (stalled) {
    this->fall_.active = this->fall_.master = true;
    for (const auto &v : voices) this->fall_.members.insert(*v.id);
    this->fall_.after_ms = this->fall_.back_ms = now_ms;
    this->raise("master-parado", "El master estuvo sin atender " +
                                     std::to_string((ms_since(stall.from_ms, stall.to_ms) + 59999U) / 60000U) + " min", now_ms);
    return;
  }
  if (voices.size() < kFallMinDevices || newest < this->fall_window_ms_) return;
  bool any_silent = false;
  for (const auto &v : voices)
    if (v.age - newest <= this->fall_window_ms_) {
      together.insert(*v.id);
      any_silent = any_silent || v.silent;
    }
  if (together.size() >= kFallMinDevices && any_silent) this->open_fall_(now_ms, together, now_ms - newest);
}

void Alerts::open_fall_(uint32_t now_ms, const std::set<std::string> &members, uint32_t since_ms) {
  this->fall_ = Fall{};
  this->fall_.active = true;
  this->fall_.members = members;
  this->fall_.since_ms = this->fall_.after_ms = since_ms;
  this->raise("sala-caida",
              "Se cayó la sala: " + std::to_string(members.size()) + " equipos sin señal " +
                  this->clock_text_(ms_since(since_ms, now_ms)),
              now_ms);
}

void Alerts::close_fall_(uint32_t now_ms) {
  const bool master = this->fall_.master;
  const uint32_t min = ms_since(this->fall_.since_ms, this->fall_.back ? this->fall_.back_ms : now_ms) / 60000U;
  this->fall_ = Fall{};
  // El master parado ya lo dijo en pasado: su vuelta no necesita otro mensaje.
  if (master) this->clear("master-parado", now_ms);
  this->recover("sala-caida", now_ms, min == 0 ? "Volvió la sala" : "Volvió la sala tras " + std::to_string(min) + " min");
}

void Alerts::set_pause(const std::string &device, int64_t until_epoch) {
  if (until_epoch == 0) this->paused_.erase(device);
  else this->paused_[device] = until_epoch;
}

bool Alerts::paused(const std::string &device) const {
  const auto it = this->paused_.find(device);
  if (it == this->paused_.end()) return false;
  if (it->second < 0) return true;
  return this->wall_.valid && this->wall_.epoch_s < it->second;
}

void Alerts::sweep(uint32_t now_ms) {
  for (auto it = this->sent_.begin(); it != this->sent_.end();) {
    if (ms_since(it->second.at_ms, now_ms) >= this->resend_window_ms_()) {
      it = this->sent_.erase(it);
    } else {
      ++it;
    }
  }
}

}  // namespace cp
