// Simulación en host de Nodos/Riego/riego.yaml: tope y descanso de la bomba, mínimo abierta de las Imperium.
// Interval y acciones ON/OFF se extraen del yaml. La bomba corre en la variante
// sin válvulas (bomba_sin_valvulas=true) para que prenda sin zona abierta.
//
// Escenarios y lo esperado, con bomba_max 600 s, descanso 1440 s, zona mínima 30 s:
//  P1  ON y OFF a los 300 s: apaga a los 300 s; un ON a los 301 s la prende (sin descanso).
//  P2  ON sin OFF: apaga entre 600 y 601 s y queda en tope; un ON a los 700 s no la prende;
//      un ON a los 600+1440+2 s sí.
//  P3  el master repite ON cada 10 s: igual apaga entre 600 y 601 s (el ON no estira el tope).
//  Z1  zona ON y OFF a los 10 s: cierra entre 30 y 31 s.
//  Z2  zona ON, OFF a los 10 s y ON a los 20 s: sigue abierta a los 40 s; OFF a los 60 s cierra entre 60 y 61 s.
//  Z3  zona ON y OFF a los 45 s: cierra entre 45 y 46 s.
//  W   P2 y Z1 cruzando la vuelta de millis(): mismos resultados.
//  F   flotantes del tanque de solución (lambda de riego.yaml, extraída por run.sh con los pines de cada placa):
//      ver flotantes() abajo. Corre en cada receta de placa (riego_placas.inc).
#include <cstdint>
#include <cstdio>
#include <functional>
#include <algorithm>
#include <cmath>
#include <limits>
#include "riego_restore.inc"

static uint32_t g_now = 0;
uint32_t millis() { return g_now; }
static int avisos_warn = 0;  // cuenta los ESP_LOGW (escenario F)
#define ESP_LOGW(...) (avisos_warn++)

struct Out {
  bool on = false;
  void turn_on() { on = true; }
  void turn_off() { on = false; }
};
Out bomba_rele, zona1_rele, zona2_rele;
// Escritura del relé (${escritura} de la receta, la reemplaza run.sh): GPIO, siempre confirma.
static bool rele_escribir(Out &r, bool energized) {
  if (energized) r.turn_on(); else r.turn_off();
  return true;
}
bool bomba_prendida = false, bomba_en_tope = false, bomba_arranque_pendiente = false, bomba_apagado_pendiente = false;
uint32_t bomba_desde_ms = 0, bomba_tope_ms = 0;
// Estado por zona, como los globals de riego.yaml (posición n - 1). El simulador maneja las zonas 1 y 2.
bool zona_pedida[6] = {}, zona_abierta[6] = {};
uint32_t zona_desde_ms[6] = {};
bool zona_bloqueada[6] = {};
bool zona_cierre_pendiente[6] = {};
bool zona_sin_confirmar[6] = {};
// Los ajustes son number de ESPHome: la lambda lee id(x).state. Tope de zona alto para no cortar en estos escenarios.
struct Num { float state; };
Num zona_max_s{604800.0f}, zona_min_abierta{30.0f}, bomba_max{600.0f}, bomba_descanso{1440.0f};
Num bomba_demora{10.0f};
// Flotantes del tanque de solución: seco = contacto abierto o cable cortado = nivel 1 (pull-up); mojado = cerrado a
// GND = nivel 0. Los pines son los de la placa que se simula; leer otro pin es una falla.
typedef int gpio_num_t;
bool seco_bajo = false, seco_corte_sol = false;
static int pin_bajo = -1, pin_corte = -1, pin_ajeno = 0;
static int gpio_get_level(gpio_num_t p) {
  if (p == pin_bajo) return seco_bajo ? 1 : 0;
  if (p == pin_corte) return seco_corte_sol ? 1 : 0;
  pin_ajeno++;
  return 0;
}
// Los escriben la lambda de los flotantes (lectura filtrada) y la de riego (traba).
// «Flotantes instalados»: switch de configuración del nodo (lo tilda la web del master).
struct { bool state = false; } flotantes_solucion;
bool sol_bajo_seco = false, sol_corte_seco = false, sol_traba = false, sol_traba_previa = false,
     sol_incoherentes = false;
uint8_t sol_lecturas = 0, sol_bajo_cand = 0, sol_corte_cand = 0;
static void bomba_on();
static void bomba_off();
struct Bomba {
  void turn_on() { bomba_on(); }
  void turn_off() { bomba_off(); }
} bomba;

