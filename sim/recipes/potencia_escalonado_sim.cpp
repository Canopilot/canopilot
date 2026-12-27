// Escalonado de lámparas de la potencia (ESP32 WROOM + módulos de relés). Del yaml se extraen TAL CUAL el script
// `prender_lamparas`, el `turn_off_action` del switch "Lámparas" y el `on_boot` (pasos en lambda_steps_*.inc, con
// `mode:` derivado); corren en un intérprete mínimo de scripts de ESPHome: modo single/restart, delay, script.stop.
// Usa cp_relay real con GPIO y preferencias simulados; no simula ESPHome entero ni contactos mecánicos.
//
// Casos, en términos de G (la espera de fábrica) y M (el máximo), que la sim LEE del yaml.
// Escalonar sí de fábrica.
//  E0 la espera de fábrica cae dentro del rango min-max del number.
//  E1 tras latido real y ON explicito: lampara1..4 prenden a 0 / G / 2G / 3G.
//  E2 espera 0,5 s: 0 / 500 / 1000 / 1500 ms. Espera máxima M: 0 / M / 2M / 3M.
//  E3 Escalonar apagado: las cuatro en el mismo instante (0 ms), y "Lámparas" ya prendida.
//     Ojo: `delay: 0` de ESPHome igual pasa por el scheduler
//     (DelayAction → set_timer_common_), así que cada lámpara espera UNA pasada del loop. Vale: las cuatro dentro de
//     100 ms, en orden, sin esperar G. No cambia nada de seguridad.
//  E4 espera inválida (NaN, inf, 0, -1, bajo el mínimo, sobre el máximo): cae a la de fábrica G; un dato malo no
//     prende las cuatro juntas.
//  E5 OFF de mantenimiento a G+5 s (L1 y L2 prendidas): las cuatro apagadas ya, y L3 y L4 no vuelven nunca.
//  E6 ON repetido a 1 s con la escalera corriendo no la reinicia ni la estira (mode: single): L2 sigue a G.
//  E7 ON después de un OFF reinicia la escalera desde la primera lámpara.
//  E8 cambiar la espera a mitad de la escalera NO la afecta (se lee una vez, al arrancar el script): G → 0,5 s a 1 s:
//     L2 sigue a G, L3 a 2G y L4 a 3G; la escalera siguiente ya usa 0,5 s.
//  E9 millis() cerca del wrap: la escalera se mantiene (0 / G / 2G / 3G) al cruzar 2^32.
//  E10 OFF sobrevive al reinicio: con "Lámparas" apagada, un reinicio y el on_boot no
//     prenden ninguna lámpara en 5 G.
//  E11 reinicio con intencion ON: queda apagada hasta latido real y un nuevo ON explicito.
//  E14 sin master (CONTINUE): conserva lo prendido, cancela lo pendiente y no convierte en ON un OFF sin confirmar.
//  E15 sin master y en horario, OFF a mano con el OFF de L2 sin confirmar: L2 no vuelve a pedirse y las cuatro quedan
//     apagadas, y ningún output las prende; un ON a mano rehace la escalera.
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include "components/cp_relay/cp_relay.h"
#include "components/cp_core/node_light.h"

static uint32_t &now_ms = esphome::fake_ms;  // el mismo reloj que cp_relay
[[maybe_unused]] static uint32_t millis() { return now_ms; }
#define id(x) (x)

static struct {
  cp::NodeLight policy{180000u};
  cp::NodeLightAction light_action() { return policy.action(now_ms); }
  bool light_can_start() { return light_action() == cp::NodeLightAction::MASTER; }
  bool light_keep_on(bool actual) { return policy.keep_on(actual, now_ms); }
  cp::NodeLightAction lamp_action() { return policy.lamp_action(now_ms); }
  bool lamp_keep_on(bool actual) { return policy.lamp_keep_on(actual, now_ms); }
  void lamp_hand_off() { policy.lamp_hand_off(now_ms); }
  bool lamp_hand_on() { return policy.lamp_hand_on(now_ms); }
  template<class F> void set_confirmed(F) {}
} cp_nodo;
static bool master_online = false;
static void heartbeat() {
  cp::Latido hb;
  hb.hay_epoch = true; hb.epoch_s = 1790000000; hb.est = false; hb.light_off_in_s = 600;
  cp_nodo.policy.heartbeat(hb, now_ms);
  master_online = true;
}

