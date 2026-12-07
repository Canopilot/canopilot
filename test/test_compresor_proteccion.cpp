// Protección del compresor del master. Cada salida compresora trae «protection» prendida de fábrica. Con un nodo que
// no sabe proteger (sin guarda), el master mismo no deja salir un ON hasta que pasaron 180 s desde el último OFF.
// Con la protección sacada no retiene nada, y a un nodo con «piso apagado» le pide 0.
#include <algorithm>
#include <map>
#include <ArduinoJson.h>
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
using namespace cp;
namespace {

struct Memoria : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false; out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};

JsonDocument parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }

SseEvent numero(const std::string &name, int value) {
  const std::string data = "{\"id\":\"number/" + name + "\",\"name\":\"" + name + "\",\"value\":" + std::to_string(value) + "," +
      "\"min_value\":\"0\",\"max_value\":\"7200\",\"step\":\"1\",\"mode\":0,\"uom\":\"s\",\"entity_category\":1}";
  return {"state", data, ""};
}
SseEvent estado(bool on) {
  return {"state", std::string("{\"id\":\"switch/Salida 1\",\"name\":\"Salida 1\",\"state\":\"") + (on ? "ON" : "OFF") +
      "\",\"value\":" + (on ? "true" : "false") + "}", ""};
}

const char *const kPrender = "/switch/Salida%201/turn_on";
const char *const kApagar = "/switch/Salida%201/turn_off";
const char *const kSalida = "pot1/salida1";
const char *const kMotivoMaster = "protección del master: compresor apagado hace menos de 3 min";

std::string equipo(const char *rol, const char *protection) {
  return std::string(R"({"id":"pot1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"pot1/salida1","role":")") + rol +
      R"(")" + protection + R"(},{"entity":"sensor/T","key":"pot1/temp"}]})";
}
// Cada regla dispara al cruzar su umbral: hace falta una lectura anterior del otro lado.
const char *const kRegla = R"({"rules":[
  {"id":"arranque","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},"do":[{"kind":"switch","output":"pot1/salida1","on":true}]},
  {"id":"parada","when":{"kind":"sensor","key":"pot1/temp","compare":"below","value":22},"do":[{"kind":"switch","output":"pot1/salida1","on":false}]}]})";

// Un compresor en un nodo, con una regla que lo prende cuando el sensor pasa de 25 y otra que lo apaga al bajar de 22. `nodo_con_piso`: el nodo publica
// «piso apagado» (guarda FLOOR); si no, no publica ninguna protección (sin guarda).
struct Banco {
  Memoria s;
  cptest::FakeLog log;
  Master m{&s, &log, nullptr};
  WallTime wall = cptest::at(10, 0);
  uint32_t ms = 1000;
  std::vector<HttpRequest> salidas;
  float temp = 20.0f;
  Banco() = default;
  ApiResponse post(const std::string &path, const std::string &body) { return m.api("POST", "/cp/api/" + path, "", body, wall, ms); }
  std::string get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall, ms).body; }
  void arrancar(const char *rol = "deshumidificador", const char *protection = "", bool nodo_con_piso = false) {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})").status, 200);
    CHECK_EQ(post("devices/confirm", equipo("", "")).status, 200);
    if (nodo_con_piso) {
      for (const char *p : {"min prendido", "min apagado", "max prendido", "descanso"})
        m.on_esphome_event("pot1", numero(std::string("Salida 1 ") + p, 0), wall, ms);
      m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 180), wall, ms);
    }
    CHECK_EQ(post("devices/confirm", equipo(rol, protection)).status, 200);
    CHECK_EQ(post("rules", kRegla).status, 200);
    recoger();
  }
  void recoger() { for (auto &r : m.take_outbox()) salidas.push_back(std::move(r)); }
  void observar(bool on) { m.on_esphome_event("pot1", estado(on), wall, ms); }
  // Avanza `segundos` de a uno con el sensor en `t`; deja lo que salió en `salidas`.
  void paso(uint32_t segundos, float t) {
    temp = t;
    for (uint32_t i = 0; i < segundos; ++i) {
      ms += 1000;
      m.room().on_sensor("pot1/temp", temp, ms, wall);
      m.tick(wall, ms);
      recoger();
    }
  }
  bool salio(const char *path) const {
    return std::any_of(salidas.begin(), salidas.end(), [&](const HttpRequest &r) { return r.path == path; });
  }
  bool salio_piso(int valor) const { return salio(("/number/Salida%201%20piso%20apagado/set?value=" + std::to_string(valor)).c_str()); }
  void olvidar() { salidas.clear(); }
  bool esperando() { return m.room().output_waiting_protection(kSalida); }
  size_t eventos(const std::string &value) const {
    return static_cast<size_t>(std::count_if(log.records.begin(), log.records.end(), [&](const LogRecord &r) {
      return r.kind == LogKind::EVENT && r.id == kSalida && r.value == value;
    }));
  }
  // «protection» del link de la salida, como lo ve la API (ausente = prendida).
  bool proteccion_api() {
    const auto doc = parse(get("devices"));
    for (JsonVariantConst d : doc["devices"].as<JsonArrayConst>())
      for (JsonVariantConst l : d["links"].as<JsonArrayConst>())
        if (l["key"] == kSalida) return !l["protection"].is<bool>() || l["protection"].as<bool>();
    CHECK(false);
    return true;
  }
  // Lectura (GET) del piso apagado de la salida, si salió. Ojo: apunta dentro de `salidas`.
  const HttpRequest *lectura_piso() const {
    for (const auto &r : salidas)
      if (r.method == "GET" && r.path == "/number/Salida%201%20piso%20apagado") return &r;
    return nullptr;
  }
  // Escrituras (POST) del piso apagado que salieron desde la última vez que se olvidó.
  size_t escrituras_piso() const {
    return static_cast<size_t>(std::count_if(salidas.begin(), salidas.end(), [](const HttpRequest &r) {
      return r.method == "POST" && r.path.rfind("/number/Salida%201%20piso%20apagado/set", 0) == 0;
    }));
  }
  // `read` de la fila del piso en `protection_updates` (fila: si existe; devuelve false si es null o no hay fila).
  bool leido_piso(float &valor, bool &fila) {
    const auto doc = parse(get("devices"));
    fila = false;
    for (JsonVariantConst d : doc["devices"].as<JsonArrayConst>())
      for (JsonVariantConst u : d["protection_updates"].as<JsonArrayConst>())
        if (u["entity"] == "number/Salida 1 piso apagado") {
          fila = true;
          if (u["read"].isNull()) return false;
          valor = u["read"].as<float>();
          return true;
        }
    return false;
  }
};

}  // namespace

