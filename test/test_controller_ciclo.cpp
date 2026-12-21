// Ciclo fijo de un controlador (cycle_s): en vez de prender y parar por la banda, cada ciclo las salidas andan la
// fracción que pide un PI lento. Se prueba contra una sala simulada, y contra la histéresis en esa misma sala.
#include <ArduinoJson.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "config_json.h"
#include "controller.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {

constexpr uint32_t kPasoMs = 10000;
constexpr uint32_t kMin = 60000;
constexpr uint32_t kHora = 60 * kMin;

// Un deshumidificador por HR: objetivo 50, banda 5.
std::string hr(const std::string &extra, const char *outputs = R"([{"role":"deshumidificador","direction":"lowers"}])",
               const char *variable = "rh") {
  return std::string(R"({"controllers":[{"id":"hr","variable":")") + variable +
         R"(","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":50,"night":50}],"band":5,"outputs":)" +
         outputs + extra + "}]}";
}

std::string leer(const std::string &json, std::vector<ControllerConfig> &list) {
  JsonDocument d;
  std::string error;
  if (deserializeJson(d, json)) return "json";
  return read_controllers(d.as<JsonObjectConst>(), list, error) ? "" : error;
}

Controller armar(const std::string &extra, const char *outputs = R"([{"role":"deshumidificador","direction":"lowers"}])") {
  std::vector<ControllerConfig> list;
  CHECK_EQ(leer(hr(extra, outputs), list), std::string());
  CHECK_EQ(list.size(), 1u);
  return Controller(list.at(0));
}

const char *const kCiclo15 = R"(,"cycle_s":900)";

// Lo que hizo un equipo: arranques, y la tanda y la pausa más cortas entre dos cambios.
struct Equipo {
  bool on{false};
  bool cambio_visto{false};
  uint32_t cambio{0};
  std::vector<uint32_t> arranques;
  uint32_t tanda_min{UINT32_MAX}, pausa_min{UINT32_MAX};
  void ver(bool ahora, uint32_t now) {
    if (ahora == this->on) return;
    if (this->cambio_visto) {
      uint32_t &corta = this->on ? this->tanda_min : this->pausa_min;
      corta = std::min(corta, now - this->cambio);
    }
    if (ahora) this->arranques.push_back(now);
    this->on = ahora;
    this->cambio = now;
    this->cambio_visto = true;
  }
};

// Sala de primer orden con retardo, medida en bandas de error: x' = (K * (carga - prendido) - x) / tau. Con la carga
// igual a la parte del tiempo que anda el equipo, queda en 0. `fuerza` = K / tau: bandas por minuto a pleno.
struct Sala {
  float tau, K, x{0.0f};
  int lado{1};  // 1: el equipo baja la medición; -1: la sube
  std::deque<float> retardo;
  std::vector<CycleEquipment> equipos;
  std::map<std::string, Equipo> hechos;  // por clave ("" = toda la salida)
  SignalTable signals;
  PhaseTable phases;
  uint32_t now{0};
  ControllerStep ultimo;

  explicit Sala(float tau_min = 30, float retardo_min = 5, float fuerza = 0.2f)
      : tau(tau_min), K(std::max(1.5f, fuerza * tau_min)),
        retardo(static_cast<size_t>(retardo_min * static_cast<float>(kMin / kPasoMs)) + 1, 0.0f) {}

  const ControllerStep &leer_valor(Controller &c, float valor, bool dato = true) {
    this->now += kPasoMs;
    if (dato) this->signals.set("clima1/rh", valor, this->now);
    ControllerContext ctx;
    ctx.signals = &this->signals;
    ctx.now_ms = this->now;
    ctx.phase = &this->phases.active();
    ctx.light = LightState::ON;
    ctx.wall_day = 1;
    ctx.sec_of_day = static_cast<int32_t>(this->now / 1000 % 86400);
    if (!this->equipos.empty()) ctx.equipment = {this->equipos};
    this->ultimo = c.step(ctx);
    for (const auto &d : this->ultimo.demands) this->hechos[d.key].ver(d.on, this->now);
    return this->ultimo;
  }
  const ControllerStep &error(Controller &c, float bandas) { return this->leer_valor(c, 50.0f + 5.0f * bandas); }
  float prendido() const {
    float n = 0;
    for (const auto &h : this->hechos) n += h.second.on ? 1.0f : 0.0f;
    return this->hechos.empty() ? 0.0f : n / static_cast<float>(this->hechos.size());
  }
  void paso(Controller &c, float carga) {
    this->error(c, static_cast<float>(this->lado) * this->x);
    this->retardo.push_back(this->prendido());
    const float u = this->retardo.front();
    this->retardo.pop_front();
    this->x += static_cast<float>(kPasoMs) / static_cast<float>(kMin) * (this->K * (carga - u) - this->x) / this->tau;
  }
};

