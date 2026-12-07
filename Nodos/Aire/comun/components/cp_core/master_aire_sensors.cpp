#include <algorithm>
#include <set>

#include "master.h"

namespace cp {
namespace {
constexpr float kCanopyMinC = 5.0f;
// Hasta 60 °C es una lectura real de un cuarto que se calienta (la alarma tiene que verla); más es un sensor roto.
constexpr float kCanopyMaxC = 60.0f;
constexpr float kCanopyMaxJumpC = 3.0f;
constexpr uint32_t kCanopyJumpWindowMs = 60000;
constexpr float kCanopyOutlierC = 3.0f;
// Histéresis: un punto ya apartado vuelve recién al bajar de este desvío. Sin ella, una diferencia que
// ronda el corte prende y apaga el aviso cada pocos segundos.
constexpr float kCanopyOutlierClearC = 2.5f;
constexpr const char *kCanopyOutlierAlert = "aire:canopy_atipico";
constexpr float kOutletMinC = -55.0f;
constexpr float kOutletMaxC = 125.0f;
constexpr float kOutletPowerOnC = 85.0f;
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
  if (!std::isfinite(value) || value < kOutletMinC || value > kOutletMaxC || value == kOutletPowerOnC ||
      ms_since(device.aire_outlet_ms, now_ms) > this->settings_.signal_max_age_s * 1000U)
    return NAN;
  return value;
}

}  // namespace cp