// Regresiones de la protección del compresor.
TEST_CASE("compresor: unknown prendido y vuelta OFF reinician los 180 s") {
  Banco b; b.arrancar(); b.observar(false); b.paso(200, 20);
  b.paso(1, 30); CHECK(b.salio(kPrender)); b.observar(true);
  b.m.room().on_device_unknown(kSalida, b.ms);
  b.m.room().forget_sent(kSalida);
  b.paso(170, 30);
  b.observar(false); b.olvidar();
  b.paso(179, 30); CHECK(!b.salio(kPrender));
  b.paso(1, 30); CHECK(b.salio(kPrender));
}

TEST_CASE("compresor: silencio prendido y vuelta OFF reinician los 180 s") {
  Banco b; b.arrancar(); b.observar(false); b.paso(200, 23);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":true})").status, 200);
  b.paso(1, 23); CHECK(b.salio(kPrender)); b.observar(true);
  b.paso(400, 23);
  bool on = false; CHECK(!b.m.room().observed(kSalida, on));
  b.observar(false); b.olvidar();
  b.paso(179, 23); CHECK(!b.salio(kPrender));
  b.paso(1, 23); CHECK(b.salio(kPrender));
}

TEST_CASE("compresor: repetir OFF conocido no posterga el vencimiento") {
  Banco b; b.arrancar(); b.observar(false); b.paso(200, 20);
  b.paso(1, 30); b.observar(true);
  b.paso(1, 20); b.observar(false); b.olvidar();
  b.paso(100, 30); b.observar(false);
  b.paso(79, 30); CHECK(!b.salio(kPrender));
  b.paso(1, 30); CHECK(b.salio(kPrender));
}

namespace {
struct BancoIr {
  cptest::FakeLog log;
  Master m{nullptr, &log, nullptr};
  WallTime wall = cptest::at(10, 0);
  uint32_t ms = 1000;
  std::vector<HttpRequest> salidas;
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall, ms);
  }
  BancoIr() {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"pot1","driver":"esphome","host":"127.0.0.8"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"pot1","kind":"potencia","links":[
      {"entity":"climate/Aire","key":"pot1/aire","role":"aire"},
      {"entity":"switch/Aux","key":"pot1/aux","role":"extractor"},
      {"entity":"sensor/T","key":"pot1/temp"}]})").status, 200);
    // R4 (aire único): un climate/ con rol aire lo maneja la página Aire, que lo mantiene prendido en frío y sumaría sus
    // órdenes a las que cuentan estos casos. Con un nodo Aire el que manda es el nodo (prioridad nodo > climate/) y
    // este climate/ queda afuera: sigue siendo compresor y lo mueven sólo las reglas, que es lo que se prueba.
    // Las órdenes del nodo no llevan «mode=»; las aserciones quedan iguales.
    CHECK_EQ(post("devices/add", R"({"id":"aire1","driver":"esphome","host":"127.0.0.9"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"aire1","kind":"aire","links":[
      {"entity":"switch/Aire","key":"aire1/aire","role":"aire","apagar_sin_dueno":false}]})").status, 200);
    CHECK_EQ(post("rules", R"({"rules":[
      {"id":"frio","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},"do":[{"kind":"ir","output":"pot1/aire","mode":"cool","temp":20}]},
      {"id":"calor","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":35},"do":[{"kind":"ir","output":"pot1/aire","mode":"heat","temp":24}]},
      {"id":"parar","when":{"kind":"sensor","key":"pot1/temp","compare":"below","value":22},"do":[{"kind":"ir","output":"pot1/aire","mode":"off"}]}]})").status, 200);
    m.take_outbox();
  }
  void paso(uint32_t segundos, float temp) {
    for (uint32_t i = 0; i < segundos; ++i) {
      ms += 1000;
      m.room().on_sensor("pot1/temp", temp, ms, wall);
      m.tick(wall, ms);
      for (auto &r : m.take_outbox()) salidas.push_back(std::move(r));
    }
  }
  size_t modos(const std::string &mode) const {
    return std::count_if(salidas.begin(), salidas.end(), [&](const HttpRequest &r) {
      return r.path.find("mode=" + mode) != std::string::npos;
    });
  }
  void observar(const std::string &mode) {
    m.on_esphome_event("pot1", {"state", "{\"id\":\"climate/Aire\",\"mode\":\"" + mode + "\"}", ""}, wall, ms);
  }
};
}  // namespace

