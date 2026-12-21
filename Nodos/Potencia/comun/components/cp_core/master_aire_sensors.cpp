#include <algorithm>
#include <set>

#include "master.h"

namespace cp {
namespace {
constexpr float kCanopyMinC = 5.0f;
// Hasta 60 °C es una lectura real de una sala que se calienta (la alarma tiene que verla); más es un sensor roto.
constexpr float kCanopyMaxC = 60.0f;
constexpr float kCanopyMaxJumpC = 3.0f;
constexpr uint32_t kCanopyJumpWindowMs = 60000;
constexpr float kCanopyOutlierC = 3.0f;
// Histéresis: un punto ya apartado vuelve recién al bajar de este desvío. Sin ella, una diferencia que
// ronda el corte prende y apaga el aviso cada pocos segundos.
constexpr float kCanopyOutlierClearC = 2.5f;
constexpr const char *kCanopyOutlierAlert = "aire:canopy_atipico";
}  // namespace

float Master::aire_canopy_(uint32_t now_ms) {
  const auto points = this->aire_points_();
  auto &previous = this->aire_canopy_samples_;
  for (auto it = previous.begin(); it != previous.end();) {
    if (std::find(points.begin(), points.end(), it->first) == points.end()) it = previous.erase(it);
    else ++it;
  }

  std::vector<std::pair<float, std::string>> values;
  for (const auto &point : points) {
    float value;
    uint32_t at_ms;
    if (!this->room_.signals().get_at(signal_key(point, Variable::TEMP), now_ms, value, at_ms) ||
        !std::isfinite(value) || value < kCanopyMinC || value > kCanopyMaxC)
      continue;
    auto &last = previous[point];
    if (std::isfinite(last.value) && ms_since(last.at_ms, at_ms) <= kCanopyJumpWindowMs &&
        std::abs(value - last.value) > kCanopyMaxJumpC)
      continue;
    last = {value, at_ms};
    values.emplace_back(value, point);
  }

  std::sort(values.begin(), values.end());
  std::string outliers;
  std::set<std::string> removed;
  while (values.size() >= 3) {
    const size_t low = (values.size() - 2) / 2;
    const size_t high = (values.size() - 1) / 2;
    std::vector<float> excesses;
    float largest = 0.0f;
    for (size_t i = 0; i < values.size(); ++i) {
      // Los índices de la mediana se desplazan si caen después de la muestra que se compara.
      const size_t other_low = low < i ? low : low + 1;
      const size_t other_high = high < i ? high : high + 1;
      const float median = (values[other_low].first + values[other_high].first) / 2.0f;
      const float limit = this->aire_canopy_outliers_.count(values[i].second) ? kCanopyOutlierClearC : kCanopyOutlierC;
      const float excess = std::abs(values[i].first - median) - limit;
      excesses.push_back(excess);
      largest = std::max(largest, excess);
    }
    if (largest <= 0.0f) break;

    // Quita primero el que más pasa su corte. En 25/25/38 los 25 se mantienen juntos.
    // Si empatan se quitan juntos, para evitar que el orden de los puntos decida.
    size_t i = 0;
    values.erase(std::remove_if(values.begin(), values.end(), [&](const auto &sample) {
      if (excesses[i++] != largest) return false;
      if (!outliers.empty()) outliers += ", ";
      outliers += sample.second;
      removed.insert(sample.second);
      return true;
    }), values.end());
  }
  this->aire_canopy_outliers_ = std::move(removed);

  float total = 0.0f;
  for (const auto &sample : values) total += sample.first;

  auto &alerts = this->room_.alerts();
  if (outliers.empty()) {
    alerts.clear(kCanopyOutlierAlert, now_ms);
  } else {
    const std::string text = "Lectura del canopy apartada de los demás puntos: " + outliers;
    const auto active = alerts.active().find(kCanopyOutlierAlert);
    if (active == alerts.active().end() || active->second.text != text)
      alerts.raise(kCanopyOutlierAlert, text, now_ms, "aire\ncontrol\npoints");
  }
  return values.empty() ? NAN : total / static_cast<float>(values.size());
}

float Master::aire_outlet_(const Device &device, uint32_t now_ms) const {
  const float value = device.aire_outlet_c;
  if (!outlet_reading_valid(value) ||
      ms_since(device.aire_outlet_ms, now_ms) > this->settings_.signal_max_age_s * 1000U)
    return NAN;
  return value;
}

// Lo que mira Cuidar el VPD: el controlador de VPD que gobierna ahora (con objetivo y dato) y el rol deshumidificador.
void Master::aire_humidity_(AireSetpointInput &in) {
  const auto &controllers = this->room_.controllers();
  const auto &steps = this->room_.controller_steps();
  for (size_t i = 0; i < controllers.size() && i < steps.size(); i++) {
    if (controllers[i].config().variable != Variable::VPD || !steps[i].active) continue;
    in.vpd_kpa = steps[i].reading;
    in.vpd_target_kpa = steps[i].target;
    in.vpd_band_kpa = controllers[i].config().band;
    break;
  }
  const auto &roles = this->room_.config().roles;
  const auto role = roles.find("deshumidificador");
  if (role == roles.end() || role->second.empty()) return;
  bool all_known = true;
  for (const auto &output : role->second) {
    bool on = false;
    if (!this->room_.observed(output, on)) all_known = false;
    else if (on) {
      in.dehu = AireDehu::ON;
      return;
    }
  }
  if (all_known) in.dehu = AireDehu::OFF;
}

}  // namespace cp
