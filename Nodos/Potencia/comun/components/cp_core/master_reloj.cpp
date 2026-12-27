#include "master.h"
#include "master_internal.h"
#include "hora_nodo.h"

namespace cp {

using namespace detail;

namespace {

// La hora real se guarda en el primer tick y después cada 15 min (para estimarla si SNTP falla al arrancar).
constexpr uint32_t kClockSaveEveryMs = 15U * 60U * 1000U;

constexpr const char *kCalefactor = "calefactor";

// Nombre con que el nodo conoce la salida: «switch/Salida 3» es «Salida 3». "" si no es un switch.
std::string nombre_salida(const EntityLink &link) {
  return link.entity.compare(0, 7, "switch/") == 0 ? link.entity.substr(link.entity.rfind('/') + 1) : "";
}

// Los calefactores del equipo que lleva el latido; los que no entran van a `fuera`.
Calefactores calefactores_de(const Device &device, std::string *fuera = nullptr) {
  Calefactores lista;
  for (const auto &link : device.links) {
    const std::string nombre = nombre_salida(link);
    if (nombre.empty() || link.role != kCalefactor) continue;
    const uint32_t clave = clave_salida(nombre);
    if (lista.tiene(clave)) continue;
    if (lista.n < Calefactores::kMax) lista.claves[lista.n++] = clave;
    else if (fuera != nullptr) *fuera += (fuera->empty() ? "" : ", ") + nombre;
  }
  return lista;
}

}  // namespace

// Hora real, o la estimada si el master arrancó sin SNTP y no vio hora real en este arranque: la última
// guardada + el uptime, con valid y est en true. Sin ancla ni hora real, sigue inválida.
WallTime Master::effective_wall_(const WallTime &wall, uint32_t now_ms) {
  if (wall.valid) {
    this->real_seen_ = true;
    this->anchor_.epoch_s = wall.epoch_s;
    this->anchor_.offset_s = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day - wall.epoch_s;
    this->anchor_.set = true;
    this->save_clock_(now_ms);
    return wall;
  }
  if (this->real_seen_ || !this->anchor_.set) return wall;
  if (!this->estimated_uptime_started_) {
    this->estimated_uptime_ms_ = now_ms;
    this->estimated_uptime_started_ = true;
  } else {
    this->estimated_uptime_ms_ += ms_since(this->estimated_last_ms_, now_ms);
  }
  this->estimated_last_ms_ = now_ms;
  const int64_t epoch = this->anchor_.epoch_s + static_cast<int64_t>(this->estimated_uptime_ms_ / 1000U);
  const int64_t local = epoch + this->anchor_.offset_s;
  WallTime est;
  est.valid = true;
  est.est = true;
  est.epoch_s = epoch;
  est.day = static_cast<int32_t>(local / kSecondsPerDay);
  est.sec_of_day = static_cast<int32_t>(local % kSecondsPerDay);
  return est;
}

// Restaura una vez, con la primera hora real (la estimada del arranque no dice cuánto estuvo apagado), antes del
// primer minuto contado. Después guarda cada 10 min: un corte pierde a lo sumo eso.
void Master::step_band_counts_(const WallTime &wall, uint32_t now_ms) {
  constexpr uint32_t kBandCountsSaveEveryMs = 10 * 60 * 1000;
  if (this->store_ == nullptr || !wall.valid || wall.est) return;
  if (!this->band_counts_restored_) {
    band_counts_restore(this->room_.controllers(), this->band_counts_raw_, wall.epoch_s);
    this->band_counts_raw_.clear();
    this->band_counts_restored_ = true;
    this->band_counts_saved_ms_ = now_ms;
    return;
  }
  if (ms_since(this->band_counts_saved_ms_, now_ms) < kBandCountsSaveEveryMs) return;
  this->band_counts_saved_ms_ = now_ms;
  const std::string json = band_counts_to_json(this->room_.controllers(), wall.epoch_s);
  if (!json.empty()) this->store_->save("band_counts", json);
}

bool Master::save_co2_usage_() {
  if (this->store_ == nullptr) return true;
  JsonDocument doc;
  this->room_.co2_usage().write(doc.to<JsonObject>());
  std::string json;
  serializeJson(doc, json);
  if (!this->store_->save("co2_uso", json)) return false;  // queda pendiente: se reintenta a los 10 min
  this->room_.co2_usage().clear_dirty();
  return true;
}

void Master::step_co2_usage_(uint32_t now_ms) {
  constexpr uint32_t kCo2UsageSaveEveryMs = 10 * 60 * 1000;
  if (!this->room_.co2_usage().dirty() || ms_since(this->co2_usage_saved_ms_, now_ms) < kCo2UsageSaveEveryMs) return;
  this->co2_usage_saved_ms_ = now_ms;
  this->save_co2_usage_();
}

void Master::load_clock_() {
  std::string data;
  if (this->store_ == nullptr || !this->store_->load("clock", data)) return;
  JsonDocument doc;
  if (deserializeJson(doc, data) || !doc["epoch"].is<int64_t>() || !doc["offset"].is<int64_t>() ||
      doc["epoch"].as<int64_t>() <= 0)
    return;
  this->anchor_.epoch_s = doc["epoch"].as<int64_t>();
  this->anchor_.offset_s = doc["offset"].as<int64_t>();
  this->anchor_.set = true;
}

void Master::save_clock_(uint32_t now_ms) {
  if (this->store_ == nullptr) return;
  if (this->clock_saved_once_ && ms_since(this->clock_saved_ms_, now_ms) < kClockSaveEveryMs) return;
  JsonDocument doc;
  doc["epoch"] = this->anchor_.epoch_s;
  doc["offset"] = this->anchor_.offset_s;
  this->store_->save("clock", to_json(doc));
  this->clock_saved_once_ = true;
  this->clock_saved_ms_ = now_ms;
}

// Cuerpo del latido (POST /cp/hb): la hora del master en UTC, y si es estimada. Sin ninguna hora, epoch nulo.
std::string Master::heartbeat_body_(const WallTime &wall, uint32_t now_ms) const {
  JsonDocument doc;
  if (wall.valid) doc["epoch"] = wall.epoch_s; else doc["epoch"] = nullptr;
  doc["epoch_est"] = wall.valid && wall.est;
  doc["light_off_in_s"] = nullptr;
  const auto &light = this->room_.light();
  const bool real_time = wall.valid && !wall.est;
  if (light.mode() == LightMode::SCHEDULE && light.state() == LightState::ON &&
      (!real_time || light.scheduled_state(wall) == LightState::ON)) {
    const int32_t remaining = light.seconds_until_off(wall, now_ms);
    if (remaining > 0 && remaining <= kMaxLightOffInS) doc["light_off_in_s"] = remaining;
  }
  // El horario de 24 h, para que la Potencia lo cuente sola si el master se calla. Sólo con hora real y fuera de
  // mantenimiento: con la alimentación cortada para trabajar, nadie la vuelve a prender.
  const LightSchedule &schedule = light.schedule();
  if (light.mode() == LightMode::SCHEDULE && real_time && !this->room_.light_maintenance() && schedule.minutes_on > 0) {
    const bool always = schedule.minutes_on >= 1440;
    doc["light_on_in_s"] = always ? 0 : schedule_seconds_until_on(schedule, wall.sec_of_day);
    doc["light_on_s"] = always ? kDaySeconds : schedule.minutes_on * 60;
  }
  return to_json(doc);
}

std::string con_calefactores(std::string body, const Device &device) {
  const Calefactores lista = calefactores_de(device);
  if (lista.n != 0) body.insert(body.size() - 1, ",\"calef\":\"" + texto_calefactores(lista) + "\"");
  return body;
}

std::string aviso_calefactores(const Device &device) {
  if (!device.cp_node) return "";
  std::string fuera, aviso;
  const Calefactores lista = calefactores_de(device, &fuera);
  if (!fuera.empty())
    aviso = "sin master, el respaldo puede prender estos calefactores: " + fuera + " (el latido lleva hasta " +
            std::to_string(Calefactores::kMax) + ")";
  for (const auto &link : device.links) {
    const std::string nombre = nombre_salida(link);
    if (nombre.empty() || link.role == kCalefactor || !lista.tiene(clave_salida(nombre))) continue;
    aviso += (aviso.empty() ? "" : "; ") + ("sin master, el respaldo apaga también " + nombre) +
             ": el nodo la confunde con un calefactor; cambiale el nombre";
  }
  return aviso;
}

}  // namespace cp