struct Resultado {
  float media{0}, sigma{0}, por_hora{0};
};
// Medio día para asentarse y medio día medido.
Resultado medir(Sala &s, Controller &c, float carga, uint32_t horas = 12) {
  for (uint32_t t = 0; t < 12 * kHora; t += kPasoMs) s.paso(c, carga);
  size_t antes = 0, despues = 0;
  for (const auto &h : s.hechos) antes += h.second.arranques.size();
  double suma = 0, suma2 = 0, n = 0;
  for (uint32_t t = 0; t < horas * kHora; t += kPasoMs) {
    s.paso(c, carga);
    suma += s.x;
    suma2 += static_cast<double>(s.x) * s.x;
    n += 1;
  }
  for (const auto &h : s.hechos) despues += h.second.arranques.size();
  Resultado r;
  r.media = static_cast<float>(suma / n);
  r.sigma = static_cast<float>(std::sqrt(std::max(0.0, suma2 / n - suma / n * suma / n)));
  r.por_hora = static_cast<float>(despues - antes) / static_cast<float>(horas * s.hechos.size());
  return r;
}

// La mayor cantidad de arranques en una hora corrida cualquiera.
size_t mas_en_una_hora(const std::vector<uint32_t> &a) {
  size_t peor = 0;
  for (size_t i = 0; i < a.size(); i++) {
    size_t n = 0;
    while (i + n < a.size() && a[i + n] - a[i] < kHora) n++;
    peor = std::max(peor, n);
  }
  return peor;
}

}  // namespace

// ---- Config ----

TEST_CASE("ciclo fijo: sin cycle_s, o en 0, el controlador es el de siempre") {
  std::vector<ControllerConfig> viejo, cero;
  CHECK_EQ(leer(hr(""), viejo), std::string());
  CHECK_EQ(leer(hr(R"(,"cycle_s":0)"), cero), std::string());
  CHECK_EQ(viejo.at(0).cycle_ms, 0u);
  CHECK_EQ(cero.at(0).cycle_ms, 0u);
  JsonDocument d;
  write_controllers(d.to<JsonObject>(), viejo);
  CHECK(d["controllers"][0]["cycle_s"].isNull());
  // Prende en el borde de arriba, para en el de abajo, y no informa duty.
  Controller c(viejo.at(0));
  Sala s;
  for (const auto &p : std::vector<std::pair<float, bool>>{{0.4f, false}, {0.5f, true}, {0.0f, true}, {-0.4f, true}, {-0.5f, false}, {0.4f, false}}) {
    const ControllerStep &paso = s.error(c, p.first);
    CHECK_EQ(paso.demands.at(0).on, p.second);
    CHECK(paso.demands.at(0).key.empty());
    CHECK(std::isnan(paso.duty));
  }
}

TEST_CASE("ciclo fijo: cycle_s va de 600 a 3600, no es para CO2 ni para salidas opuestas, y se guarda") {
  for (const char *mal : {"1", "599", "3601", "-900", "true", R"("900")", "null", "{}"}) {
    std::vector<ControllerConfig> list;
    const std::string error = leer(hr(std::string(R"(,"cycle_s":)") + mal), list);
    CHECK(error.find("el ciclo fijo tiene que ser 0 o de 600 a 3600 s") != std::string::npos);
  }
  for (const char *bien : {"600", "900", "3600"}) {
    std::vector<ControllerConfig> list, vuelta;
    CHECK_EQ(leer(hr(std::string(R"(,"cycle_s":)") + bien), list), std::string());
    JsonDocument d;
    write_controllers(d.to<JsonObject>(), list);
    std::string error;
    CHECK(read_controllers(d.as<JsonObjectConst>(), vuelta, error));
    CHECK_EQ(vuelta.at(0).cycle_ms, static_cast<uint32_t>(std::stoi(bien)) * 1000u);
  }
  const char *const opuestas = R"([{"role":"deshumidificador","direction":"lowers"},{"role":"humidificador","direction":"raises"}])";
  std::vector<ControllerConfig> list;
  CHECK(leer(hr(kCiclo15, opuestas), list).find("no admite salidas que suben y salidas que bajan") != std::string::npos);
  CHECK_EQ(leer(hr(R"(,"cycle_s":0)", opuestas), list), std::string());
  const char *const valvula = R"([{"role":"co2_valvula","direction":"raises"}])";
  CHECK(leer(hr(kCiclo15, valvula, "co2"), list).find("el CO2 no lleva ciclo fijo") != std::string::npos);
}