TEST_CASE("compresor: IR directa retenida sale sola a los 180 s una vez") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30);
  b.paso(178, 30); CHECK_EQ(b.modos("COOL"), 0U);
  b.paso(1, 30); CHECK_EQ(b.modos("COOL"), 1U);
  b.paso(20, 30); CHECK_EQ(b.modos("COOL"), 1U);
}

TEST_CASE("compresor: otra IR reemplaza el ON retenido de la misma salida") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30); b.paso(1, 40);
  b.paso(177, 40); CHECK_EQ(b.modos("HEAT"), 0U);
  b.paso(1, 40);
  CHECK_EQ(b.modos("COOL"), 0U); CHECK_EQ(b.modos("HEAT"), 1U);
}

TEST_CASE("compresor: IR OFF cancela el ON retenido y sale sin demora") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30); b.paso(1, 20);
  CHECK_EQ(b.modos("OFF"), 1U); CHECK_EQ(b.modos("COOL"), 0U);
  b.paso(200, 23); CHECK_EQ(b.modos("COOL"), 0U);
}

TEST_CASE("compresor: manual OFF cancela una IR retenida") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/aire","on":false})").status, 200);
  b.paso(1, 30); CHECK(b.modos("OFF") > 0);
  b.paso(200, 30); CHECK_EQ(b.modos("COOL"), 0U);
}

TEST_CASE("compresor: una orden para otra salida conserva la IR retenida") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/aux","on":false})").status, 200);
  b.paso(178, 30); CHECK_EQ(b.modos("COOL"), 0U);
  b.paso(1, 30); CHECK_EQ(b.modos("COOL"), 1U);
}

TEST_CASE("compresor: manual ON reemplaza la IR retenida con la nueva consigna") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/aire","on":true,"mode":"heat","temp":24})").status, 200);
  b.paso(178, 30); CHECK_EQ(b.modos("HEAT"), 0U);
  b.paso(1, 30); CHECK_EQ(b.modos("HEAT"), 1U); CHECK_EQ(b.modos("COOL"), 0U);
}

TEST_CASE("compresor: soltar un manual inexistente conserva la IR retenida de la regla") {
  BancoIr b; b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.post("auto", R"({"output":"pot1/aire"})").status, 200);
  b.paso(178, 30); CHECK_EQ(b.modos("COOL"), 0U);
  b.paso(1, 30); CHECK_EQ(b.modos("COOL"), 1U);
}

TEST_CASE("compresor: OFF posterior en el mismo tick cancela IR retenida") {
  BancoIr b;
  CHECK_EQ(b.post("rules", R"({"rules":[{"id":"dos","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},"do":[
    {"kind":"ir","output":"pot1/aire","mode":"cool","temp":20},
    {"kind":"ir","output":"pot1/aire","mode":"off"}]}]})").status, 200);
  b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.modos("OFF"), 1U);
  b.paso(200, 30); CHECK_EQ(b.modos("COOL"), 0U);
}

TEST_CASE("compresor: switch OFF posterior en el mismo tick reemplaza IR retenida") {
  BancoIr b;
  CHECK_EQ(b.post("rules", R"({"rules":[{"id":"dos","when":{"kind":"sensor","key":"pot1/temp","compare":"above","value":25},"do":[
    {"kind":"ir","output":"pot1/aire","mode":"cool","temp":20},
    {"kind":"switch","output":"pot1/aire","on":false}]}]})").status, 200);
  b.paso(1, 20); b.paso(1, 30);
  CHECK_EQ(b.modos("OFF"), 1U);
  b.paso(200, 30); CHECK_EQ(b.modos("COOL"), 0U);
}

TEST_CASE("compresor: manual ON responde ok y sale solo al vencer la retencion") {
  Banco b; b.arrancar(); b.observar(false); b.paso(200, 23);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":true})").status, 200);
  b.paso(1, 23); b.observar(true);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":false})").status, 200);
  b.paso(1, 23); CHECK(b.salio(kApagar)); b.observar(false); b.olvidar();
  b.paso(60, 23);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":true})").status, 200);
  b.paso(119, 23); CHECK(!b.salio(kPrender));
  b.paso(1, 23); CHECK(b.salio(kPrender));
}

TEST_CASE("compresor: manual OFF reemplaza el manual ON retenido sin demora") {
  Banco b; b.arrancar(); b.observar(false); b.paso(1, 23);
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":true})").status, 200);
  b.paso(1, 23); CHECK(!b.salio(kPrender));
  CHECK_EQ(b.post("manual", R"({"output":"pot1/salida1","on":false})").status, 200);
  b.paso(1, 23); CHECK(b.salio(kApagar));
  b.paso(200, 23); CHECK(!b.salio(kPrender));
}

