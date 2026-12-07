#include <cstdint>
#include <functional>

#include "harness.h"
#include "node_light.h"

namespace {
uint32_t now_ms = 0;
#define id(x) (x)

// Solo adaptamos la fachada de CpNode; permiso, envejecimiento y plazo son NodeLight real.
struct Node {
  cp::NodeLight policy{180000u};
  cp::NodeLightAction light_action() { return policy.action(now_ms); }
  bool light_can_start() { return light_action() == cp::NodeLightAction::MASTER; }
  bool light_keep_on(bool actual) { return policy.keep_on(actual, now_ms); }
} cp_nodo;

bool bus_ok = true;
struct Relay {
  bool on = false;
  bool requested = false;
  std::function<bool(bool)> permission;
  void set_lamp_permission(std::function<bool(bool)> callback) { permission = callback; }
  void lamp_write(bool value) {
    if (value && permission) value = permission(on);
    requested = value;  // Un nuevo valor reemplaza el pedido I2C aun con el bus caido.
    if (bus_ok) on = value;
  }
  bool is_on() const { return on; }
  void retry() { lamp_write(requested); }
} salida1_rele, salida2_rele, salida3_rele, salida4_rele;
Relay *relays[] = {&salida1_rele, &salida2_rele, &salida3_rele, &salida4_rele};

void write1(bool state) {
#include "lamparas-write1.inc"
}
void write2(bool state) {
#include "lamparas-write2.inc"
}
void write3(bool state) {
#include "lamparas-write3.inc"
}
void write4(bool state) {
#include "lamparas-write4.inc"
}
using Write = void (*)(bool);
Write writes[] = {write1, write2, write3, write4};
struct Output {
  Write write;
  void turn_off() { write(false); }
} lampara1{write1}, lampara2{write2}, lampara3{write3}, lampara4{write4};

struct Script {
  bool running = false;
  unsigned executions = 0;
  void execute() { running = true; ++executions; }
  void stop() { running = false; }
  bool is_running() const { return running; }
} prender_lamparas;
bool lamparas_prendidas = false;
bool lamparas_guardada = true;
struct Lamps { void turn_off(); } lamparas;
void Lamps::turn_off() {
#include "lamparas-off.inc"
}
void boot() {
#include "lamparas-boot.inc"
}
void lamps_on() {
#include "lamparas-on.inc"
}
void tick() {
#include "lamparas-tick.inc"
}

struct Dimmer {
  bool on = false;
  struct Values {
    const Dimmer *owner;
    bool is_on() const { return owner->on; }
  } remote_values{this};
  uint32_t last_transition = 60000u;
  unsigned calls = 0;
  struct Call {
    Dimmer &owner;
    bool value;
    uint32_t transition = 60000u;
    Call &set_transition_length(uint32_t ms) { transition = ms; return *this; }
    void perform() {
      owner.on = value;
      owner.last_transition = transition;
      ++owner.calls;
    }
  };
  Call turn_on() { return {*this, true}; }
  Call turn_off() { return {*this, false}; }
} luces_dim;
void dim_on() {
#include "potencia-dim-on.inc"
}
void dim_off() {
#include "potencia-dim-off.inc"
}
cp::NodeLightOutput dim_respaldo;
struct RawPwm {
  float level = 0.0f;
  void set_level(float value) { level = value; }
} dim_pwm_raw;
void pwm_write(float state) {
#include "potencia-dim-write.inc"
}
void pwm_tick() {
#include "potencia-dim-tick.inc"
}
#undef id

void reset() {
  now_ms = 0;
  cp_nodo = Node{};
  bus_ok = true;
  for (auto *relay : relays) *relay = Relay{};
  prender_lamparas = Script{};
  lamparas_prendidas = false;
  lamparas_guardada = true;  // Caso de fabrica o intencion ON restaurada del arranque anterior.
  luces_dim.on = false;
  luces_dim.last_transition = 60000u;
  luces_dim.calls = 0;
  dim_respaldo = cp::NodeLightOutput{};
  dim_pwm_raw = RawPwm{};
}
void heartbeat(int32_t deadline_s = 600, bool real = true, int32_t on_in_s = -1, int32_t on_s = -1) {
  cp::Latido hb;
  hb.hay_epoch = real;
  hb.epoch_s = real ? 1790000000 : 0;
  hb.est = !real;
  hb.light_off_in_s = deadline_s;
  hb.light_on_in_s = on_in_s;
  hb.light_on_s = on_s;
  cp_nodo.policy.heartbeat(hb, now_ms);
}
void check_off() {
  for (auto *relay : relays) {
    CHECK(!relay->on);
    CHECK(!relay->requested);
  }
}
}