// ---- El lazo ----

TEST_CASE("ciclo fijo: estable y centrado con salas de 10 a 90 min y hasta 5 min de retardo") {
  for (float tau : {10.0f, 30.0f, 90.0f})
    for (float retardo : {0.0f, 5.0f})
      for (float fuerza : {0.1f, 0.2f})
        for (float carga : {0.2f, 0.5f, 0.8f}) {
          Sala s(tau, retardo, fuerza);
          Controller c = armar(kCiclo15);
          const Resultado r = medir(s, c, carga);
          const bool bien = std::fabs(r.media) < 0.05f && r.sigma < 0.32f && r.por_hora <= 4.01f;
          if (!bien)
            std::printf("      tau %.0f retardo %.0f fuerza %.1f carga %.1f: media %.2f sigma %.2f arranques/h %.1f\n",
                        static_cast<double>(tau), static_cast<double>(retardo), static_cast<double>(fuerza),
                        static_cast<double>(carga), static_cast<double>(r.media), static_cast<double>(r.sigma),
                        static_cast<double>(r.por_hora));
          CHECK(bien);
        }
}

TEST_CASE("ciclo fijo: con un equipo lento y 5 min de retardo, menos de 0,6 de la dispersión de la histéresis") {
  for (float tau : {30.0f, 90.0f})
    for (float carga : {0.2f, 0.5f, 0.8f}) {
      Sala a(tau, 5, 0.2f), b(tau, 5, 0.2f);
      Controller ciclo = armar(kCiclo15), histeresis = armar("");
      const Resultado rc = medir(a, ciclo, carga), rh = medir(b, histeresis, carga);
      CHECK(rh.sigma > 0.45f);  // la histéresis se pasa de la banda (±0,5) por el retardo
      CHECK(rc.sigma < 0.6f * rh.sigma);
      CHECK(rc.por_hora > rh.por_hora);  // el precio: más arranques, siempre dentro del tope
      CHECK(rc.por_hora <= 4.01f);
    }
}

TEST_CASE("ciclo fijo: aprende la carga aunque arranque lejos de medio ciclo") {
  for (float carga : {0.2f, 0.8f}) {
    Sala s(30, 5, 0.2f);
    Controller c = armar(kCiclo15);
    medir(s, c, carga);
    CHECK_NEAR(s.ultimo.duty, carga, 0.06);
  }
}

// ---- Arranques, tanda y pausa ----

TEST_CASE("ciclo fijo: con la carga saltando, nunca más de 60/ciclo arranques por hora ni tandas o pausas de menos del mínimo") {
  for (uint32_t cycle_s : {600u, 900u, 3600u})
    for (uint32_t minimo_s : {0u, 300u}) {
      Sala s(10, 0, 0.6f);  // sala nerviosa: entra y sale de «lejos» todo el tiempo
      s.equipos = {{"deshu", minimo_s * 1000u, minimo_s * 1000u}};
      Controller c = armar(R"(,"cycle_s":)" + std::to_string(cycle_s));
      uint32_t azar = 12345;
      float carga = 0.5f;
      size_t lejos = 0;
      for (uint32_t t = 0; t < 48 * kHora; t += kPasoMs) {
        azar = azar * 1103515245u + 12345u;
        if ((azar >> 16) % 40u == 0) carga = static_cast<float>((azar >> 8) % 101u) / 100.0f;
        s.paso(c, carga);
        lejos += s.ultimo.duty == 1.0f || s.ultimo.duty == 0.0f ? 1 : 0;
      }
      const Equipo &e = s.hechos.at("deshu");
      const uint32_t minimo = std::max(180u, minimo_s) * 1000u;
      CHECK(lejos > 100);
      CHECK(e.arranques.size() > 20);
      CHECK(mas_en_una_hora(e.arranques) <= 3600u / cycle_s);
      CHECK(e.tanda_min >= minimo);
      CHECK(e.pausa_min >= minimo);
    }
}

