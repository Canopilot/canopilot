#include "hora_nodo.h"

#include <ArduinoJson.h>

#include <algorithm>

namespace cp {

namespace {

// Mismo piso que el master (VALID_EPOCH): antes de esto el reloj no está en hora.
constexpr int64_t kEpochMinimo = 1700000000;
// El contrato del latido es uint32 de segundos UTC.
constexpr int64_t kEpochMaximo = 4294967295LL;
// Un latido hasta 1 s por delante del reloj cuenta como uptime 0 (igual que el silencio).
constexpr uint32_t kMaxAdelantoMs = 1000;
constexpr uint32_t kDiaMs = static_cast<uint32_t>(kDaySeconds) * 1000U;
constexpr size_t kLetrasPorClave = 6;

bool en_rango(int64_t epoch_s) { return epoch_s >= kEpochMinimo && epoch_s <= kEpochMaximo; }

}  // namespace

uint32_t clave_salida(const std::string &nombre) {
  uint32_t hash = 2166136261U;  // FNV-1a
  for (const char c : nombre) hash = (hash ^ static_cast<uint8_t>(c)) * 16777619U;
  return (hash ^ (hash >> 24)) & 0xFFFFFFU;
}

bool Calefactores::operator==(const Calefactores &otros) const {
  return this->n == otros.n && std::equal(this->claves.begin(), this->claves.begin() + this->n, otros.claves.begin());
}

std::string texto_calefactores(const Calefactores &lista) {
  std::string texto;
  for (size_t i = 0; i < lista.n; ++i)
    for (int bits = 20; bits >= 0; bits -= 4) texto += "0123456789abcdef"[(lista.claves[i] >> bits) & 0xF];
  return texto;
}

bool parse_calefactores(const char *texto, size_t len, Calefactores &out) {
  if (len % kLetrasPorClave != 0 || len / kLetrasPorClave > Calefactores::kMax) return false;
  Calefactores leidos;
  for (size_t i = 0; i < len; ++i) {
    const char c = texto[i];
    const bool cifra = c >= '0' && c <= '9';
    if (!cifra && (c < 'a' || c > 'f')) return false;
    uint32_t &clave = leidos.claves[i / kLetrasPorClave];
    clave = (clave << 4) | static_cast<uint32_t>(cifra ? c - '0' : c - 'a' + 10);
  }
  leidos.n = len / kLetrasPorClave;
  out = leidos;
  return true;
}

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
  if (doc["calef"].is<const char *>()) {
    const JsonString texto = doc["calef"].as<JsonString>();
    out.hay_calefactores = parse_calefactores(texto.c_str(), texto.size(), out.calefactores);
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

// Hora de una base más el uptime transcurrido desde que llegó.
int64_t HoraNodo::envejecer_(Base &base, uint32_t now_ms) {
  const uint32_t adelanto = ms_since(now_ms, base.ms);  // base - now, mod 2^32: > 0 sólo si la base va adelante
  if (adelanto != 0 && adelanto <= kMaxAdelantoMs) return base.epoch_s;
  // Los días enteros pasan a la base antes de que millis() dé la vuelta (49,7 días). Queda al menos uno atrás: una
  // lectura con un now apenas anterior no la encuentra adelante.
  const uint32_t dias = ms_since(base.ms, now_ms) / kDiaMs;
  if (dias > 1) {
    base.ms += (dias - 1) * kDiaMs;
    base.epoch_s += static_cast<int64_t>(dias - 1) * kDaySeconds;
  }
  return base.epoch_s + static_cast<int64_t>(ms_since(base.ms, now_ms) / 1000);
}

HoraNodo::Hora HoraNodo::ahora(uint32_t now_ms, bool rtc_valid, int64_t rtc_epoch_s) {
  // Las dos, se usen o no: la que hoy no manda también daría la vuelta.
  const int64_t latido = envejecer_(this->latido_, now_ms);
  const int64_t guardada = envejecer_(this->guardada_, now_ms);
  if (this->latido_.hay && !this->latido_.est)
    return Hora{true, true, latido, Source::MASTER};
  if (rtc_valid)
    return Hora{true, true, rtc_epoch_s, Source::SNTP};
  if (this->latido_.hay)
    return Hora{true, false, latido, Source::MASTER};
  if (this->guardada_.hay)
    return Hora{true, false, guardada, Source::SAVED};
  return Hora{};
}

}  // namespace cp
