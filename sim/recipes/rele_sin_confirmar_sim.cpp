// Un apagado que no se confirma no figura apagado, y se reescribe hasta confirmar.
// Usa cp_relay real y las lambdas de estado, protecciones, apertura y cierre extraídas de cp-salida, cp-lamparas y
// cp-potencia-co2.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "components/cp_relay/cp_relay.h"
#include "esphome/core/hal.h"

using namespace esphome;
using cp_relay::Relay;
struct Pin : GPIOPin {
  void setup() override {}
  void digital_write(bool) override {}
};
// La bobina de verdad y lo que el bus dice de cada escritura.
struct Bobina {
  bool prendida = false;
  bool error = false;   // la escritura vuelve con error
  bool cambia = false;  // y aun así llegó al relé (se perdió la respuesta)
  std::vector<bool> escritas;
  int intentos = 0;
  bool escribir(bool energized) {
    ++intentos;
    if (!error || cambia) {
      prendida = energized;
      escritas.push_back(energized);
    }
    return !error;
  }
};
static Relay salida1_rele, salida5_rele, salida7_rele;
static Bobina lampara, salida, valvula;
static bool lamparas_prendidas = false, valvula_abierta = false, co2_cierre_pendiente = false;
static uint32_t co2_abierta_desde_ms = 0, co2_abierta_hora_ms = 0, co2_cerrada_ms = 0, co2_hora_guardada_ms = 0;
static ESPPreferenceObject co2_hora_flash;
struct Num { float state; };
static Num salida5_min_apagado{0}, salida5_min_prendido{0}, salida5_max_prendido{60}, salida5_descanso{120};
static Num salida5_piso_apagado{0};
static bool salida5_prendida = false, salida5_descansando = false;
static uint32_t salida5_revision = 0, salida5_ultimo_ms = 0, salida5_en_estado_ms = 0, salida5_rafaga_ms = 0;

#define id(x) (x)
static bool figura_salida() {
#include "estado_salida.inc"
}
static bool figura_lamparas() {
#include "estado_lamparas.inc"
}
static bool figura_valvula() {
#include "estado_valvula.inc"
}
static void abrir() {
#include "co2_abre.inc"
}
static void cerrar() {
#include "co2_cierra.inc"
}
static void protecciones() {
#include "salida_protecciones.inc"
}
#undef id

static int checks = 0, fails = 0;
static void check(bool ok, const char *name) {
  ++checks;
  if (!ok) { ++fails; std::printf("FAIL %s\n", name); }
}
// Un segundo de nodo: el loop de cada relé y el tick de 1 s de la válvula.
static void segundo() {
  fake_ms += 1000;
  for (Relay *r : {&salida1_rele, &salida5_rele, &salida7_rele}) r->loop();
  if (co2_cierre_pendiente) cerrar();
}
// Cuántas veces se le escribe a esa bobina en 3 s, con un loop cada 10 ms.
static int intentos_en_3s(Bobina &b) {
  b.intentos = 0;
  for (int i = 0; i < 300; ++i) {
    fake_ms += 10;
    for (Relay *r : {&salida1_rele, &salida5_rele, &salida7_rele}) r->loop();
  }
  return b.intentos;
}
static bool uno_por_segundo(Bobina &b) {
  const int n = intentos_en_3s(b);
  return n >= 2 && n <= 3;
}
// Corre segundos con las protecciones de Salida 5; devuelve cuántos estuvo prendida de verdad.
static int prendida_en(int segundos) {
  int n = 0;
  for (int s = 0; s < segundos; ++s) {
    segundo();
    protecciones();
    n += salida.prendida;
  }
  return n;
}

