// Rótulos de presentación: nunca cambian identidad, fuentes ni referencias.
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
using namespace cp;
namespace {
struct LabelStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &s, std::string &out) override { if (!data.count(s)) return false; out = data[s]; return true; }
  bool save(const std::string &s, const std::string &v) override { data[s] = v; return true; }
};
JsonDocument label_json(const std::string &s) { JsonDocument j; CHECK(!deserializeJson(j, s)); return j; }
ApiResponse label_post(Master &m, const char *path, const std::string &body) { return m.api("POST", std::string("/cp/api/") + path, "", body, cptest::at(10, 0), 1000); }
std::string label_get(Master &m, const char *path) { return m.api("GET", std::string("/cp/api/") + path, "", "", cptest::at(10, 0), 1000).body; }
const char *label_links = R"([{"entity":"sensor/CO2","key":"CO₂/co2","role":""},{"entity":"switch/Luz","key":"otro/prefijo/luz","role":"luz","dimmable":false,"apagar_sin_dueno":false}])";
}
TEST_CASE("rotulos: API persiste equipo y entidad sin renombrar identidades ni referencias") {
  LabelStore store; Master m{&store, nullptr, nullptr}; m.begin();
  // El alta propone un id normalizado; el ID Unicode se elige explícitamente al confirmar.
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"co2","driver":"esphome","host":"192.0.2.17"})").status, 200);
  CHECK_EQ(label_post(m, "devices/confirm", std::string(R"({"id":"co2","new_id":"CO₂","kind":"clima","links":)") + label_links + "}").status, 200);
  CHECK_EQ(label_post(m, "rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"CO₂/co2","compare":"above","value":1000},"do":[{"kind":"switch","output":"otro/prefijo/luz","on":false}]}]})").status, 200);
  CHECK_EQ(label_post(m, "virtuals", R"({"virtuals":[{"id":"combinado","op":"average","points":["CO₂"]}]})").status, 200);
  const std::string virtuals = label_get(m, "virtuals");
  m.on_esphome_event("CO₂", SseEvent{"state", R"({"id":"sensor/CO2","value":650,"state":"650 ppm"})", ""}, cptest::at(10, 0), 1000);
  const std::string rules = label_get(m, "rules"), room = label_get(m, "room");
  const std::string renamed = R"({"id":"CO₂","kind":"clima","label":"Clima de floración 🌱","links":[{"entity":"sensor/CO2","key":"CO₂/co2","label":"Dióxido de carbono"},{"entity":"switch/Luz","key":"otro/prefijo/luz","role":"luz","label":"Lámparas del fondo"}]})";
  CHECK_EQ(label_post(m, "devices/confirm", renamed).status, 200);
  auto j = label_json(label_get(m, "devices")); auto d = j["devices"][0];
  CHECK_EQ(d["label"].as<std::string>(), std::string("Clima de floración 🌱"));
  CHECK_EQ(d["id"].as<std::string>(), std::string("CO₂"));
  CHECK_EQ(d["name"].as<std::string>(), std::string(""));  // el alta por IP no inventa un anuncio mDNS
  CHECK_EQ(d["links"][1]["key"].as<std::string>(), std::string("otro/prefijo/luz"));
  CHECK_EQ(d["links"][1]["label"].as<std::string>(), std::string("Lámparas del fondo"));
  CHECK(!d["links"][1]["dimmable"].as<bool>()); CHECK(!d["links"][1]["apagar_sin_dueno"].as<bool>());
  CHECK_EQ(label_get(m, "rules"), rules); CHECK_EQ(label_get(m, "room"), room);
  CHECK_EQ(label_get(m, "virtuals"), virtuals);
  auto state = label_json(label_get(m, "state")); bool found = false;
  for (JsonObjectConst sensor : state["sensors"].as<JsonArrayConst>())
    if (sensor["key"] == "CO₂/co2") { found = true; CHECK_EQ(sensor["value"].as<int>(), 650); }
  CHECK(found);
  auto backup = label_json(label_get(m, "backup"));
  CHECK_EQ(backup["config"]["devices"]["devices"][0]["label"].as<std::string>(), std::string("Clima de floración 🌱"));
  LabelStore restored_store; Master restored{&restored_store, nullptr, nullptr}; restored.begin();
  CHECK_EQ(label_post(restored, "backup", label_get(m, "backup")).status, 200);
  auto restored_json = label_json(label_get(restored, "devices"));
  CHECK_EQ(restored_json["devices"][0]["label"].as<std::string>(), std::string("Clima de floración 🌱"));
  CHECK_EQ(restored_json["devices"][0]["links"][1]["key"].as<std::string>(), std::string("otro/prefijo/luz"));
  Master reboot{&store, nullptr, nullptr}; reboot.begin();
  auto after = label_json(label_get(reboot, "devices"));
  CHECK_EQ(after["devices"][0]["label"].as<std::string>(), std::string("Clima de floración 🌱"));
  CHECK_EQ(after["devices"][0]["links"][1]["label"].as<std::string>(), std::string("Lámparas del fondo"));
  // Omitir conserva; vacío explícito borra sólo el rótulo.
  CHECK_EQ(label_post(reboot, "devices/confirm", std::string(R"({"id":"CO₂","kind":"clima","links":)") + label_links + "}").status, 200);
  after = label_json(label_get(reboot, "devices"));
  CHECK_EQ(after["devices"][0]["label"].as<std::string>(), std::string("Clima de floración 🌱"));
  CHECK_EQ(after["devices"][0]["links"][1]["label"].as<std::string>(), std::string("Lámparas del fondo"));
  CHECK_EQ(label_post(reboot, "devices/confirm", R"({"id":"CO₂","label":"","kind":"clima","links":[{"entity":"switch/Luz","key":"otro/prefijo/luz","role":"luz","label":""}]})").status, 200);
  // Los rótulos vacíos son opcionales también en el JSON de salida.
  after = label_json(label_get(reboot, "devices")); CHECK(after["devices"][0]["label"].isUnbound());
  CHECK(after["devices"][0]["links"][0]["label"].isUnbound());
}
TEST_CASE("rotulos: config vieja sin label restaura ids y claves literales") {
  LabelStore store; store.data["devices"] = std::string(R"({"devices":[{"id":"CO₂","name":"anuncio-mdns","host":"192.0.2.17","driver":"esphome","status":"confirmed","room":"Sala","links":)") + label_links + "}]}";
  Master m{&store, nullptr, nullptr}; m.begin(); auto j = label_json(label_get(m, "devices"));
  CHECK_EQ(j["devices"][0]["id"].as<std::string>(), std::string("CO₂"));
  CHECK_EQ(j["devices"][0]["name"].as<std::string>(), std::string("anuncio-mdns"));
  CHECK_EQ(j["devices"][0]["links"][1]["key"].as<std::string>(), std::string("otro/prefijo/luz"));
  CHECK(j["devices"][0]["label"].isUnbound());
  LabelStore restored_store; Master restored{&restored_store, nullptr, nullptr}; restored.begin();
  CHECK_EQ(label_post(restored, "backup", label_get(m, "backup")).status, 200);
  auto after = label_json(label_get(restored, "devices"));
  CHECK_EQ(after["devices"][0]["id"].as<std::string>(), std::string("CO₂"));
  CHECK_EQ(after["devices"][0]["links"][1]["key"].as<std::string>(), std::string("otro/prefijo/luz"));
}

