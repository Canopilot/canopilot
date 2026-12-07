#include "phase.h"

#include "tod.h"
#include "datalog.h"
#include "profile.h"
#include "vpd.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace cp {

std::string phase_date(int32_t day) {
  const auto d = civil_from_days(day);
  char buf[24];
  snprintf(buf, sizeof(buf), "%04d-%02u-%02u", d.year, d.month, d.day);
  return buf;
}

bool parse_phase_date(const std::string &date, int32_t &day) {
  int y = 0; unsigned m = 0, d = 0;
  if (date.size() != 10 || sscanf(date.c_str(), "%4d-%2u-%2u", &y, &m, &d) != 3 ||
      y < 1970 || y > 9999 || m < 1 || m > 12 || d < 1 || d > 31)
    return false;
  const int32_t candidate = days_from_civil(y, m, d);
  if (phase_date(candidate) != date) return false;
  day = candidate; return true;
}

bool parse_phase_time(const std::string &hhmm, int32_t &minute) {
  if (hhmm.size() != 5 || hhmm[2] != ':') return false;
  for (const size_t i : {0U, 1U, 3U, 4U})
    if (hhmm[i] < '0' || hhmm[i] > '9') return false;
  const int32_t h = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
  const int32_t m = (hhmm[3] - '0') * 10 + (hhmm[4] - '0');
  if (h > 23 || m > 59) return false;
  minute = h * 60 + m; return true;
}

int32_t scheduled_minute(const std::string &at, int32_t lights_on_minute) {
  int32_t minute = lights_on_minute;
  if (!at.empty()) parse_phase_time(at, minute);
  return minute;
}

bool PhaseTable::schedule(const std::string &name, const std::string &on, const std::string &at) {
  int32_t day = 0, minute = 0;
  if (!this->find(name) || !parse_phase_date(on, day) || (!at.empty() && !parse_phase_time(at, minute))) return false;
  scheduled_name_ = name; scheduled_on_ = on; scheduled_at_ = at; return true;
}

ClimateSetpoint setpoint_by_rh(float temp_c, float rh_pct) {
  ClimateSetpoint sp;
  sp.temp_c = temp_c;
  sp.by = HumidityBy::RH;
  sp.rh_pct = rh_pct;
  sp.vpd_kpa = NAN;
  return sp;
}

ClimateSetpoint setpoint_by_vpd(float temp_c, float vpd_kpa) {
  ClimateSetpoint sp;
  sp.temp_c = temp_c;
  sp.by = HumidityBy::VPD;
  sp.rh_pct = NAN;
  sp.vpd_kpa = vpd_kpa;
  return sp;
}

float setpoint_rh(const ClimateSetpoint &sp) {
  return sp.by == HumidityBy::RH ? sp.rh_pct : rh_for_vpd_pct(sp.temp_c, sp.vpd_kpa);
}

float setpoint_vpd(const ClimateSetpoint &sp) {
  return sp.by == HumidityBy::VPD ? sp.vpd_kpa : vpd_air_kpa(sp.temp_c, sp.rh_pct);
}

namespace {

// Un VPD de aire objetivo razonable para un cuarto: sobre 0 y hasta 5 kPa.
bool setpoint_ok(const ClimateSetpoint &sp, bool effective_targets) {
  if (sp.by != HumidityBy::VPD) return true;
  const float vpd = sp.vpd_kpa;
  return (effective_targets ? vpd >= 0.0f : vpd > 0.0f) && vpd <= 5.0f;
}

// El VPD de fábrica sale de los T/HR de antes, redondeado a 0,1 kPa.
ClimateSetpoint factory_vpd(float temp_c, float rh_pct) {
  return setpoint_by_vpd(temp_c, std::round(vpd_air_kpa(temp_c, rh_pct) * 10.0f) / 10.0f);
}

}  // namespace

// El mismo día de luz cubre la noche siguiente, incluso si cruza medianoche.
int32_t phase_ramp_day(const Phase &phase, const WallTime &wall) {
  int32_t start = 0;
  if (!wall.valid || !parse_phase_date(phase.started_on, start) || wall.day <= start) return 0;
  const bool has_edge = phase.light_minutes > 0 && phase.light_minutes < kMinutesPerDay;
  const bool before_on = has_edge && wall.sec_of_day / 60 < phase.lights_on_minute;
  return wall.day - start - static_cast<int32_t>(before_on);
}

