// Simulación en host del tope de dosis G2 de Nodos/Potencia/potencia.yaml (y potencia-s3.yaml).
// Del yaml se extraen y se incluyen tal cual (run.sh): el interval de 1 s, la condición de apertura, la reserva en
// flash antes de abrir, la apertura y el cierre de valvula_co2. El pulso (máximo 30 s, acortado al saldo) usa la duración extraída del script cierre_co2.
// Cada escenario corre en su propio proceso: los static de la lambda arrancan limpios. Un reinicio (escenarios H)
// pasa a una segunda copia del interval, con sus static nuevos, y conserva sólo la flash (preferencias_sim.h).
// «CO2 tope por hora» es un number del nodo: el simulador lo fija (300 s, salvo H4 y H5).
//
// Escenarios y lo esperado, con tope 300 s y pulso máximo de 30 s:
//  A  master que abre cada vez que puede, 6 h: máximo abierto en cualquier ventana de 60 min
//     de 300 s exactos; total en 6 h entre 1770 y 1800 s (no abre en los primeros 300 s).
//  B  calentamiento: tras el arranque no abre antes de 300 s (co2_calentamiento). Master que pide
//     siempre: primera apertura exactamente en 300,0 s (la muestra 2999 cerrada, la 3000 abierta).
//  C  controlador normal (5 s cada 2 min = 150 s/h), desde 6 min (tras el calentamiento): 0 rechazos,
//     177 pulsos = 885 s en 6 h; nunca corta por G2.
//  D  como A, cruzando la vuelta de millis(): mismos límites.
//  E  como A, con el loop atrasado (ticks cada 0,9-1,5 s): máximo <= 300 s.
//  R  reinicio del conteo: tras 61 min cerrada, vuelve a abrir.
//  F  como A pero la ráfaga arranca a mitad de un balde (30,5 s): máximo de 300 s exactos.
//     Con 60 baldes (ventana de 59-60 min) tiene que pasarse ~29 s.
//  G  el master abre y cierra cada 7 s (300 no es múltiplo): máximo de 300 s exactos.
//     Sin el cierre por tope, sólo el rechazo al abrir, se pasa hasta 7 s.
//  P  puerta abierta de 400 a 460 s; el master pide a 390, 430 y 470 s (abre a 390 s, pulso de 30 s):
//     cerrada en [401,0; 460,0) s (la pedida a 430 s se rechaza), abre a 470,0 s, WARN una sola vez.
//     Contra el yaml viejo (sin puerta): abiertas 49,0 s en [401,0; 460,0) s y WARN 0.
//  W  como A: las escrituras en flash en 6 h son más de 100 (dos por pulso) y menos de 1440 (nunca una por tick).
//  H1 reinicio con la válvula cerrada y el tope cumplido: el master pide siempre; a los 20 min el nodo se reinicia
//     (5 s apagado). Después del reinicio no abre en 60 min y vuelve a abrir antes de 61 min + 8 s; en ninguna
//     ventana de 60 min pasa de 300 s. Contra el yaml viejo (el conteo en RAM): reabre al toque y suma ~600 s.
//  H2 reinicio con la válvula abierta: reserva un pulso de 30 s, espera 15 min y conserva la dosis previa.
//     Reabre antes de 15 min + 8 s; ninguna ventana de 60 min pasa de 300 s.
//  H3 un pulso de 30 s y 70 min quieto: lo escrito baja a 0 al vencer el balde; después de reiniciar abre antes de
//     2 s de arrancar.
//  H4 tope 120 s (el de fábrica), master que pide siempre, 6 h: máximo en 60 min de 120 s exactos.
//  H5 tope no válido (NaN): no abre nunca en 10 min.
//  H6 antes del primer tick (lo guardado todavía sin leer) no abre.
//  H7 reinicio durante un pulso con consumo previo: a los 15 min sólo usa el saldo; no duplica la dosis.
//  H8 flash del firmware anterior (sin bit alto): conserva toda la deuda de dosis.
//  H9 otro reinicio durante la espera: vuelve a contar 15 min, incluso con vuelta de millis().
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>
#include <vector>
#include "preferencias_sim.h"

