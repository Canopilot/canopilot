#include "camera.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cstdio>
#include <set>

namespace cp::camera {

namespace {

constexpr uint32_t kDaySeconds = 86400;

bool digits(const std::string &s, size_t from, size_t count) {
  for (size_t i = from; i < from + count; ++i)
    if (s[i] < '0' || s[i] > '9')
      return false;
  return true;
}

int clamp_int(int v, int lo, int hi) { return std::min(std::max(v, lo), hi); }

}  // namespace

bool valid_id(const std::string &id) {
  if (id.empty() || id.size() > 32)
    return false;
  for (char c : id)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
      return false;
  return true;
}

bool valid_date(const std::string &d) {
  if (d.size() != 10 || d[4] != '-' || d[7] != '-' || !digits(d, 0, 4) || !digits(d, 5, 2) || !digits(d, 8, 2))
    return false;
  const int month = (d[5] - '0') * 10 + (d[6] - '0');
  const int day = (d[8] - '0') * 10 + (d[9] - '0');
  return month >= 1 && month <= 12 && day >= 1 && day <= 31;
}

bool valid_photo_name(const std::string &f) {
  // HHMMSS-mmm.jpg
  if (f.size() != 14 || f[6] != '-' || f.compare(10, 4, ".jpg") != 0 || !digits(f, 0, 6) || !digits(f, 7, 3))
    return false;
  const int hh = (f[0] - '0') * 10 + (f[1] - '0');
  const int mm = (f[2] - '0') * 10 + (f[3] - '0');
  const int ss = (f[4] - '0') * 10 + (f[5] - '0');
  return hh <= 23 && mm <= 59 && ss <= 59;
}

std::string photo_name(uint32_t sec_of_day, uint32_t ms) {
  const uint32_t s = sec_of_day % kDaySeconds;
  char buf[32];
  std::snprintf(buf, sizeof buf, "%02u%02u%02u-%03u.jpg", static_cast<unsigned>(s / 3600),
                static_cast<unsigned>((s % 3600) / 60), static_cast<unsigned>(s % 60), static_cast<unsigned>(ms % 1000));
  return buf;
}

std::vector<uint32_t> photo_times(uint32_t on_s, uint32_t light_s, int n) {
  std::vector<uint32_t> out;
  if (n <= 0 || light_s == 0)
    return out;
  out.reserve(static_cast<size_t>(n));
  for (int k = 0; k < n; ++k) {
    // (k + 0.5) * light_s / n en enteros: (2k + 1) * light_s / (2n), redondeado hacia abajo.
    const uint64_t off = (static_cast<uint64_t>(2 * k + 1) * light_s) / (2 * static_cast<uint64_t>(n));
    out.push_back(static_cast<uint32_t>((on_s + off) % kDaySeconds));
  }
  return out;
}

int due_photo(const std::vector<uint32_t> &times, uint32_t sec_of_day, uint64_t done_mask, uint32_t grace_s) {
  const uint32_t now = sec_of_day % kDaySeconds;
  // done_mask tiene 64 bits: las tomas con índice >= 64 no se pueden marcar, así que no disparan.
  for (size_t k = 0; k < times.size() && k < 64; ++k) {
    if (done_mask & (uint64_t{1} << k))
      continue;
    const uint32_t since = (now + kDaySeconds - times[k] % kDaySeconds) % kDaySeconds;
    if (since < grace_s)
      return static_cast<int>(k);
  }
  return -1;
}

std::vector<Config> read_config(const std::string &json) {
  std::vector<Config> out;
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonArrayConst>())
    return out;
  std::set<std::string> seen;
  for (JsonObjectConst o : doc.as<JsonArrayConst>()) {
    Config c;
    c.id = o["id"] | "";
    if (!valid_id(c.id) || !seen.insert(c.id).second)
      continue;
    c.name = o["name"] | "";
    c.host = o["host"] | "";
    c.port = clamp_int(o["port"] | 8080, 1, 65535);
    c.photos_per_day = clamp_int(o["photos_per_day"] | 4, 0, 48);
    c.live_interval_s = clamp_int(o["live_interval_s"] | 1, 1, 60);
    out.push_back(c);
  }
  return out;
}

std::string write_config(const std::vector<Config> &cams) {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (const Config &c : cams) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = c.id.c_str();
    o["name"] = c.name.c_str();
    o["host"] = c.host.c_str();
    o["port"] = c.port;
    o["photos_per_day"] = c.photos_per_day;
    o["live_interval_s"] = c.live_interval_s;
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

bool Shared::frame(uint64_t now_ms, uint32_t interval_ms, const Capture &capture, std::string &out, uint32_t idle_ms) {
  std::unique_lock<std::mutex> lock(this->mu_);
  // Los que llegan mientras hay una captura en curso esperan esa y después miran el cuadro que dejó.
  this->cv_.wait(lock, [this] { return !this->busy_; });
  if (this->have_ && now_ms >= this->at_ms_ && now_ms - this->at_ms_ < interval_ms) {
    out = this->last_;
    return true;
  }
  this->busy_ = true;
  const bool idle = !this->have_ || now_ms < this->at_ms_ || now_ms - this->at_ms_ > idle_ms;
  lock.unlock();  // la red no se hace con el mutex tomado

  std::string jpeg;
  // Ocioso: el primer disparo puede ser un cuadro viejo de la cola de ESPHome; se descarta y vale el segundo.
  const bool ok = idle ? (capture(jpeg) && capture(jpeg)) : capture(jpeg);

  lock.lock();
  if (ok) {
    this->last_ = jpeg;
    this->at_ms_ = now_ms;
    this->have_ = true;
    out = this->last_;
  }
  this->busy_ = false;
  this->cv_.notify_all();
  return ok;
}

}  // namespace cp::camera