TEST_CASE("rotulos: el nombre del alta y del virtual identifica sus puntos y avisos") {
  LabelStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"Clima CO2","label":"Clima CO2","driver":"esphome","host":"192.0.2.18"})").status, 200);
  auto devices = label_json(label_get(m, "devices"));
  CHECK_EQ(devices["devices"][0]["display_name"].as<std::string>(), std::string("Clima CO2"));
  CHECK_EQ(label_post(m, "devices/confirm", R"({"id":"clima-co2","kind":"clima","links":[{"entity":"sensor/T","key":"clima-co2/clima/temp"}]})").status, 200);
  CHECK_EQ(label_post(m, "virtuals", R"({"virtuals":[{"id":"max-canopy","name":"Máximo canopy","op":"max","points":["clima-co2/clima"]}]})").status, 200);
  const auto state = label_json(label_get(m, "state"));
  CHECK_EQ(state["point_labels"]["clima-co2/clima"].as<std::string>(), std::string("Clima CO2"));
  CHECK_EQ(state["point_labels"]["max-canopy"].as<std::string>(), std::string("Máximo canopy"));
}

TEST_CASE("rotulos: un Clima con temperatura y luz conserva el nombre del equipo") {
  LabelStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"Clima CO2","label":"Clima CO2","driver":"esphome","host":"192.0.2.18"})").status, 200);
  CHECK_EQ(label_post(m, "devices/confirm", R"({"id":"clima-co2","kind":"clima","links":[
    {"entity":"sensor/Temperatura clima_sht4x_44","key":"clima-co2/sht4x_44/temp"},
    {"entity":"sensor/Humedad clima_sht4x_44","key":"clima-co2/sht4x_44/rh"},
    {"entity":"sensor/Luz clima_bh1750_23","key":"clima-co2/bh1750_23/lux"}
  ]})").status, 200);
  const auto state = label_json(label_get(m, "state"));
  CHECK_EQ(state["point_labels"]["clima-co2/sht4x_44"].as<std::string>(), std::string("Clima CO2"));
  m.room().set_phase("flora", cptest::at(2, 0), 1000);
  for (int min = 0; min <= 10; ++min) {
    const auto night = cptest::at(2, min);
    const auto now = 1000 + 60000 * min;
    m.room().on_sensor("clima-co2/bh1750_23/lux", 30000, now, night);
    m.room().tick(night, now);
  }
  const auto &alerts = m.room().alerts().active();
  CHECK(alerts.count("luz-noche") == 1);
  if (alerts.count("luz-noche"))
    CHECK(alerts.at("luz-noche").text.find("Clima CO2 marca 30000 lx") != std::string::npos);
}