static uint32_t g_now = 0;
// Función y no comparación directa: con calentamiento 0 (la potencia, que no mide) `g_now >= 0u` no
// compila con -Werror=type-limits.
static uint32_t calentamiento_ms() { return CO2_CALENTAMIENTO_MS; }
uint32_t millis() { return g_now; }
// Binary_sensor «puerta» y el WARN del interval: el simulador los cuenta.
struct { bool state = false; bool has_state() const { return true; } } puerta;
// «Puerta corta CO2» viene apagado de fábrica; el escenario P prueba el corte, así que va tildado.
struct { bool state = true; } puerta_corta_co2;
// «CO2 tope por hora» (number del nodo).
struct { float state = 300.0f; } co2_tope_hora;
struct { float state = 30.0f; } co2_pulso_max;  // «CO2 pulso máximo»: de fábrica, el de la receta
static int warns = 0;
#define ESP_LOGW(tag, ...) (warns++)

struct Out {
  bool on = false;
  void turn_on() { on = true; }
  void turn_off() { on = false; }
};
Out valvula_co2_rele;
// S3's interval also reconciles CH7. Dose-only scenarios use this register view;
// actual I2C failures and boot setup are covered by Nodos/Potencia/tests/probar_perfiles.py and pca9554_boot_sim.cpp.
struct RelayRegister {
  uint16_t get_output_mask() const { return valvula_co2_rele.on ? 0x40 : 0; }
  bool write_output_mask(uint16_t mask, uint16_t value) {
    if (mask & 0x40) valvula_co2_rele.on = (value & 0x40) != 0;
    return true;
  }
} reles;
bool valvula_abierta = false;
uint32_t co2_abierta_hora_ms = 0;
uint32_t co2_abierta_desde_ms = 0;
uint32_t co2_cerrada_ms = 0;
bool co2_hora_cargada = false;
bool co2_reinicio_espera = false;
static uint32_t co2_reinicio_desde_ms = 0;
ESPPreferenceObject co2_hora_flash;
uint32_t co2_hora_guardada_ms = 0;
static bool pulso_activo = false;
static uint32_t pulso_desde = 0;
static uint32_t pulso_duracion = 0;

#define id(x) (x)
// Cierre como en el yaml (turn_off_action y script cierre_co2): integra el pulso que termina y lo escribe en flash.
static void cerrar() {
#include "g2_cierre.inc"
}
static bool puede_abrir() {
#include "g2_apertura.inc"
}
static uint32_t duracion_pulso() {
#include "g2_duracion.inc"
}
struct Sw {
  // turn_off_action del template switch: output off, flag, script.stop
  void turn_off() {
    valvula_co2_rele.turn_off();
    cerrar();
    pulso_activo = false;
  }
  // turn_on_action: la condición del yaml (más el calentamiento, que la potencia no tiene), la reserva y la apertura.
  bool turn_on() {
    if (!puede_abrir() || g_now < calentamiento_ms()) return false;
    {
#include "g2_reserva.inc"
    }
    valvula_co2_rele.turn_on();
#include "g2_abre.inc"
    pulso_activo = true;
    pulso_desde = g_now;
    pulso_duracion = duracion_pulso();
    return true;
  }
};
Sw valvula_co2;

// Dos copias del interval: la segunda arranca con sus static limpios, como después de un reinicio.
static void tick_arranque() {
#include "g2.inc"
}
static void tick_reinicio() {
#include "g2.inc"
}
static void (*tick)() = tick_arranque;
// Reinicio del nodo: la RAM vuelve a los valores iniciales del yaml, el relé suelta y lo escrito en flash queda.
static void reiniciar() {
  valvula_co2_rele.on = false;
  valvula_abierta = pulso_activo = false;
  co2_abierta_hora_ms = co2_abierta_desde_ms = co2_cerrada_ms = 0;
  co2_hora_cargada = false;
  co2_reinicio_espera = false;
  co2_reinicio_desde_ms = 0;
  co2_hora_flash = ESPPreferenceObject{};
  co2_hora_guardada_ms = 0;
  flash_reinicio();
  tick = tick_reinicio;
}

