#include <ArduinoJson.h>
#include <string>
#include <vector>

#include "config_json.h"
#include "controller.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {

// Un deshumidificador por HR con banda 5 sobre 50: el rango en banda es [47.5, 52.5].
std::string hr(const std::string &extra) {
  return std::string(R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima1"]},)"
                     R"("targets":[{"phase":"vege","day":50,"night":50}],"band":5,)"
                     R"("outputs":[{"role":"deshumidificador","direction":"lowers"}])") +
         extra + "}]}";
}

bool read(const std::string &json, std::vector<ControllerConfig> &list) {
  JsonDocument d;
  if (deserializeJson(d, json)) return false;
  std::string error;
  return read_controllers(d.as<JsonObjectConst>(), list, error);
}

bool demand(const ControllerStep &step, const char *role) {
  for (const auto &d : step.demands) {
    if (d.role == role) return d.on;
  }
  return false;
}

struct Bench {
  SignalTable signals;
  PhaseTable phases;
  LightState light{LightState::ON};
  uint32_t now{0};

  ControllerContext ctx() {
    ControllerContext c;
    c.signals = &this->signals;
    c.now_ms = this->now;
    c.phase = &this->phases.active();
    c.light = this->light;
    c.exhaust_on = false;
    c.wall_day = 1;
    c.sec_of_day = static_cast<int32_t>(this->now / 1000);
    return c;
  }
  ControllerStep feed(Controller &ctrl, const char *key, float value) {
    this->now += 1000;
    this->signals.set(key, value, this->now);
    return ctrl.step(this->ctx());
  }
};

// Ciclo del split: 60 s en 56 % (arriba de la banda) y 60 s en 44 % (abajo). El promedio de 600 s queda en 50.
float ciclo_split(int t) { return ((t / 60) % 2 == 0) ? 56.0f : 44.0f; }

// 700 s en 50 %: el promedio llena la ventana y el deshumidificador queda apagado antes del ciclo.
void calentar(Bench &b, Controller &ctrl) {
  for (int t = 1; t <= 700; ++t) b.feed(ctrl, "clima1/rh", 50.0f);
}

// Cuenta encendidos (apagado -> prendido) durante 1200 s del ciclo.
int subidas(Bench &b, Controller &ctrl) {
  int n = 0;
  bool antes = false;
  for (int t = 1; t <= 1200; ++t) {
    const bool ahora = demand(b.feed(ctrl, "clima1/rh", ciclo_split(t)), "deshumidificador");
    if (ahora && !antes) ++n;
    antes = ahora;
  }
  return n;
}

ApiResponse save(Master &m, const std::string &body) {
  if (m.registry().find("fixture") == nullptr)
    CHECK(m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "Sala", "clima",
                            {{"sensor/Temperatura", "fixture/temp", ""}, {"sensor/Humedad", "fixture/rh", ""}}));
  return m.api("POST", "/cp/api/controllers", "", body, cptest::at(10, 0), 1000);
}

}  // namespace

TEST_CASE("promedio: con avg_s el deshumidificador no reacciona a los picos del ciclo del split") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(R"(,"avg_s":600)"), list));
  CHECK_EQ(list.size(), 1u);
  Controller ctrl(list[0]);
  Bench b;
  calentar(b, ctrl);
  CHECK_EQ(subidas(b, ctrl), 0);
}

TEST_CASE("promedio: «En banda hoy» cuenta la lectura cruda, no el promedio que decide el mando") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(R"(,"avg_s":600)"), list));
  Controller ctrl(list[0]);
  Bench b;
  calentar(b, ctrl);
  const uint32_t antes_in = ctrl.today().day.in, antes_total = ctrl.today().day.total;
  CHECK_EQ(subidas(b, ctrl), 0);  // el promedio queda en 50: el mando no se mueve
  CHECK(ctrl.today().day.total - antes_total >= 19u);
  CHECK_EQ(ctrl.today().day.in - antes_in, 0u);  // 56 y 44 están fuera de [47.5, 52.5] todo el ciclo
}

TEST_CASE("promedio: el paso trae la lectura cruda (reading) además del promedio (value)") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(R"(,"avg_s":600)"), list));
  Controller ctrl(list[0]);
  Bench b;
  calentar(b, ctrl);
  const ControllerStep step = b.feed(ctrl, "clima1/rh", 56.0f);
  CHECK_NEAR(step.reading, 56.0, 1e-4);
  CHECK(step.value < 51.0f);
}

