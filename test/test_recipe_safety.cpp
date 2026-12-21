#include <cmath>
#include <cstdint>
#include "harness.h"

namespace {
uint32_t node_now = 0;
uint32_t millis() { return node_now; }
#define id(x) (x)
// Ajustes del nodo (number de ESPHome): las lambdas leen id(x).state. Fixture de tope de zona: 60 s.
struct Num { float state; };
Num zona_max_s{60.0f}, zona_min_abierta{30.0f}, bomba_max{600.0f}, bomba_descanso{1440.0f};
bool zona_pedida[6] = {};
bool zona_abierta[6] = {};
bool zona_bloqueada[6] = {};
bool zona_cierre_pendiente[6] = {};
bool zona_sin_confirmar[6] = {};
uint32_t zona_desde_ms[6] = {};
std::vector<int> off_order;
struct Relay {
  int index;
  bool on = false;
  bool falla = false;   // la escritura no se confirma (bus I2C caído) y el relé queda como estaba
  bool cambia = false;  // con falla: no se confirma, pero el relé cambió igual (se perdió la respuesta)
  void turn_on() { on = true; }
  void turn_off() { off_order.push_back(index); on = false; }
};
// La escritura de la placa (escritura y escritura_bomba): extract-recipes.sh la reemplaza por ésta.
bool rele_escribir(Relay &r, bool energized) {
  if (r.falla) {
    if (r.cambia) r.on = energized;
    return false;
  }
  if (energized) r.turn_on();
  else r.turn_off();
  return true;
}
Relay zona1_rele{1}, zona2_rele{2}, zona3_rele{3}, zona4_rele{4}, zona5_rele{5}, zona6_rele{6}, bomba_rele{0};
Relay *zones[] = {&zona1_rele, &zona2_rele, &zona3_rele, &zona4_rele, &zona5_rele, &zona6_rele};
bool bomba_prendida = false;
struct Pump {
  void turn_on();
  void turn_off();
} bomba;
using Action = void (*)();
// Default real de fábrica: zona max abierta = 0 (las zonas no abren).
void default_cap(Action on) {
  zona_max_s.state = 0.0f;
  on();
  zona_max_s.state = 60.0f;
}
uint32_t bomba_desde_ms = 0, bomba_tope_ms = 0;
bool bomba_en_tope = false;
bool bomba_arranque_pendiente = false;
bool bomba_apagado_pendiente = false;
// Traba del tanque de solución (flotante CORTE seco): la escribe la lambda de los flotantes.
bool sol_traba = false;
Num bomba_demora{0.0f}; // Casos existentes sin demora; los casos nuevos usan los 10 s de fábrica.
#define ESP_LOGW(...) ((void)0)
void mi_pump_on() {
#include "riego-pump.inc"
}
void mi_pump_alone() {
#include "riego-pump-alone.inc"
}
void mi_on1() {
#include "riego-on1.inc"
}
void mi_off1() {
#include "riego-off1.inc"
}
void mi_default1() { default_cap(mi_on1); }
void mi_tick1() {
#include "riego-tick1.inc"
}
void mi_on2() {
#include "riego-on2.inc"
}
void mi_off2() {
#include "riego-off2.inc"
}
void mi_default2() { default_cap(mi_on2); }
void mi_tick2() {
#include "riego-tick2.inc"
}
void mi_on3() {
#include "riego-on3.inc"
}
void mi_off3() {
#include "riego-off3.inc"
}
void mi_default3() { default_cap(mi_on3); }
void mi_tick3() {
#include "riego-tick3.inc"
}
void mi_on4() {
#include "riego-on4.inc"
}
void mi_off4() {
#include "riego-off4.inc"
}
void mi_default4() { default_cap(mi_on4); }
void mi_tick4() {
#include "riego-tick4.inc"
}
void mi_on5() {
#include "riego-on5.inc"
}
void mi_off5() {
#include "riego-off5.inc"
}
void mi_default5() { default_cap(mi_on5); }
void mi_tick5() {
#include "riego-tick5.inc"
}
void mi_on6() {
#include "riego-on6.inc"
}
void mi_off6() {
#include "riego-off6.inc"
}
void mi_default6() { default_cap(mi_on6); }
void mi_tick6() {
#include "riego-tick6.inc"
}
void mi_pump_tick() {
#include "riego-tick.inc"
}
// Mismo orden que el nodo: los intervalos de cada zona (paquetes) corren antes que el de la bomba.
void mi_tick() {
  mi_tick1(); mi_tick2(); mi_tick3(); mi_tick4(); mi_tick5(); mi_tick6();
  mi_pump_tick();
}
void mi_long_tick() {
  zona_max_s.state = 700.0f; // Fixture de zona de 700 s; la bomba conserva su default de 600 s.
  mi_tick();
  zona_max_s.state = 60.0f;
}
[[maybe_unused]] void Pump::turn_on() {
  mi_pump_on();
}
void Pump::turn_off() {
#include "riego-pump-off.inc"
}
bool figura_bomba() {
#include "riego-pump-state.inc"
}
bool figura_zona1() {
#include "riego-state1.inc"
}
#undef ESP_LOGW
#undef id

struct Recipe {
  unsigned zone_count;
  Action on[6], off[6], defaults[6];
  Action pump_on, pump_alone, tick;
};
const Recipe mi_recipe{6, {mi_on1, mi_on2, mi_on3, mi_on4, mi_on5, mi_on6},
  {mi_off1, mi_off2, mi_off3, mi_off4, mi_off5, mi_off6},
  {mi_default1, mi_default2, mi_default3, mi_default4, mi_default5, mi_default6}, mi_pump_on, mi_pump_alone, mi_tick};

void reset() {
  node_now = 0;
  zona_max_s.state = 60.0f;
  zona_min_abierta.state = 30.0f;
  bomba_max.state = 600.0f;
  bomba_descanso.state = 1440.0f;
  bomba_rele.on = bomba_rele.falla = bomba_rele.cambia = bomba_prendida = false;
  for (unsigned i = 0; i < 6; ++i) {
    zones[i]->on = zones[i]->falla = zones[i]->cambia = zona_pedida[i] = zona_abierta[i] = zona_bloqueada[i] = false;
    zona_cierre_pendiente[i] = zona_sin_confirmar[i] = false;
    zona_desde_ms[i] = 0;
  }
  bomba_en_tope = false;
  bomba_desde_ms = bomba_tope_ms = 0;
  bomba_arranque_pendiente = bomba_apagado_pendiente = false;
  sol_traba = false;
  bomba_demora.state = 0.0f;
  off_order.clear();
}
void check_pump_off_first(unsigned zone) {
  CHECK(off_order.size() >= 2);
  if (off_order.size() >= 2) {
    CHECK_EQ(off_order.front(), 0);
    CHECK_EQ(off_order.back(), static_cast<int>(zone + 1));
  }
  CHECK(!bomba_rele.on);
  CHECK(!bomba_prendida);
}
void check_recipe(const Recipe &recipe) {
  // Mismos casos para cada zona de ambas recetas. Fixture de tope: 60 s.
  for (unsigned i = 0; i < recipe.zone_count; ++i) {
    reset();
    recipe.off[i]();
    recipe.pump_on();
    CHECK(!bomba_rele.on);
    recipe.on[i]();
    CHECK(zones[i]->on);
    CHECK(zona_abierta[i]);
    recipe.pump_on();
    CHECK(bomba_rele.on);
    CHECK(bomba_prendida);
    node_now = 59999;
    recipe.on[i](); // ON repetido no estira el tope.
    recipe.tick();
    CHECK(zones[i]->on);
    CHECK_EQ(zona_desde_ms[i], 0U);
    node_now = 60000;
    off_order.clear();
    recipe.tick();
    CHECK(!zones[i]->on);
    CHECK(!zona_abierta[i]);
    CHECK(zona_bloqueada[i]);
    check_pump_off_first(i);
    recipe.on[i]();
    CHECK(!zones[i]->on); // Bloqueada hasta OFF explícito.
    recipe.pump_on();
    CHECK(!bomba_rele.on);
    recipe.off[i]();
    CHECK(!zona_bloqueada[i]);
    recipe.on[i]();
    CHECK(zones[i]->on);
    node_now = 120000;
    recipe.tick();
    CHECK(!zones[i]->on);
    recipe.off[i]();
    recipe.defaults[i]();
    CHECK(!zones[i]->on); // Default real zona_max_s = 0.
    recipe.pump_on();
    CHECK(!bomba_rele.on);
    node_now = 0xFFFFFFFFU - 5000U;
    recipe.on[i]();
    recipe.pump_on();
    CHECK(zones[i]->on);
    node_now += 59999U;
    recipe.tick();
    CHECK(zones[i]->on);
    node_now += 1U;
    off_order.clear();
    recipe.tick();
    CHECK(!zones[i]->on);
    check_pump_off_first(i);

    // OFF normal después del mínimo existente: bomba antes que válvula.
    reset();
    recipe.on[i]();
    recipe.pump_on();
    node_now = 30000;
    off_order.clear();
    recipe.off[i]();
    CHECK(!zones[i]->on);
    CHECK(!zona_abierta[i]);
    check_pump_off_first(i);
  }

  // Varios relojes independientes: cortar una zona siempre apaga la bomba.
  reset();
  recipe.on[0]();
  node_now = 1000;
  recipe.on[1]();
  recipe.pump_on();
  node_now = 60000;
  recipe.tick();
  CHECK(!zones[0]->on);
  CHECK(zones[1]->on);
  CHECK(!bomba_rele.on);
  recipe.pump_on(); // La otra zona todavía da permiso.
  CHECK(bomba_rele.on);
  node_now = 61000;
  recipe.tick();
  CHECK(!zones[1]->on);
  CHECK(!bomba_rele.on);

  reset();
  recipe.pump_alone(); // Variante explícita sin válvulas.
  CHECK(bomba_rele.on);
  CHECK(bomba_prendida);
}
}