// Avanza el tiempo en pasos de 100 ms; tick cada `gap()` ms; el master actúa con `master(t)`.
// `reinicio_ms`: a esa altura el nodo se reinicia y queda 5 s apagado (sin ticks ni pedidos; la válvula, cerrada).
template <class Gap, class Master>
static std::vector<uint8_t> run(uint32_t t0, uint32_t dur_ms, Gap gap, Master master, int *refusals,
                                uint32_t reinicio_ms = UINT32_MAX) {
  g_now = t0;
  std::vector<uint8_t> open;
  uint32_t next_tick = t0 + gap();
  for (uint32_t el = 0; el < dur_ms; el += 100) {
    g_now = t0 + el;
    if (el == reinicio_ms) reiniciar();
    if (el >= reinicio_ms && el - reinicio_ms < 5000u) {
      open.push_back(0);
      next_tick = g_now + gap();
      continue;
    }
    if (pulso_activo && g_now - pulso_desde >= pulso_duracion) {  // script cierre_co2
      valvula_co2_rele.turn_off();
      cerrar();
      pulso_activo = false;
    }
    if ((int32_t)(g_now - next_tick) >= 0) {
      tick();
      next_tick = g_now + gap();
    }
    int m = master(el);
    if (m == 1 && !valvula_abierta) {
      if (!valvula_co2.turn_on()) (*refusals)++;
    } else if (m == 2 && valvula_abierta) {
      valvula_co2.turn_off();
    }
    open.push_back(valvula_co2_rele.on ? 1 : 0);
  }
  return open;
}

static double max_window_s(const std::vector<uint8_t> &open) {
  const size_t w = 36000;  // 60 min en pasos de 100 ms
  std::vector<uint32_t> pre(open.size() + 1, 0);
  for (size_t k = 0; k < open.size(); k++) pre[k + 1] = pre[k] + open[k];
  uint32_t best = 0;
  for (size_t k = 0; k + w <= open.size(); k++) best = std::max(best, pre[k + w] - pre[k]);
  return best / 10.0;
}
static double total_s(const std::vector<uint8_t> &open) {
  uint32_t s = 0;
  for (auto v : open) s += v;
  return s / 10.0;
}
// Segundos abiertos en [desde_ms, hasta_ms) del run.
static double abierta_entre(const std::vector<uint8_t> &open, uint32_t desde_ms, uint32_t hasta_ms) {
  uint32_t s = 0;
  for (size_t k = desde_ms / 100u; k < hasta_ms / 100u && k < open.size(); k++) s += open[k];
  return s / 10.0;
}
// Primer instante (s del run) desde `desde_ms` con la válvula abierta, o -1.
static double primera_apertura(const std::vector<uint8_t> &open, uint32_t desde_ms) {
  for (size_t k = desde_ms / 100u; k < open.size(); k++)
    if (open[k]) return k / 10.0;
  return -1;
}

static int fails = 0;
static void check(bool ok, const char *what, double v) {
  std::printf("%s  %-58s %.1f\n", ok ? "ok  " : "FAIL", what, v);
  if (!ok) fails++;
}