namespace {

float ramp_value(float initial, const RampValue &ramp, int32_t duration, int32_t day, float scale) {
  if (day < 0 || !ramp.final || duration == 0 || initial == *ramp.final) return initial;
  const bool anchored = ramp.anchor && day >= ramp.anchor->day;
  const float from = anchored ? ramp.anchor->value : initial;
  const int32_t from_day = anchored ? ramp.anchor->day : 0;
  const int32_t last = std::max(duration - 1, anchored ? from_day + 1 : 0);
  if (day >= last) return *ramp.final;
  if (day <= from_day || from == *ramp.final) return from;
  const double fraction = static_cast<double>(day - from_day) / (last - from_day);
  const double value = from + (static_cast<double>(*ramp.final) - from) * fraction;
  // La escala es decimal. Redondear en la precisión del campo estabiliza los empates de sus floats.
  return std::round(static_cast<float>(value * scale)) / scale;
}

float humidity_target(const ClimateSetpoint &sp) {
  return sp.by == HumidityBy::VPD ? sp.vpd_kpa : sp.rh_pct;
}

void anchor_value(const RampValue &old, RampValue &next, float old_start, float next_start,
                  int32_t old_days, int32_t next_days, int32_t day, float scale) {
  if (old_start != next_start || !next.final || next_days == 0 || next_start == *next.final) return;
  if (old.final == next.final && old_days == next_days) {
    next.anchor = old.anchor;
  } else if (day > 0) {
    next.anchor = RampAnchor{day, ramp_value(old_start, old, old_days, day, scale)};
  }
}

}  // namespace

ClimateSetpoint phase_setpoint(const Phase &phase, bool day, int32_t ramp_day) {
  const auto &start = day ? phase.day : phase.night;
  const auto &ramp = day ? phase.day_ramp : phase.night_ramp;
  if (!ramp.temp.final && !ramp.humidity.final && !ramp.temp.anchor && !ramp.humidity.anchor) return start;
  const float temp = ramp_value(start.temp_c, ramp.temp, phase.duration_days, ramp_day, 2.0f);
  const bool vpd = start.by == HumidityBy::VPD;
  const float humidity = ramp_value(humidity_target(start), ramp.humidity, phase.duration_days, ramp_day, vpd ? 20.0f : 1.0f);
  return vpd ? setpoint_by_vpd(temp, humidity) : setpoint_by_rh(temp, humidity);
}

void anchor_phase_edit(const Phase &old, Phase &next, int32_t day) {
  if (old.started_on != next.started_on) return;
  const auto anchor = [&](const ClimateSetpoint &before, const ClimateRamp &old_ramp,
                          const ClimateSetpoint &after, ClimateRamp &next_ramp) {
    anchor_value(old_ramp.temp, next_ramp.temp, before.temp_c, after.temp_c, old.duration_days, next.duration_days, day, 2.0f);
    if (before.by == after.by)
      anchor_value(old_ramp.humidity, next_ramp.humidity, humidity_target(before), humidity_target(after),
                   old.duration_days, next.duration_days, day, before.by == HumidityBy::VPD ? 20.0f : 1.0f);
  };
  anchor(old.day, old.day_ramp, next.day, next.day_ramp);
  anchor(old.night, old.night_ramp, next.night, next.night_ramp);
}

void clear_phase_anchors(Phase &phase) {
  phase.day_ramp.temp.anchor.reset();
  phase.day_ramp.humidity.anchor.reset();
  phase.night_ramp.temp.anchor.reset();
  phase.night_ramp.humidity.anchor.reset();
}

bool phase_is_valid(const Phase &phase, bool effective_targets) {
  int32_t day = 0;
  return !phase.name.empty() && setpoint_ok(phase.day, effective_targets) && setpoint_ok(phase.night, effective_targets) &&
         phase.lights_on_minute >= 0 && phase.lights_on_minute < kMinutesPerDay &&
         phase.light_minutes >= 0 && phase.light_minutes <= kMinutesPerDay && phase.duration_days >= 0 &&
         (phase.light_pct == -1 || (phase.light_pct >= 1 && phase.light_pct <= 100)) &&
         (phase.started_on.empty() || parse_phase_date(phase.started_on, day));
}

std::vector<Phase> default_phases() {
  std::vector<Phase> phases(3);
  phases[0].name = "vege";
  phases[0].light_minutes = 18 * 60;
  phases[0].day = factory_vpd(25.0f, 65.0f);
  phases[0].night = factory_vpd(21.0f, 65.0f);

  phases[1].name = "flora";
  phases[1].light_minutes = 12 * 60;
  phases[1].day = factory_vpd(25.0f, 50.0f);
  phases[1].night = factory_vpd(20.0f, 50.0f);

  phases[2].name = "secado";
  phases[2].light_minutes = 0;
  phases[2].day = setpoint_by_rh(18.0f, 60.0f);
  phases[2].night = setpoint_by_rh(18.0f, 60.0f);
  return phases;
}

PhaseTable::PhaseTable() : phases_(default_phases()) {}

int PhaseTable::light_pct(const Phase &phase, int32_t ramp_day) const {
  int32_t start = 0;
  if (!this->automatic_ || !this->gradient_ || phase.duration_days <= 0 || phase.light_pct < 1 ||
      !parse_phase_date(phase.started_on, start)) return phase.light_pct;
  const Phase *next = this->find(phase.next);
  if (next == nullptr || next->name == phase.name || next->light_pct < 1) return phase.light_pct;
  return static_cast<int>(ramp_value(static_cast<float>(phase.light_pct),
      RampValue{static_cast<float>(next->light_pct), std::nullopt}, phase.duration_days, ramp_day, 1.0f));
}