TEST_CASE("control seguridad riego espera apertura antes de arrancar bomba") {
  for (unsigned zone = 0; zone < 2; ++zone) {
    for (uint32_t t0 : {0u, 0xFFFFFFFFu - 5000u}) {
      reset();
      bomba_demora.state = 10.0f;
      node_now = t0;
      mi_recipe.on[zone]();
      mi_pump_on();
      CHECK(!bomba_rele.on);
      node_now = t0 + 9999u;
      mi_tick();
      CHECK(!bomba_rele.on);
      node_now = t0 + 10000u;
      mi_tick();
      CHECK(bomba_rele.on);
      CHECK_EQ(bomba_desde_ms, node_now);
    }
  }
}

TEST_CASE("control seguridad riego OFF cancela arranque pendiente") {
  reset();
  bomba_demora.state = 10.0f;
  mi_on1();
  mi_pump_on();
  node_now = 1000u;
  mi_off1();
  node_now = 10000u;
  mi_tick();
  CHECK(!bomba_rele.on);
  CHECK(!bomba_arranque_pendiente);
}

TEST_CASE("control seguridad riego no arranca la bomba con el tanque de solución vacío") {
  for (bool traba : {false, true}) {
    reset();
    bomba_demora.state = 0.0f;
    sol_traba = traba;
    mi_on1();
    mi_pump_on();
    node_now = 1000u;
    mi_tick();
    CHECK_EQ(bomba_rele.on, !traba);
    CHECK(!bomba_arranque_pendiente);
  }
}

