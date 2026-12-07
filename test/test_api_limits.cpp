// Contrato de /cp/api/limits (topes que la web carga al arrancar) y del campo `silent` de /cp/api/devices
// (el mismo criterio del aviso de equipo silencioso: 5 min).
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

struct LimitsStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

void parse_body(const std::string &body, JsonDocument &doc) { deserializeJson(doc, body); }

void add_device(Master &m) {
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"esphome","host":"127.0.0.1","id":"p"})",
                 at(9, 59), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"p","links":[{"entity":"switch/Salida","key":"p/out"}]})", at(9, 59), 0).status, 200);
}

bool silent_in_api(Master &m, uint32_t now_ms) {
  JsonDocument d;
  parse_body(m.api("GET", "/cp/api/devices", "", "", at(10, 5), now_ms).body, d);
  return d["devices"][0]["silent"].as<bool>();
}

}  // namespace

TEST_CASE("limits: GET /cp/api/limits entrega los topes que la web carga al arrancar") {
  LimitsStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  const ApiResponse r = m.api("GET", "/cp/api/limits", "", "", at(10, 0), 0);
  CHECK_EQ(r.status, 200);
  JsonDocument d;
  parse_body(r.body, d);
  CHECK(d["temp_c"]["min"].as<float>() == -10.0f);
  CHECK(d["temp_c"]["max"].as<float>() == 80.0f);
  CHECK_EQ(d["atajo_minutos"]["min"].as<int>(), 1);
  CHECK_EQ(d["atajo_minutos"]["max"].as<int>(), 1440);
  CHECK(d["prueba_riego_max_s"].as<float>() == 300.0f);
  CHECK(d["prueba_bomba_max_s"].as<float>() == 10.0f);
  CHECK(d["pulso_co2_max_s"].as<float>() == 600.0f);
  CHECK_EQ(d["vistas_max"].as<int>(), 10);
  CHECK_EQ(d["senales_max"].as<int>(), 16);
  CHECK_EQ(d["telegram_espera_s"].as<int>(), 20);
  CHECK_EQ(d["fase_nueva"]["light_minutes"].as<int>(), 720);
  CHECK_EQ(d["fase_nueva"]["lights_on_minute"].as<int>(), 360);
  CHECK(d["fase_nueva"]["day"]["temp_c"].as<float>() == 24.0f);
  CHECK_EQ(d["fase_nueva"]["day"]["rh_pct"].as<int>(), 60);
  CHECK(d["fase_nueva"]["night"]["temp_c"].as<float>() == 20.0f);
  CHECK_EQ(d["fase_nueva"]["night"]["rh_pct"].as<int>(), 60);
  // Qué le hace cada rol a cada variable: la física fija el sentido; el extractor (afuera) se elige. El aire no figura:
  // lo maneja la página Aire, no un ambiente.
  CHECK_EQ(d["efectos"]["rh"]["deshumidificador"].as<std::string>(), std::string("lowers"));
  CHECK_EQ(d["efectos"]["vpd"]["deshumidificador"].as<std::string>(), std::string("raises"));
  CHECK_EQ(d["efectos"]["rh"]["humidificador"].as<std::string>(), std::string("raises"));
  CHECK_EQ(d["efectos"]["vpd"]["humidificador"].as<std::string>(), std::string("lowers"));
  CHECK_EQ(d["efectos"]["temp"]["calefactor"].as<std::string>(), std::string("raises"));
  CHECK(d["efectos"]["temp"]["aire"].isNull());
  CHECK_EQ(d["efectos"]["vpd"]["extractor"].as<std::string>(), std::string("elegir"));
  CHECK_EQ(d["efectos"]["co2"]["co2_valvula"].as<std::string>(), std::string("raises"));
  CHECK(d["efectos"]["co2"]["extractor"].isNull());
  CHECK(d["efectos"]["rh"]["aire"].isNull());
  CHECK(d["efectos"]["temp"]["humidificador"].isNull());
  CHECK_EQ(d["efectos"]["co2"].size(), 1U);
}

TEST_CASE("ambientes: el sentido de un rol conocido lo pone la física, no la config") {
  LimitsStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  const auto ambiente = [](const char *variable, const char *salida) {
    return std::string(R"({"controllers":[{"id":"a","variable":")") + variable +
           R"(","source":{"op":"single","points":["clima"]},"band":0.1,"outputs":[)" + salida + "]}]}";
  };
  const auto post = [&](const std::string &body) {
    if (m.registry().find("clima") == nullptr) CHECK(m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "clima"));
    CHECK(m.registry().confirm("clima", "clima", "cuarto", "clima",
                              {{"sensor/Temperatura", "clima/temp", ""}, {"sensor/Humedad", "clima/rh", ""}}));
    return m.api("POST", "/cp/api/controllers", "", body, at(10, 0), 0);
  };
  const auto sentido = [&]() {
    JsonDocument d;
    parse_body(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body, d);
    return d["controllers"][0]["outputs"][0]["direction"].as<std::string>();
  };
  // Un deshumidificador en VPD que diga "baja" se guarda subiendo: con "baja" prendería con el VPD alto y lo subiría más.
  CHECK_EQ(post(ambiente("vpd", R"({"role":"deshumidificador","direction":"lowers"})")).status, 200);
  CHECK_EQ(sentido(), std::string("raises"));
  // Sin sentido en la config también vale: sale de la tabla.
  CHECK_EQ(post(ambiente("rh", R"({"role":"humidificador"})")).status, 200);
  CHECK_EQ(sentido(), std::string("raises"));
  // El extractor en temperatura respeta el sentido elegido; sin sentido es un error.
  CHECK_EQ(post(ambiente("temp", R"({"role":"extractor","direction":"raises"})")).status, 200);
  CHECK_EQ(sentido(), std::string("raises"));
  CHECK_EQ(post(ambiente("temp", R"({"role":"extractor"})")).status, 400);
  const ApiResponse aire = post(ambiente("temp", R"({"role":"aire","direction":"lowers"})"));
  CHECK_EQ(aire.status, 400);
  CHECK(aire.body.find("página Aire") != std::string::npos);
  CHECK_EQ(post(ambiente("temp", R"({"role":"aire","direction":"raises"})")).status, 400);
  // Un rol que no mueve la variable no puede ser salida de ese ambiente.
  const ApiResponse ventilador = post(ambiente("rh", R"({"role":"ventilador","direction":"lowers"})"));
  CHECK_EQ(ventilador.status, 400);
  CHECK(ventilador.body.find("no regula la humedad") != std::string::npos);
  CHECK_EQ(post(ambiente("rh", R"({"role":"aire","direction":"lowers"})")).status, 400);
  CHECK_EQ(post(ambiente("co2", R"({"role":"extractor","direction":"lowers"})")).status, 400);
}

TEST_CASE("limits: devices marca silent con el umbral del aviso de equipo silencioso (5 min)") {
  LimitsStore store;
  Master original(&store, nullptr, nullptr);
  original.begin();
  add_device(original);
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.tick(at(10, 4, 59), 299999);
  CHECK(!silent_in_api(m, 299999));
  m.tick(at(10, 5), 300000);
  CHECK(silent_in_api(m, 300000));
}
