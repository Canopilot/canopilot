// Ejecuta las lambdas reales de perfil e intervalo de cp-salida.yaml sin master ni red.
// Predicciones: CH9 compresor exige 300/300 s, piso 180 y descanso 900;
// CH6 calefactor sigue el pedido al próximo tick; restaurar conserva perfil y ajustes.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

static uint32_t now_ms;
uint32_t millis() { return now_ms; }
struct Num {
  float state, saved;
  explicit Num(float value) : state(value), saved(value) {}
  struct Call {
    Num &number;
    float value = 0;
    void set_value(float v) { value = v; }
    void perform() { number.state = number.saved = value; }
  };
  Call make_call() { return {*this}; }
  void restore() { state = saved; }
};
struct Relay {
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
};
template<int Piso, int Min, int Descanso> struct Node {
  Num salida_piso_apagado{Piso}, salida_min_prendido{Min}, salida_min_apagado{Min};
  Num salida_max_prendido{0}, salida_descanso{Descanso};
  Relay salida_rele;
  bool salida_pedido = false, salida_prendida = false, salida_descansando = false;
  uint32_t salida_ultimo_ms = 0, salida_en_estado_ms = 0, salida_rafaga_ms = 0;
  uint32_t salida_revision = 0;
  Node() { salida_rele.pedido = &salida_pedido; }
#define id(x) (x)
  void profile(float x) {
#include "salida_rol_profile.inc"
    // TemplateNumber::control publica y guarda el piso después del set_action.
    salida_piso_apagado.state = salida_piso_apagado.saved = x;
  }
  void tick() {
#include "salida_rol_interval.inc"
  }
#undef id
  void advance(uint32_t ms) { now_ms += ms; tick(); }
  void reboot() {
    now_ms = salida_ultimo_ms = salida_en_estado_ms = salida_rafaga_ms = 0;
    salida_pedido = salida_prendida = salida_descansando = salida_rele.on = false;
    for (Num *n : {&salida_piso_apagado, &salida_min_prendido, &salida_min_apagado,
                   &salida_max_prendido, &salida_descanso}) n->restore();
  }
};
static int checks, failures;
static void check(bool ok, const char *name) {
  ++checks;
  if (!ok) ++failures;
  std::printf("%s %s\n", ok ? "ok" : "FAIL", name);
}
int main() {
  now_ms = 0;
  Node<0, 0, 0> ch9;
  ch9.profile(180);  // Igual para deshumidificador y aire: el master envía este perfil.
  check(ch9.salida_min_prendido.saved == 300 && ch9.salida_min_apagado.saved == 300 &&
        ch9.salida_descanso.saved == 900 && ch9.salida_max_prendido.saved == 0,
        "CH9 compresor guarda 300/300/0/900");
  ch9.salida_pedido = true;
  ch9.advance(299000);
  check(!ch9.salida_rele.on, "CH9 sin master espera 300 s apagada");
  ch9.advance(1000);
  check(ch9.salida_rele.on, "CH9 sin master arranca a los 300 s");
  ch9.salida_pedido = false;
  ch9.advance(299000);
  check(ch9.salida_rele.on, "CH9 sin master conserva minimo prendido");
  ch9.advance(1000);
  check(!ch9.salida_rele.on, "CH9 sin master apaga a los 300 s");
  ch9.reboot();
  ch9.salida_min_apagado.state = 0;  // Un POST directo tampoco elimina el piso restaurado.
  ch9.salida_pedido = true;
  ch9.advance(179000);
  check(!ch9.salida_rele.on, "CH9 tras reinicio sin master mantiene piso 180");
  ch9.advance(1000);
  check(ch9.salida_rele.on, "CH9 cumple piso restaurado");
  ch9.reboot();
  ch9.salida_max_prendido.state = 300;
  ch9.salida_pedido = true;
  ch9.advance(300000);
  ch9.advance(300000);
  check(!ch9.salida_rele.on && ch9.salida_descansando, "CH9 tope inicia descanso local");
  ch9.advance(899000);
  check(!ch9.salida_rele.on, "CH9 sin master espera 900 s de descanso");
  ch9.advance(1000);
  check(ch9.salida_rele.on, "CH9 vuelve tras descanso completo");

  now_ms = 0;
  Node<180, 300, 900> ch6;
  check(ch6.salida_piso_apagado.state == 180 && ch6.salida_min_apagado.state == 300,
        "CH6 sin asignacion conserva proteccion anterior");
  ch6.profile(0);
  ch6.reboot();
  check(ch6.salida_piso_apagado.state == 0 && ch6.salida_min_prendido.state == 0 &&
        ch6.salida_min_apagado.state == 0 && ch6.salida_descanso.state == 0,
        "CH6 calefactor restaura todos los tiempos en cero");
  ch6.salida_pedido = true;
  ch6.advance(1000);
  check(ch6.salida_rele.on, "CH6 calefactor prende al proximo tick");
  ch6.salida_pedido = false;
  ch6.advance(1000);
  check(!ch6.salida_rele.on, "CH6 calefactor apaga al proximo tick");
  std::printf("salida por rol: %d checks, %d fallos\n", checks, failures);
  return failures ? 1 : 0;
}