TEST_CASE("ciclo fijo: una tanda de menos del mínimo se acumula para el ciclo siguiente") {
  Sala s(30, 0, 0.2f);
  Controller c = armar(kCiclo15);
  const Resultado r = medir(s, c, 0.08f);  // 72 s por ciclo: no llega a los 3 min
  CHECK(r.por_hora < 3.0f);
  CHECK(r.por_hora > 0.5f);
  CHECK(s.hechos.at("").tanda_min >= 180000u);
  CHECK(std::fabs(r.media) < 0.15f);
}

TEST_CASE("ciclo fijo: con el duty quieto por debajo del mínimo, prende cada tanto y en total anda lo pedido") {
  Sala s;
  Controller c = armar(kCiclo15);
  for (uint32_t t = 0; t < 9 * 15 * kMin; t += kPasoMs) s.error(c, -0.9f);  // baja a un 10 %: menos de 3 min por ciclo
  for (uint32_t t = 0; t < 2 * 15 * kMin; t += kPasoMs) s.error(c, 0.0f);
  const float duty = s.ultimo.duty;
  CHECK(duty > 0.03f);
  CHECK(duty * 15.0f < 3.0f);
  float prendido = 0, pasos = 0;
  for (uint32_t t = 0; t < 12 * kHora; t += kPasoMs, pasos += 1) prendido += s.error(c, 0.0f).demands.at(0).on ? 1.0f : 0.0f;
  CHECK_EQ(s.ultimo.duty, duty);
  CHECK_NEAR(prendido / pasos, duty, 0.015);
  CHECK(s.hechos.at("").tanda_min >= 180000u);
}

TEST_CASE("ciclo fijo: cerca de 100 % queda prendido sin cortes, y a plena carga no para nunca") {
  Sala s(30, 5, 0.2f);
  Controller c = armar(kCiclo15);
  const Resultado r = medir(s, c, 0.93f);
  CHECK(r.por_hora < 3.0f);  // no corta en todos los ciclos
  CHECK(s.hechos.at("").pausa_min >= 180000u);
  Sala llena(30, 5, 0.2f);
  Controller d = armar(kCiclo15);
  CHECK_EQ(medir(llena, d, 1.0f).por_hora, 0.0f);
  CHECK(llena.hechos.at("").on);
}

// ---- Lejos del objetivo ----

TEST_CASE("ciclo fijo: a más de una banda queda fijo, y al volver retoma el PI sin salto") {
  Sala s;
  Controller c = armar(kCiclo15);
  medir(s, c, 0.5f);
  const float antes = s.ultimo.duty;
  CHECK_NEAR(antes, 0.5, 0.05);
  // Lejos por arriba: prende apenas lo dejan la pausa y el arranque anterior, y no para más.
  uint32_t t = 0;
  while (!s.error(c, 1.5f).demands.at(0).on && t < 900000) t += kPasoMs;
  CHECK(t < 900000);
  CHECK_EQ(s.ultimo.duty, 1.0f);
  CHECK_EQ(s.ultimo.cycle_left_ms, 0u);
  for (int i = 0; i < 60; i++) CHECK(s.error(c, 1.5f).demands.at(0).on);  // 10 min más que cualquier tanda de medio ciclo
  CHECK(s.error(c, 0.6f).demands.at(0).on);
  CHECK_EQ(s.ultimo.duty, 1.0f);  // todavía lejos: vuelve recién a media banda
  s.error(c, 0.4f);
  CHECK(std::fabs(s.ultimo.duty - antes) < 0.15f);
  CHECK(s.ultimo.demands.at(0).on);  // lo que venía prendido es la tanda de este ciclo
  CHECK(s.ultimo.cycle_left_ms > 0u);
  // Lejos por abajo: apaga ya, sin esperar el fin del ciclo.
  for (int i = 0; i < 18; i++) s.error(c, 0.4f);
  CHECK(s.ultimo.demands.at(0).on);
  CHECK(!s.error(c, -1.5f).demands.at(0).on);
  CHECK_EQ(s.ultimo.duty, 0.0f);
  for (int i = 0; i < 180; i++) CHECK(!s.error(c, -1.5f).demands.at(0).on);
}