TEST_CASE("compresor: tiempo anterior al boot no vence la retencion") {
  Room r(nullptr, nullptr, nullptr); auto wall = cptest::at(10, 0);
  r.tick(wall, 1000);
  r.set_master_guard({"comp"}, 180000, 999);
  CHECK(r.output_waiting_protection("comp"));
  r.set_master_guard({"comp"}, 180000, 180999);
  CHECK(r.output_waiting_protection("comp"));
  r.set_master_guard({"comp"}, 180000, 181000);
  CHECK(!r.output_waiting_protection("comp"));
}

TEST_CASE("compresor: tiempo anterior al OFF no vence la retencion") {
  Room r(nullptr, nullptr, nullptr); auto wall = cptest::at(10, 0);
  r.tick(wall, 1000); r.set_master_guard({"comp"}, 180000, 181000);
  r.on_device_state("comp", true, wall, 200000);
  r.on_device_state("comp", false, wall, 201000);
  r.set_master_guard({"comp"}, 180000, 200999);
  CHECK(r.output_waiting_protection("comp"));
  r.set_master_guard({"comp"}, 180000, 380999);
  CHECK(r.output_waiting_protection("comp"));
  r.set_master_guard({"comp"}, 180000, 381000);
  CHECK(!r.output_waiting_protection("comp"));
}

TEST_CASE("compresor: los 180 s cruzan la vuelta de millis") {
  Room r(nullptr, nullptr, nullptr); auto wall = cptest::at(10, 0);
  const uint32_t start = UINT32_MAX - 100000U;
  r.tick(wall, start); r.set_master_guard({"comp"}, 180000, start);
  r.on_device_state("comp", true, wall, start);
  r.on_device_state("comp", false, wall, start);
  r.set_master_guard({"comp"}, 180000, start + 179999U);
  CHECK(r.output_waiting_protection("comp"));
  r.set_master_guard({"comp"}, 180000, start + 180000U);
  CHECK(!r.output_waiting_protection("comp"));
}

TEST_CASE("compresor: FAN_ONLY cuenta OFF y COOL espera 180 s") {
  BancoIr b; b.paso(200, 23); b.observar("COOL");
  b.ms += 1000; b.observar("FAN_ONLY");
  bool on = true; CHECK(b.m.room().observed("pot1/aire", on)); CHECK(!on);
  b.salidas.clear();
  CHECK_EQ(b.post("manual", R"({"output":"pot1/aire","on":true,"mode":"cool","temp":20})").status, 200);
  b.paso(179, 23); CHECK_EQ(b.modos("COOL"), 0U);
  b.paso(1, 23); CHECK_EQ(b.modos("COOL"), 1U);
}

TEST_CASE("compresor sin guarda: un ON a los 60 s de un OFF queda retenido y sale a los 180 s") {
  Banco b; b.arrancar();
  b.observar(false);
  b.paso(200, 20.0f);                    // pasa el arranque
  b.olvidar();
  b.paso(1, 30.0f);
  CHECK(b.salio(kPrender));              // lejos de un OFF: sale enseguida
  b.observar(true);
  b.paso(10, 30.0f);
  b.olvidar();
  b.paso(1, 20.0f);
  CHECK(b.salio(kApagar));
  b.observar(false);                     // el nodo confirma el OFF: desde acá cuentan los 180 s
  b.olvidar();
  b.paso(60, 30.0f);                     // vuelve la demanda a los 60 s
  CHECK(!b.salio(kPrender));
  CHECK(b.esperando());
  b.paso(115, 30.0f);                    // 175 s
  CHECK(!b.salio(kPrender));
  b.paso(8, 30.0f);                      // 183 s: sale solo, sin reenviar nada
  CHECK(b.salio(kPrender));
  CHECK(!b.esperando());
}

TEST_CASE("compresor sin guarda: el motivo se anota una vez por retención") {
  Banco b; b.arrancar();
  b.observar(false);
  b.paso(200, 20.0f);
  b.paso(1, 30.0f); b.observar(true); b.paso(5, 30.0f);
  b.paso(1, 20.0f); b.observar(false);
  b.olvidar();
  b.paso(100, 30.0f);
  CHECK_EQ(b.eventos(kMotivoMaster), 1U);   // cien ticks retenido, un solo evento
  b.paso(100, 30.0f);                        // sale a los 180 s
  CHECK(b.salio(kPrender));
  CHECK_EQ(b.eventos(kMotivoMaster), 1U);
  b.observar(true); b.paso(5, 30.0f);
  b.paso(1, 20.0f); b.observar(false);       // otro OFF: otra retención
  b.paso(30, 30.0f);
  CHECK_EQ(b.eventos(kMotivoMaster), 2U);
}

TEST_CASE("compresor sin guarda: un OFF nunca se demora") {
  Banco b; b.arrancar();                     // sin estado observado: el arranque cuenta como un OFF
  b.paso(1, 30.0f);
  b.paso(1, 20.0f);                          // la regla pide OFF
  CHECK(b.esperando());                      // un ON esperaría...
  CHECK(b.salio(kApagar));                   // ...pero el OFF sale en el acto
}

TEST_CASE("compresor sin guarda: al arrancar sin dato del OFF y sin verlo prendido, cuenta desde el arranque") {
  Banco b; b.arrancar();
  b.observar(false);
  b.paso(1, 20.0f);
  b.paso(99, 30.0f);                         // la regla pide ON desde el segundo 2
  CHECK(!b.salio(kPrender));
  CHECK(b.esperando());
  b.paso(85, 30.0f);                         // ~185 s desde el arranque
  CHECK(b.salio(kPrender));
}

