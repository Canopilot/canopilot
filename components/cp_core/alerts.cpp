#include "alerts.h"

#include "clock.h"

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
  if (!newly_active && this->repeat_ms_ == 0) return false;  // 0 = una sola vez mientras siga activo
  const auto it = this->sent_.find(key);
  if (it != this->sent_.end() && ms_since(it->second.at_ms, now_ms) < this->resend_window_ms_())
    return false;
  this->sent_[key] = Sent{now_ms};
  if (!newly_active) record_(event);
  if (this->notifier_ != nullptr) {
    // Repetido: ya salió antes y sigue activo (no es otra ocurrencia).
    const bool again = !newly_active && this->announced_.count(key) != 0;
    this->notifier_->notify(!marked ? text : (again ? "⚠️ Sigue: " : "⚠️ ") + text);
    if (this->notifier_->configured()) this->announced_.insert(key);
  }
  return true;
}

void Alerts::device_seen(const std::string &device, uint32_t now_ms) {
  const auto prev = this->devices_.find(device);
  // Cuánto estuvo callado: desde la última vez que se lo oyó (no desde que salió el aviso).
  const uint32_t min = prev == this->devices_.end() ? 0 : ms_since(prev->second.at_ms, now_ms) / 60000U;
  this->devices_[device] = Seen{now_ms, false};
  const std::string name = this->display_device_name(device);
  recover("sin-senal:" + device, now_ms,
          min == 0 ? name + " volvió" : name + " volvió tras " + std::to_string(min) + " min sin señal");
}

void Alerts::watch_device(const std::string &device, uint32_t now_ms) {
  this->devices_.emplace(device, Seen{now_ms, false});
}

void Alerts::device_offline(const std::string &device, uint32_t now_ms) {
  this->devices_[device] = Seen{now_ms, true};
}

void Alerts::forget_device(const std::string &device) {
  clear("sin-senal:" + device, devices_.count(device) ? devices_[device].at_ms : 0);
  this->devices_.erase(device);
  this->paused_.erase(device);
  this->held_.erase(device);
}

bool Alerts::device_silent(const std::string &device, uint32_t now_ms) const {
  const auto it = this->devices_.find(device);
  return it != this->devices_.end() &&
         (it->second.silent || ms_since(it->second.at_ms, now_ms) >= this->device_silent_ms_);
}

void Alerts::check_devices(uint32_t now_ms) {
  for (auto &kv : this->devices_) {
    if (!kv.second.silent && ms_since(kv.second.at_ms, now_ms) >= this->device_silent_ms_)
      kv.second.silent = true;  // queda marcado: la vuelta de millis no lo "revive"
    if (!kv.second.silent) continue;
    const std::string key = "sin-senal:" + kv.first;
    if (this->paused(kv.first)) this->clear(key, now_ms);  // pausado: no hay aviso vivo ni sale
    else this->raise(key, this->display_device_name(kv.first) + " sin señal", now_ms, "", kv.first);
  }
}

void Alerts::set_pause(const std::string &device, int64_t until_epoch) {
  if (until_epoch == 0) this->paused_.erase(device);
  else this->paused_[device] = until_epoch;
}

bool Alerts::paused_by_user(const std::string &device) const {
  const auto it = this->paused_.find(device);
  if (it == this->paused_.end()) return false;
  if (it->second < 0) return true;
  return this->wall_.valid && this->wall_.epoch_s < it->second;
}

void Alerts::hold(const std::string &device, uint32_t now_ms, uint32_t for_ms) {
  if (for_ms == 0) this->held_.erase(device);
  else this->held_[device] = Hold{now_ms, for_ms};
}

void Alerts::sweep(uint32_t now_ms) {
  for (auto it = this->held_.begin(); it != this->held_.end();) {
    if (ms_since(it->second.at_ms, now_ms) >= it->second.for_ms) it = this->held_.erase(it);
    else ++it;
  }
  for (auto it = this->sent_.begin(); it != this->sent_.end();) {
    if (ms_since(it->second.at_ms, now_ms) >= this->resend_window_ms_()) {
      it = this->sent_.erase(it);
    } else {
      ++it;
    }
  }
}

}  // namespace cp
