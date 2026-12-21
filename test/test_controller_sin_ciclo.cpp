// Sin ciclo fijo (cycle_s ausente o 0) un controlador pide exactamente lo de siempre. Se compara, paso por paso y con la
// lectura caminando al azar, contra la histéresis escrita aparte acá: prende en un borde de la banda, para en el otro,
// y sin dato conserva 60 s y después apaga.
#include <ArduinoJson.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "config_json.h"
#include "controller.h"
#include "harness.h"

using namespace cp;

namespace {

struct Caso {
  const char *variable;
  float objetivo, banda, paso;
  const char *salidas;
  std::vector<bool> bajan;  // por salida: true si baja la medición
};

const std::vector<Caso> kCasos = {
    {"rh", 50.0f, 5.0f, 1.0f, R"([{"role":"deshumidificador","direction":"lowers"}])", {true}},
    {"rh", 50.0f, 5.0f, 1.0f,
     R"([{"role":"deshumidificador","direction":"lowers"},{"role":"humidificador","direction":"raises"}])", {true, false}},
    {"temp", 25.0f, 2.0f, 0.5f, R"([{"role":"calefactor","direction":"raises"}])", {false}},
};

// Dos días de a 10 s, con tramos sin dato y guardados. Devuelve los pasos que no coinciden; `cambios`, los que hubo.
int distintos(const Caso &caso, const std::string &campo, int &cambios, int &sin_lectura) {
  const std::string objetivo = std::to_string(static_cast<int>(caso.objetivo));
  const std::string json = std::string(R"({"controllers":[{"id":"x","variable":")") + caso.variable +
      R"(","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":)" + objetivo + R"(,"night":)" + objetivo +
      R"(}],"band":)" + std::to_string(static_cast<int>(caso.banda)) + R"(,"outputs":)" + caso.salidas + campo + "}]}";
  JsonDocument d;
  std::vector<ControllerConfig> list;
  std::string error;
  CHECK(!deserializeJson(d, json));
  CHECK(read_controllers(d.as<JsonObjectConst>(), list, error));
  if (list.size() != 1u) return -1;
  Controller c(list[0]);
  SignalTable signals;
  PhaseTable phases;
  const std::string clave = std::string("p/") + caso.variable;
  const float arriba = caso.objetivo + caso.banda / 2.0f, abajo = caso.objetivo - caso.banda / 2.0f;
  uint32_t azar = 2026, now = 0, corte = 0, sin_desde = 0;
  float valor = caso.objetivo, leida = valor;  // sin dato nuevo, el control sigue un rato con la última lectura
  bool falta = false;
  std::vector<bool> on(caso.bajan.size(), false);
  int mal = 0;
  const auto dado = [&](uint32_t n) {
    azar = azar * 1103515245u + 12345u;
    return (azar >> 16) % n;
  };
  for (int i = 0; i < 2 * 8640; i++) {
    now += 10000;
    valor += caso.paso * (static_cast<float>(dado(201)) / 100.0f - 1.0f) + 0.02f * (caso.objetivo - valor);
    if (corte == 0 && dado(400) == 0) corte = 1 + dado(120);
    if (corte > 0) corte--;
    else signals.set(clave, leida = valor, now);
    if (dado(700) == 0) {  // un guardado: controlador nuevo que hereda el estado
      Controller otro(list[0]);
      otro.inherit_state(c);
      c = otro;
    }
    ControllerContext ctx;
    ctx.signals = &signals;
    ctx.now_ms = now;
    ctx.phase = &phases.active();
    ctx.light = LightState::ON;
    ctx.wall_day = static_cast<int32_t>(now / 86400000u);
    ctx.sec_of_day = static_cast<int32_t>(now / 1000u % 86400u);
    const ControllerStep s = c.step(ctx);

    bool bien = std::isnan(s.duty) && s.cycle_left_ms == 0;
    bool conserva = false;
    if (s.why == ControllerWhy::NO_DATA) {
      sin_lectura++;
      if (!falta) sin_desde = now;
      falta = true;
      conserva = now - sin_desde < 60000u;
      if (!conserva) on.assign(on.size(), false);
    } else {
      falta = false;
      bool alguna = false;
      for (size_t k = 0; k < on.size(); k++) {
        const bool prende = caso.bajan[k] ? leida >= arriba : leida <= abajo;
        const bool para = caso.bajan[k] ? leida <= abajo : leida >= arriba;
        if (on[k] ? para : prende) {
          on[k] = !on[k];
          cambios++;
        }
        alguna = alguna || on[k];
      }
      const bool en_banda = leida >= abajo && leida <= arriba;
      bien = bien && s.why == (alguna ? ControllerWhy::DEMAND : en_banda ? ControllerWhy::IN_BAND : ControllerWhy::OUT_OF_BAND);
    }
    // En la espera sin dato no pide nada (queda lo que había); si no, una orden por salida y para todo el rol.
    bien = bien && s.demands.size() == (conserva ? 0u : on.size());
    if (bien && !conserva)
      for (size_t k = 0; k < on.size(); k++)
        bien = bien && s.demands[k].on == on[k] && s.demands[k].key.empty() && s.demands[k].role == list[0].outputs[k].role;
    if (!bien && mal++ == 0) std::printf("      %s: primer paso distinto a los %u s\n", caso.variable, now / 1000u);
  }
  return mal;
}

}  // namespace

TEST_CASE("sin ciclo fijo: el control pide paso por paso lo mismo de siempre, sin cycle_s y con cycle_s en 0") {
  for (const Caso &caso : kCasos) {
    for (const char *campo : {"", R"(,"cycle_s":0)"}) {
      int cambios = 0, sin_lectura = 0;
      CHECK_EQ(distintos(caso, campo, cambios, sin_lectura), 0);
      CHECK(cambios > 20);  // la traza cruza la banda muchas veces y pasa por cortes de dato
      CHECK(sin_lectura > 20);
    }
  }
}