TEST_CASE("compresor sin guarda: al arrancar con el compresor observado prendido no retiene nada") {
  Banco b; b.arrancar();
  b.observar(true);
  b.paso(3, 30.0f);
  CHECK(!b.esperando());
  b.paso(1, 20.0f);                          // se apaga: ahora sí cuentan los 180 s desde ese OFF
  b.observar(false);
  b.olvidar();
  b.paso(30, 30.0f);
  CHECK(b.esperando());
  CHECK(!b.salio(kPrender));
}

TEST_CASE("compresor sin guarda: el piso que el nodo publica después le pasa la guarda al nodo") {
  Banco b; b.arrancar();
  b.observar(false);
  b.paso(1, 20.0f);
  b.paso(10, 30.0f);
  CHECK(b.esperando());                      // retenido por el master
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 180), b.wall, b.ms);
  b.paso(1, 30.0f);
  CHECK(!b.esperando());                     // el nodo ya protege: conducta de siempre
  CHECK(b.salio(kPrender));
}

TEST_CASE("compresor con la protección sacada: el ON sale enseguida y queda un evento") {
  Banco b; b.arrancar("deshumidificador", R"(,"protection":false)");
  b.observar(false);
  b.paso(1, 20.0f);
  b.paso(3, 30.0f);
  CHECK(!b.esperando());
  CHECK(b.salio(kPrender));
  CHECK_EQ(b.eventos("protección del compresor desactivada"), 1U);
  CHECK(!b.proteccion_api());
  CHECK_EQ(b.eventos(kMotivoMaster), 0U);
}

TEST_CASE("compresor: sacar y volver a poner la protección con el equipo andando") {
  Banco b; b.arrancar();
  b.observar(false);
  b.paso(1, 20.0f);
  b.paso(10, 30.0f);
  CHECK(b.esperando());
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":false)")).status, 200);
  CHECK(!b.esperando());                     // se libera en el acto
  b.paso(2, 30.0f);
  CHECK(b.salio(kPrender));
  CHECK_EQ(b.eventos("protección del compresor desactivada"), 1U);
  b.observar(true);
  b.paso(1, 20.0f); b.observar(false);       // OFF con la protección sacada
  b.olvidar();
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  CHECK_EQ(b.eventos("protección del compresor activada"), 1U);
  b.paso(30, 30.0f);                         // activada de nuevo: el OFF reciente cuenta
  CHECK(b.esperando());
  CHECK(!b.salio(kPrender));
  CHECK(b.proteccion_api());
}

TEST_CASE("compresor: un confirm sin el campo conserva la protección sacada") {
  Banco b; b.arrancar("deshumidificador", R"(,"protection":false)");
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", "")).status, 200);
  CHECK(!b.proteccion_api());
  CHECK_EQ(b.eventos("protección del compresor activada"), 0U);
}

TEST_CASE("compresor: protection tiene que ser verdadero o falso, y sólo cuenta en un compresor") {
  Banco b; b.arrancar();
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":"no")")).status, 400);
  CHECK(b.proteccion_api());
  // Un rol que no es compresor no guarda la protección sacada: al volver a ser compresor, viene prendida.
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":false)")).status, 200);
  CHECK(!b.proteccion_api());
  CHECK_EQ(b.post("devices/confirm", equipo("extractor", R"(,"protection":false)")).status, 200);
  CHECK(b.proteccion_api());
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", "")).status, 200);
  CHECK(b.proteccion_api());
}

TEST_CASE("compresor: config sin el campo vale protegido; la protección sacada sobrevive al reinicio") {
  Banco b; b.arrancar();                     // el JSON guardado no lleva «protection»
  CHECK(b.get("backup").find("\"protection\"") == std::string::npos);
  {
    Master reinicio(&b.s, nullptr, nullptr); reinicio.begin();
    reinicio.tick(b.wall, b.ms);
    reinicio.on_esphome_event("pot1", estado(false), b.wall, b.ms);
    reinicio.tick(b.wall, b.ms + 1000);
    CHECK(reinicio.room().output_waiting_protection(kSalida));   // vieja = protegida
  }
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":false)")).status, 200);
  const std::string respaldo = b.get("backup");
  CHECK(respaldo.find("\"protection\":false") != std::string::npos);
  Master reinicio(&b.s, nullptr, nullptr); reinicio.begin();
  reinicio.tick(b.wall, b.ms);
  reinicio.on_esphome_event("pot1", estado(false), b.wall, b.ms);
  reinicio.tick(b.wall, b.ms + 1000);
  CHECK(!reinicio.room().output_waiting_protection(kSalida));    // ida y vuelta
  const auto doc = parse(reinicio.api("GET", "/cp/api/devices", "", "", b.wall, b.ms).body);
  bool visto = false;
  for (JsonVariantConst l : doc["devices"][0]["links"].as<JsonArrayConst>())
    if (l["key"] == kSalida) visto = l["protection"].is<bool>() && !l["protection"].as<bool>();
  CHECK(visto);
}