TEST_CASE("ciclo fijo: ciclos enteros lejos del objetivo también corrigen el duty") {
  Sala s;
  Controller c = armar(kCiclo15);
  medir(s, c, 0.5f);
  const float antes = s.ultimo.duty;
  for (uint32_t t = 0; t < kHora; t += kPasoMs) s.error(c, 1.5f);
  s.error(c, 0.4f);
  CHECK(s.ultimo.duty > antes + 0.1f);
}

// ---- Sin dato ----

TEST_CASE("ciclo fijo: sin dato conserva lo pedido durante la espera y después apaga, como siempre") {
  Sala s;
  Controller c = armar(kCiclo15);
  while (!s.error(c, 0.0f).demands.at(0).on) CHECK(s.now < kHora);
  const uint32_t ultimo_dato = s.now;
  bool apagado = false;
  while (s.now - ultimo_dato < 2 * kHora) {
    const ControllerStep &paso = s.leer_valor(c, 0.0f, false);
    if (!paso.no_data) continue;
    CHECK(std::isnan(paso.duty));
    apagado = apagado || (!paso.demands.empty() && !paso.demands.at(0).on);
    // En la espera no pide nada nuevo; después, apagado y nunca un arranque.
    CHECK(paso.demands.empty() || !paso.demands.at(0).on);
  }
  CHECK(apagado);
  // Vuelve el dato con el valor apenas pasado: sigue apagado, hace primero la pausa, y el duty es el que tenía.
  s.error(c, -0.2f);
  CHECK(!s.ultimo.demands.at(0).on);
  CHECK_NEAR(s.ultimo.duty, 0.5, 0.01);
}

// ---- Dos equipos ----

TEST_CASE("ciclo fijo: dos equipos andan lo mismo, desfasados medio ciclo, también si suben la medición") {
  for (int lado : {1, -1}) {
    Sala s(30, 5, 0.2f);
    s.lado = lado;
    s.equipos = {{"a", 0, 0}, {"b", 0, 0}};
    Controller c = armar(kCiclo15, lado > 0 ? R"([{"role":"deshumidificador","direction":"lowers"}])"
                                            : R"([{"role":"humidificador","direction":"raises"}])");
    const Resultado r = medir(s, c, 0.5f);
    CHECK(std::fabs(r.media) < 0.05f);
    CHECK(r.sigma < 0.1f);  // las dos tandas se tapan entre ellas
    const Equipo &a = s.hechos.at("a"), &b = s.hechos.at("b");
    CHECK(a.arranques.size() > 40 && b.arranques.size() > 40);
    const uint32_t desfase = (b.arranques.back() - a.arranques.back() + 900000u) % 900000u;
    CHECK(desfase >= 420000u && desfase <= 480000u);
    CHECK(mas_en_una_hora(a.arranques) <= 4u && mas_en_una_hora(b.arranques) <= 4u);
  }
}

// ---- Guardar, vuelta del reloj ----

TEST_CASE("ciclo fijo: guardar otra cosa del controlador no mueve el duty ni la fase; cambiar el largo sólo la fase") {
  Sala s;
  Controller c = armar(kCiclo15);
  medir(s, c, 0.8f);
  while (s.ultimo.cycle_left_ms < 400000u || s.ultimo.cycle_left_ms > 500000u) s.paso(c, 0.8f);
  const ControllerStep antes = s.ultimo;
  Controller igual = armar(std::string(kCiclo15) + R"(,"name":"otro")");
  igual.inherit_state(c);
  s.paso(igual, 0.8f);
  CHECK_NEAR(s.ultimo.duty, antes.duty, 0.001);
  CHECK_EQ(s.ultimo.cycle_left_ms, antes.cycle_left_ms - kPasoMs);
  CHECK_EQ(s.ultimo.demands.at(0).on, antes.demands.at(0).on);
  Controller largo = armar(R"(,"cycle_s":1800)");
  largo.inherit_state(igual);
  s.paso(largo, 0.8f);
  CHECK_NEAR(s.ultimo.duty, 0.8, 0.1);
  CHECK(s.ultimo.cycle_left_ms > 900000u);
  // Y al apagar el modo vuelve la histéresis con lo que estaba pedido.
  Controller sin = armar("");
  sin.inherit_state(largo);
  const bool pedido = s.ultimo.demands.at(0).on;
  CHECK_EQ(s.error(sin, 0.0f).demands.at(0).on, pedido);
  CHECK(std::isnan(s.ultimo.duty));
}