int main(int argc, char **argv) {
  const char s = argc > 1 ? argv[1][0] : 'A';
  const char h = argc > 1 && argv[1][0] ? argv[1][1] : 0;
  int refusals = 0;
  auto every_s = [] { return 1000u; };
  auto greedy = [](uint32_t) { return 1; };  // pide abrir siempre
  const uint32_t six_h = 6u * 3600u * 1000u;
  const uint32_t min = 60000u;
  if (s == 'A' || s == 'D') {
    const uint32_t t0 = s == 'D' ? 0xFFFFFFFFu - 30u * 60u * 1000u : 5000u;
    auto open = run(t0, six_h, every_s, greedy, &refusals);
    double mx = max_window_s(open), tot = total_s(open);
    check(mx == 300.0, s == 'D' ? "D max en 60 min (vuelta de millis) de 300 s exactos" : "A max en 60 min de 300 s exactos", mx);
    check(tot >= 1500.0, "total en 6 h >= 1500 s", tot);
    if (s == 'A') check(tot >= 1770.0 && tot <= 1800.0, "A total en 6 h entre 1770 y 1800 s (calentamiento de 5 min)", tot);
    if (s == 'A') check(flash_escrituras > 100 && flash_escrituras < 1440, "W escrituras en flash en 6 h: mas de 100 y menos de 1440", flash_escrituras);
  } else if (s == 'B') {
    // Calentamiento: el master pide siempre desde el arranque (0 ms). Nada antes de 300 s; sí a los 300 s.
    auto open = run(0u, 6u * 60000u, every_s, greedy, &refusals);
    check(open[2999] == 0, "B calentamiento: cerrada a los 299,9 s", open[2999]);
    check(open[3000] == 1, "B calentamiento: abre a los 300,0 s", open[3000]);
  } else if (s == 'C') {
    // Régimen normal desde 6 min: el calentamiento (B) bloquea los primeros 300 s.
    const uint32_t warm = 6u * 60000u;
    auto normal = [warm](uint32_t el) {
      if (el < warm) return 0;
      uint32_t ph = (el - warm) % 120000u;
      return ph == 0 ? 1 : (ph == 5000u ? 2 : 0);
    };
    auto open = run(5000u, six_h, every_s, normal, &refusals);
    check(refusals == 0, "C controlador normal (desde 6 min): 0 rechazos", refusals);
    check(std::fabs(total_s(open) - 177 * 5.0) < 1.0, "C abierta 5 s x 177 pulsos", total_s(open));
  } else if (s == 'E') {
    std::mt19937 rng(7);
    std::uniform_int_distribution<uint32_t> d(9, 15);
    auto jitter = [&] { return d(rng) * 100u; };
    auto open = run(5000u, six_h, jitter, greedy, &refusals);
    double mx = max_window_s(open);
    check(mx == 300.0, "E max en 60 min con loop atrasado <= 300 s", mx);
  } else if (s == 'F') {
    auto late = [](uint32_t el) { return el >= 30500u ? 1 : 0; };
    auto open = run(5000u, six_h, every_s, late, &refusals);
    double mx = max_window_s(open);
    check(mx == 300.0, "F rafaga a mitad de balde: max en 60 min de 300 s exactos", mx);
  } else if (s == 'G') {
    auto seven = [](uint32_t el) { return (el % 7100u) < 7000u ? 1 : 2; };
    auto open = run(5000u, six_h, every_s, seven, &refusals);
    double mx = max_window_s(open);
    check(mx == 300.0, "G pulsos de 7 s: max en 60 min de 300 s exactos", mx);
  } else if (s == 'R') {
    // abre hasta el tope, después 61 min sin pedir, después pide: tiene que abrir.
    auto pat = [](uint32_t el) { return (el < 20u * 60000u || el >= 81u * 60000u) ? 1 : 0; };
    auto open = run(5000u, 90u * 60000u, every_s, pat, &refusals);
    double tarde = 0;
    for (size_t k = 81u * 600u; k < open.size(); k++) tarde += open[k];
    check(tarde / 10.0 >= 29.0, "R vuelve a abrir despues de 61 min", tarde / 10.0);
  } else if (s == 'P') {
    // Puerta: abierta de 400 a 460 s; el master pide a 390, 430 y 470 s (ver predicción P arriba).
    auto master = [](uint32_t el) {
      puerta.state = el >= 400000u && el < 460000u;
      return (el == 390000u || el == 430000u || el == 470000u) ? 1 : 0;
    };
    auto open = run(0u, 480u * 1000u, every_s, master, &refusals);
    check(open[3990] == 1, "P valvula abierta a 399,0 s (puerta cerrada)", open[3990]);
    check(open[4010] == 0, "P cerrada a 401,0 s (puerta abierta hace 1 s)", open[4010]);
    double dentro = 0;
    for (size_t k = 4010; k < 4600; k++) dentro += open[k];
    check(dentro == 0, "P abierta en [401,0; 460,0) s con la puerta abierta: 0", dentro / 10.0);
    check(open[4700] == 1, "P vuelve a abrir a 470,0 s (puerta cerrada)", open[4700]);
    check(warns == 1, "P WARN una vez por apertura de puerta", warns);
  } else if (s == 'H' && h == '1') {
    // Pide siempre; reinicio a los 20 min, con el tope cumplido y la válvula cerrada.
    const uint32_t r = 20u * min;
    auto open = run(5000u, 120u * min, every_s, greedy, &refusals, r);
    check(abierta_entre(open, r, r + 60u * min) == 0, "H1 reinicio con el tope cumplido: no abre en 60 min", abierta_entre(open, r, r + 60u * min));
    const double vuelve = primera_apertura(open, r) - r / 1000.0;
    check(vuelve > 0 && vuelve <= 61 * 60.0 + 8.0, "H1 vuelve a abrir antes de 61 min + 8 s (s desde el reinicio)", vuelve);
    check(max_window_s(open) <= 300.0, "H1 con el reinicio, ninguna ventana de 60 min pasa de 300 s", max_window_s(open));
  } else if (s == 'H' && h == '2') {
    // Un solo pedido a los 2 s (después del primer tick); reinicio a los 12 s, con la válvula abierta; después pide
    // siempre.
    const uint32_t r = 12000u;
    auto pat = [r](uint32_t el) { return (el == 2000u || el >= r) ? 1 : 0; };
    uint32_t escrito = 0;
    auto mira = [&](uint32_t el) { if (el == r - 100u) escrito = flash_ms; return pat(el); };
    auto open = run(5000u, 70u * min, every_s, mira, &refusals, r);
    check(escrito == (0x80000000u | 30000u), "H2 reserva un pulso maximo y marca apertura pendiente", escrito & 0x7fffffffu);
    check(abierta_entre(open, r, r + 15u * min) == 0, "H2 reinicio con la valvula abierta: no abre en 15 min", abierta_entre(open, r, r + 15u * min));
    const double vuelve = primera_apertura(open, r) - r / 1000.0;
    check(vuelve >= 15 * 60.0 && vuelve <= 15 * 60.0 + 8.0, "H2 vuelve a abrir a los 15 min + hasta 8 s", vuelve);
    check(max_window_s(open) <= 300.0, "H2 ninguna ventana de 60 min pasa de 300 s", max_window_s(open));
  } else if (s == 'H' && h == '3') {
    // Un pulso a los 2 s (después del primer tick), 70 min quieto, reinicio, y después pide siempre.
    const uint32_t r = 70u * min;
    auto pat = [r](uint32_t el) { return (el == 2000u || el >= r) ? 1 : 0; };
    uint32_t escrito = 1;
    auto mira = [&](uint32_t el) { if (el == r - 100u) escrito = flash_ms; return pat(el); };
    auto open = run(5000u, r + 2u * min, every_s, mira, &refusals, r);
    check(escrito == 0, "H3 al vencer el balde, lo escrito baja a 0 (s)", escrito / 1000.0);
    const double vuelve = primera_apertura(open, r) - r / 1000.0 - 5.0;
    check(vuelve >= 0 && vuelve <= 2.0, "H3 todo vencido: abre antes de 2 s de arrancar", vuelve);
  } else if (s == 'H' && h == '4') {
    co2_tope_hora.state = 120.0f;
    auto open = run(5000u, six_h, every_s, greedy, &refusals);
    const double mx = max_window_s(open);
    check(mx == 120.0, "H4 tope de fabrica 120 s: max en 60 min de 120 s exactos", mx);
  } else if (s == 'H' && h == '5') {
    co2_tope_hora.state = std::numeric_limits<float>::quiet_NaN();
    auto open = run(5000u, 10u * min, every_s, greedy, &refusals);
    check(total_s(open) == 0, "H5 tope no valido (NaN): no abre", total_s(open));
  } else if (s == 'H' && h == '6') {
    g_now = 5000u;
    const bool abrio = valvula_co2.turn_on();
    check(!abrio && !valvula_co2_rele.on, "H6 antes del primer tick no abre", valvula_co2_rele.on);
  } else if (s == 'H' && h == '7') {
    const uint32_t r = 252000u;
    auto open = run(5000u, 120u * min, every_s, greedy, &refusals, r);
    const double vuelve = primera_apertura(open, r) - r / 1000.0;
    check(vuelve >= 900.0 && vuelve <= 908.0, "H7 con consumo previo reabre a los 15 min", vuelve);
    const double saldo = abierta_entre(open, r, r + 60u * min);
    check(saldo > 0 && saldo <= 31.0, "H7 antes de vencer la deuda usa solo el saldo de 30 s", saldo);
    check(max_window_s(open) <= 300.0, "H7 ninguna ventana de 60 min pasa de 300 s", max_window_s(open));
  } else if (s == 'H' && h == '8') {
    flash_hay = true;
    flash_ms = 3600000u;
    auto open = run(5000u, 70u * min, every_s, greedy, &refusals);
    check(abierta_entre(open, 0, 60u * min) == 0, "H8 reserva antigua no se borra al actualizar", total_s(open));
    check(primera_apertura(open, 0) <= 61 * 60.0 + 2.0, "H8 reserva antigua vence y permite abrir", primera_apertura(open, 0));
  } else if (s == 'H' && h == '9') {
    flash_hay = true;
    flash_ms = 0x80000000u | 30000u;
    g_now = UINT32_MAX - 600000u;
    tick();
    g_now += 899000u;
    tick();
    check(!puede_abrir() && (flash_ms & 0x80000000u), "H9 tras 899 s sigue la espera y su marca en flash", co2_reinicio_espera);
    reiniciar();
    g_now += 1000u;
    tick();
    g_now += 899000u;
    tick();
    check(!puede_abrir(), "H9 otro reinicio exige 15 min completos", co2_reinicio_espera);
    g_now += 1000u;
    tick();
    check(puede_abrir() && flash_ms == 30000u, "H9 a los 15 min libera la espera y conserva dosis", flash_ms);
  } else if (s == 'Q') {
    // «CO2 pulso máximo» ajustable: 60 s alarga el pulso y la reserva; fuera de 1-600 s vuelve al de la receta.
    co2_pulso_max.state = 60.0f;
    check(duracion_pulso() == 60000u, "Q pulso de 60 s con el number en 60", duracion_pulso() / 1000.0);
    auto open = run(5000u, 2u * 60u * 60000u, every_s, greedy, &refusals);
    check(max_window_s(open) <= 300.0, "Q con pulso de 60 s ninguna ventana de 60 min pasa del tope", max_window_s(open));
    co2_pulso_max.state = std::numeric_limits<float>::quiet_NaN();
    check(duracion_pulso() <= 30000u, "Q number NaN: pulso de la receta", duracion_pulso() / 1000.0);
    co2_pulso_max.state = 700.0f;
    check(duracion_pulso() <= 30000u, "Q number fuera de rango: pulso de la receta", duracion_pulso() / 1000.0);
  } else {
    std::printf("FAIL escenario desconocido: %s\n", argc > 1 ? argv[1] : "");
    return 1;
  }
  return fails ? 1 : 0;
}