TEST_CASE("compresor con piso apagado y la protección sacada: el master le pide piso 0") {
  Banco b; b.arrancar("deshumidificador", "", true);
  b.olvidar();
  b.observar(false);
  CHECK(!b.esperando());                     // el nodo ya publicó 180: conducta de siempre
  CHECK_EQ(b.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 piso apagado","value":0})").status, 400);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":false)")).status, 200);
  b.recoger();
  CHECK(b.salio_piso(0));
  CHECK(!b.esperando());                     // sin protección el master no espera ni el acuse
  b.paso(1, 20.0f);
  b.paso(3, 30.0f);
  CHECK(b.salio(kPrender));
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), b.wall, b.ms);
  CHECK_EQ(b.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 piso apagado","value":0})").status, 200);
  // Volver a protegerlo pide 180 y espera a verlo publicado.
  b.olvidar();
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  CHECK(b.salio_piso(180));
  CHECK(b.esperando());
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 180), b.wall, b.ms);
  CHECK(!b.esperando());
}

TEST_CASE("protección pendiente: una orden frenada al drenar la cola con la salida observada prendida no se olvida") {
  Banco b; b.arrancar("deshumidificador", "", true);
  b.observar(false);
  b.paso(1, 20.0f);
  b.olvidar();
  b.ms += 1000; b.m.room().on_sensor("pot1/temp", 30.0f, b.ms, b.wall); b.m.tick(b.wall, b.ms);   // la regla prende: la orden queda en la cola
  CHECK(b.m.room().output_sent_on(kSalida));
  b.observar(true);                                                                                 // el compresor ya está prendido
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), b.wall, b.ms);                   // el piso cambia: se frena la cola
  CHECK(b.esperando());
  b.recoger();
  CHECK(!b.salio(kPrender));
  CHECK(b.m.room().output_sent_on(kSalida));  // prendido: no hay nada que reenviar, lo mandado se conserva
}
// Agregar al final de test/test_compresor_proteccion.cpp; usa parse() existente.
namespace {
const char *const kEventoOff = "protección del compresor desactivada";
const char *const kEventoOn = "protección del compresor activada";
struct BancoEventos {
  struct Almacen : Memoria {
    bool fallar{false};
    bool save(const std::string &key, const std::string &value) override {
      return !fallar && Memoria::save(key, value);
    }
  } s;
  cptest::FakeLog log;
  Master m{&s, &log, nullptr};
  BancoEventos() { m.begin(); }
  ApiResponse post(const char *path, const std::string &body) {
    return m.api("POST", std::string("/cp/api/") + path, "", body, cptest::at(10, 0), 1000);
  }
  std::string backup() { return m.api("GET", "/cp/api/backup", "", "", cptest::at(10, 0), 1000).body; }
  std::string confirmar(const char *entity, const char *role, bool protection) {
    JsonDocument d;
    d["id"] = "evento";
    auto l = d["links"].to<JsonArray>().add<JsonObject>();
    l["entity"] = entity; l["key"] = "evento/out"; l["role"] = role; l["protection"] = protection;
    std::string text; serializeJson(d, text); return text;
  }
  void alta(const char *driver, const char *entity, const char *role) {
    CHECK_EQ(post("devices/add", std::string("{\"id\":\"evento\",\"host\":\"192.0.2.77\",\"driver\":\"") + driver + "\"}").status, 200);
    CHECK_EQ(post("devices/confirm", confirmar(entity, role, true)).status, 200);
    log.records.clear();
  }
  size_t eventos(const char *value, const char *key = "evento/out") const {
    return static_cast<size_t>(std::count_if(log.records.begin(), log.records.end(), [&](const LogRecord &r) {
      return r.kind == LogKind::EVENT && r.id == key && r.value == value;
    }));
  }
  std::string respaldo(bool protection, const char *key = "evento/out", const char *device = "evento",
                       const char *entity = "climate/Aire") {
    auto d = parse(backup());
    auto dev = d["config"]["devices"]["devices"][0];
    dev["id"] = device;
    auto l = dev["links"][0]; l["protection"] = protection; l["key"] = key; l["entity"] = entity;
    std::string text; serializeJson(d, text); return text;
  }
};
}

TEST_CASE("compresor: confirmar Shelly, Tasmota y climate registra ambas transiciones una vez") {
  struct Caso { const char *driver; const char *entity; const char *role; };
  for (const auto &c : {Caso{"shelly", "switch:0", "deshumidificador"},
                        Caso{"tasmota", "POWER1", "deshumidificador"},
                        Caso{"esphome", "climate/Aire", "aire"}}) {
    BancoEventos b; b.alta(c.driver, c.entity, c.role);
    CHECK_EQ(b.post("devices/confirm", b.confirmar(c.entity, c.role, false)).status, 200);
    CHECK_EQ(b.eventos(kEventoOff), 1U);
    CHECK_EQ(b.post("devices/confirm", b.confirmar(c.entity, c.role, false)).status, 200);
    CHECK_EQ(b.eventos(kEventoOff), 1U);
    CHECK_EQ(b.post("devices/confirm", b.confirmar(c.entity, c.role, true)).status, 200);
    CHECK_EQ(b.eventos(kEventoOn), 1U);
  }
}