TEST_CASE("estado: la ultima lectura valida sobrevive a una señal vencida o ausente") {
  LabelStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  m.room().on_sensor("clima/temp", 23, 1000);
  m.room().on_sensor_unknown("clima/temp", 2000);
  m.room().on_sensor_unknown("clima/rh", 2000);
  const auto state = label_json(m.api("GET", "/cp/api/state", "", "", cptest::at(10, 5), 301000).body);
  for (JsonObjectConst sensor : state["sensors"].as<JsonArrayConst>()) {
    CHECK(sensor["value"].isNull());
    if (sensor["key"] == "clima/temp") {
      CHECK_EQ(sensor["last_value"].as<int>(), 23);
      CHECK_EQ(sensor["last_value_age_s"].as<int>(), 300);
    } else {
      CHECK(sensor["last_value"].isNull());
    }
  }
}

TEST_CASE("rotulos: label invalido se rechaza sin cambios parciales") {
  LabelStore store; Master m{&store, nullptr, nullptr}; m.begin();
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"clima","driver":"esphome","host":"192.0.2.18"})").status, 200);
  CHECK_EQ(label_post(m, "devices/confirm", R"({"id":"clima","label":"Original","links":[]})").status, 200);
  const std::string before = label_get(m, "devices");
  for (const std::string &body : {std::string(R"({"id":"clima","label":false,"links":[]})"),
      std::string(R"({"id":"clima","label":"Cambiado","links":[{"entity":"sensor/T","key":"clima/temp","label":42}]})"),
      std::string(R"({"id":"clima","label":")") + std::string(129, 'x') + R"(","links":[]})"}) {
    CHECK_EQ(label_post(m, "devices/confirm", body).status, 400);
    CHECK_EQ(label_get(m, "devices"), before);
  }
}
TEST_CASE("rotulos: aviso usa nombre actual con clave estable e historial previo literal") {
  Alerts alerts{nullptr, 600000, 1000};
  alerts.watch_device("CO₂", 0); alerts.check_devices(1001);
  CHECK_EQ(alerts.active().at("sin-senal:CO₂").text, std::string("CO₂ sin señal"));
  alerts.set_names({{"CO₂", "Clima del fondo"}}); alerts.check_devices(1100);
  CHECK_EQ(alerts.active().at("sin-senal:CO₂").text, std::string("Clima del fondo sin señal"));
  CHECK_EQ(alerts.history().front().text, std::string("CO₂ sin señal"));
}

TEST_CASE("rotulos: avisos separan namespace de id de equipo y clave de entidad") {
  Alerts alerts{nullptr, 600000, 1000};
  // Un id coincide con el rótulo de otro: cada identidad se resuelve una sola vez.
  alerts.set_names({{"bomba", "Equipo A"}, {"Equipo A", "Equipo C"}}, {{"bomba", "Salida B"}});
  alerts.watch_device("Equipo A", 0);
  alerts.watch_device("bomba", 0); alerts.check_devices(1001);
  CHECK_EQ(alerts.active().at("sin-senal:bomba").text, std::string("Equipo A sin señal"));
  CHECK_EQ(alerts.display_name("bomba"), std::string("Salida B"));
  CHECK_EQ(alerts.active().at("sin-senal:Equipo A").text, std::string("Equipo C sin señal"));
}

