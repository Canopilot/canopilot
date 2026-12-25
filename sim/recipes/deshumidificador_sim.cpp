// Simulación en host de la salida con piso de compresor de recipes/packages/cp-salida.yaml (n=1, piso=180) con sus ajustes como number (id(x).state).
// La lambda del interval se extrae del yaml; RECETA_POTENCIA usa el include real de la potencia.
//
// Escenarios y lo esperado, con min apagado 300 s, min prendido 300 s, sin tope, descanso 900 s:
//  D1  pedido desde t=0: prende recién a los 300 s (no antes).
//  D2  min apagado ajustado a 10 s (debajo del piso): igual prende a los 180 s, no antes.
//  D3  tope de marcha 600 s con pedido sostenido: apaga a los 600 s y no vuelve hasta 900 s de descanso.
//  D4  tope de marcha 100 s con min prendido 300 s: rige el mínimo, apaga a los 300 s (no antes).
//  D5  sin pedido, prendido: apaga recién cuando pasó el min prendido (300 s).
#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <cstdio>
#include <cmath>
#include <limits>

static uint32_t g_now = 0;
uint32_t millis() { return g_now; }
struct Num { float state; };
Num salida1_min_apagado{300.0f}, salida1_min_prendido{300.0f}, salida1_max_prendido{0.0f}, salida1_descanso{900.0f};
Num salida1_piso_apagado{180.0f};
struct Out {
  const bool *pedido = nullptr;
  bool is_valve() const { return false; }
  bool is_reserved() const { return false; }
  bool is_on() const { return on; }
  bool may_be_on() const { return on; }
  uint32_t revision() const { return 0; }
  bool requested() const { return *pedido; }
  bool common_write(bool value) { on = value; return true; }
  bool on = false;
  void turn_on() { on = true; }
  void turn_off() { on = false; }
} salida1_rele;
bool salida1_prendida = false, salida1_pedido = false, salida1_descansando = false;
uint32_t salida1_revision = 0, salida2_revision = 0;
uint32_t salida1_ultimo_ms = 0, salida1_en_estado_ms = 0;
uint32_t salida1_rafaga_ms = 0;

#define id(x) (x)
static void tick() {
salida1_rele.pedido = &salida1_pedido;
#include "deshumidificador_interval.inc"
}
// Salida libre (n=2, piso 0): sin protecciones de fábrica sigue al pedido en el tick siguiente.
Num salida2_min_apagado{0.0f}, salida2_min_prendido{0.0f}, salida2_max_prendido{0.0f}, salida2_descanso{0.0f};
Num salida2_piso_apagado{0.0f};
Out salida2_rele;
bool salida2_prendida = false, salida2_pedido = false, salida2_descansando = false;
uint32_t salida2_ultimo_ms = 0, salida2_en_estado_ms = 0;
uint32_t salida2_rafaga_ms = 0;
static void tick2() {
salida2_rele.pedido = &salida2_pedido;
#include "salida_libre_interval.inc"
}

static int fails = 0;
static void check(bool ok, const char *what, double v) {
  std::printf("%s  %-62s %.1f\n", ok ? "ok  " : "FAIL", what, v);
  if (!ok) fails++;
}
static void reset(uint32_t t0) {
  g_now = t0;
  salida1_ultimo_ms = t0;
  salida1_en_estado_ms = 0;
  salida1_rafaga_ms = 0;
  salida1_prendida = salida1_pedido = salida1_descansando = false;
  salida1_rele.on = false;
  salida1_min_apagado.state = 300; salida1_min_prendido.state = 300;
  salida1_max_prendido.state = 0; salida1_descanso.state = 900;
}
// Corre en pasos de 1 s hasta `dur_s`; devuelve el segundo en que el relé cambió a `a` (o -1).
static double until(bool a, uint32_t dur_s) {
  for (uint32_t s = 1; s <= dur_s; ++s) {
    g_now += 1000;
    tick();
    if (salida1_rele.on == a) return s;
  }
  return -1;
}