TEST_CASE("compresor: restaurar registra el cambio persistido por device y entity aunque cambie la key") {
  BancoEventos b; b.alta("esphome", "climate/Aire", "aire");
  CHECK_EQ(b.post("backup", b.respaldo(false, "evento/nueva")).status, 200);
  CHECK_EQ(b.eventos(kEventoOff, "evento/nueva"), 1U);
  CHECK_EQ(b.eventos(kEventoOff), 0U);
  CHECK_EQ(b.post("backup", b.backup()).status, 200);
  CHECK_EQ(b.eventos(kEventoOff, "evento/nueva"), 1U);
  CHECK_EQ(b.post("backup", b.respaldo(true, "evento/nueva")).status, 200);
  CHECK_EQ(b.eventos(kEventoOn, "evento/nueva"), 1U);
}

TEST_CASE("compresor: otro device o entity usa proteccion predeterminada aunque reutilice una key") {
  for (bool otro_device : {false, true}) {
    BancoEventos b; b.alta("esphome", "climate/Aire", "aire");
    CHECK_EQ(b.post("backup", b.respaldo(false, "evento/out", otro_device ? "otro" : "evento",
                                        otro_device ? "climate/Aire" : "climate/Otro")).status, 200);
    CHECK_EQ(b.eventos(kEventoOff), 1U);  // entidad nueva: parte de protection=true
  }
}

TEST_CASE("compresor: restore fallido e invalido no registran cambios ni mutan protection") {
  BancoEventos b; b.alta("esphome", "climate/Aire", "aire");
  const auto previo = b.backup();
  const auto propuesto = b.respaldo(false);
  b.s.fallar = true;
  CHECK_EQ(b.post("backup", propuesto).status, 503);
  CHECK_EQ(b.eventos(kEventoOff), 0U);
  CHECK_EQ(b.backup(), previo);
  b.s.fallar = false;
  CHECK_EQ(b.post("backup", "{}").status, 400);
  CHECK_EQ(b.eventos(kEventoOff), 0U);
  CHECK_EQ(b.backup(), previo);
}

TEST_CASE("compresor: cargar respaldo al boot no registra una transicion del usuario") {
  BancoEventos b; b.alta("esphome", "climate/Aire", "aire");
  b.s.data["config"] = b.respaldo(false);
  cptest::FakeLog log;
  Master reboot{&b.s, &log, nullptr}; reboot.begin();
  CHECK(!reboot.registry().find("evento")->links[0].protection);
  CHECK(std::none_of(log.records.begin(), log.records.end(), [](const LogRecord &r) {
    return r.kind == LogKind::EVENT && (r.value == kEventoOff || r.value == kEventoOn);
  }));
}

TEST_CASE("compresor: confirmar Zigbee registra ambas transiciones una vez") {
  BancoEventos b;
  CHECK_EQ(b.post("settings", R"({"mqtt_host":"localhost"})").status, 200);
  b.m.on_mqtt_status(true, "", 1000);
  b.m.on_mqtt_message("zigbee2mqtt/bridge/devices", R"([{
    "type":"Router","ieee_address":"0x01","friendly_name":"evento","definition":{"exposes":[
      {"type":"switch","features":[{"type":"binary","property":"state","access":7,"value_on":true,"value_off":false}]}
    ]}}])", cptest::at(10, 0), 1000);
  CHECK(b.m.registry().find("evento") != nullptr);
  CHECK_EQ(b.post("devices/confirm", b.confirmar("state", "deshumidificador", true)).status, 200);
  b.log.records.clear();
  CHECK_EQ(b.post("devices/confirm", b.confirmar("state", "deshumidificador", false)).status, 200);
  CHECK_EQ(b.eventos(kEventoOff), 1U);
  CHECK_EQ(b.post("devices/confirm", b.confirmar("state", "deshumidificador", false)).status, 200);
  CHECK_EQ(b.eventos(kEventoOff), 1U);
  CHECK_EQ(b.post("devices/confirm", b.confirmar("state", "deshumidificador", true)).status, 200);
  CHECK_EQ(b.eventos(kEventoOn), 1U);
}

namespace {
// Caché del piso en 0 y sin pedidos en vuelo: se saca la protección (pide 0) y el nodo publica 0.
// Aire ya no va en una salida del Potencia: el paso previo deja la salida en luz y el cambio de rol que
// prueban estos casos es hacia el deshumidificador, el compresor que queda en un Potencia.
void piso_en_cero(Banco &b) {
  b.arrancar("deshumidificador", "", true);
  CHECK_EQ(b.post("devices/confirm", equipo("luz", "")).status, 200);
  b.recoger();
  b.olvidar();
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), b.wall, b.ms);
  b.recoger();
  b.olvidar();
}
}  // namespace

TEST_CASE("piso confirmado: al vencer el pedido sin eco el master lee el piso y, si ya dice 180, cierra sin escribir") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 1u);
  CHECK(b.esperando());
  b.olvidar();
  b.paso(30, 23.0f);
  const HttpRequest *lectura = b.lectura_piso();
  CHECK(lectura != nullptr);
  if (lectura == nullptr) return;
  const HttpRequest pedido = *lectura;
  b.olvidar();
  b.m.on_response(pedido, 200, numero("Salida 1 piso apagado", 180).data, b.wall, b.ms);
  b.recoger();
  CHECK(!b.esperando());
  b.paso(1, 23.0f);
  CHECK_EQ(b.escrituras_piso(), 0u);
  float leido = 0.0f;
  bool fila = true;
  CHECK(!b.leido_piso(leido, fila));
  CHECK(!fila);
}