TEST_CASE("potencia lamparas YAML boot no restaura ON aunque la intencion guardada sea true") {
  reset();
  CHECK(lamparas_guardada);
  boot();
  for (auto *relay : relays) CHECK(static_cast<bool>(relay->permission));
  lamps_on();
  tick();
  check_off();
  CHECK(!prender_lamparas.running);
  CHECK_EQ(prender_lamparas.executions, 0u);
  CHECK(!lamparas_prendidas);
}

TEST_CASE("potencia lamparas YAML rechaza ON sin latido real con hora") {
  for (bool send_without_time : {false, true}) {
    reset();
    lamparas_guardada = false;
    if (send_without_time) heartbeat(600, false);
    lamps_on();
    dim_on();
    for (auto write : writes) write(true);  // Tampoco el write_action permite saltar el permiso.
    check_off();
    CHECK(!lamparas_guardada);
    CHECK_EQ(prender_lamparas.executions, 0u);
    CHECK_EQ(luces_dim.calls, 0u);
  }
}

TEST_CASE("potencia lamparas YAML conserva solo canales ON y cancela escalonado e I2C al perder master") {
  for (unsigned already_on = 0; already_on < 4; ++already_on) {
    reset();
    heartbeat();
    lamps_on();
    CHECK(prender_lamparas.running);
    CHECK(lamparas_guardada);
    writes[already_on](true);
    bus_ok = false;
    for (auto write : writes) write(true);  // Los otros tres quedaron pendientes del bus.
    now_ms = 180000u;
    CHECK(cp_nodo.light_action() == cp::NodeLightAction::CONTINUE);
    tick();
    CHECK(!prender_lamparas.running);
    lamps_on();
    CHECK_EQ(prender_lamparas.executions, 1u);
    for (unsigned i = 0; i < 4; ++i) {
      CHECK_EQ(relays[i]->on, i == already_on);
      CHECK_EQ(relays[i]->requested, i == already_on);
      writes[i](true);  // Una continuacion tardia tampoco arranca los canales que faltaban.
      CHECK_EQ(relays[i]->requested, i == already_on);
    }
    bus_ok = true;
    for (auto *relay : relays) relay->retry();
    for (unsigned i = 0; i < 4; ++i) CHECK_EQ(relays[i]->on, i == already_on);
  }
}

TEST_CASE("potencia lamparas YAML plazo corta todos y recuperacion no enciende sola") {
  reset();
  heartbeat();
  lamps_on();
  for (auto write : writes) write(true);
  lamparas_prendidas = true;
  now_ms = 599999u;
  tick();
  for (auto *relay : relays) CHECK(relay->on);
  now_ms = 600000u;
  tick();
  check_off();
  CHECK(!prender_lamparas.running);
  CHECK(!lamparas_prendidas);
  CHECK(!lamparas_guardada);
  heartbeat();
  tick();
  check_off();
  CHECK(!prender_lamparas.running);
  CHECK_EQ(prender_lamparas.executions, 1u);
  lamps_on();
  CHECK(prender_lamparas.running);  // Hace falta un ON nuevo del master.
}

TEST_CASE("potencia dimmer YAML OFF del respaldo usa transicion cero") {
  reset();
  heartbeat();
  dim_on();
  CHECK(luces_dim.on);
  dim_off();
  CHECK_EQ(luces_dim.last_transition, 60000u);  // OFF con master conserva la rampa.
  dim_on();
  now_ms = 600000u;
  CHECK(cp_nodo.light_action() == cp::NodeLightAction::OFF);
  dim_off();
  CHECK(!luces_dim.on);
  CHECK_EQ(luces_dim.last_transition, 0u);
  heartbeat();
  CHECK(!luces_dim.on);
}

TEST_CASE("potencia lamparas: no genera OFF local y dimmer conserva rampa con master vivo") {
  reset();
  heartbeat(10);
  lamps_on();
  for (auto write : writes) write(true);
  lamparas_prendidas = true;
  dim_on();
  pwm_write(0.5f);
  now_ms = 10000u;
  tick();
  pwm_tick();
  for (auto *relay : relays) CHECK(relay->on);
  CHECK(lamparas_prendidas);  // Ningún OFF espontáneo que el master pueda leer como mantenimiento.
  CHECK_EQ(dim_pwm_raw.level, 0.5f);
  dim_off();  // OFF horario del master: debe conservar su rampa.
  CHECK_EQ(luces_dim.last_transition, 60000u);
  heartbeat(-1);
  lamps_on();  // Un ON manual/atajo sigue permitido mientras el master esté vivo.
  for (auto write : writes) write(true);
  now_ms = 40000u;
  heartbeat(-1);
  tick();
  for (auto *relay : relays) CHECK(relay->on);
}