static bool lamparas_prendidas = false;
static uint32_t espera_lamparas_ms = 0;
static struct { bool state = true; } escalonar_lamparas;
static struct { float state = 0.0f; } espera_entre_lamparas;
static bool lamparas_guardada = true;  // global restore_value: intención de "Lámparas"; initial true (primera vez)
#include "lambda_flags.inc"

struct Out {
  struct Pin : esphome::GPIOPin {
    void setup() override {}
    void digital_write(bool) override {}
  } pin;
  esphome::cp_relay::Relay relay;
  bool fail = false;
  bool on = false;
  uint32_t on_ms = 0;  // cuándo prendió (relativo al inicio de la corrida)
  int ons = 0;
  void setup(unsigned channel) {
    relay.set_channel(channel);
    relay.set_pin(&pin);
    relay.set_lamp_capable(true);
    relay.set_writer([this](bool) { return !fail; });
    relay.setup();
  }
  void sync() {
    const bool next = relay.is_on();
    if (next && !on) { on_ms = now_ms; ++ons; }
    on = next;
  }
  void turn_on() { relay.lamp_write(true); sync(); }
  void turn_off() { relay.lamp_write(false); sync(); }
  void tick() { relay.loop(); sync(); }
  void conservar() { relay.lamp_write(relay.is_on()); sync(); }  // CONTINUE en el interval de cp-lamparas.yaml
  bool lamp_ready() const { return relay.lamp_ready(); }
};
static Out lampara1, lampara2, lampara3, lampara4;

struct Step {
  void (*act)();
  uint32_t (*delay)();
  bool (*until)() = nullptr;
};
// Un script de ESPHome: pasos en orden; un delay detiene el cursor hasta cumplirse.
struct Script {
  const Step *steps = nullptr;
  size_t n = 0;
  size_t pc = 0;
  bool running = false, waiting = false;
  uint32_t wake = 0;
  bool single = true;
  void run() {
    while (running && !waiting && pc < n) {
      const Step &s = steps[pc++];
      if (s.until) { if (!s.until()) { --pc; return; } }
      else if (s.delay) { wake = now_ms + s.delay(); waiting = true; }
      else s.act();
    }
    if (!waiting && pc >= n) running = false;
  }
  void execute() {
    if (running && single) return;
    running = true; waiting = false; pc = 0;
    run();
  }
  void stop() { running = false; waiting = false; }
  void tick() {
    if (running && waiting && static_cast<int32_t>(now_ms - wake) >= 0) { waiting = false; run(); }
    else if (running && !waiting) run();
  }
};
static Script prender_lamparas;
static void switch_off();
static struct { void turn_off() { switch_off(); } } lamparas;

static const Step steps_prender[] = {
#include "steps_prender.inc"
};
static const Step steps_off[] = {
#include "steps_off.inc"
};
static const Step steps_boot[] = {
#include "steps_boot.inc"
};
static const Step steps_on[] = {
#include "steps_on.inc"
};
static void run_sync(const Step *steps, size_t n) {  // acciones de un trigger: sin delay
  for (size_t i = 0; i < n; ++i) steps[i].act();
}
static void boot() { run_sync(steps_boot, sizeof steps_boot / sizeof *steps_boot); }
static void switch_on() { run_sync(steps_on, sizeof steps_on / sizeof *steps_on); }  // turn_on_action de "Lámparas" (steps_on.inc)
static void switch_off() { run_sync(steps_off, sizeof steps_off / sizeof *steps_off); }
static void start_master() { boot(); heartbeat(); switch_on(); }