TEST_CASE("ciclo fijo: la vuelta del contador de 49 días no mueve ningún arranque") {
  Sala a;
  Controller ca = armar(kCiclo15);
  medir(a, ca, 0.5f);
  const auto &esperados = a.hechos.at("").arranques;
  // La vuelta cae dentro de lo medido; con tres corrimientos, alguna cae en plena tanda.
  for (uint32_t corrimiento_s : {0u, 300u, 600u}) {
    const uint32_t desde = 0u - (14 * kHora - corrimiento_s * 1000u + 5000u);
    Sala b;
    b.now = desde;
    Controller cb = armar(kCiclo15);
    medir(b, cb, 0.5f);
    const auto &hechos = b.hechos.at("").arranques;
    CHECK_EQ(hechos.size(), esperados.size());
    bool iguales = hechos.size() == esperados.size();
    for (size_t i = 0; iguales && i < hechos.size(); i++) iguales = hechos[i] - desde == esperados[i];
    CHECK(iguales);
  }
}

// ---- En el master ----

namespace {

struct Banco {
  cptest::FakeLog log;
  Master m{nullptr, &log, nullptr};
  uint32_t ms = 1000;
  int64_t seg = 10 * 3600;
  std::map<std::string, bool> ordenes;  // la última orden que salió a cada salida
  Banco() {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"switch/Salida 1","key":"pot1/s1","role":"deshumidificador"},
      {"entity":"switch/Salida 2","key":"pot1/s2","role":"deshumidificador"},
      {"entity":"sensor/HR","key":"clima1/rh"}]})").status, 200);
  }
  WallTime pared() const { return cptest::at_second(this->seg); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, this->pared(), ms);
  }
  void numero(const std::string &name, int value) {
    m.on_esphome_event("pot1", {"state", "{\"id\":\"number/" + name + "\",\"name\":\"" + name + "\",\"value\":" + std::to_string(value) +
        ",\"min_value\":\"0\",\"max_value\":\"7200\",\"step\":\"1\",\"mode\":0,\"uom\":\"s\",\"entity_category\":1}", ""}, this->pared(), ms);
  }
  // Con HR `valor` durante `segundos`; devuelve /state.
  JsonDocument estado(uint32_t segundos, float valor) {
    for (uint32_t i = 0; i < segundos; ++i) {
      ms += 1000;
      seg += 1;
      m.room().on_sensor("clima1/rh", valor, ms, this->pared());
      m.tick(this->pared(), ms);
      for (const auto &r : m.take_outbox())
        for (const char *n : {"1", "2"}) {
          const std::string salida = std::string("/switch/Salida%20") + n + "/turn_";
          if (r.path.rfind(salida, 0) != 0) continue;
          const bool on = ordenes[n] = r.path.rfind(salida + "on", 0) == 0;
          m.on_esphome_event("pot1", {"state", std::string(R"({"id":"switch/Salida )") + n + R"(","name":"Salida )" + n +
              (on ? R"(","state":"ON","value":true})" : R"(","state":"OFF","value":false})"), ""}, this->pared(), ms);
        }
    }
    JsonDocument d;
    CHECK(!deserializeJson(d, m.api("GET", "/cp/api/state", "", "", this->pared(), ms).body));
    return d;
  }
  bool pedida(const char *n) const {
    const auto it = this->ordenes.find(n);
    return it != this->ordenes.end() && it->second;
  }
};

}  // namespace

TEST_CASE("ciclo fijo en el master: 400 con mensaje, y /state muestra duty y cycle_left_s sólo con el modo") {
  Banco b;
  const ApiResponse mal = b.post("controllers", hr(R"(,"cycle_s":300)"));
  CHECK_EQ(mal.status, 400);
  CHECK(mal.body.find("de 600 a 3600 s") != std::string::npos);
  CHECK_EQ(b.post("controllers", hr("")).status, 200);
  JsonDocument d = b.estado(5, 50.0f);
  CHECK(d["controllers"][0]["duty"].isNull());
  CHECK(d["controllers"][0]["cycle_left_s"].isNull());
  CHECK_EQ(b.post("controllers", hr(kCiclo15)).status, 200);
  d = b.estado(400, 50.0f);
  CHECK_EQ(d["controllers"][0]["duty"].as<int>(), 50);
  CHECK(d["controllers"][0]["cycle_left_s"].as<int>() > 0);
  CHECK(d["controllers"][0]["cycle_left_s"].as<int>() <= 900);
  // Un rol sin ninguna salida asignada: mide y no pide nada.
  CHECK_EQ(b.post("controllers", hr(kCiclo15, R"([{"role":"humidificador","direction":"raises"}])")).status, 200);
  d = b.estado(1200, 40.0f);
  CHECK_EQ(d["controllers"][0]["why"].as<std::string>(), std::string("out_of_band"));
  CHECK(!b.pedida("1") && !b.pedida("2"));
}

