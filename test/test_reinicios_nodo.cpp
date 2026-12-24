// Reinicios de nodos: el sensor Prendido (uptime) del paquete base vuelve para atrás y el master lo anota en el
// historial con el Motivo reinicio, lo muestra en /devices y avisa sólo si son más de N por hora.
#include <ArduinoJson.h>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

struct Nodo {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  int64_t second{10 * 3600};
  uint32_t ms{1000};

  Nodo() {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"clima3","driver":"esphome","host":"127.0.0.5"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"clima3","kind":"clima","links":[
      {"entity":"sensor/Temp","key":"clima3/temp","role":""}]})").status, 200);
  }
  WallTime wall() const { return cptest::at_second(second); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall(), ms); }
  void pasar(uint32_t s) {
    second += s;
    ms += s * 1000U;
    m.tick(wall(), ms);
  }
  void uptime(float s) {
    char buf[160];
    snprintf(buf, sizeof(buf), R"({"id":"sensor/Prendido","name":"Prendido","state":"%.0f s","value":%.0f,"uom":"s"})",
             static_cast<double>(s), static_cast<double>(s));
    m.on_esphome_event("clima3", SseEvent{"state", buf, ""}, wall(), ms);
    m.tick(wall(), ms);
  }
  void motivo(const std::string &texto) {
    const std::string data = R"({"id":"text_sensor/Motivo reinicio","name":"Motivo reinicio","state":")" + texto +
                             R"(","value":")" + texto + R"(","entity_category":2})";
    m.on_esphome_event("clima3", SseEvent{"state", data, ""}, wall(), ms);
    m.tick(wall(), ms);
  }
  int reinicios_en_historial(const std::string &cause = "") const {
    int n = 0;
    for (const auto &r : log.records)
      if (r.id == "clima3" && r.value == "reinicio" && (cause.empty() || r.cause == cause)) n++;
    return n;
  }
  JsonObject equipo(JsonDocument &doc) {
    CHECK(!deserializeJson(doc, get("devices").body));
    for (JsonObject d : doc["devices"].as<JsonArray>())
      if (d["id"] == "clima3") return d;
    return JsonObject();
  }
  bool aviso() {
    JsonDocument d;
    CHECK(!deserializeJson(d, get("alerts").body));
    for (JsonObject x : d["active"].as<JsonArray>())
      if (x["key"] == "reinicios:clima3") return true;
    return false;
  }
};
}  // namespace

TEST_CASE("reinicios: el uptime que sube no es un reinicio, ni la primera lectura grande") {
  Nodo n;
  n.uptime(86400);  // el master arranca con el nodo prendido hace un día
  n.pasar(60);
  n.uptime(86460);
  n.pasar(60);
  n.uptime(86500);  // atrasado 20 s: dentro del margen
  n.pasar(120);
  CHECK_EQ(n.reinicios_en_historial(), 0);
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK_EQ(d["restarts"].size(), 0U);
  CHECK(d["uptime_s"].as<uint32_t>() >= 86500U);
}

TEST_CASE("reinicios: un uptime que llega atrasado porque el master estuvo trabado no es un reinicio") {
  Nodo n;
  n.uptime(1200000);
  n.pasar(400);
  n.uptime(1200060);  // el reporte del minuto siguiente, leído 340 s tarde
  n.pasar(120);
  CHECK_EQ(n.reinicios_en_historial(), 0);
}

TEST_CASE("reinicios: una lectura atrasada no tapa el reinicio que viene detras") {
  Nodo n;
  n.uptime(1200000);
  n.pasar(400);
  n.uptime(1200060);  // de antes de reiniciar, leída 340 s tarde
  n.pasar(3);
  n.uptime(200);  // la de ahora: reinició hace 200 s
  n.pasar(60);
  CHECK_EQ(n.reinicios_en_historial(), 1);
}

TEST_CASE("reinicios: una WiFi que se corta y vuelve no cuenta como reinicio") {
  Nodo n;
  n.uptime(5000);
  n.pasar(600);      // diez minutos sin stream
  n.uptime(5590);    // el volcado al reconectar: el uptime siguió corriendo
  n.pasar(120);
  CHECK_EQ(n.reinicios_en_historial(), 0);
}

TEST_CASE("reinicios: el uptime que vuelve para atrás entra al historial con el motivo y a la ficha") {
  Nodo n;
  n.uptime(3000);
  n.pasar(60);
  n.uptime(12);  // reinició
  CHECK_EQ(n.reinicios_en_historial(), 0);  // espera el motivo
  n.motivo("Brownout Reset");
  CHECK_EQ(n.reinicios_en_historial("Brownout Reset"), 1);
  n.pasar(120);
  CHECK_EQ(n.reinicios_en_historial(), 1);  // una sola vez
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK_EQ(d["restarts"].size(), 1U);
  CHECK(d["restarts"][0]["reason"] == "Brownout Reset");
  CHECK(d["restarts"][0]["epoch"].as<int64_t>() == cptest::at_second(10 * 3600 + 60 - 12).epoch_s);
  CHECK_EQ(d["restarts_hour"].as<int>(), 1);
  CHECK(d["reset_reason"] == "Brownout Reset");
  CHECK(!n.aviso());  // un reinicio solo no avisa
}

