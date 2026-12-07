#include "tod.h"

namespace cp {

int32_t tod_wrap(int32_t minutes) {
  int32_t m = minutes % kMinutesPerDay;
  return m < 0 ? m + kMinutesPerDay : m;
}

int32_t tod_until(int32_t from, int32_t to) { return tod_wrap(to - from); }

}  // namespace cp