TEST_CASE("ciclo fijo en el master: los dos equipos de un rol se piden por separado, y uno que deja de tomarse se suelta") {
  Banco b;
  CHECK_EQ(b.post("controllers", hr(kCiclo15)).status, 200);
  bool juntos = false, solo1 = false, solo2 = false;
  for (int i = 0; i < 120; ++i) {
    b.estado(30, 50.0f);
    const bool s1 = b.pedida("1"), s2 = b.pedida("2");
    solo1 = solo1 || (s1 && !s2);
    solo2 = solo2 || (s2 && !s1);
    juntos = juntos || (s1 && s2 && i > 60);
  }
  CHECK(solo1);
  CHECK(solo2);
  CHECK(!juntos);  // a 50 % las tandas no se pisan
  while (!b.pedida("2") && b.ms < 3 * kHora) b.estado(10, 50.0f);
  CHECK(b.pedida("2"));
  CHECK_EQ(b.post("controllers", hr(kCiclo15, R"([{"role":"deshumidificador","direction":"lowers","keys":["pot1/s1"]}])")).status, 200);
  b.estado(5, 50.0f);
  CHECK(!b.pedida("2"));
}

TEST_CASE("ciclo fijo en el master: Manual manda sobre el ciclo, y al vencer se respeta la pausa del equipo") {
  Banco b;
  CHECK_EQ(b.post("controllers", hr(kCiclo15, R"([{"role":"deshumidificador","direction":"lowers","keys":["pot1/s1"]}])")).status, 200);
  const auto hasta = [&b](bool prendida) {
    const uint32_t desde = b.ms;
    while (b.pedida("1") != prendida && b.ms - desde < kHora) b.estado(5, 50.0f);
    CHECK_EQ(b.pedida("1"), prendida);
    return (b.ms - desde) / 1000;
  };
  hasta(true);
  for (bool on : {false, true}) {  // 40 min cubren más de dos ciclos: sin Manual habría cambiado
    CHECK_EQ(b.post("manual", std::string(R"({"output":"pot1/s1","minutes":40,"on":)") + (on ? "true}" : "false}")).status, 200);
    b.estado(60, 50.0f);
    for (int i = 0; i < 225; ++i) {
      b.estado(10, 50.0f);
      CHECK_EQ(b.pedida("1"), on);
    }
    hasta(!on);  // venció: el ciclo vuelve a mandar
  }
  hasta(true);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/s1","minutes":1,"on":false})").status, 200);
  b.estado(5, 50.0f);
  CHECK(!b.pedida("1"));
  CHECK(hasta(true) >= 170);  // de fábrica, 180 s apagado
}

TEST_CASE("ciclo fijo en el master: usa «min prendido» y «min apagado» que publica el nodo") {
  // El primer arranque espera la pausa mínima del equipo: 180 s de fábrica, o la que publica el nodo.
  for (int minimo : {0, 1200}) {
    Banco b;
    if (minimo > 0) {
      b.numero("Salida 1 min prendido", 300);
      b.numero("Salida 1 min apagado", minimo);
    }
    CHECK_EQ(b.post("controllers", hr(kCiclo15, R"([{"role":"deshumidificador","direction":"lowers","keys":["pot1/s1"]}])")).status, 200);
    const uint32_t desde = b.ms;
    while (!b.pedida("1") && b.ms - desde < 3 * kHora) b.estado(10, 50.0f);
    const uint32_t espera_s = (b.ms - desde) / 1000;
    CHECK(b.pedida("1"));
    CHECK(espera_s >= (minimo > 0 ? 1200u : 180u));
    CHECK(espera_s <= (minimo > 0 ? 1800u : 600u));
  }
}