#define id(x) (x)
static void tick_zona1() {
#include "riego_zona1_tick.inc"
}
static void tick_zona2() {
#include "riego_zona2_tick.inc"
}
static void tick_bomba() {
#include "riego_interval.inc"
}
// Mismo orden que el nodo: los intervalos de cada zona (paquetes) corren antes que el de la bomba.
static void tick() {
  tick_zona1();
  tick_zona2();
  tick_bomba();
}
static void bomba_on() {
#include "riego_bomba_on.inc"
}
static void bomba_off() {
#include "riego_bomba_off.inc"
}
static void zona1_on() {
#include "riego_zona1_on.inc"
}
static void zona1_off() {
#include "riego_zona1_off.inc"
}
static void zona2_on() {
#include "riego_zona2_on.inc"
}
static void zona2_off() {
#include "riego_zona2_off.inc"
}

static void reset() {
  bomba_prendida = bomba_en_tope = bomba_rele.on = false;
  bomba_arranque_pendiente = bomba_apagado_pendiente = false;
  bomba_desde_ms = bomba_tope_ms = 0;
  for (int z = 0; z < 6; z++) zona_pedida[z] = zona_abierta[z] = zona_bloqueada[z] = zona_cierre_pendiente[z] = zona_sin_confirmar[z] = false;
  zona1_rele.on = zona2_rele.on = false;
  zona_max_s.state = 604800; zona_min_abierta.state = 30;
  bomba_max.state = 600; bomba_descanso.state = 1440;
}

// Corre `dur_s` segundos en pasos de 100 ms, tick cada 1 s; `ev(el_ms)` dispara acciones del master.
// Devuelve el primer instante (ms desde t0) en que `cond()` pasó a verdadero después de `desde_ms`.
static void run(uint32_t t0, uint32_t dur_ms, const std::function<void(uint32_t)> &ev,
                const std::function<void(uint32_t)> &obs) {
  g_now = t0;
  for (uint32_t el = 0; el <= dur_ms; el += 100) {
    g_now = t0 + el;
    ev(el);
    if (el % 1000u == 500u) tick();  // tick desfasado medio segundo de los eventos del master
    obs(el);
  }
}

static int fails = 0;
static void check(bool ok, const char *what, double v) {
  std::printf("%s  %-62s %.1f\n", ok ? "ok  " : "FAIL", what, v);
  if (!ok) fails++;
}

static void p2(uint32_t t0, const char *tag) {
  reset();
  bomba_prendida = bomba_en_tope = false;
  bomba_rele.on = false;
  double off_at = -1;
  bool on_700 = true, on_late = false;
  run(t0, 2100000u,
      [&](uint32_t el) {
        if (el == 0) bomba_on();
        if (el == 700000u) { bomba_on(); on_700 = bomba_rele.on; }
        if (el == (600u + 1440u + 2u) * 1000u) { bomba_on(); on_late = bomba_rele.on; }
      },
      [&](uint32_t el) { if (off_at < 0 && !bomba_rele.on && el > 0) off_at = el / 1000.0; });
  char b[96];
  std::snprintf(b, sizeof b, "%s ON sin OFF: apaga en [600,601] s", tag);
  check(off_at >= 600.0 && off_at <= 601.0, b, off_at);
  std::snprintf(b, sizeof b, "%s ON a los 700 s (en tope) no prende", tag);
  check(!on_700, b, on_700);
  std::snprintf(b, sizeof b, "%s ON despues del descanso prende", tag);
  check(on_late, b, on_late);
}

static void z1(uint32_t t0, const char *tag) {
  reset();
  zona_pedida[0] = zona_abierta[0] = false;
  zona1_rele.on = false;
  double off_at = -1;
  run(t0, 60000u,
      [&](uint32_t el) {
        if (el == 0) zona1_on();
        if (el == 10000u) zona1_off();
      },
      [&](uint32_t el) { if (off_at < 0 && !zona1_rele.on && el > 0) off_at = el / 1000.0; });
  char b[96];
  std::snprintf(b, sizeof b, "%s zona OFF a los 10 s cierra en [30,31] s", tag);
  check(off_at >= 30.0 && off_at <= 31.0, b, off_at);
}