TEST_CASE("control seguridad riego corta la bomba al entrar la traba del tanque de solución") {
  reset();
  bomba_demora.state = 0.0f;
  mi_on1();
  mi_pump_on();
  node_now = 1000u;
  mi_tick();
  CHECK(bomba_rele.on);
  sol_traba = true;
  mi_tick();
  CHECK(!bomba_rele.on);
}

// Escritura sin confirmar (expansor por I2C): el estado real no cambia; un apagado se reintenta cada segundo y un
// prendido queda apagado.
TEST_CASE("control seguridad riego un cierre de zona sin confirmar se reintenta cada segundo") {
  for (unsigned i = 0; i < mi_recipe.zone_count; ++i) {
    reset();
    mi_recipe.on[i]();
    CHECK(zones[i]->on);
    zones[i]->falla = true;
    node_now = 30000u;  // cumplido el mínimo abierta
    mi_recipe.off[i]();
    CHECK(zona_abierta[i]);
    CHECK(zones[i]->on);
    node_now = 31000u;
    mi_tick();
    CHECK(zona_abierta[i]);
    zones[i]->falla = false;
    node_now = 32000u;
    mi_tick();
    CHECK(!zona_abierta[i]);
    CHECK(!zones[i]->on);
  }
}

// Un expansor que arranca en caliente conserva los relés: una zona energizada que el firmware da por cerrada se
// cierra en cuanto el bus confirma, sin que nadie la pida.
TEST_CASE("control seguridad riego al arrancar un relé de zona energizado se cierra al confirmar") {
  for (unsigned i = 0; i < mi_recipe.zone_count; ++i) {
    reset();
    zones[i]->on = true;
    zona_cierre_pendiente[i] = true;
    zones[i]->falla = true;
    node_now = 1000u;
    mi_tick();
    CHECK(zones[i]->on);
    CHECK(zona_cierre_pendiente[i]);
    zones[i]->falla = false;
    node_now = 2000u;
    mi_tick();
    CHECK(!zones[i]->on);
    CHECK(!zona_cierre_pendiente[i]);
    CHECK(!zona_abierta[i]);
  }
}