TEST_CASE("potencia dimmer YAML filtra ON directo y corta rampa fisica aun con intencion OFF") {
  reset();
  heartbeat();
  now_ms = 180000u;
  pwm_write(0.6f);
  CHECK_EQ(dim_pwm_raw.level, 0.0f);  // CONTINUE no puede arrancar un PWM que estaba en cero.

  reset();
  heartbeat();
  pwm_write(0.4f);
  CHECK_EQ(dim_pwm_raw.level, 0.4f);
  now_ms = 180000u;
  pwm_write(0.6f);
  CHECK_EQ(dim_pwm_raw.level, 0.6f);  // El nivel aplicado ya estaba encendido.
  luces_dim.on = false;  // REST dice OFF, pero la rampa aun tiene salida fisica.
  now_ms = 599999u;
  pwm_tick();
  CHECK_EQ(dim_pwm_raw.level, 0.6f);
  now_ms = 600000u;
  pwm_tick();
  CHECK_EQ(dim_pwm_raw.level, 0.0f);
  CHECK_EQ(luces_dim.last_transition, 0u);
  CHECK_EQ(luces_dim.calls, 1u);
  pwm_write(0.8f);  // Un paso de rampa pendiente tampoco puede reencender.
  CHECK_EQ(dim_pwm_raw.level, 0.0f);
}

TEST_CASE("potencia lamparas: CONTINUE publica OFF cuando rechaza un ON directo con PWM en cero") {
  reset();
  heartbeat();
  dim_on();
  pwm_write(0.0f);  // Con master vivo puede ser el comienzo de la rampa de ON.
  pwm_tick();
  CHECK(luces_dim.on);

  reset();
  heartbeat();
  now_ms = 180000u;
  luces_dim.turn_on().perform();  // ON REST directo, sin pasar por el switch interno.
  pwm_write(0.6f);
  CHECK(luces_dim.on);
  CHECK_EQ(dim_pwm_raw.level, 0.0f);
  pwm_tick();
  CHECK(!luces_dim.on);  // El estado publicado debe coincidir con la salida aplicada.
  CHECK_EQ(luces_dim.last_transition, 0u);
  CHECK(cp_nodo.light_action() == cp::NodeLightAction::CONTINUE);

  reset();
  heartbeat();
  dim_on();
  pwm_write(0.4f);
  now_ms = 180000u;
  pwm_tick();
  CHECK(luces_dim.on);  // CONTINUE conserva un PWM que sí estaba prendido.
  CHECK_EQ(dim_pwm_raw.level, 0.4f);
}

TEST_CASE("potencia horario contado YAML: sin master prende la escalera, después el dimmer, y apaga al final") {
  reset();
  boot();
  heartbeat(-1, true, 3600, 7200);  // apagada, prende en 1 h y dura 2 h
  now_ms = 180000u;
  tick();
  pwm_tick();
  check_off();
  CHECK_EQ(prender_lamparas.executions, 0u);
  now_ms = 3600000u;
  CHECK(cp_nodo.light_action() == cp::NodeLightAction::ON);
  tick();
  CHECK(prender_lamparas.running);
  CHECK_EQ(prender_lamparas.executions, 1u);
  tick();  // Una sola escalera: no la reinicia cada segundo.
  CHECK_EQ(prender_lamparas.executions, 1u);
  pwm_tick();
  CHECK(!luces_dim.on);  // El dimmer espera a que las lámparas terminen de prender.
  for (auto write : writes) write(true);  // La escalera llega al final.
  prender_lamparas.running = false;
  lamparas_prendidas = true;
  for (auto *relay : relays) CHECK(relay->on);
  pwm_tick();
  CHECK(luces_dim.on);
  CHECK_EQ(luces_dim.last_transition, 60000u);  // Con la rampa, no de golpe.
  pwm_write(0.5f);
  CHECK_EQ(dim_pwm_raw.level, 0.5f);
  now_ms = 3600000u + 7200000u;
  tick();
  pwm_tick();
  check_off();
  CHECK(!luces_dim.on);
  CHECK_EQ(dim_pwm_raw.level, 0.0f);
}

// Oraculo: lambdas + acciones simples de OFF extraidas del YAML y NodeLight real. Script, relay y
// light son adaptadores minimos: no prueban scheduler ESPHome, CpRelay real, fallos fisicos ni pin/DIM.
