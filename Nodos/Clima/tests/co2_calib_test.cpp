#include "../components/cp_clima/co2_calib.h"
#include <cstdlib>
#include <cstring>
#include <iostream>

static int passed = 0, failed = 0;
static void check(bool ok, const char *what) {
  if (ok) {
    ++passed;
  } else {
    ++failed;
    std::cout << "FALLA: " << what << '\n';
  }
}

// Una lectura cada 5 s durante ms, todas en ppm.
static uint32_t run(co2::CalibGate &g, uint32_t now, uint32_t ms, float ppm) {
  for (uint32_t t = 0; t < ms; t += 5000) g.feed(ppm, now + t);
  return now + ms;
}

int main() {
  using co2::kCalibStableMs;
  using co2::kCalibStableMhz19Ms;
  {
    co2::CalibGate g;
    check(g.refuse(0, kCalibStableMs) != nullptr, "sin lecturas no calibra");
    uint32_t now = run(g, 1000, kCalibStableMs, 420.0f);
    check(g.refuse(now, kCalibStableMs) == nullptr, "aire libre estable 3 min: calibra");
    check(g.refuse(now, kCalibStableMhz19Ms) != nullptr, "MH-Z19 a los 3 min todavía no");
    now = run(g, now, kCalibStableMhz19Ms, 430.0f);
    check(g.refuse(now, kCalibStableMhz19Ms) == nullptr, "MH-Z19 tras 20 min estable: calibra");
  }
  {
    co2::CalibGate g;  // cuarto enriquecido, estable: nunca
    uint32_t now = run(g, 0, kCalibStableMhz19Ms * 2, 1200.0f);
    check(g.refuse(now, kCalibStableMs) != nullptr, "1200 ppm estable no calibra");
    now = run(g, now, kCalibStableMs * 2, 850.0f);
    check(g.refuse(now, kCalibStableMs) != nullptr, "850 ppm no calibra");
    now = run(g, now, kCalibStableMs * 2, 250.0f);
    check(g.refuse(now, kCalibStableMs) != nullptr, "250 ppm no calibra");
  }
  {
    // Rango 350-550: bordes adentro calibran, apenas afuera no.
    const float adentro[] = {350.0f, 545.0f, 550.0f};
    for (float ppm : adentro) {
      co2::CalibGate g;
      uint32_t now = run(g, 0, kCalibStableMs, ppm);
      check(g.refuse(now, kCalibStableMs) == nullptr, "dentro de 350-550 estable: calibra");
    }
    const float afuera[] = {340.0f, 349.0f, 551.0f, 600.0f, 780.0f};
    for (float ppm : afuera) {
      co2::CalibGate g;
      uint32_t now = run(g, 0, kCalibStableMs * 2, ppm);
      check(g.refuse(now, kCalibStableMs) != nullptr, "fuera de 350-550: no calibra");
    }
    co2::CalibGate g;
    check(std::strstr(g.refuse(0, kCalibStableMs), "350 y 550") != nullptr, "el motivo dice 350 y 550");
  }
  {
    co2::CalibGate g;  // un salto mayor a la banda reinicia la racha
    uint32_t now = run(g, 0, kCalibStableMs, 400.0f);
    g.feed(520.0f, now);
    check(g.refuse(now + 5000, kCalibStableMs) != nullptr, "salto de 120 ppm reinicia la racha");
    now = run(g, now + 5000, kCalibStableMs, 520.0f);
    check(g.refuse(now, kCalibStableMs) == nullptr, "racha nueva de 3 min en 520: calibra");
  }
  {
    co2::CalibGate g;  // deriva lenta que se va de la banda
    uint32_t now = 0;
    for (int i = 0; i < 36; i++, now += 5000) g.feed(400.0f + 3.0f * i, now);  // 400 -> 505 en 3 min
    check(g.refuse(now, kCalibStableMs) != nullptr, "deriva de 105 ppm en 3 min no calibra");
  }
  {
    co2::CalibGate g;  // NaN (timeout del filtro) corta la racha
    uint32_t now = run(g, 0, kCalibStableMs, 410.0f);
    g.feed(NAN, now);
    check(g.refuse(now, kCalibStableMs) != nullptr, "NaN corta la racha");
    now = run(g, now, kCalibStableMs - 5000, 410.0f);
    check(g.refuse(now, kCalibStableMs) != nullptr, "tras NaN vuelve a contar desde cero");
  }
  {
    co2::CalibGate g;  // vuelta de millis()
    uint32_t now = run(g, 0xFFFFFFFFu - 60000u, kCalibStableMs, 415.0f);
    check(g.refuse(now, kCalibStableMs) == nullptr, "cruza la vuelta de millis sin romperse");
  }
  {
    using co2::CalibState;
    using co2::Family;
    // Estado de calibración en NVS: familia*10+estado.
    // Familias de co2_probe.h: NONE, SCD4X, SCD30, MHZ19, S8. La clave NVS es por slot, así que no hay valores viejos.
    check(co2::calib_encode(Family::MHZ19, CalibState::kOk) == 31u, "MH-Z19 ok se guarda como 31");
    check(co2::calib_encode(Family::SCD4X, CalibState::kNoTomo) == 12u, "SCD4x no tomo se guarda como 12");
    check(co2::calib_restore(31u, Family::MHZ19) == CalibState::kOk, "arranque con la misma familia: ok");
    check(co2::calib_restore(12u, Family::MHZ19) == CalibState::kSinCalibrar, "arranque con otra familia: sin calibrar");
    check(co2::calib_restore(12u, Family::SCD4X) == CalibState::kNoTomo, "arranque con no tomo guardado: no tomo");
    check(co2::calib_restore(0u, Family::MHZ19) == CalibState::kSinCalibrar, "NVS vacia: sin calibrar");
    check(co2::calib_restore(1u, Family::NONE) == CalibState::kSinCalibrar, "sin sensor: sin calibrar aunque la NVS tenga algo");
    check(co2::calib_restore(57u, Family::MHZ19) == CalibState::kSinCalibrar, "estado desconocido: sin calibrar");
    // 90 s despues de una calibracion aceptada: 400 +-75 ppm, la ultima lectura.
    check(co2::calib_verdict(400.0f) == CalibState::kOk, "400 ppm: ok");
    check(co2::calib_verdict(325.0f) == CalibState::kOk, "borde 325 ppm: ok");
    check(co2::calib_verdict(475.0f) == CalibState::kOk, "borde 475 ppm: ok");
    check(co2::calib_verdict(324.9f) == CalibState::kNoTomo, "324.9 ppm: no tomo");
    check(co2::calib_verdict(475.1f) == CalibState::kNoTomo, "475.1 ppm: no tomo");
    check(co2::calib_verdict(NAN) == CalibState::kNoTomo, "sin lectura: no tomo");
    check(co2::calib_verdict(1200.0f) == CalibState::kNoTomo, "cuarto enriquecido: no tomo");
    check(std::strcmp(co2::calib_text(CalibState::kSinCalibrar), "sin calibrar") == 0, "texto sin calibrar");
    check(std::strcmp(co2::calib_text(CalibState::kOk), "ok") == 0, "texto ok");
    check(std::strcmp(co2::calib_text(CalibState::kNoTomo), "no tomo") == 0, "texto no tomo");
    check(co2::kCalibCheckMs == 90u * 1000u, "veredicto a los 90 s");
  }
  std::cout << "CO2_CALIB passed=" << passed << " failed=" << failed << '\n';
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