TEST_CASE("control seguridad riego una apertura de zona sin confirmar deja un cierre pendiente") {
  for (unsigned i = 0; i < mi_recipe.zone_count; ++i) {
    reset();
    zones[i]->falla = true;
    mi_recipe.on[i]();
    CHECK(!zona_abierta[i]);
    CHECK(zona_cierre_pendiente[i]);
    zones[i]->falla = false;
    node_now = 1000u;
    mi_tick();
    CHECK(!zona_cierre_pendiente[i]);
    CHECK(!zones[i]->on);
  }
}

TEST_CASE("control seguridad riego un tope de zona sin confirmar queda bloqueado y se reintenta") {
  reset();
  mi_on1();
  zona1_rele.falla = true;
  node_now = 60000u;  // tope de zona del fixture
  mi_tick();
  CHECK(zona_bloqueada[0]);
  CHECK(zona_abierta[0]);
  CHECK(zona1_rele.on);
  zona1_rele.falla = false;
  node_now = 61000u;
  mi_tick();
  CHECK(!zona_abierta[0]);
  CHECK(!zona1_rele.on);
  CHECK(zona_bloqueada[0]);
  mi_on1();  // bloqueada hasta el próximo OFF
  CHECK(!zona1_rele.on);
}

TEST_CASE("control seguridad riego lo que no se pudo apagar no figura apagado") {
  reset();
  // Arranque en caliente con el bus caído: la bomba y la zona quedaron como estaban.
  zona_cierre_pendiente[0] = true;
  CHECK(!figura_zona1());  // todavía no se intentó: no inventa una apertura en cada arranque
  bomba_rele.on = bomba_rele.falla = zona1_rele.on = zona1_rele.falla = true;
  bomba.turn_off();
  mi_tick();
  CHECK(figura_bomba());
  CHECK(figura_zona1());
  bomba_rele.falla = zona1_rele.falla = false;
  node_now = 1000u;
  mi_tick();
  CHECK(!bomba_rele.on);
  CHECK(!zona1_rele.on);
  CHECK(!figura_bomba());
  CHECK(!figura_zona1());
  zona1_rele.falla = true;
  mi_on1();
  CHECK(!zona_abierta[0]);
  CHECK(figura_zona1());
}

