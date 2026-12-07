#include "signal_table.h"

#include <cmath>
#include <set>
#include <utility>

#include "clock.h"
#include "controller.h"
#include "vpd.h"

namespace cp {

namespace {

// Virtual dentro de virtual más hondo que esto: validate_virtuals ya no deja ciclos; esto sólo corta si llega.
constexpr int kVpdMaxDepth = 8;

// El más viejo de dos instantes: el que vence primero.
uint32_t older_at(uint32_t a, uint32_t b, uint32_t now_ms) {
  return ms_since(a, now_ms) >= ms_since(b, now_ms) ? a : b;
}

}  // namespace

std::string signal_key(const std::string &point, Variable variable) {
  switch (variable) {
    case Variable::TEMP:
      return point + "/temp";
    case Variable::RH:
      return point + "/rh";
    case Variable::VPD:
      return point + "/vpd";
    case Variable::CO2:
      return point + "/co2";
    case Variable::LUX:
      return point + "/lux";
  }
  return point;
}

bool split_signal_key(const std::string &key, std::string &point, Variable &variable) {
  const size_t slash = key.rfind('/');
  if (slash == std::string::npos || slash == 0)
    return false;
  const std::string last = key.substr(slash + 1);
  if (last == "temp") {
    variable = Variable::TEMP;
  } else if (last == "rh") {
    variable = Variable::RH;
  } else if (last == "co2") {
    variable = Variable::CO2;
  } else if (last == "lux") {
    variable = Variable::LUX;
  } else {
    return false;
  }
  point = key.substr(0, slash);
  return true;
}

float plausible_reading(const std::string &key, float value) {
  std::string point;
  Variable variable;
  if (!split_signal_key(key, point, variable))
    return value;
  switch (variable) {
    case Variable::TEMP:
      return value >= kTempMinC && value <= kTempMaxC ? value : NAN;
    case Variable::RH:
      return value > 0.0f && value <= kRhMaxPct ? value : NAN;
    case Variable::CO2:
      return value >= kCo2MinPpm && value <= kCo2MaxPpm ? value : NAN;
    case Variable::VPD:
    case Variable::LUX:
      return value;
  }
  return value;
}

void SignalTable::set(const std::string &key, float value, uint32_t now_ms) {
  this->entries_[key] = Entry{value, now_ms, std::isfinite(value)};
}

void SignalTable::sweep(uint32_t now_ms) {
  for (auto &kv : this->entries_) {
    if (kv.second.fresh && ms_since(kv.second.at_ms, now_ms) > this->max_age_ms_)
      kv.second.fresh = false;
  }
}

void SignalTable::set_virtuals(std::vector<VirtualDef> defs) {
  this->virtuals_.clear();
  for (auto &def : defs) {
    const std::string id = def.id;
    this->virtuals_[id] = std::move(def);
  }
}

void SignalTable::publish_vpd(uint32_t now_ms) {
  // Sólo puntos con temperatura. Un virtual de clima entra porque publica la suya (el min/máx/diff igual
  // calcula el VPD por miembro). Un virtual sin temperatura —un máximo de lux, por ejemplo— no tiene de
  // dónde salir el VPD: publicarlo dejaría una señal vacía para siempre. Se junta la lista antes de
  // escribir: set() agrega claves y no recorremos el mapa mientras tanto.
  std::set<std::string> points;
  for (const auto &kv : this->entries_) {
    std::string point;
    Variable variable;
    if (split_signal_key(kv.first, point, variable) && variable == Variable::TEMP)
      points.insert(point);
  }
  for (const auto &kv : this->virtuals_)
    if (!points.count(kv.first))
      this->erase(kv.first + "/vpd");
  for (const auto &point : points) {
    float vpd = 0.0f;
    uint32_t at_ms = now_ms;
    const bool valid = this->vpd_of_point_(point, now_ms, vpd, at_ms, 0.0f, false, 0);
    // Un virtual sin VPD calculable no deja la clave: en el estado figuraría vacía para siempre. Un punto
    // físico con temperatura sigue publicando aunque falte la humedad.
    if (this->virtuals_.find(point) != this->virtuals_.end() && !valid) {
      this->erase(point + "/vpd");
      continue;
    }
    this->set(point + "/vpd", valid ? vpd : NAN, valid ? at_ms : now_ms);
  }
}

bool SignalTable::get(const std::string &key, uint32_t now_ms, float &out) const {
  const auto it = this->entries_.find(key);
  if (it == this->entries_.end() || !it->second.fresh || ms_since(it->second.at_ms, now_ms) > this->max_age_ms_)
    return false;
  out = it->second.value;
  return true;
}

void SignalTable::for_each(uint32_t now_ms,
                           const std::function<void(const std::string &, float, uint32_t, bool)> &fn) const {
  for (const auto &kv : this->entries_) {
    const uint32_t age = ms_since(kv.second.at_ms, now_ms);
    fn(kv.first, kv.second.value, age, kv.second.fresh && age <= this->max_age_ms_);
  }
}

bool SignalTable::get_at(const std::string &key, uint32_t now_ms, float &out, uint32_t &at_ms) const {
  const auto it = this->entries_.find(key);
  if (it == this->entries_.end() || !it->second.fresh || ms_since(it->second.at_ms, now_ms) > this->max_age_ms_)
    return false;
  out = it->second.value;
  at_ms = it->second.at_ms;
  return true;
}

bool SignalTable::point_value(const std::string &point, Variable variable, uint32_t now_ms, float &out,
                              float leaf_offset_c, bool unclamped) const {
  if (variable != Variable::VPD)
    return this->get(signal_key(point, variable), now_ms, out);
  uint32_t at_ms = 0;
  return this->vpd_of_point_(point, now_ms, out, at_ms, leaf_offset_c, unclamped, 0);
}

bool SignalTable::vpd_of_point_(const std::string &point, uint32_t now_ms, float &out, uint32_t &at_ms,
                                float leaf_offset_c, bool unclamped, int depth) const {
  const auto virt = this->virtuals_.find(point);
  const SourceOp op = virt != this->virtuals_.end() ? virt->second.op : SourceOp::AVERAGE;
  const bool per_member = virt != this->virtuals_.end() && depth < kVpdMaxDepth &&
                          (op == SourceOp::MIN || op == SourceOp::MAX || op == SourceOp::DIFF || op == SourceOp::FIRST);
  if (!per_member) {
    // Punto normal, o promedio: su VPD sale de su T y su HR (las del punto, ya agregadas si es virtual).
    float t = 0.0f;
    float rh = 0.0f;
    uint32_t t_at = 0;
    uint32_t rh_at = 0;
    if (!this->get_at(signal_key(point, Variable::TEMP), now_ms, t, t_at) ||
        !this->get_at(signal_key(point, Variable::RH), now_ms, rh, rh_at))
      return false;
    at_ms = older_at(t_at, rh_at, now_ms);
    out = unclamped ? vpd_leaf_raw_kpa(t, rh, leaf_offset_c) : vpd_leaf_kpa(t, rh, leaf_offset_c);
    return std::isfinite(out);
  }

  // Min, máx o diff: el VPD de cada miembro con su T y su HR, y la operación sobre esos VPD. Igual que source_value,
  // el diff pide los dos puntos y min/máx se saltean los miembros sin dato.
  const VirtualDef &def = virt->second;
  // Principal con respaldo: el VPD del primer miembro que lo tenga, con su T y su HR (no mezcla dos sensores).
  if (def.op == SourceOp::FIRST) {
    for (const auto &member : def.points)
      if (this->vpd_of_point_(member, now_ms, out, at_ms, leaf_offset_c, unclamped, depth + 1)) return true;
    return false;
  }
  if (def.op == SourceOp::DIFF) {
    float a = 0.0f;
    float b = 0.0f;
    uint32_t a_at = 0;
    uint32_t b_at = 0;
    if (def.points.size() < 2 ||
        !this->vpd_of_point_(def.points[0], now_ms, a, a_at, leaf_offset_c, unclamped, depth + 1) ||
        !this->vpd_of_point_(def.points[1], now_ms, b, b_at, leaf_offset_c, unclamped, depth + 1))
      return false;
    out = a - b;
    at_ms = older_at(a_at, b_at, now_ms);
    return std::isfinite(out);
  }
  int count = 0;
  double acc = 0.0;
  uint32_t oldest = 0;
  for (const auto &member : def.points) {
    float v = 0.0f;
    uint32_t v_at = 0;
    if (!this->vpd_of_point_(member, now_ms, v, v_at, leaf_offset_c, unclamped, depth + 1))
      continue;
    if (count == 0) {
      acc = static_cast<double>(v);
      oldest = v_at;
    } else {
      acc = def.op == SourceOp::MIN ? (v < acc ? v : acc) : (v > acc ? v : acc);
      oldest = older_at(oldest, v_at, now_ms);
    }
    count++;
  }
  if (count == 0)
    return false;
  out = static_cast<float>(acc);
  at_ms = oldest;
  return std::isfinite(out);
}

}  // namespace cp