static void findings() {
  // #1: cero a los 10 s no corta ninguna Imperium antes del piso; bloquea aperturas.
  reset();
  double closed = -1;
  run(1000, 32000, [&](uint32_t el) {
    if (el == 0) { zona1_on(); zona2_on(); }
    if (el == 10000) zona_max_s.state = 0;
  }, [&](uint32_t el) {
    if (closed < 0 && (!zona1_rele.on || !zona2_rele.on) && el > 0) closed = el / 1000.0;
  });
  check(closed >= 30 && closed <= 31, "#1 cero respeta minimo en ambas zonas", closed);
  zona_bloqueada[0] = false; zona1_on();
  check(!zona1_rele.on, "#1 cero bloquea nueva apertura", zona1_rele.on);

  // #3: dos tandas de 300 s con OFF de 1 s agotan los 600 s acumulados.
  for (uint32_t t0 : {1000u, 0xFFFFFFFFu - 100000u}) {
    reset();
    bool stopped = false, blocked = false, resumed = false;
    run(t0, 2045000, [&](uint32_t el) {
      if (el == 0 || el == 301000) bomba_on();
      if (el == 300000) bomba_off();
      if (el == 700000) { bomba_on(); blocked = !bomba_rele.on; }
      if (el == 2043000) { bomba_on(); resumed = bomba_rele.on; }
    }, [&](uint32_t el) { if (el == 602000) stopped = !bomba_rele.on && bomba_en_tope; });
    check(stopped && blocked && resumed, "#3 OFF/ON acumula rafaga y exige descanso (tambien wrap)", stopped && blocked && resumed);
    reset(); zona_max_s.state = 600;
    bool in_tope = false;
    run(t0, 603000, [&](uint32_t el) {
      if (el == 0) { zona1_on(); bomba_on(); }
    }, [&](uint32_t el) { if (el == 601000) in_tope = bomba_en_tope; });
    check(in_tope, "#3 corte de zona coincidente conserva tope de bomba", in_tope);
    reset();
    bool full = false;
    run(t0, 2342000, [&](uint32_t el) {
      if (el == 0 || el == 1741000) bomba_on();
      if (el == 300000) bomba_off();
    }, [&](uint32_t el) { if (el == 2340000) full = bomba_rele.on; });
    check(full, "#3 OFF continuo completo reinicia el presupuesto", full);
  }

  // #4: estado guardado; uptime/timers se pierden al reiniciar.
  reset();
  bomba_en_tope = restore_bomba_en_tope;
  zona_bloqueada[0] = zona_bloqueada[1] = restore_zona_bloqueada;
  // Setup de ESPHome: el switch sin restore_mode DISABLED corre su turn_off_action.
  if (boot_off_bomba) bomba_off();
  if (boot_off_zona1) zona1_off();
  if (boot_off_zona2) zona2_off();
  bool early = false, late = false;
  run(0, 1442000, [&](uint32_t el) {
    if (el == 1439000) { bomba_on(); early = bomba_rele.on; zona1_on(); zona2_on(); }
    if (el == 1441000) { bomba_on(); late = bomba_rele.on; }
  }, [](uint32_t) {});
  check(!early && late && restore_bomba_en_tope, "#4 reinicio conserva tope y exige descanso completo", !early && late);
  check(!zona1_rele.on && !zona2_rele.on && zona_bloqueada[1], "#4 reinicio conserva bloqueo de ambas zonas", zona_bloqueada[1]);
  zona1_off(); zona1_on();
  check(zona1_rele.on, "#4 OFF explicito libera bloqueo restaurado", zona1_rele.on);

  // #6: cada no finito debe bloquear topes y conservar piso sin conversiones invalidas.
  for (float bad : {std::numeric_limits<float>::quiet_NaN(),
                    std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()}) {
    reset(); bomba_max.state = bad; g_now = 1000; bomba_on();
    check(!bomba_rele.on, "#6 bomba max no finito bloquea apertura", bomba_rele.on);
    reset(); zona_max_s.state = bad; g_now = 1000; zona1_on(); zona2_on();
    check(!zona1_rele.on && !zona2_rele.on, "#6 zona max no finito bloquea ambas aperturas", zona1_rele.on || zona2_rele.on);
    reset(); zona_min_abierta.state = bad; closed = -1;
    run(1000, 32000, [&](uint32_t el) {
      if (el == 0) { zona1_on(); zona2_on(); }
      if (el == 10000) { zona1_off(); zona2_off(); }
    }, [&](uint32_t el) { if (closed < 0 && (!zona1_rele.on || !zona2_rele.on) && el > 0) closed = el / 1000.0; });
    check(closed >= 30 && closed <= 31 && !zona1_rele.on && !zona2_rele.on,
          "#6 minimo no finito usa 30 s en ambas zonas", closed);
  }
}

// Lambda de los flotantes, un tick por placa (riego_flotantes_<receta>.inc = cuerpo de la lambda de riego.yaml con
// los pines de esa receta). riego_placas.inc declara los GPIO_NUM_* y la tabla de placas.
struct Placa { const char *receta; int bajo, corte; void (*tick)(); };
#include "riego_placas.inc"
static const Placa *placa = nullptr;