TEST_CASE("control seguridad riego un apagado de bomba sin confirmar se reintenta cada segundo") {
  reset();
  mi_pump_alone();
  CHECK(bomba_prendida);
  bomba_rele.falla = true;
  node_now = 1000u;
  bomba.turn_off();
  CHECK(bomba_prendida);
  CHECK(bomba_rele.on);
  CHECK(bomba_apagado_pendiente);
  node_now = 2000u;
  mi_tick();
  CHECK(bomba_prendida);
  CHECK(bomba_apagado_pendiente);
  bomba_rele.falla = false;
  node_now = 3000u;
  mi_tick();
  CHECK(!bomba_prendida);
  CHECK(!bomba_rele.on);
  CHECK(!bomba_apagado_pendiente);
}

TEST_CASE("control seguridad riego un prendido sin confirmar queda apagado y no queda pendiente") {
  reset();
  zona1_rele.falla = true;
  mi_on1();
  CHECK(!zona_abierta[0]);
  CHECK(!zona1_rele.on);
  bomba_rele.falla = true;
  mi_pump_alone();
  CHECK(!bomba_prendida);
  CHECK(!bomba_rele.on);
  CHECK(!bomba_arranque_pendiente);
  node_now = 1000u;
  mi_tick();
  CHECK(!zona_abierta[0]);
  CHECK(!bomba_prendida);
}

TEST_CASE("control seguridad riego un prendido que no se confirmó pero prendió se apaga solo") {
  reset();
  bomba_rele.falla = bomba_rele.cambia = true;
  mi_pump_alone();
  CHECK(bomba_rele.on);
  CHECK(!bomba_prendida);
  CHECK(bomba_apagado_pendiente);
  bomba_rele.falla = false;
  node_now = 1000u;
  mi_tick();
  CHECK(!bomba_rele.on);
  CHECK(!bomba_apagado_pendiente);
  zona1_rele.falla = zona1_rele.cambia = true;
  mi_on1();
  CHECK(zona1_rele.on);
  zona1_rele.falla = false;
  node_now = 2000u;
  mi_tick();
  CHECK(!zona1_rele.on);
}

TEST_CASE("control seguridad riego un prendido confirmado deja atrás un apagado pendiente") {
  reset();
  bomba_rele.falla = true;
  bomba.turn_off();  // con la bomba apagada: el apagado sin confirmar queda pendiente igual
  CHECK(bomba_apagado_pendiente);
  bomba_rele.falla = false;
  mi_pump_alone();
  CHECK(bomba_prendida);
  CHECK(!bomba_apagado_pendiente);
  node_now = 1000u;
  mi_tick();
  CHECK(bomba_prendida);
  CHECK(bomba_rele.on);
}

