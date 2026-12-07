#include "output_duty.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "clock.h"

namespace cp {

namespace {

int64_t floor_div(int64_t value, int64_t divisor) {
  int64_t quotient = value / divisor;
  if (value % divisor < 0) --quotient;
  return quotient;
}

int32_t positive_mod(int32_t value, int32_t divisor) {
  const int32_t result = value % divisor;
  return result < 0 ? result + divisor : result;
}

size_t cycle_index(DutyCycle cycle) {
  return cycle == DutyCycle::DAY ? 0 : cycle == DutyCycle::NIGHT ? 1 : 2;
}

template <typename BucketT>
uint32_t covered_of(const BucketT &bucket) {
  uint32_t covered = 0;
  for (const DutyCycleTotal &total : bucket.by_cycle) covered += total.covered_ms;
  return covered;
}

bool valid_schedule(const DutyTimeContext &context) {
  return context.lights_on_minute >= 0 && context.lights_on_minute < 1440 &&
         context.light_minutes >= 0 && context.light_minutes <= 1440;
}

DutyCycle cycle_at(const DutyTimeContext &context, int64_t epoch_s) {
  if (!context.valid || !valid_schedule(context)) return DutyCycle::UNKNOWN;
  if (context.light_minutes == 0) return DutyCycle::NIGHT;
  if (context.light_minutes == 1440) return DutyCycle::DAY;
  const int64_t local_s = epoch_s + context.utc_offset_s;
  const int32_t minute = positive_mod(static_cast<int32_t>(local_s % kSecondsPerDay), kSecondsPerDay) / 60;
  const int32_t relative = positive_mod(minute - context.lights_on_minute, 1440);
  return relative < context.light_minutes ? DutyCycle::DAY : DutyCycle::NIGHT;
}

int64_t next_boundary(const DutyTimeContext &context, int64_t epoch_s) {
  if (!context.valid || !valid_schedule(context) || context.light_minutes == 0 || context.light_minutes == 1440)
    return std::numeric_limits<int64_t>::max();
  const int64_t local_s = epoch_s + context.utc_offset_s;
  const int64_t local_day = floor_div(local_s, kSecondsPerDay);
  const int32_t off_minute = (context.lights_on_minute + context.light_minutes) % 1440;
  int64_t on = local_day * kSecondsPerDay + static_cast<int64_t>(context.lights_on_minute) * 60;
  int64_t off = local_day * kSecondsPerDay + static_cast<int64_t>(off_minute) * 60;
  if (on <= local_s) on += kSecondsPerDay;
  if (off <= local_s) off += kSecondsPerDay;
  return std::min(on, off) - context.utc_offset_s;
}

}  // namespace

void OutputDuty::clear_() {
  this->head_ = 0;
  this->count_ = 0;
  this->covered_ms_ = 0;
  this->on_ms_ = 0;
}

void OutputDuty::observe(bool on, uint32_t now_ms, DutyCycle cycle) {
  this->advance(now_ms, true, cycle);
  this->known_ = true;
  this->on_ = on;
}

void OutputDuty::observe(bool on, uint32_t now_ms, const DutyTimeContext &context) {
  this->advance_time_(now_ms, true, context);
  if (this->known_ && !this->on_ && on && context.valid) ++this->starts_;
  this->known_ = true;
  this->on_ = on;
}

void OutputDuty::advance(uint32_t now_ms, bool live, DutyCycle cycle) {
  const uint32_t elapsed = ms_since(this->last_ms_, now_ms);
  this->last_ms_ = now_ms;
  if (!live) {
    this->clear_();
    this->known_ = false;
  }
  if (!this->known_ || elapsed == 0) {
    this->cycle_ = cycle;
    return;
  }

  this->add_segment_(std::min(elapsed, kDutyWindowMs), this->on_, this->cycle_);
  this->cycle_ = cycle;
}

void OutputDuty::advance(uint32_t now_ms, bool live, const DutyTimeContext &context) {
  this->advance_time_(now_ms, live, context);
}

// Recorta el tramo mas viejo hasta sacar `discard` ms cubiertos. El ON de lo recortado no se
// guarda por tramo: se prorratea por ciclo, asi que el error queda dentro de una cubeta.
void OutputDuty::trim_front_(uint32_t discard) {
  while (discard > 0 && this->count_ > 0) {
    Bucket &front = this->buckets_[this->head_];
    const uint32_t front_covered = covered_of(front);
    const uint32_t removed = std::min(discard, front_covered);
    uint32_t remaining = removed;
    for (DutyCycleTotal &total : front.by_cycle) {
      const uint32_t cut = std::min(remaining, total.covered_ms);
      const uint32_t on_cut = total.covered_ms == 0 ? 0
          : static_cast<uint32_t>(static_cast<uint64_t>(cut) * total.on_ms / total.covered_ms);
      total.covered_ms -= cut;
      total.on_ms -= on_cut;
      this->on_ms_ -= on_cut;
      remaining -= cut;
    }
    this->covered_ms_ -= removed;
    discard -= removed;
    if (removed == front_covered) {
      this->head_ = static_cast<uint8_t>((this->head_ + 1) % kDutyBucketSlots);
      --this->count_;
    }
  }
}

void OutputDuty::add_segment_(uint32_t duration, bool on, DutyCycle cycle) {
  if (duration == 0) return;
  const uint32_t discard = this->covered_ms_ + duration > kDutyWindowMs
                               ? this->covered_ms_ + duration - kDutyWindowMs : 0;
  this->trim_front_(discard);
  const size_t index = cycle_index(cycle);
  while (duration > 0) {
    // Cubetas llenas en orden: solo la ultima puede quedar parcial. Tras recortar, la cobertura
    // es <= 24 h - duration, asi que nunca hacen falta mas de kDutyBucketSlots cubetas.
    if (this->count_ == 0 ||
        covered_of(this->buckets_[(this->head_ + this->count_ - 1) % kDutyBucketSlots]) == kDutyBucketMs) {
      this->buckets_[(this->head_ + this->count_) % kDutyBucketSlots] = Bucket{};
      ++this->count_;
    }
    Bucket &back = this->buckets_[(this->head_ + this->count_ - 1) % kDutyBucketSlots];
    const uint32_t take = std::min(duration, kDutyBucketMs - covered_of(back));
    DutyCycleTotal &total = back.by_cycle[index];
    total.covered_ms += take;
    if (on) total.on_ms += take;
    this->covered_ms_ += take;
    if (on) this->on_ms_ += take;
    duration -= take;
  }
}

void OutputDuty::advance_time_(uint32_t now_ms, bool live, const DutyTimeContext &context) {
  if (context.valid) {
    const int64_t day = floor_div(context.epoch_s + context.utc_offset_s, kSecondsPerDay);
    if (!this->starts_day_known_ || day != this->starts_day_) {
      this->starts_ = 0;
      this->starts_day_ = day;
      this->starts_day_known_ = true;
    }
  }
  const uint32_t elapsed = ms_since(this->last_ms_, now_ms);
  this->last_ms_ = now_ms;
  if (!live) {
    this->clear_();
    this->known_ = false;
    this->time_context_ = context;
    return;
  }
  if (!this->known_ || elapsed == 0) {
    this->time_context_ = context;
    return;
  }

  const uint32_t duration = std::min(elapsed, kDutyWindowMs);
  const int64_t wall_elapsed_ms = (context.epoch_s - this->time_context_.epoch_s) * 1000;
  const int64_t clock_error_ms = wall_elapsed_ms - static_cast<int64_t>(elapsed);
  const bool continuous_wall = this->time_context_.valid && context.valid &&
      std::llabs(clock_error_ms) <= 1000;
  if (continuous_wall)
    this->credit_days_((context.epoch_s + context.utc_offset_s) * 1000 - static_cast<int64_t>(elapsed), elapsed, this->on_);
  if (!continuous_wall || !valid_schedule(this->time_context_)) {
    this->add_segment_(duration, this->on_, DutyCycle::UNKNOWN);
    this->time_context_ = context;
    return;
  }

  // If more than a day elapsed between updates, only the rolling tail matters. Keep the old
  // effective schedule and offset for that interval; the new context starts at this observation.
  const uint32_t skipped = elapsed - duration;
  int64_t cursor_s = this->time_context_.epoch_s + skipped / 1000U;
  int32_t cursor_ms = static_cast<int32_t>(skipped % 1000U);
  uint32_t remaining = duration;
  while (remaining > 0) {
    const DutyCycle cycle = cycle_at(this->time_context_, cursor_s);
    const int64_t boundary = next_boundary(this->time_context_, cursor_s);
    uint64_t until_boundary = boundary == std::numeric_limits<int64_t>::max() ? remaining
        : static_cast<uint64_t>(std::max<int64_t>(0, boundary - cursor_s)) * 1000U -
              static_cast<uint32_t>(cursor_ms);
    if (until_boundary == 0) {
      ++cursor_s;
      cursor_ms = 0;
      continue;
    }
    const uint32_t segment = static_cast<uint32_t>(std::min<uint64_t>(remaining, until_boundary));
    this->add_segment_(segment, this->on_, cycle);
    remaining -= segment;
    const uint32_t advanced = static_cast<uint32_t>(cursor_ms) + segment;
    cursor_s += advanced / 1000U;
    cursor_ms = static_cast<int32_t>(advanced % 1000U);
  }
  this->time_context_ = context;
}

// Reparte un tramo entre los días locales que cruza; al pasar la medianoche, el día en curso queda como el anterior.
void OutputDuty::credit_days_(int64_t start_local_ms, uint32_t duration, bool on) {
  constexpr int64_t kDayMs = static_cast<int64_t>(kSecondsPerDay) * 1000;
  while (duration > 0) {
    const int64_t day = floor_div(start_local_ms, kDayMs);
    const uint32_t take = static_cast<uint32_t>(std::min<int64_t>(duration, (day + 1) * kDayMs - start_local_ms));
    if (!this->day_known_ || day != this->day_) {
      if (this->day_known_ && day > this->day_) {
        this->prev_day_ = this->day_;
        this->prev_on_ms_ = this->day_on_ms_;
        this->prev_known_ = true;
      }
      this->day_ = day;
      this->day_on_ms_ = 0;
      this->day_known_ = true;
    }
    if (on) this->day_on_ms_ += take;
    start_local_ms += take;
    duration -= take;
  }
}

bool OutputDuty::on_ms_of_day(int64_t day, uint32_t &on_ms) const {
  if (this->day_known_ && day == this->day_) on_ms = this->day_on_ms_;
  else if (this->prev_known_ && day == this->prev_day_) on_ms = this->prev_on_ms_;
  else return false;
  return true;
}

uint32_t OutputDuty::starts_today() const { return this->starts_; }

float OutputDuty::percent() const {
  if (!this->known_ || this->covered_ms_ != kDutyWindowMs)
    return NAN;
  return static_cast<float>(100.0 * this->on_ms_ / kDutyWindowMs);
}

DutyCycleSummary OutputDuty::cycle_summary() const {
  DutyCycleSummary summary;
  DutyCycleTotal *totals[3] = {&summary.day, &summary.night, &summary.unknown};
  for (uint8_t i = 0; i < this->count_; ++i) {
    const Bucket &bucket = this->buckets_[(this->head_ + i) % kDutyBucketSlots];
    for (size_t c = 0; c < 3; ++c) {
      totals[c]->covered_ms += bucket.by_cycle[c].covered_ms;
      totals[c]->on_ms += bucket.by_cycle[c].on_ms;
    }
  }
  return summary;
}

}  // namespace cp