// Flotantes del tanque de solución. Un segundo: tick de la lambda de riego y después la de los flotantes (orden de los intervalos).
// Valores iniciales de los globals de riego.yaml (fail-safe: seco y trabado hasta la primera lectura). Pines: mojados.
static void flot_reset(bool activos = true) {
  seco_bajo = seco_corte_sol = false;
  flotantes_solucion.state = activos;
  sol_bajo_seco = sol_corte_seco = true;
  sol_traba = true;
  sol_traba_previa = sol_incoherentes = false;
  sol_lecturas = sol_bajo_cand = sol_corte_cand = 0;
}
static void flot_ticks(int n) {
  for (int i = 0; i < n; i++) { g_now += 1000; tick(); placa->tick(); }
}
static void flotantes(const Placa &pl) {
  placa = &pl; pin_bajo = pl.bajo; pin_corte = pl.corte; pin_ajeno = 0;
  std::printf("-- flotantes en %s (BAJO GPIO%d, CORTE GPIO%d)\n", pl.receta, pl.bajo, pl.corte);
  int w0 = 0;
  // F0 abierto o cable cortado en los dos (nivel 1 = seco): la bomba no arranca; si andaba, corta.
  reset(); flot_reset(); seco_bajo = seco_corte_sol = true;
  bool prendio0 = false;
  for (int i = 0; i < 8; i++) { bomba_on(); flot_ticks(1); prendio0 |= bomba_rele.on; }
  check(!prendio0 && sol_traba && !sol_incoherentes, "F0 los dos abiertos o cortados: la bomba no arranca", prendio0);
  reset(); flot_reset(); flot_ticks(6); bomba_on(); flot_ticks(1);
  check(bomba_rele.on, "F0 los dos cerrados (mojado = 0): la bomba anda", bomba_rele.on);
  seco_bajo = seco_corte_sol = true; flot_ticks(8);
  check(!bomba_rele.on && sol_traba, "F0 se cortan los dos cables andando: corta", bomba_rele.on);
  // F1 CORTE seco con flotantes: la bomba no arranca, no queda pendiente y avisa una sola vez.
  reset(); flot_reset(); seco_corte_sol = true; w0 = avisos_warn;
  bool prendio = false;
  for (int i = 0; i < 5; i++) { bomba_on(); flot_ticks(1); prendio |= bomba_rele.on; }
  check(!prendio && !bomba_arranque_pendiente, "F1 CORTE seco con flotantes: la bomba no arranca ni queda pendiente", prendio);
  check(avisos_warn - w0 == 1, "F1 traba: WARN una sola vez por entrada", avisos_warn - w0);
  // F2 se seca con la bomba andando: corta al cumplirse el filtro (5 lecturas) y un tick después (orden de intervalos).
  reset(); flot_reset(); flot_ticks(6); bomba_on(); flot_ticks(1);
  check(bomba_rele.on, "F2 con agua la bomba anda", bomba_rele.on);
  seco_corte_sol = true;
  int corte_en = -1;
  for (int i = 1; i <= 8; i++) { flot_ticks(1); if (corte_en < 0 && !bomba_rele.on) corte_en = i; }
  check(corte_en == 6, "F2 se seca andando: corta en el tick 6 (5 lecturas + 1)", corte_en);
  // F3 CORTE seco 3 s y vuelve: no corta.
  reset(); flot_reset(); flot_ticks(6); bomba_on(); flot_ticks(1);
  bool se_corto = false;
  seco_corte_sol = true; for (int i = 0; i < 3; i++) { flot_ticks(1); se_corto |= !bomba_rele.on; }
  seco_corte_sol = false; for (int i = 0; i < 6; i++) { flot_ticks(1); se_corto |= !bomba_rele.on; }
  check(!se_corto && bomba_rele.on && !sol_traba, "F3 CORTE seco 3 s y vuelve: no corta", se_corto);
  // F4 «Flotantes instalados» destildado, todo seco: después de la primera lectura arranca, sin traba ni aviso.
  // Salidas observables: aviso = «Flotantes instalados» && sol_bajo_seco; traba = sol_traba; incoherentes.
  reset(); flot_reset(false); seco_bajo = seco_corte_sol = true; w0 = avisos_warn;
  flot_ticks(1); bomba_on(); flot_ticks(3);
  check(bomba_rele.on && !sol_traba && !sol_incoherentes && !(flotantes_solucion.state && sol_bajo_seco) && avisos_warn == w0,
        "F4 sin flotantes, todo seco: la bomba arranca, sin aviso ni traba", bomba_rele.on);
  // F8 recién arrancado, antes de la primera lectura: la bomba no arranca ni queda pendiente, aun sin flotantes.
  reset(); flot_reset(false); w0 = avisos_warn;
  bomba_on();
  check(!bomba_rele.on && !bomba_arranque_pendiente && avisos_warn == w0,
        "F8 antes de la primera lectura: no arranca ni queda pendiente, sin WARN", bomba_rele.on);
  // F5 BAJO seco y CORTE mojado: Tanque de riego bajo ON y el riego anda.
  reset(); flot_reset(); seco_bajo = true; flot_ticks(6); bomba_on(); flot_ticks(1);
  check(sol_bajo_seco && bomba_rele.on && !sol_traba && !sol_incoherentes,
        "F5 BAJO seco y CORTE mojado: Tanque de riego bajo y el riego anda", bomba_rele.on);
  // F6 BAJO mojado y CORTE seco: traba e incoherentes.
  reset(); flot_reset(); seco_corte_sol = true; flot_ticks(6); bomba_on(); flot_ticks(1);
  check(sol_traba && sol_incoherentes && !bomba_rele.on && !bomba_arranque_pendiente,
        "F6 BAJO mojado y CORTE seco: traba y Flotantes incoherentes", sol_incoherentes);
  // F7 CORTE vuelve mojado: se destraba solo.
  seco_corte_sol = false; flot_ticks(6); bomba_on(); flot_ticks(1);
  check(!sol_traba && !sol_incoherentes && bomba_rele.on, "F7 CORTE vuelve mojado: se destraba sola", sol_traba);
  check(pin_ajeno == 0, "la lambda lee sólo los pines de la placa", pin_ajeno);
}

