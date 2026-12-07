// Ejecuta las lambdas reales de envío y transmisión; no simula ESPHome ni señal IR.
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

namespace esphome::climate {
enum ClimateMode { CLIMATE_MODE_OFF, CLIMATE_MODE_COOL, CLIMATE_MODE_DRY, CLIMATE_MODE_FAN_ONLY, CLIMATE_MODE_HEAT };
enum ClimateFanMode { CLIMATE_FAN_AUTO, CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH };
struct Climate {
  int envios = 0;
  ClimateMode modo = CLIMATE_MODE_OFF;
  ClimateFanMode fan = CLIMATE_FAN_AUTO;
  float temperatura = 0;
  bool tiene_temp = false, tiene_fan = false, admite_modo = true, admite_fan = true;
  unsigned ventiladores_admitidos = 0xF;  // bit i: ClimateFanMode i
  struct Traits {
    Climate *c;
    bool supports_mode(ClimateMode) const { return c->admite_modo; }
    bool supports_fan_mode(ClimateFanMode f) const {
      return c->admite_fan && ((c->ventiladores_admitidos >> static_cast<unsigned>(f)) & 1u);
    }
  };
  Traits get_traits() { return {this}; }
  struct Call {
    Climate *c;
    ClimateMode modo = CLIMATE_MODE_OFF;
    ClimateFanMode fan = CLIMATE_FAN_AUTO;
    float temp = 0;
    bool tiene_temp = false, tiene_fan = false;
    void set_mode(ClimateMode v) { modo = v; }
    void set_fan_mode(ClimateFanMode v) { fan = v; tiene_fan = true; }
    void set_target_temperature(float v) { temp = v; tiene_temp = true; }
    void perform() {
      ++c->envios; c->modo = modo; c->fan = fan; c->temperatura = temp;
      c->tiene_temp = tiene_temp; c->tiene_fan = tiene_fan;
    }
  };
  Call make_call() { return {this}; }
};
}
using namespace esphome::climate;
struct Node {
  struct Select {
    std::string state;
    std::optional<size_t> indice;
    std::vector<std::string> options{"Sin seleccionar", "Uno", "Dos", "Tres"};
    std::string current_option() const { return state; }
    std::optional<size_t> active_index() const { return indice; }
    const char *option_at(int i) const { return options.at(static_cast<size_t>(i)).c_str(); }
    std::optional<size_t> indice_de(const std::string &v) const {
      for (size_t i = 0; i < options.size(); ++i) if (options[i] == v) return i;
      return std::nullopt;
    }
    struct Call {
      Select *s;
      std::string value;
      Call &set_option(const std::string &v) { value = v; return *this; }
      // restore_value: make_call guarda; publish_state no.
      void perform() { s->state = value; s->persistido = value; s->indice = s->indice_de(value); }
    };
    Call make_call() { return {this, ""}; }
    struct Traits {
      std::vector<std::string> *opts;
      int *llamadas;  // set_options viaja por SSE en HEAD: el test cuenta las llamadas
      void set_options(std::initializer_list<const char *> l) { opts->assign(l.begin(), l.end()); ++*llamadas; }
    };
    std::string persistido{};  // lo que sobrevive a un reinicio
    int set_options_llamadas = 0;
    Traits traits{&options, &set_options_llamadas};
    void publish_state(const char *s) { state = s; }
  } aire_protocolo_publico{"", 0}, aire_modo{"Frío", {}}, aire_tipo{"Frío", {}}, aire_ventilador{"Auto", {}};
  struct Number { float state = 24; } aire_consigna;
  struct Text { std::string state; void publish_state(const std::string &s) { state = s; } } aire_asistente;
  struct Switch { bool state = false; void publish_state(bool s) { state = s; } } aire;
  struct Stop { int paradas = 0; void stop() { ++paradas; } } aire_reaplicar, aire_buscar;
  struct Guardar { int veces = 0; void execute() { ++veces; } } aire_guardar_ya;
  struct Transmitir {
    Node *n;
    void execute(int i, int m, float t, int f, bool b) { n->transmitir(i, m, t, f, b); }
  } aire_transmitir{this};
  Climate candidatos[3];
  std::vector<Climate *> aire_catalogo{&candidatos[0], &candidatos[1], &candidatos[2]};
  bool aire_listo = true, aire_barriendo = false, aire_envio_ok = false;
  bool aire_ultimo_comando = false, aire_habilitado = false;
  int aire_indice = 0, aire_ultimo = -1, aire_anterior = -1;
  std::string aire_etapa, aire_candidatos_json, aire_protocolo_guardado, aire_tipo_guardado;
  int total() const { int n = 0; for (const auto &c : candidatos) n += c.envios; return n; }
  void enviar(bool encender) {
#define id(x) (x)
#include "aire_enviar.inc"
#undef id
  }
  void transmitir(int indice, int modo, float temperatura, int ventilador, bool barrido) {
#define id(x) (x)
#include "aire_transmitir.inc"
#undef id
  }
  void buscar_paso() {
#define id(x) (x)
#include "aire_buscar_paso.inc"
#undef id
  }
  void elegir() {
#define id(x) (x)
#include "aire_elegir.inc"
#undef id
  }
  void protocolo_on_value() {
#define id(x) (x)
#include "aire_protocolo.inc"
#undef id
  }
  // HEAD recibe `cambio` como parámetro del script; la versión nueva lo deriva de aire_tipo_guardado e ignora
  // el argumento. Los bloques anidados evitan que su `const bool cambio` choque con el parámetro.
  void tipo_actualizar(bool cambio_arg) {
#define id(x) (x)
    {
      [[maybe_unused]] const bool cambio = cambio_arg;
      {
#include "aire_tipo_actualizar.inc"
      }
    }
#undef id
  }
  void cancelar() {
#define id(x) (x)
#include "aire_cancelar.inc"
#undef id
  }
};
static int checks = 0, failures = 0;
static void check(bool ok, const char *name) {
  ++checks; if (!ok) { ++failures; std::printf("FAIL %s\n", name); }
}
int main() {
  const char *modos[] = {"Frío", "Seco", "Ventilar", "Calor"};
  const ClimateMode esperados[] = {CLIMATE_MODE_COOL, CLIMATE_MODE_DRY, CLIMATE_MODE_FAN_ONLY, CLIMATE_MODE_HEAT};
  const char *fans[] = {"Auto", "Baja", "Media", "Alta"};
  for (int p = 0; p < 3; ++p) for (int m = 0; m < 4; ++m) for (int f = 0; f < 4; ++f) {
    Node n; n.aire_protocolo_publico.indice = p + 1; n.aire_tipo.state = "Frío y calor";
    n.aire_modo.state = modos[m]; n.aire_ventilador.state = fans[f]; n.aire_consigna.state = 28;
    n.enviar(true);
    const auto &c = n.candidatos[p];
    check(n.total() == 1 && c.modo == esperados[m] && c.tiene_temp && c.temperatura == 28 &&
          c.tiene_fan && c.fan == static_cast<ClimateFanMode>(f) && n.aire_ultimo_comando,
          "ON único con modo, consigna y ventilador");
    n.enviar(false);
    check(n.total() == 2 && c.modo == CLIMATE_MODE_OFF && !c.tiene_temp && !c.tiene_fan &&
          !n.aire_ultimo_comando, "OFF único sin consigna ni ventilador");
  }
  Node n;
  n.enviar(true); n.enviar(false);
  check(n.total() == 0, "sin protocolo no transmite");
  n.aire_protocolo_publico.indice = 1; n.aire_barriendo = true;
  n.enviar(true); n.enviar(false); n.transmitir(0, 1, 24, 0, false);
  check(n.total() == 0, "barrido bloquea órdenes normales");
  n.transmitir(1, 1, 24, 0, true);
  check(n.total() == 1 && n.candidatos[1].modo == CLIMATE_MODE_COOL &&
        n.candidatos[1].temperatura == 24 && n.candidatos[1].fan == CLIMATE_FAN_AUTO &&
        !n.aire_habilitado, "barrido envía sólo candidato y no habilita reaplicación");
  n.aire_barriendo = false; n.aire_modo.state = "Calor";
  n.enviar(true);
  check(n.total() == 1, "calor rechazado en equipo frío");
  n.aire_modo.state = "Frío"; n.candidatos[0].admite_fan = false; n.enviar(true);
  check(n.total() == 2 && n.aire_envio_ok && !n.candidatos[0].tiene_fan, "sin ventilador admitido envía sin fijarlo");
  int antes = n.total();
  n.candidatos[0].admite_fan = true; n.candidatos[0].admite_modo = false; n.aire_envio_ok = false; n.enviar(true);
  check(n.total() == antes && !n.aire_envio_ok, "modo no admitido no transmite");
  antes = n.total();
  n.aire_listo = false; n.enviar(true); n.transmitir(0, 1, 24, 0, false);
  check(n.total() == antes, "antes del arranque no transmite");
  Node b; b.aire_barriendo = true;
  b.buscar_paso();
  b.candidatos[1].admite_modo = false;
  b.buscar_paso();
  b.buscar_paso();
  check(b.total() == 2 && b.aire_ultimo == 2 && b.aire_anterior == 0,
        "barrido recuerda sólo candidatos enviados");
  b.elegir();
  check(!b.aire_barriendo && b.aire_etapa == "found" &&
        b.aire_protocolo_publico.state == "Tres" && b.aire_candidatos_json == "[\"Tres\",\"Uno\"]",
        "elegir conserva el último y anterior enviados");
  b.aire_etapa = "cancelled";
  b.aire_candidatos_json = "[]";
  b.elegir();
  check(b.aire_etapa == "cancelled" && b.aire_candidatos_json == "[]",
        "elegir después de cancelar no recupera candidatos descartados");

  // C1: ventilador pedido no admitido cae a AUTO, luego al primero admitido, y si no hay ninguno se envía sin fijarlo.
  Node v; v.aire_protocolo_publico.indice = 1; v.aire_tipo.state = "Frío"; v.aire_modo.state = "Frío";
  v.aire_ventilador.state = "Alta"; v.candidatos[0].ventiladores_admitidos = 0b0101;
  v.enviar(true);
  check(v.total() == 1 && v.candidatos[0].tiene_fan && v.candidatos[0].fan == CLIMATE_FAN_AUTO,
        "fan fallback: Alta no admitida cae a AUTO");
  Node w; w.aire_protocolo_publico.indice = 1; w.aire_tipo.state = "Frío"; w.aire_modo.state = "Frío";
  w.aire_ventilador.state = "Alta"; w.candidatos[0].ventiladores_admitidos = 0b0110;
  w.enviar(true);
  check(w.total() == 1 && w.candidatos[0].tiene_fan && w.candidatos[0].fan == CLIMATE_FAN_LOW,
        "fan fallback: sin AUTO cae al primero admitido");
  Node x; x.aire_protocolo_publico.indice = 1; x.aire_tipo.state = "Frío"; x.aire_modo.state = "Frío";
  x.aire_ventilador.state = "Alta"; x.candidatos[0].ventiladores_admitidos = 0;
  x.enviar(true);
  check(x.total() == 1 && x.candidatos[0].envios == 1 && !x.candidatos[0].tiene_fan,
        "fan fallback: sin ventiladores admitidos envía sin fijar");

  // C2: reenviar el mismo protocolo no apaga la reaplicación; cambiarlo sí.
  Node r; r.aire_protocolo_publico.indice = 2; r.aire_tipo.state = "Frío"; r.aire_modo.state = "Frío";
  r.aire_protocolo_publico.make_call().set_option("Dos").perform(); r.protocolo_on_value();
  r.enviar(true);
  check(r.aire_habilitado, "ON deja la reaplicación habilitada");
  r.aire_protocolo_publico.make_call().set_option("Dos").perform(); r.protocolo_on_value();
  check(r.aire_habilitado, "reenviar el mismo protocolo mantiene la reaplicación");
  r.aire_protocolo_publico.make_call().set_option("Tres").perform(); r.protocolo_on_value();
  check(!r.aire_habilitado, "cambiar de protocolo corta la reaplicación");
  check(r.aire_guardar_ya.veces == 2, "cambiar de protocolo lo guarda en flash ya (Dos y Tres); reenviar el mismo no");

  // C2 (Tipo): reenviar el mismo Tipo no apaga la reaplicación; cambiarlo sí.
  Node t; t.aire_protocolo_publico.indice = 1; t.aire_tipo.state = "Frío y calor"; t.aire_modo.state = "Frío";
  t.aire_modo.options = {"Frío", "Seco", "Ventilar", "Calor"};
  t.tipo_actualizar(false);
  t.enviar(true);
  t.tipo_actualizar(true);
  check(t.aire_habilitado, "reenviar el mismo Tipo mantiene la reaplicación");
  t.aire_tipo.make_call().set_option("Frío").perform(); t.tipo_actualizar(true);
  check(!t.aire_habilitado, "cambiar de Tipo corta la reaplicación");
  check(t.aire_guardar_ya.veces == 1, "cambiar de Tipo lo guarda en flash ya; el arranque y reenviar no");

  // C3: Calor no vuelve tras Frío: el cambio de Tipo deja el modo guardado en Frío, y Modo conserva sus cuatro opciones.
  Node c; c.aire_protocolo_publico.indice = 1; c.aire_tipo.state = "Frío y calor";
  c.aire_modo.options = {"Frío", "Seco", "Ventilar", "Calor"};
  c.tipo_actualizar(false);
  c.aire_modo.make_call().set_option("Calor").perform();
  c.aire_tipo.make_call().set_option("Frío").perform();
  c.tipo_actualizar(true);
  check(c.aire_modo.persistido == "Frío" && c.aire_modo.current_option() == "Frío", "Calor no vuelve tras Frío");
  check(c.aire_modo.options.size() == 4, "Modo conserva sus cuatro opciones con Tipo Frío");
  check(c.aire_modo.set_options_llamadas == 0, "cambiar Tipo no llama set_options (no viaja por SSE)");

  // C4/M3: Calor con Tipo Frío no envía y avisa en Asistente.
  Node f; f.aire_protocolo_publico.indice = 1; f.aire_tipo.state = "Frío"; f.aire_modo.state = "Calor";
  f.enviar(true);
  check(f.total() == 0 && !f.aire_asistente.state.empty(), "Calor con Tipo Frío se rechaza con mensaje");

  // C2 (arranque): el primer llamado de Tipo (boot) no es cambio y no corta la reaplicación.
  Node u; u.aire_protocolo_publico.indice = 1; u.aire_tipo.state = "Frío y calor"; u.aire_modo.state = "Frío";
  u.aire_habilitado = true;
  u.tipo_actualizar(false);
  check(u.aire_habilitado, "arranque de Tipo no corta la reaplicación");

  // M2: Cancelar fuera de una búsqueda no toca la reaplicación ni la etapa.
  Node k; k.aire_habilitado = true; k.aire_etapa = "found";
  k.cancelar();
  check(k.aire_habilitado && k.aire_etapa == "found" && k.aire_reaplicar.paradas == 0 && k.aire_buscar.paradas == 0,
        "cancelar fuera de búsqueda no corta la reaplicación");
  // M2: Cancelar durante una búsqueda corta la búsqueda y la reaplicación.
  Node m; m.aire_barriendo = true; m.aire_habilitado = true; m.aire_etapa = "running";
  m.cancelar();
  check(m.aire_etapa == "cancelled" && !m.aire_barriendo && !m.aire_habilitado &&
        m.aire_buscar.paradas == 1 && m.aire_reaplicar.paradas == 1,
        "cancelar durante búsqueda corta búsqueda y reaplicación");

  // M1: elegir sin ningún protocolo probado no deja la etapa en "running".
  Node e; e.aire_barriendo = true; e.aire_etapa = "running"; e.aire_ultimo = -1;
  e.elegir();
  check(e.aire_etapa == "idle", "elegir sin protocolo probado deja la etapa en idle");

  std::printf("aire: %d checks, %d fallas\n", checks, failures);
  return failures ? 1 : 0;
}