Phase PhaseTable::climate_phase(const Phase &phase, float leaf_offset_c) const {
  Phase effective = phase;
  int32_t start = 0;
  if (!this->automatic_ || !this->gradient_ || phase.duration_days <= 0 ||
      !parse_phase_date(phase.started_on, start) || phase.day_ramp.temp.final || phase.day_ramp.humidity.final ||
      phase.night_ramp.temp.final || phase.night_ramp.humidity.final) return effective;
  const Phase *next = this->find(phase.next);
  if (next == nullptr || next->name == phase.name) return effective;
  const auto ramp_to = [](const ClimateSetpoint &from, const ClimateSetpoint &to, ClimateRamp &ramp, float offset) {
    ramp.temp = RampValue{to.temp_c, std::nullopt};
    float humidity = to.by == HumidityBy::VPD ? to.vpd_kpa : to.rh_pct;
    if (from.by != to.by) {
      humidity = from.by == HumidityBy::VPD ? vpd_leaf_kpa(to.temp_c, to.rh_pct, offset) :
          (saturation_vapor_pressure_kpa(to.temp_c + offset) - to.vpd_kpa) /
              saturation_vapor_pressure_kpa(to.temp_c) * 100.0f;
    }
    // Un destino VPD imposible con este offset no inventa una HR negativa.
    const bool valid = from.by == HumidityBy::VPD ? humidity >= 0.0f : humidity >= 1.0f && humidity <= 100.0f;
    if (std::isfinite(humidity) && valid) ramp.humidity = RampValue{humidity, std::nullopt};
  };
  ramp_to(phase.day, next->day, effective.day_ramp, leaf_offset_c);
  ramp_to(phase.night, next->night, effective.night_ramp, 0.0f);
  return effective;
}

int PhaseTable::index_of_(const std::string &name) const {
  for (size_t i = 0; i < this->phases_.size(); i++) {
    if (this->phases_[i].name == name)
      return static_cast<int>(i);
  }
  return -1;
}

const Phase *PhaseTable::find(const std::string &name) const {
  const int i = this->index_of_(name);
  return i < 0 ? nullptr : &this->phases_[static_cast<size_t>(i)];
}

bool PhaseTable::activate(const std::string &name) {
  const int i = this->index_of_(name);
  if (i < 0)
    return false;
  this->active_ = static_cast<size_t>(i);
  return true;
}

bool PhaseTable::upsert(const Phase &phase) {
  if (!phase_is_valid(phase))
    return false;
  const int i = this->index_of_(phase.name);
  if (i < 0) {
    this->phases_.push_back(phase);
  } else {
    this->phases_[static_cast<size_t>(i)] = phase;
  }
  return true;
}

void PhaseTable::position_late_flora() {
  int late = this->index_of_("Flora tardía");
  if (late < 0) late = this->index_of_("flora tardía");
  if (late < 0) return;
  const int flora = this->index_of_("flora");
  const int target = flora < 0 ? static_cast<int>(this->phases_.size()) - 1 : flora + (late > flora ? 1 : 0);
  if (late == target) return;

  const std::string active = this->active().name;
  const auto begin = this->phases_.begin();
  if (late < target) std::rotate(begin + late, begin + late + 1, begin + target + 1);
  else std::rotate(begin + target, begin + late, begin + late + 1);
  this->activate(active);
}

bool PhaseTable::remove(const std::string &name) {
  const int i = this->index_of_(name);
  if (i < 0 || static_cast<size_t>(i) == this->active_ || this->phases_.size() <= 1)
    return false;
  this->phases_.erase(this->phases_.begin() + i);
  if (scheduled_name_ == name) cancel_schedule();
  if (static_cast<size_t>(i) < this->active_)
    this->active_--;
  return true;
}

bool PhaseTable::rename(const std::string &from, const std::string &to) {
  const int i = this->index_of_(from);
  if (i < 0 || to.empty() || to.size() > kPhaseNameMax || (to != from && this->index_of_(to) >= 0)) return false;
  for (auto &phase : this->phases_) {
    if (phase.name == from) phase.name = to;
    if (phase.next == from) phase.next = to;
  }
  if (this->scheduled_name_ == from) this->scheduled_name_ = to;
  for (auto &entry : this->cycle_)
    if (entry.phase == from) entry.phase = to;
  return true;
}

bool PhaseTable::reorder(const std::vector<std::string> &names) {
  if (names.size() != this->phases_.size()) return false;
  std::vector<Phase> ordered;
  for (const auto &name : names) {
    const int i = this->index_of_(name);
    if (i < 0) return false;
    for (const auto &taken : ordered) if (taken.name == name) return false;
    ordered.push_back(this->phases_[static_cast<size_t>(i)]);
  }
  const std::string active = this->active().name;
  this->phases_ = std::move(ordered);
  return this->activate(active);
}

void PhaseTable::add_cycle_entry(const CycleEntry &entry) {
  this->cycle_.push_back(entry);
  if (this->cycle_.size() > kMaxCycleEntries)
    this->cycle_.erase(this->cycle_.begin());
}

}  // namespace cp