int main() {
  for (uint32_t t0 : {1000u, 0xFFFFFFFFu - 100000u}) {
    const char *w = t0 == 1000u ? "" : "W ";
    char b[96];
    reset(t0);
    salida1_pedido = true;
    double at = until(true, 1000);
    std::snprintf(b, sizeof b, "%sD1 prende a los 300 s", w);
    check(at >= 300.0 && at <= 301.0, b, at);

    reset(t0);
    salida1_min_apagado.state = 10;
    salida1_pedido = true;
    at = until(true, 1000);
    std::snprintf(b, sizeof b, "%sD2 min apagado 10 s: prende a los 180 s (piso)", w);
    check(at >= 180.0 && at <= 181.0, b, at);

    reset(t0);
    salida1_max_prendido.state = 600;
    salida1_pedido = true;
    at = until(true, 1000);
    const double on_at = at;
    g_now += 0;
    double off = until(false, 2000);
    std::snprintf(b, sizeof b, "%sD3 tope 600 s: apaga a los 600 s prendido", w);
    check(on_at > 0 && off >= 600.0 && off <= 601.0, b, off);
    at = until(true, 1200);
    std::snprintf(b, sizeof b, "%sD3 vuelve recién tras 900 s de descanso", w);
    check(at >= 900.0 && at <= 901.0, b, at);

    reset(t0);
    salida1_max_prendido.state = 100;
    salida1_pedido = true;
    until(true, 1000);
    off = until(false, 2000);
    std::snprintf(b, sizeof b, "%sD4 tope 100 < min prendido 300: apaga a los 300 s", w);
    check(off >= 300.0 && off <= 301.0, b, off);

    reset(t0);
    salida1_pedido = true;
    until(true, 1000);
    salida1_pedido = false;
    off = until(false, 2000);
    std::snprintf(b, sizeof b, "%sD5 sin pedido apaga al cumplir min prendido (300 s)", w);
    check(off >= 1.0 && off <= 301.0, b, off);
  }

  // S1: NumberCall admite fracciones aunque step sea 1. No acortar los mínimos.
  reset(0); salida1_min_apagado.state = 300.75f; salida1_pedido = true;
  g_now = 300000; tick();
  check(!salida1_rele.on, "S1 min apagado 300.75: no arranca a los 300 s", salida1_rele.on);
  g_now = 300750; tick();
  check(salida1_rele.on, "S1 arranca al cumplir 300.75 s", salida1_rele.on);
  salida1_min_prendido.state = 300.75f; salida1_pedido = false;
  g_now += 300000; tick();
  check(salida1_rele.on, "S1 min prendido 300.75: no corta a los 300 s", salida1_rele.on);
  g_now += 750; tick();
  check(!salida1_rele.on, "S1 corta al cumplir 300.75 s", salida1_rele.on);
  reset(0); salida1_min_apagado.state = 180; salida1_min_prendido.state = 0;
  salida1_max_prendido.state = 0.5f; salida1_pedido = true;
  until(true, 200);
  check(until(false, 2) == 1, "S1 tope 0.5 s no se convierte en sin tope", salida1_rele.on);
  reset(0); salida1_min_apagado.state = 180; salida1_min_prendido.state = 0;
  salida1_max_prendido.state = 1; salida1_descanso.state = 180.75f; salida1_pedido = true;
  until(true, 200); until(false, 2);
  g_now += 180000; tick();
  check(!salida1_rele.on, "S1 descanso 180.75: no reinicia a los 180 s", salida1_rele.on);
  g_now += 750; tick();
  check(salida1_rele.on, "S1 reinicia al cumplir descanso 180.75", salida1_rele.on);

  // S2: estados restaurados/publicados inválidos no autorizan un arranque.
  for (float bad : {std::numeric_limits<float>::quiet_NaN(),
                    std::numeric_limits<float>::infinity(), -1.0f, 90000.0f}) {
    for (Num *num : {&salida1_min_apagado, &salida1_min_prendido,
                    &salida1_max_prendido, &salida1_descanso}) {
      reset(0); tick();  // publica los cuatro ajustes válidos antes de la falla
      num->state = bad; salida1_pedido = true;
      g_now = 8000000; tick();
      check(!salida1_rele.on, "S2 estado invalido: bloquea nuevo arranque", bad);
    }
  }
  // S3: una falla de ajuste con el relé ON no elimina el mínimo ni lo deja ON indefinidamente.
  reset(0); salida1_pedido = true; until(true, 400);
  salida1_min_prendido.state = std::numeric_limits<float>::quiet_NaN();
  g_now += 1000; tick();
  check(salida1_rele.on, "S3 ajuste invalido ON: conserva ultimo minimo valido", salida1_rele.on);
  const double fault_off = until(false, 400);
  check(fault_off == 299, "S3 ajuste invalido ON: corta tras minimo valido", fault_off);

  // S4: el saturador debe funcionar aun con dt mayor que su propio techo.
  reset(0); salida1_en_estado_ms = 600000;
  g_now = 0xFFFFFFFFu; tick();
  check(salida1_en_estado_ms == 4000000000u,
        "S4 dt UINT32_MAX: tiempo satura sin overflow", salida1_en_estado_ms);

  // L1 y L2: una salida libre (protecciones en 0) prende y apaga en el tick siguiente al pedido.
  {
    g_now = 1000; salida2_ultimo_ms = 1000; salida2_en_estado_ms = 0; salida2_pedido = true;
    g_now += 1000; tick2();
    check(salida2_rele.on, "L1 salida libre: prende en el tick siguiente al pedido", salida2_rele.on);
    salida2_pedido = false; g_now += 1000; tick2();
    check(!salida2_rele.on, "L2 salida libre: apaga en el tick siguiente al pedido", salida2_rele.on);
    salida2_min_prendido.state = 60; salida2_pedido = true; g_now += 1000; tick2();
    salida2_pedido = false; g_now += 30000; tick2();
    check(salida2_rele.on, "L3 salida libre con min prendido 60 s: sigue prendida a los 30 s", salida2_rele.on);
    g_now += 31000; tick2();
    check(!salida2_rele.on, "L3 y apaga al cumplirlo", salida2_rele.on);
  }
#ifdef RECETA_POTENCIA
#include "deshumidificador_restore.inc"
  for (uint32_t t0 : {1000u, 0xFFFFFFFFu - 100000u}) {
    reset(t0); salida1_max_prendido.state = 600; salida1_pedido = true;
    until(true, 1000);
    for (int s = 0; s < 300; ++s) { g_now += 1000; tick(); }
    salida1_pedido = false; until(false, 2);
    salida1_pedido = true; until(true, 400);
    const double off = until(false, 1000);
    check(off >= 299 && off <= 300 && salida1_descansando,
          "M1 potencia OFF/ON conserva rafaga acumulada", off);
    const double on = until(true, 1200);
    check(on == 900, "M1 potencia exige 900 s apagada tras tope", on);
    reset(t0); salida1_descansando = restore_salida1_descansando; salida1_pedido = true;
    const double reboot_on = until(true, 1000);
    check(reboot_on == 900, "M2 potencia reinicio exige descanso restaurado", reboot_on);
  }
#endif
  return fails ? 1 : 0;
}