int main() {
  static Pin pins[3];
  // Reinicio en caliente con el bus caído: los tres relés quedaron prendidos de antes.
  int n = 0;
  for (auto &par : {std::pair<Relay *, Bobina *>{&salida1_rele, &lampara}, {&salida5_rele, &salida},
                    {&salida7_rele, &valvula}}) {
    Bobina *b = par.second;
    b->prendida = b->error = true;
    par.first->set_channel(n == 0 ? 1 : n == 1 ? 5 : 7);
    par.first->set_pin(&pins[n++]);
    par.first->set_writer([b](bool energized) { return b->escribir(energized); });
  }
  salida1_rele.set_lamp_capable(true);
  for (Relay *r : {&salida1_rele, &salida5_rele, &salida7_rele}) r->setup();
  lampara.intentos = 0;
  salida1_rele.loop();
  check(lampara.intentos == 1, "arranque sin confirmar: el OFF se repite en la primera vuelta del loop");
  for (Bobina *b : {&lampara, &salida, &valvula})
    check(uno_por_segundo(*b), "arranque sin confirmar: después, un intento por segundo");
  for (int s = 0; s < 3; ++s) {
    check(figura_salida(), "arranque sin confirmar: Salida N no figura apagada");
    check(figura_lamparas(), "arranque sin confirmar: Lámparas no figura apagada");
    check(figura_valvula(), "arranque sin confirmar: Valvula CO2 no figura cerrada");
    segundo();
  }
  salida5_rele.request(true);
  check(!figura_salida(), "con un ON pedido figura apagada: el master avisa que no obedece");
  salida5_rele.request(false);
  lampara.error = salida.error = valvula.error = false;
  segundo();
  check(!lampara.prendida && !salida.prendida && !valvula.prendida, "al volver el bus, el OFF del arranque sale solo");
  check(!figura_salida() && !figura_lamparas() && !figura_valvula(), "confirmado el OFF, figuran apagadas");

  // Se pierde la respuesta de un ON: prendió, y al retirar el pedido el OFF se escribe aunque is_on() diga apagado.
  salida5_rele.request(true);
  salida.error = salida.cambia = true;
  check(!salida5_rele.common_write(true) && salida.prendida, "ON sin confirmar que prendió igual");
  check(!figura_salida(), "ON sin confirmar no figura cumplido");
  salida5_rele.request(false);
  check(figura_salida(), "retirado el pedido figura prendida hasta confirmar el OFF");
  salida.error = salida.cambia = false;
  segundo();
  check(!salida.prendida && !figura_salida(), "el OFF se escribe y se confirma");
  // Si lo siguen pidiendo, se confirma sin pasar por OFF: un compresor no hace un corte corto.
  salida5_rele.request(true);
  salida.error = salida.cambia = true;
  salida5_rele.common_write(true);
  salida.error = salida.cambia = false;
  salida.escritas.clear();
  segundo();
  check(salida.escritas == std::vector<bool>({true}) && figura_salida(), "ON todavía pedido: se confirma sin cortar");
  // Un OFF por protección local (tope de marcha) con el pedido vigente se reintenta como OFF.
  salida.error = true;
  check(!salida5_rele.common_write(false) && salida.prendida, "OFF por tope sin confirmar");
  salida.error = false;
  segundo();
  check(!salida.prendida && salida5_rele.requested() && !figura_salida(), "se reintenta el OFF, no el pedido");
  segundo();
  check(!salida.prendida, "confirmado el OFF, cp_relay no vuelve a prender solo");
  salida5_rele.request(false);

  // Lámpara: el ON perdido no termina la escalera y el OFF siempre se escribe.
  lampara.error = lampara.cambia = true;
  check(!salida1_rele.lamp_write(true) && !salida1_rele.lamp_ready() && lampara.prendida, "lámpara: ON sin confirmar");
  check(uno_por_segundo(lampara), "lámpara: el ON se repite una vez por segundo");
  lampara.intentos = 0;
  check(!salida1_rele.lamp_write(false) && figura_lamparas(), "lámpara: OFF sin confirmar figura prendida");
  check(lampara.intentos == 1 && !lampara.prendida, "lámpara: el OFF sale en el acto, sin esperar el segundo");
  check(uno_por_segundo(lampara), "lámpara: el OFF se repite una vez por segundo");
  lampara.prendida = true;
  lampara.error = lampara.cambia = false;
  segundo();
  check(!lampara.prendida && !figura_lamparas(), "lámpara: el OFF se escribe y se confirma");

  // Válvula: una apertura sin confirmar que abrió igual cuenta como pulso y se cierra sola.
  valvula.error = valvula.cambia = true;
  abrir();
  check(valvula.prendida && figura_valvula() && co2_cierre_pendiente, "válvula: apertura sin confirmar figura abierta");
  valvula.cambia = false;
  segundo();
  check(figura_valvula(), "válvula: sin confirmar el cierre sigue figurando abierta");
  valvula.error = false;
  segundo();
  check(!valvula.prendida && !figura_valvula() && !co2_cierre_pendiente, "válvula: se cierra sola");
  check(co2_cerrada_ms == 2000, "válvula: el tiempo abierto va al tope de la hora");
  // Con el cierre anterior sin confirmar no se vuelve a abrir.
  valvula.error = true;
  valvula.escritas.clear();
  esphome::cp_relay::valve_write(false);
  valvula.error = false;
  abrir();
  check(valvula.escritas.empty() && !valvula_abierta && figura_valvula(), "válvula: no abre sin el cierre confirmado");
  segundo();
  check(!figura_valvula(), "válvula: cp_relay confirma el cierre");
  abrir();
  check(valvula.prendida && valvula_abierta && !co2_cierre_pendiente, "válvula: confirmado, abre normal");

  // Tope de marcha (60 s) con la respuesta del ON perdida: prendió y no se sabe. Corre desde el primer intento.
  salida5_ultimo_ms = fake_ms;
  salida5_rele.request(true);
  salida.error = salida.cambia = true;
  check(prendida_en(100) == 60 && !salida.prendida, "tope: un ON sin confirmar también se corta");
  check(salida5_descansando, "tope: queda descansando, con el pedido puesto");
  // El descanso (120 s) cuenta desde el OFF confirmado, no desde el primer intento de apagar.
  salida.error = salida.cambia = false;
  check(prendida_en(115) == 0, "tope: el descanso empieza con el OFF confirmado");
  check(prendida_en(75) == 60 && !salida.prendida, "tope: descansada, prende y vuelve a cortar a los 60 s");
  // Un ON que el bus confirma tarde no pierde su mínimo prendido: cuenta desde la confirmación.
  salida5_max_prendido.state = 0;
  salida5_min_prendido.state = 30;
  salida.error = true;
  prendida_en(170);
  check(!salida5_rele.confirmed() && !salida.prendida, "mínimo: ON intentado, todavía sin confirmar");
  salida.error = false;
  prendida_en(2);
  salida5_rele.request(false);
  const int minimo = prendida_en(40);
  check(minimo >= 27 && minimo <= 30 && !salida.prendida, "mínimo: cuenta desde que el ON se confirma");
  // Tope 60 s, mínimo 30 s: el ON que prendió sin respuesta se confirma 2 s antes del tope, y corta igual a los 60.
  salida5_max_prendido.state = 60;
  prendida_en(125);
  salida5_rele.request(true);
  salida.error = salida.cambia = true;
  const int en_duda = prendida_en(58);
  salida.error = salida.cambia = false;
  const int confirmada = prendida_en(1);
  check(en_duda == 58 && confirmada == 1 && salida5_rele.is_on(), "tope tardío: el ON se confirma antes del tope");
  check(prendida_en(60) == 1 && !salida.prendida, "tope tardío: confirmarse tarde no le suma otro mínimo");
  // El tope acumulado de la marcha anterior no acorta el mínimo de la siguiente.
  salida5_rele.request(false);
  prendida_en(125);
  salida5_rele.request(true);
  prendida_en(50);
  salida5_rele.request(false);
  prendida_en(10);
  salida5_rele.request(true);
  check(prendida_en(60) == 30, "tope: con marcha acumulada igual cumple el mínimo");
  std::printf("rele sin confirmar: %d/%d passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