// Aire ya no va en una salida del Potencia: la Salida 6 rotulada es un calefactor; el rótulo es lo que se prueba.
TEST_CASE("rotulos: salidas sin label usan rol y canal duplicado sin cambiar API") {
  LabelStore store; Master m{&store, nullptr, nullptr}; m.begin();
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"potencia","driver":"esphome","host":"192.0.2.19"})").status, 200);
  const std::string body = R"({"id":"potencia","kind":"potencia","links":[
    {"entity":"switch/Salida 5","key":"ajeno/canal5","role":"deshumidificador"},
    {"entity":"switch/Salida 8","key":"potencia/salida_8","role":"ventilador"},
    {"entity":"switch/Salida 12","key":"potencia/salida_12","role":"ventilador"},
    {"entity":"switch/Salida 6","key":"potencia/salida_6","role":"calefactor","label":"Aire del fondo 🌱"},
    {"entity":"switch/Relé libre","key":"potencia/salida_7","role":""},
    {"entity":"switch/Salida 9","key":"potencia/salida_9","role":"otro","label":"Far red"}]})";
  CHECK_EQ(label_post(m, "devices/confirm", body).status, 200);
  auto &alerts = m.room().alerts();
  CHECK_EQ(alerts.display_name("ajeno/canal5"), std::string("Deshumidificador"));
  CHECK_EQ(alerts.display_name("potencia/salida_8"), std::string("Ventilador · Salida 8"));
  CHECK_EQ(alerts.display_name("potencia/salida_12"), std::string("Ventilador · Salida 12"));
  CHECK_EQ(alerts.display_name("potencia/salida_6"), std::string("Aire del fondo 🌱"));
  CHECK_EQ(alerts.display_name("potencia/salida_7"), std::string("Relé libre"));
  CHECK_EQ(alerts.display_name("potencia/salida_9"), std::string("Far red"));
  const auto config = label_json(label_get(m, "devices"));
  CHECK_EQ(config["devices"][0]["links"][0]["key"].as<std::string>(), std::string("ajeno/canal5"));
  CHECK(config["devices"][0]["links"][0]["label"].isUnbound());
  // El aviso y Telegram nacen con el nombre visible; key/ref e historia anterior siguen literales.
  CHECK_EQ(label_post(m, "settings", R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})").status, 200);
  CHECK_EQ(label_post(m, "manual", R"({"output":"ajeno/canal5","on":false})").status, 200);
  m.tick(cptest::at(23, 0), 43202000U);
  const auto event = alerts.active().at("manual-largo:ajeno/canal5");
  CHECK_EQ(event.text, std::string("Deshumidificador está en manual hace más de 12 h"));
  m.tick(cptest::at(23, 0, 6), 43208000U);
  bool telegram = false;
  for (const auto &request : m.take_outbox()) if (request.host == "api.telegram.org") {
    const auto payload = label_json(request.body);
    telegram = telegram || payload["text"].as<std::string>().find(event.text) != std::string::npos;
  }
  CHECK(telegram);
  std::string renamed = body;
  const std::string role = "\"role\":\"deshumidificador\"";
  renamed.replace(renamed.find(role), role.size(), role + ",\"label\":\"Secador del fondo\"");
  CHECK_EQ(label_post(m, "devices/confirm", renamed).status, 200);
  CHECK_EQ(alerts.display_name("ajeno/canal5"), std::string("Secador del fondo"));
  CHECK_EQ(alerts.history().back().text, event.text);
  const auto state = label_json(label_get(m, "state"));
  bool literal = false;
  for (JsonObjectConst output : state["outputs"].as<JsonArrayConst>()) if (output["key"] == "ajeno/canal5") {
    literal = true;
    CHECK_EQ(output["cause"].as<std::string>(), std::string("manual"));
  }
  CHECK(literal);
}

TEST_CASE("estado: una puerta quieta conserva su valor mientras su equipo hable") {
  LabelStore store;
  Master m{&store, nullptr, nullptr};
  m.begin();
  CHECK_EQ(label_post(m, "devices/add", R"({"id":"potencia","label":"Potencia","driver":"esphome","host":"192.0.2.19"})").status, 200);
  CHECK_EQ(label_post(m, "devices/confirm", R"({"id":"potencia","kind":"potencia","links":[{"entity":"binary_sensor/Puerta","key":"potencia/puerta"}]})").status, 200);
  const auto door = [&m](uint32_t now_ms) {
    const auto state = label_json(m.api("GET", "/cp/api/state", "", "", cptest::at(10, 5), now_ms).body);
    for (JsonObjectConst sensor : state["sensors"].as<JsonArrayConst>())
      if (sensor["key"] == "potencia/puerta") return sensor["value"].isNull() ? -1 : sensor["value"].as<int>();
    return -2;
  };
  m.room().on_device_seen("potencia", 1000);
  m.room().on_sensor("potencia/puerta", 0, 1000);
  CHECK_EQ(door(2000), 0);
  // Diez minutos sin cambios, con el equipo hablando: sigue cerrada, no «sin lectura».
  m.room().on_device_seen("potencia", 600000);
  CHECK_EQ(door(601000), 0);
  // Un unknown explícito, o el equipo callado: no se sabe.
  m.room().on_sensor_unknown("potencia/puerta", 602000);
  CHECK_EQ(door(603000), -1);
  m.room().on_sensor("potencia/puerta", 1, 604000);
  CHECK_EQ(door(605000), 1);
  CHECK_EQ(door(604000 + 3600000), -1);
}