static void init(bool escalonar = true, float espera = static_cast<float>(gap_factory_s), uint32_t t0 = 0) {
  now_ms = t0;
  cp_nodo.policy = cp::NodeLight{180000u};
  master_online = false;
  lampara1 = lampara2 = lampara3 = lampara4 = Out{};
  esphome::flash.clear();
  esphome::cp_relay::port_loaded = false;
  esphome::cp_relay::selected_port = 7;
  esphome::cp_relay::relays.fill(nullptr);
  lampara1.setup(lamp_channels[0]); lampara2.setup(lamp_channels[1]);
  lampara3.setup(lamp_channels[2]); lampara4.setup(lamp_channels[3]);
  lamparas_prendidas = false;
  lamparas_guardada = true;  // Intencion guardada no habilita un ON en este arranque.
  espera_lamparas_ms = static_cast<uint32_t>(gap_factory_s * 1000.0);
  escalonar_lamparas.state = escalonar;
  espera_entre_lamparas.state = espera;
  prender_lamparas = Script{};
  prender_lamparas.steps = steps_prender;
  prender_lamparas.n = sizeof steps_prender / sizeof *steps_prender;
  prender_lamparas.single = prender_single;
}
// Reinicio: salidas y script arrancan como en frío; lo restaurado (intención de "Lámparas", escalonar, espera) sobrevive.
static void reboot(uint32_t t0) {
  const bool guardada = lamparas_guardada;
  init(escalonar_lamparas.state, espera_entre_lamparas.state, t0);
  lamparas_guardada = guardada;
}
static void advance(uint32_t ms) {
  for (uint32_t i = 0; i < ms; ++i) {
    ++now_ms;
    if (master_online && now_ms % 1000u == 0) heartbeat();
    lampara1.tick(); lampara2.tick(); lampara3.tick(); lampara4.tick();
    prender_lamparas.tick();
  }
}
static int checks = 0, fails = 0;
static void check(bool ok, const char *name) {
  ++checks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", name);
  if (!ok) ++fails;
}
static bool prendidas(bool a, bool b, bool c, bool d) {
  return lampara1.on == a && lampara2.on == b && lampara3.on == c && lampara4.on == d;
}
// Instantes de prendido, relativos a t0, de las cuatro; -1 si no prendió.
static bool times(uint32_t t0, int64_t a, int64_t b, int64_t c, int64_t d) {
  auto rel = [t0](const Out &o) -> int64_t { return o.ons ? static_cast<int64_t>(static_cast<uint32_t>(o.on_ms - t0)) : -1; };
  return rel(lampara1) == a && rel(lampara2) == b && rel(lampara3) == c && rel(lampara4) == d;
}

