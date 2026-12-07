#include "hora_nodo.h"

#include <ArduinoJson.h>

namespace cp {

namespace {

// Mismo piso que el master (VALID_EPOCH): antes de esto el reloj no está en hora.
constexpr int64_t kEpochMinimo = 1700000000;
// El contrato del latido es uint32 de segundos UTC.
constexpr int64_t kEpochMaximo = 4294967295LL;
// Un latido hasta 1 s por delante del reloj cuenta como uptime 0 (igual que el silencio).
constexpr uint32_t kMaxAdelantoMs = 1000;

bool en_rango(int64_t epoch_s) { return epoch_s >= kEpochMinimo && epoch_s <= kEpochMaximo; }

// Hora de una base más el uptime transcurrido desde que llegó. Sobrevive a la vuelta de millis().
int64_t envejecida(uint32_t base_ms, int64_t base_epoch_s, uint32_t now_ms) {
  const uint32_t adelanto = ms_since(now_ms, base_ms);  // base - now, mod 2^32: > 0 sólo si la base va adelante
  const uint32_t transcurrido = (adelanto != 0 && adelanto <= kMaxAdelantoMs) ? 0 : ms_since(base_ms, now_ms);
  return base_epoch_s + static_cast<int64_t>(transcurrido / 1000);
}

}  // namespace

bool parse_latido(const char *body, size_t len, Latido &out) {
  JsonDocument doc;
  if (deserializeJson(doc, body, len))
    return false;
  out = Latido{};
  if (doc["epoch"].is<int64_t>()) {
    out.hay_epoch = true;
    out.epoch_s = doc["epoch"].as<int64_t>();
  }
  out.est = doc["epoch_est"].is<bool>() ? doc["epoch_est"].as<bool>() : true;
  if (doc["light_off_in_s"].is<int32_t>()) {
    const int32_t seconds = doc["light_off_in_s"].as<int32_t>();
    if (seconds > 0 && seconds <= kMaxLightOffInS) out.light_off_in_s = seconds;
  }
  if (doc["light_on_in_s"].is<int32_t>() && doc["light_on_s"].is<int32_t>()) {
    const int32_t in_s = doc["light_on_in_s"].as<int32_t>();
    const int32_t on_s = doc["light_on_s"].as<int32_t>();
    if (in_s >= 0 && in_s < kDaySeconds && on_s > 0 && on_s <= kDaySeconds) {
      out.light_on_in_s = in_s;
      out.light_on_s = on_s;
    }
  }
  return true;
}

void HoraNodo::latido(int64_t epoch_s, bool est, uint32_t now_ms) {
  if (!en_rango(epoch_s))
    return;
  this->latido_ = Base{true, est, epoch_s, now_ms};
}

void HoraNodo::cargar_guardada(int64_t epoch_s, uint32_t now_ms) {
  if (!en_rango(epoch_s))
    return;
  this->guardada_ = Base{true, true, epoch_s, now_ms};
}

HoraNodo::Hora HoraNodo::ahora(uint32_t now_ms, bool rtc_valid, int64_t rtc_epoch_s) const {
  if (this->latido_.hay && !this->latido_.est)
    return Hora{true, true, envejecida(this->latido_.ms, this->latido_.epoch_s, now_ms), Source::MASTER};
  if (rtc_valid)
    return Hora{true, true, rtc_epoch_s, Source::SNTP};
  if (this->latido_.hay)
    return Hora{true, false, envejecida(this->latido_.ms, this->latido_.epoch_s, now_ms), Source::MASTER};
  if (this->guardada_.hay)
    return Hora{true, false, envejecida(this->guardada_.ms, this->guardada_.epoch_s, now_ms), Source::SAVED};
  return Hora{};
}

}  // namespace cp