int main() {
  {  // P1
    double off_at = -1;
    bool on_301 = false;
    run(1000u, 400000u,
        [&](uint32_t el) {
          if (el == 0) bomba_on();
          if (el == 300000u) bomba_off();
          if (el == 301000u) { bomba_on(); on_301 = bomba_rele.on; }
        },
        [&](uint32_t el) { if (off_at < 0 && !bomba_rele.on && el > 0) off_at = el / 1000.0; });
    check(off_at == 300.0, "P1 OFF normal a los 300 s", off_at);
    check(on_301, "P1 ON a los 301 s prende (sin descanso)", on_301);
    bomba_off();
  }
  p2(1000u, "P2");
  {  // P3
    reset();
    bomba_prendida = bomba_en_tope = false;
    bomba_rele.on = false;
    double off_at = -1;
    run(1000u, 700000u, [&](uint32_t el) { if (el % 10000u == 0) bomba_on(); },
        [&](uint32_t el) { if (off_at < 0 && !bomba_rele.on && el > 0) off_at = el / 1000.0; });
    check(off_at >= 600.0 && off_at <= 601.0, "P3 ON repetido cada 10 s: igual apaga en [600,601] s", off_at);
  }
  z1(1000u, "Z1");
  {  // Z2
    reset();
    zona_pedida[0] = zona_abierta[0] = false;
    zona1_rele.on = false;
    bool open_40 = false;
    double off_at = -1;
    run(1000u, 90000u,
        [&](uint32_t el) {
          if (el == 0) zona1_on();
          if (el == 10000u) zona1_off();
          if (el == 20000u) zona1_on();
          if (el == 60000u) zona1_off();
        },
        [&](uint32_t el) {
          if (el == 40000u) open_40 = zona1_rele.on;
          if (off_at < 0 && !zona1_rele.on && el > 0) off_at = el / 1000.0;
        });
    check(open_40, "Z2 ON de nuevo a los 20 s: abierta a los 40 s", open_40);
    check(off_at >= 60.0 && off_at <= 61.0, "Z2 OFF a los 60 s cierra en [60,61] s", off_at);
  }
  {  // Z3
    reset();
    zona_pedida[0] = zona_abierta[0] = false;
    zona1_rele.on = false;
    double off_at = -1;
    run(1000u, 60000u,
        [&](uint32_t el) {
          if (el == 0) zona1_on();
          if (el == 45000u) zona1_off();
        },
        [&](uint32_t el) { if (off_at < 0 && !zona1_rele.on && el > 0) off_at = el / 1000.0; });
    check(off_at >= 45.0 && off_at <= 46.0, "Z3 OFF a los 45 s cierra en [45,46] s", off_at);
  }
  p2(0xFFFFFFFFu - 100000u, "W");
  z1(0xFFFFFFFFu - 15000u, "W");
  findings();
  for (const Placa &pl : placas) flotantes(pl);
  return fails ? 1 : 0;
}