int main() {
  const uint32_t G = static_cast<uint32_t>(gap_factory_s * 1000.0 + 0.5);  // espera de fábrica, ms
  const uint32_t M = static_cast<uint32_t>(gap_max_s * 1000.0 + 0.5);      // espera máxima, ms
  check(gap_factory_s >= gap_min_s && gap_factory_s <= gap_max_s, "E0 la espera de fábrica está dentro del rango del number");
  init();
  boot();
  advance(5 * G);
  check(prendidas(false, false, false, false) && !prender_lamparas.running,
        "E0 boot con intencion true queda apagado");
  switch_on();
  check(prendidas(false, false, false, false) && !prender_lamparas.running,
        "E0 ON sin latido real no arranca");
  heartbeat();
  check(prendidas(false, false, false, false), "E0 latido solo no arranca");
  // E1
  init();
  start_master();
  check(prendidas(true, false, false, false) && !lamparas_prendidas, "E1 ON explicito: sólo L1 a 0 ms");
  advance(G - 1);
  check(prendidas(true, false, false, false), "E1 un ms antes de la espera todavía sólo L1");
  advance(1);
  check(prendidas(true, true, false, false), "E1 L2 a la espera de fábrica");
  advance(G);
  check(prendidas(true, true, true, false) && !lamparas_prendidas, "E1 L3 a 2 esperas, 'Lámparas' todavía no");
  advance(G);
  check(prendidas(true, true, true, true) && lamparas_prendidas, "E1 L4 a 3 esperas y 'Lámparas' prendida");
  check(times(0, 0, G, 2 * G, 3 * G), "E1 instantes 0/G/2G/3G");

  // E2
  init(true, 0.5f); start_master(); advance(10000);
  check(times(0, 0, 500, 1000, 1500), "E2 espera 0,5 s: 0/500/1000/1500");
  init(true, static_cast<float>(gap_max_s)); start_master(); advance(4 * M);
  check(times(0, 0, M, 2 * M, 3 * M), "E2 espera máxima: 0/M/2M/3M");

  // E3
  init(false); start_master();
  advance(100);
  check(prendidas(true, true, true, true) && lamparas_prendidas, "E3 sin escalonar: las cuatro prendidas a 100 ms");
  check(lampara1.on_ms <= lampara2.on_ms && lampara2.on_ms <= lampara3.on_ms && lampara3.on_ms <= lampara4.on_ms &&
            lampara4.on_ms < 100,
        "E3 en orden y sin esperar la espera");

  // E4
  for (float invalida : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 0.0f, -1.0f,
                         static_cast<float>(gap_min_s) - 0.1f, static_cast<float>(gap_max_s) + 1.0f}) {
    init(true, invalida); start_master(); advance(4 * G);
    check(times(0, 0, G, 2 * G, 3 * G), "E4 espera inválida cae a la de fábrica");
  }

  // E5
  init(); start_master(); advance(G + std::min<uint32_t>(5000, G / 2));
  check(prendidas(true, true, false, false), "E5 entre G y 2G: L1 y L2");
  switch_off();
  check(prendidas(false, false, false, false) && !lamparas_prendidas, "E5 OFF apaga las cuatro juntas");
  advance(5 * G);
  check(prendidas(false, false, false, false) && !lamparas_prendidas, "E5 L3 y L4 no vuelven nunca");

  // E6
  init(); start_master(); advance(1000);
  switch_on();
  advance(G - 1000);
  check(lampara2.on && times(0, 0, G, -1, -1), "E6 ON repetido no reinicia: L2 sigue a la espera de fábrica");
  advance(3 * G);
  check(times(0, 0, G, 2 * G, 3 * G), "E6 y la escalera termina en 0/G/2G/3G");

  // E7
  init(); start_master(); advance(4 * G);
  switch_off();
  advance(5000);
  const uint32_t t_on = now_ms;
  lampara1.ons = lampara2.ons = lampara3.ons = lampara4.ons = 0;
  switch_on();
  check(prendidas(true, false, false, false), "E7 ON tras OFF: arranca por L1");
  advance(4 * G);
  check(times(t_on, 0, G, 2 * G, 3 * G) && lamparas_prendidas, "E7 y repite la escalera 0/G/2G/3G");

  // E8
  init(); start_master(); advance(1000);
  espera_entre_lamparas.state = 0.5f;
  advance(4 * G);
  check(times(0, 0, G, 2 * G, 3 * G), "E8 cambiar la espera a mitad de escalera no la afecta");
  switch_off();
  lampara1.ons = lampara2.ons = lampara3.ons = lampara4.ons = 0;
  const uint32_t t_8 = now_ms;
  switch_on(); advance(5000);
  check(times(t_8, 0, 500, 1000, 1500), "E8 la escalera siguiente usa 0,5 s");

  // E9
  init(true, static_cast<float>(gap_factory_s), UINT32_MAX - 2999u);
  start_master(); advance(4 * G);
  check(times(UINT32_MAX - 2999u, 0, G, 2 * G, 3 * G), "E9 la escalera cruza el wrap de millis()");

  // E10: OFF sobrevive al reinicio.
  init(); start_master(); advance(4 * G);
  switch_off();
  advance(5000);
  reboot(now_ms);
  boot();
  advance(5 * G);
  check(prendidas(false, false, false, false) && !lamparas_prendidas, "E10 OFF sobrevive al reinicio: ninguna lámpara prende");

  // E11: ON guardado no restaura luz; necesita latido y ON nuevos.
  init(); start_master(); advance(4 * G);
  advance(5000);
  reboot(now_ms);
  boot();
  advance(4 * G);
  check(prendidas(false, false, false, false) && !lamparas_prendidas,
        "E11 reinicio pierde ON aunque la intencion estaba guardada");
  heartbeat();
  advance(G);
  check(prendidas(false, false, false, false), "E11 latido tras reinicio no arranca solo");
  const uint32_t t_11 = now_ms;
  switch_on();
  advance(4 * G);
  check(times(t_11, 0, G, 2 * G, 3 * G) && lamparas_prendidas,
        "E11 ON explicito tras latido repite escalera 0/G/2G/3G");

  // E12: tras un fallo I2C, la espera arranca desde el encendido confirmado.
  init(); lampara1.fail = true; start_master(); advance(4 * G);
  check(prendidas(false, false, false, false), "E12 fallo ON frena toda la escalera");
  lampara1.fail = false;
  for (const uint32_t t_12 = now_ms; !lampara1.on && now_ms - t_12 < 1000;) advance(1);
  check(prendidas(true, false, false, false), "E12 reintento ON en el loop, dentro del segundo");
  advance(G - 1);
  check(!lampara2.on, "E12 no junta arranques al recuperar I2C");
  advance(1);
  check(lampara2.on && lampara2.on_ms - lampara1.on_ms == G, "E12 espera completa tras recuperar");
  lampara1.fail = true; switch_off();
  check(lampara1.on && !lamparas_prendidas, "E12 OFF fallido queda pendiente");
  lampara1.fail = false; advance(1000);
  check(prendidas(false, false, false, false), "E12 OFF reintenta aun con script cancelado");

  // E13: el Relay real revalida el permiso en loop, aun sin ejecutar el interval del YAML.
  init(); start_master(); lampara2.fail = true; advance(G);
  check(prendidas(true, false, false, false), "E13 L2 tiene ON pendiente de I2C");
  master_online = false;
  advance(180000u);
  lampara2.fail = false;
  advance(1000);
  check(prendidas(true, false, false, false) && lampara2.ons == 0,
        "E13 recuperar I2C en respaldo no ejecuta el ON pendiente antes del tick YAML");
  advance(600000u);
  check(prendidas(false, false, false, false), "E13 Relay.loop corta por plazo sin tick YAML");

  // E14: L1 y L2 prendidas, L3 con el ON pendiente de I2C; se va el master y el OFF de L2 no se confirma.
  for (const bool por_output : {false, true}) {
    init(); start_master(); lampara3.fail = true; advance(2 * G);
    master_online = false;
    advance(180000u);
    prender_lamparas.stop();
    auto conservar = [] { for (Out *o : {&lampara1, &lampara2, &lampara3, &lampara4}) o->conservar(); };
    conservar();
    lampara3.fail = false;
    advance(1000);
    check(cp_nodo.light_action() == cp::NodeLightAction::CONTINUE && prendidas(true, true, false, false),
          "E14 sin master conserva lo prendido y cancela lo pendiente");
    lampara2.fail = true; switch_off();
    check(prendidas(false, true, false, false), "E14 el OFF de L2 queda sin confirmar");
    // El write_action de los outputs sólo agrega otra condición al ON: si acá no prende, ahí tampoco.
    if (por_output) lampara2.turn_on(); else conservar();
    lampara2.fail = false;
    advance(1000);
    check(prendidas(false, false, false, false),
          por_output ? "E14 un output tardio no convierte en ON el OFF sin confirmar"
                     : "E14 conservar no convierte en ON el OFF sin confirmar");
  }
  init(); start_master(); advance(4 * G);
  lampara2.fail = true; switch_off(); switch_on(); advance(2 * G);
  lampara2.fail = false; advance(4 * G);
  check(prendidas(true, true, true, true), "E14 con master, un ON posterior al OFF sin confirmar prende");

  // E15: el último latido fue de noche; prende a los 200 s, por 1 h. La escalera la lanza el interval de la receta.
  init(); boot();
  cp::Latido noche;
  noche.hay_epoch = true; noche.epoch_s = 1790000000; noche.est = false;
  noche.light_on_in_s = 200; noche.light_on_s = 3600;
  cp_nodo.policy.heartbeat(noche, now_ms);
  advance(190000u);
  check(cp_nodo.lamp_action() == cp::NodeLightAction::OFF, "E15 sin master y de noche, OFF");
  advance(10000u);
  check(cp_nodo.lamp_action() == cp::NodeLightAction::ON, "E15 el horario contado prende");
  prender_lamparas.execute(); advance(3 * G + 1000);
  check(prendidas(true, true, true, true), "E15 escalera completa sin master");
  lampara2.fail = true; switch_off();
  check(prendidas(false, true, false, false) && cp_nodo.light_action() == cp::NodeLightAction::ON &&
        cp_nodo.lamp_action() == cp::NodeLightAction::OFF, "E15 OFF a mano: las lámparas quedan OFF en pleno horario");
  lampara1.turn_on(); lampara2.turn_on();
  lampara2.fail = false;
  advance(60000u);
  check(prendidas(false, false, false, false), "E15 nada las vuelve a prender, tampoco el OFF sin confirmar");
  switch_on(); advance(3 * G + 1000);
  check(prendidas(true, true, true, true) && lamparas_prendidas, "E15 un ON a mano rehace la escalera");

  std::printf("potencia escalonado: %d/%d\n", checks - fails, checks);
  return fails ? 1 : 0;
}