TEST_CASE("promedio: guardar la config no lo reinicia; con otra fuente empieza de cero") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(R"(,"avg_s":600)"), list));
  Controller ctrl(list[0]);
  Bench b;
  // 700 s en 52 %: por debajo de los 52,5 donde prende, el deshumidificador queda apagado.
  for (int t = 1; t <= 700; ++t) b.feed(ctrl, "clima1/rh", 52.0f);

  // Se guarda otro objetivo de noche: el promedio sigue y una lectura suelta de 56 no prende nada.
  ControllerConfig otro_objetivo = list[0];
  otro_objetivo.targets[0].target.night = 45.0f;
  Controller guardado(otro_objetivo);
  guardado.inherit_state(ctrl);
  const ControllerStep step = b.feed(guardado, "clima1/rh", 56.0f);
  CHECK(step.value < 52.3f);
  CHECK(!demand(step, "deshumidificador"));

  // Una ventana más corta usa sólo lo que entra en ella: 11 muestras en 52 y la última en 56 (con las 60 daría 52,07).
  ControllerConfig corta = list[0];
  corta.avg_ms = 120000;
  Controller menos(corta);
  menos.inherit_state(ctrl);
  const float corto = menos.step(b.ctx()).value;
  CHECK(corto > 52.2f);
  CHECK(corto < 52.6f);

  // Otra fuente u otra operación: lo promediado era de otra cosa.
  ControllerConfig otra_fuente = list[0];
  otra_fuente.source.points = {"clima2"};
  Controller mudado(otra_fuente);
  mudado.inherit_state(ctrl);
  CHECK_NEAR(b.feed(mudado, "clima2/rh", 40.0f).value, 40.0, 1e-4);

  ControllerConfig otra_operacion = list[0];
  otra_operacion.source.op = SourceOp::MAX;
  Controller maximo(otra_operacion);
  maximo.inherit_state(ctrl);
  CHECK_NEAR(b.feed(maximo, "clima1/rh", 40.0f).value, 40.0, 1e-4);

  // Deshabilitado y vuelto a habilitar: lo de antes de la pausa no cuenta.
  ControllerConfig apagado = list[0];
  apagado.enabled = false;
  Controller pausa(apagado);
  pausa.inherit_state(ctrl);
  b.feed(pausa, "clima1/rh", 40.0f);
  Controller vuelve(list[0]);
  vuelve.inherit_state(pausa);
  CHECK_NEAR(b.feed(vuelve, "clima1/rh", 40.0f).value, 40.0, 1e-4);

  ControllerConfig sin_promedio = list[0];
  sin_promedio.avg_ms = 0;
  Controller crudo(sin_promedio);
  crudo.inherit_state(ctrl);
  CHECK_NEAR(b.feed(crudo, "clima1/rh", 56.0f).value, 56.0, 1e-4);
}

TEST_CASE("promedio: sin avg_s el deshumidificador reacciona al pico, como hoy") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(""), list));
  Controller ctrl(list[0]);
  Bench b;
  calentar(b, ctrl);
  CHECK(subidas(b, ctrl) > 0);
}

TEST_CASE("promedio: avg_s va de 0 (apagado) o 120 a 1800 s; fuera de eso no se acepta") {
  for (const char *bad : {"60", "119", "1801", "1900", "-1", "null", "true", R"("600")", "{}"}) {
    std::vector<ControllerConfig> list;
    CHECK(!read(hr(std::string(R"(,"avg_s":)") + bad), list));
  }
  for (const char *good : {"0", "120", "600", "1800"}) {
    std::vector<ControllerConfig> list;
    CHECK(read(hr(std::string(R"(,"avg_s":)") + good), list));
  }
}

TEST_CASE("promedio: avg_s ida y vuelta por config_json en segundos") {
  std::vector<ControllerConfig> list;
  CHECK(read(hr(R"(,"avg_s":600)"), list));
  JsonDocument out;
  write_controllers(out.to<JsonObject>(), list);
  CHECK_NEAR(out["controllers"][0]["avg_s"].as<float>(), 600.0, 1e-6);
}

TEST_CASE("promedio: el master responde 400 a avg_s fuera de rango y no cambia la configuracion") {
  const std::string fixture =
      R"({"controllers":[{"id":"fixture","variable":"rh","source":{"op":"single","points":["fixture"]},)"
      R"("targets":[{"phase":"vege","day":55,"night":50}],"band":5,"outputs":[],"avg_s":)";
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(save(m, fixture + "600}]}").status, 200);
  CHECK_EQ(save(m, fixture + "60}]}").status, 400);
  const ApiResponse get = m.api("GET", "/cp/api/controllers", "", "", cptest::at(10, 0), 1000);
  JsonDocument d;
  CHECK(!deserializeJson(d, get.body));
  CHECK_NEAR(d["controllers"][0]["avg_s"].as<float>(), 600.0, 1e-6);
}