TEST_CASE("control seguridad riego tope local de valvula riego (6 zonas)") {
  check_recipe(mi_recipe);
}
TEST_CASE("control seguridad riego conserva minimo de apertura Imperium") {
  for (unsigned i = 0; i < mi_recipe.zone_count; ++i) {
    reset();
    mi_recipe.on[i]();
    mi_pump_on();
    node_now = 1;
    mi_recipe.off[i]();
    CHECK(!bomba_rele.on);
    CHECK(zones[i]->on);
    node_now = 29999;
    mi_tick();
    CHECK(zones[i]->on);
    node_now = 30000;
    off_order.clear();
    mi_tick();
    CHECK(!zones[i]->on);
    check_pump_off_first(i);

    reset();
    mi_recipe.on[i]();
    node_now = 1;
    mi_recipe.off[i]();
    node_now = 1000;
    mi_recipe.on[i](); // Cancela OFF pendiente sin reiniciar el reloj.
    node_now = 30000;
    mi_tick();
    CHECK(zones[i]->on);
    CHECK_EQ(zona_desde_ms[i], 0U);
    node_now = 60000;
    mi_tick();
    CHECK(!zones[i]->on);
    CHECK(zona_bloqueada[i]);
  }
}
TEST_CASE("control seguridad riego aplica los ajustes del nodo (number) y sus limites cruzados") {
  // Zona max menor que el minimo abierta: rige el minimo (la Imperium no se corta antes de 30 s).
  reset();
  zona_max_s.state = 10.0f;
  mi_on1();
  CHECK(zona1_rele.on);
  node_now = 29999;
  mi_tick();
  CHECK(zona1_rele.on);
  node_now = 30000;
  mi_tick();
  CHECK(!zona1_rele.on);
  CHECK(zona_bloqueada[0]);
  // Un minimo abierta mayor se respeta al cerrar y en el tick; uno menor que 30 s no baja el piso.
  reset();
  zona_min_abierta.state = 45.0f;
  mi_on1();
  node_now = 1;
  mi_off1();
  node_now = 44999;
  mi_tick();
  CHECK(zona1_rele.on);
  node_now = 45000;
  mi_tick();
  CHECK(!zona1_rele.on);
  reset();
  zona_min_abierta.state = 0.0f;
  mi_on1();
  node_now = 1;
  mi_off1();
  CHECK(zona1_rele.on);
  node_now = 30000;
  mi_tick();
  CHECK(!zona1_rele.on);
  // Zona max 0, negativo o sin numero: bloquea la apertura; una zona ya abierta cumple su minimo y se corta.
  const float bloquean[] = {0.0f, -5.0f, NAN, 0.5f};
  for (float v : bloquean) {
    reset();
    zona_max_s.state = v;
    mi_on1();
    CHECK(!zona1_rele.on);
    zona_max_s.state = 60.0f;
    mi_on1();
    CHECK(zona1_rele.on);
    zona_max_s.state = v;
    node_now = 29999;
    mi_tick();
    CHECK(zona1_rele.on);
    node_now = 30000;
    mi_tick();
    CHECK(!zona1_rele.on);
    CHECK(zona_bloqueada[0]);
  }
  // Tope y descanso de la bomba ajustados.
  reset();
  bomba_max.state = 120.0f;
  bomba_descanso.state = 60.0f;
  zona_max_s.state = 700.0f;
  mi_on1();
  mi_pump_on();
  node_now = 119999;
  mi_tick();
  CHECK(bomba_rele.on);
  node_now = 120000;
  mi_tick();
  CHECK(!bomba_rele.on);
  CHECK(bomba_en_tope);
  node_now = 179999;
  mi_tick();
  CHECK(bomba_en_tope);
  node_now = 180000;
  mi_tick();
  CHECK(!bomba_en_tope);
  // Bomba max 0 o sin numero: bloquea, la bomba no arranca.
  const float bomba_bloquean[] = {0.0f, NAN};
  for (float v : bomba_bloquean) {
    reset();
    bomba_max.state = v;
    zona_max_s.state = 700.0f;
    mi_on1();
    mi_pump_on();
    CHECK(!bomba_rele.on);
  }
}
TEST_CASE("control seguridad riego conserva tope y descanso de bomba") {
  reset();
  mi_on1();
  mi_pump_on();
  node_now = 599999;
  mi_pump_on(); // ON repetido tampoco estira el tope de bomba.
  mi_long_tick(); // Fixture de zona de 700 s, bomba conserva su default de 600 s.
  CHECK(bomba_rele.on);
  CHECK_EQ(bomba_desde_ms, 0U);
  node_now = 600000;
  mi_long_tick();
  CHECK(!bomba_rele.on);
  CHECK(bomba_en_tope);
  CHECK(zona1_rele.on);
  mi_pump_on();
  CHECK(!bomba_rele.on);
  mi_off1();
  node_now = 2039999;
  mi_long_tick();
  CHECK(bomba_en_tope);
  mi_on1();
  mi_pump_on();
  CHECK(!bomba_rele.on);
  node_now = 2040000;
  mi_long_tick();
  CHECK(!bomba_en_tope);
  mi_pump_on();
  CHECK(bomba_rele.on);
}