TEST_CASE("piso confirmado: una lectura que sigue en 0 mantiene el bloqueo y la informa en read") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  b.olvidar();
  b.paso(30, 23.0f);
  const HttpRequest *lectura = b.lectura_piso();
  CHECK(lectura != nullptr);
  if (lectura == nullptr) return;
  const HttpRequest pedido = *lectura;
  b.olvidar();
  b.m.on_response(pedido, 200, numero("Salida 1 piso apagado", 0).data, b.wall, b.ms);
  b.recoger();
  CHECK(b.esperando());
  CHECK_EQ(b.escrituras_piso(), 0u);
  float leido = -1.0f;
  bool fila = false;
  CHECK(b.leido_piso(leido, fila));
  CHECK(fila);
  CHECK_EQ(leido, 0.0f);
}

TEST_CASE("piso confirmado: un GET con error o sin valor válido deja el bloqueo y read en null") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  b.olvidar();
  b.paso(30, 23.0f);
  const HttpRequest *lectura = b.lectura_piso();
  CHECK(lectura != nullptr);
  if (lectura == nullptr) return;
  const HttpRequest pedido = *lectura;
  b.olvidar();
  b.m.on_response(pedido, 500, "", b.wall, b.ms);
  b.m.on_response(pedido, 200, "{no es json", b.wall, b.ms);
  b.recoger();
  CHECK(b.esperando());
  CHECK_EQ(b.escrituras_piso(), 0u);
  float leido = -1.0f;
  bool fila = false;
  CHECK(!b.leido_piso(leido, fila));
  CHECK(fila);
}

TEST_CASE("piso confirmado: una respuesta de otro pedido o de otra entidad no cierra el pedido") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  b.olvidar();
  b.paso(30, 23.0f);
  const HttpRequest *lectura = b.lectura_piso();
  CHECK(lectura != nullptr);
  if (lectura == nullptr) return;
  const HttpRequest pedido = *lectura;
  HttpRequest otro_pedido = *lectura;
  otro_pedido.tag = lectura->tag + 1;
  b.olvidar();
  b.m.on_response(otro_pedido, 200, numero("Salida 1 piso apagado", 180).data, b.wall, b.ms);
  b.m.on_response(pedido, 200, numero("Salida 1 min apagado", 180).data, b.wall, b.ms);
  b.recoger();
  CHECK(b.esperando());
  CHECK_EQ(b.escrituras_piso(), 0u);
}

TEST_CASE("piso confirmado: un reporte SSE discrepante tras el vencimiento no reenvía el POST") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  b.olvidar();
  b.paso(30, 23.0f);
  b.olvidar();
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), b.wall, b.ms);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 0u);
  CHECK(b.esperando());
}

TEST_CASE("piso confirmado: un reset con el mismo pedido pendiente no lo vuelve a encolar tras el vencimiento") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  b.olvidar();
  b.paso(30, 23.0f);
  b.olvidar();
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 0u);
  CHECK(b.esperando());
}

TEST_CASE("piso confirmado: con el piso publicado en 180 cambiar de rol no escribe el piso") {
  Banco b;
  b.arrancar("luz", "", true);
  b.olvidar();
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 0u);
  CHECK(!b.esperando());
}

TEST_CASE("piso confirmado: con el piso publicado en 0 cambiar de rol escribe 180 una vez") {
  Banco b;
  piso_en_cero(b);
  CHECK_EQ(b.post("devices/confirm", equipo("deshumidificador", R"(,"protection":true)")).status, 200);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 1u);
  CHECK(b.salio_piso(180));
  CHECK(b.esperando());
}

TEST_CASE("piso confirmado: devices/setting con el piso que ya tiene el nodo no manda POST") {
  Banco b;
  b.arrancar("deshumidificador", "", true);
  b.olvidar();
  CHECK_EQ(b.post("devices/setting", R"({"device":"pot1","entity":"number/Salida 1 piso apagado","value":180})").status, 200);
  b.recoger();
  CHECK_EQ(b.escrituras_piso(), 0u);
}

TEST_CASE("piso confirmado: una salida bloqueada sin pedido se informa como differs con el piso leído") {
  Banco b;
  b.arrancar("deshumidificador", "", true);
  b.olvidar();
  b.m.on_esphome_event("pot1", numero("Salida 1 piso apagado", 0), b.wall, b.ms);
  b.recoger();
  b.olvidar();
  const auto doc = parse(b.get("devices"));
  size_t filas = 0;
  for (JsonVariantConst d : doc["devices"].as<JsonArrayConst>())
    for (JsonVariantConst u : d["protection_updates"].as<JsonArrayConst>()) {
      if (!(u["entity"] == "number/Salida 1 piso apagado")) continue;
      ++filas;
      CHECK(u["state"] == "differs");
      CHECK(u["output"] == "pot1/salida1");
      CHECK_EQ(u["value"].as<float>(), 180.0f);
      CHECK(!u["read"].isNull());
      CHECK_EQ(u["read"].as<float>(), 0.0f);
    }
  CHECK_EQ(filas, 1u);
  CHECK_EQ(b.escrituras_piso(), 0u);
}
