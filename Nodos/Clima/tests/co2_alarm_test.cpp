#include "../components/cp_clima/co2_alarm.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

int passed = 0, failed = 0;
void check(bool ok, const char *name) {
  if (ok) ++passed;
  else {
    ++failed;
    std::cerr << "FAIL " << name << '\n';
  }
}

int main() {
  // Regla 1: alguna lectura >= 5000 da true, con o sin alarma previa.
  {
    const float mixed[]{4999.0f, 5000.0f};
    const float high[]{5200.0f};
    check(co2::alarm(false, mixed, 2) && co2::alarm(false, high, 1) && co2::alarm(true, high, 1),
          "regla 1: alguna lectura >= 5000 activa");
  }
  // Regla 2: con alarma previa, todas las lecturas no-NaN < 4000 (y al menos una) apagan.
  {
    const float low[]{3999.0f};
    const float low_nan[]{3000.0f, NAN};
    check(!co2::alarm(true, low, 1) && !co2::alarm(true, low_nan, 2),
          "regla 2: con prev true, todas < 4000 apaga");
  }
  // Regla 3: todo NaN o n=0 devuelve prev.
  {
    const float all_nan[]{NAN, NAN};
    check(co2::alarm(true, all_nan, 2) && !co2::alarm(false, all_nan, 2) &&
              co2::alarm(true, nullptr, 0) && !co2::alarm(false, nullptr, 0),
          "regla 3: todo NaN o n=0 devuelve prev");
  }
  // Regla 4: entre 4000 y 5000 (4000 incluido) devuelve prev.
  {
    const float mid[]{4500.0f};
    const float border[]{4000.0f, 4999.9f};
    check(co2::alarm(true, mid, 1) && !co2::alarm(false, mid, 1) &&
              co2::alarm(true, border, 2) && !co2::alarm(false, border, 2),
          "regla 4: entre 4000 y 5000 devuelve prev");
  }
  std::cout << "CO2_ALARM passed=" << passed << " failed=" << failed << '\n';
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
