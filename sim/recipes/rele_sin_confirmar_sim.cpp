// Un apagado que no se confirma no figura apagado, y se reescribe hasta confirmar.
// Usa cp_relay real y las lambdas de estado, apertura y cierre extraídas de cp-salida, cp-lamparas y cp-potencia-co2.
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
  bool escribir(bool energized) {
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
[[maybe_unused]] static void abrir() {
#include "co2_abre.inc"
}
[[maybe_unused]] static void cerrar() {
#include "co2_cierra.inc"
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
  std::printf("rele sin confirmar: %d/%d passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
