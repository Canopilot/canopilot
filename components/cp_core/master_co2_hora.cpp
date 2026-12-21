// Tope de CO2 por hora del nodo: la válvula se cierra sola al llegar a «CO2 tope por hora» (s por hora) aunque el master
// siga pidiendo gas. El nodo publica lo usado (sensor «CO2 valvula ultima hora»); acá sólo se lee y se avisa una vez por
// episodio. No cambia ninguna orden: el corte es del nodo. Sin dato vigente no se avisa ni se cierra nada.

#include <cmath>

#include "master.h"
#include "master_internal.h"

namespace cp {

namespace {
constexpr uint32_t kCo2HourFreshMs = 180000U;  // el nodo publica cada 60 s
}

bool Master::co2_hour_cap_(const Device &d, float &cap) const {
  const auto *settings = this->gateway_.settings_of(d.id);
  if (settings == nullptr) return false;
  for (const auto &par : *settings)
    if (par.second.name == "CO2 tope por hora" && std::isfinite(par.second.value) && par.second.value > 0.0f) {
      cap = par.second.value;
      return true;
    }
  return false;
}

bool Master::co2_hour_used_(const Device &d, uint32_t now_ms, float &used) const {
  if (!std::isfinite(d.co2_valve_hour_s) || ms_since(d.co2_valve_hour_ms, now_ms) > kCo2HourFreshMs) return false;
  used = d.co2_valve_hour_s;
  return true;
}

void Master::step_co2_hour_(uint32_t now_ms) {
  Alerts &alerts = this->room_.alerts();
  for (const auto &d : this->registry_.devices()) {
    const std::string key = "co2-tope-hora:" + d.id;
    float cap = NAN, used = NAN;
    if (d.status != DeviceStatus::CONFIRMED || !this->co2_hour_cap_(d, cap) || !this->co2_hour_used_(d, now_ms, used)) continue;
    const bool active = alerts.active().count(key) != 0;
    if (!active && used >= cap - 0.5f && !alerts.paused(d.id)) {
      // Una sola vez por episodio: mientras siga activo no se vuelve a levantar.
      alerts.raise(key, "Tope de CO₂ por hora alcanzado (" + std::to_string(static_cast<int>(cap + 0.5f)) + " s)", now_ms,
                   "dispositivos\n" + d.id, d.id, "Hay saldo de CO₂ por hora de nuevo");
    } else if (active && used < cap / 2.0f) {
      alerts.recover(key, now_ms, "Hay saldo de CO₂ por hora de nuevo");  // la hora que pasó liberó la mitad del tope
    }
  }
}

}  // namespace cp