TEST_CASE("reinicios: el motivo que llega antes que el uptime en el mismo volcado también vale") {
  Nodo n;
  n.uptime(3000);
  n.pasar(60);
  n.motivo("Task Watchdog Reset");
  n.uptime(8);
  CHECK_EQ(n.reinicios_en_historial("Task Watchdog Reset"), 1);
}

TEST_CASE("reinicios: dos cortes en menos de dos minutos son dos reinicios") {
  Nodo n;
  n.uptime(28502.7f);
  n.pasar(120);
  n.uptime(3);
  n.motivo("power-on event");
  n.pasar(54);
  n.uptime(2);  // el tiempo encendido bajó: volvió a arrancar, aunque quede cerca de lo esperado
  n.motivo("power-on event");
  CHECK_EQ(n.reinicios_en_historial("power-on event"), 2);
  n.pasar(60);
  n.uptime(62);
  n.pasar(5);
  n.uptime(62);  // el mismo valor repetido al reconectar el stream no es otro
  n.pasar(120);
  CHECK_EQ(n.reinicios_en_historial(), 2);
}

TEST_CASE("reinicios: sin motivo en un minuto, entra al historial «sin motivo»") {
  Nodo n;
  n.uptime(3000);
  n.pasar(60);
  n.uptime(20);
  n.pasar(30);
  CHECK_EQ(n.reinicios_en_historial(), 0);
  n.pasar(31);
  CHECK_EQ(n.reinicios_en_historial("sin motivo"), 1);
}

TEST_CASE("reinicios: un reinicio que el master no vio pasar se detecta igual por el uptime esperado") {
  Nodo n;
  n.uptime(100);
  n.pasar(2000);   // el stream estuvo caído media hora
  n.uptime(500);   // esperado ~2100: reinició hace 500 s
  n.motivo("Power On Reset");
  CHECK_EQ(n.reinicios_en_historial("Power On Reset"), 1);
}

TEST_CASE("reinicios: más de N en una hora avisa, con N en Ajustes, y se cierra cuando pasa la hora") {
  Nodo n;
  float up = 3000;
  n.uptime(up);
  for (int i = 0; i < 3; i++) {
    n.pasar(300);
    n.uptime(10);
    n.motivo("Brownout Reset");
  }
  CHECK(!n.aviso());  // 3 con N = 3 (de fábrica): no pasa
  n.pasar(300);
  n.uptime(10);
  n.motivo("Brownout Reset");
  CHECK(n.aviso());
  JsonDocument d;
  CHECK(!deserializeJson(d, n.get("alerts").body));
  bool texto = false;
  for (JsonObject x : d["active"].as<JsonArray>())
    if (x["key"] == "reinicios:clima3")
      texto = std::string(x["text"].as<const char *>()).find("4 veces en la última hora (último motivo: Brownout Reset)") !=
              std::string::npos;
  CHECK(texto);
  // 0 = sin aviso.
  CHECK_EQ(n.post("settings", R"({"node_restarts_hour":0})").status, 200);
  n.pasar(1);
  CHECK(!n.aviso());
  CHECK_EQ(n.post("settings", R"({"node_restarts_hour":2})").status, 200);
  n.pasar(1);
  CHECK(n.aviso());
  // Pasa la hora sin reinicios: se cierra solo.
  for (int i = 0; i < 70; i++) {
    n.pasar(60);
    n.uptime(60.0f * static_cast<float>(i + 1));
  }
  CHECK(!n.aviso());
}

TEST_CASE("reinicios: node_restarts_hour se valida y se devuelve") {
  Nodo n;
  CHECK_EQ(n.post("settings", R"({"node_restarts_hour":61})").status, 400);
  CHECK_EQ(n.post("settings", R"({"node_restarts_hour":-1})").status, 400);
  CHECK_EQ(n.post("settings", R"({"node_restarts_hour":5})").status, 200);
  JsonDocument d;
  CHECK(!deserializeJson(d, n.get("settings").body));
  CHECK_EQ(d["node_restarts_hour"].as<int>(), 5);
}

TEST_CASE("reinicios: la temperatura del chip sale en la ficha") {
  Nodo n;
  n.m.on_esphome_event("clima3", SseEvent{"state", R"({"id":"sensor/Temperatura chip","name":"Temperatura chip","state":"51.5 °C","value":51.5,"uom":"°C"})", ""},
                       n.wall(), n.ms);
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK_NEAR(d["chip_temp_c"].as<float>(), 51.5f, 0.01);
}
