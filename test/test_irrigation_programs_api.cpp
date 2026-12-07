#include <string>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

JsonDocument parse_json(const std::string &body) {
  JsonDocument doc;
  deserializeJson(doc, body);
  return doc;
}

void configure_valves(Master &m) {
  RoomConfig config;
  config.irrigation.pump = "p/pump";
  config.irrigation.zone_valves = {"p/z1", "p/z2", "p/z3"};
  config.irrigation.prime_s = {2, 3, 0};
  m.room().configure(config);
}

// POST de programas re-deriva la config de riego de las entidades confirmadas (apply_room_config_),
// así que el setup con valves a mano se pisa. Se confirma el dispositivo como en la aceptación.
void confirm_riego(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
        {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
        {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
        {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})",
        at(10, 0), 0);
}

}  // namespace

TEST_CASE("programas: de fábrica las 8 zonas están apagadas y GET responde 200") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const ApiResponse r = m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0);
  CHECK_EQ(r.status, 200);
  JsonDocument doc = parse_json(r.body);
  CHECK_EQ(doc["zones"].size(), 8U);
  if (doc["zones"].size() == 8U) CHECK_EQ(doc["zones"][0]["enabled"].as<bool>(), false);
}

TEST_CASE("programas: la zona 8 se guarda y GET la devuelve") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const std::string z8 =
      R"({"zones":[{"zone":8,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", z8, at(10, 0), 0).status, 200);
  JsonDocument doc = parse_json(m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  CHECK_EQ(doc["zones"].size(), 8U);
  if (doc["zones"].size() != 8U) return;
  CHECK_EQ(doc["zones"][7]["enabled"].as<bool>(), true);
}

TEST_CASE("programas: POST guarda el programa y GET lo devuelve; zona fuera de 1-8 responde 400") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const std::string ok =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":4,"amount":120,"start_min":120,"every_min":120}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", ok, at(10, 0), 0).status, 200);
  JsonDocument doc = parse_json(m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  CHECK_EQ(doc["zones"][0]["enabled"].as<bool>(), true);
  CHECK_EQ(doc["zones"][0]["blocks"][0]["count"].as<int>(), 4);
  const std::string zona9 =
      R"({"zones":[{"zone":9,"enabled":false,"unit":"s","blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", zona9, at(10, 0), 0).status, 400);
}

TEST_CASE("irrigate ml sin caudal calibrado responde 409 zona sin caudal") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const ApiResponse r = m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"ml":100})", at(10, 0), 0);
  CHECK_EQ(r.status, 409);
  CHECK(r.body.find("zona sin caudal") != std::string::npos);
}

TEST_CASE("irrigate ml usa el caudal del programa: 600 ml a 60 ml/min son 600 s") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const std::string caudal =
      R"({"zones":[{"zone":1,"enabled":false,"unit":"ml","flow_ml_min":60,)"
      R"("blocks":[{"count":1,"amount":100,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", caudal, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"ml":600})", at(10, 0), 0).status, 200);
  JsonDocument state = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_NEAR(state["irrigation"]["last"]["seconds"].as<double>(), 600.0, .01);
}

TEST_CASE("irrigate exige exactamente seconds o ml: sin duración o con las dos responde 400") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_valves(m);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60,"ml":10})", at(10, 0), 0).status, 400);
  // Control positivo: sin esto, un servidor que rechace todo con 400 también pasaría los dos casos de arriba.
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 0).status, 200);
}

TEST_CASE("riego: el máximo de la válvula incluye cebado y aplica a segundos y ml") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto post = [&](const char *path, const char *body) { return m.api("POST", path, "", body, at(10, 0), 1000); };
  CHECK_EQ(post("/cp/api/irrigation/programs", R"({"zones":[{"zone":1,"enabled":false,"unit":"s","flow_ml_min":60,"prime_s":20,"blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]})").status, 200);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":180,"min_value":"0","max_value":"604800"})", ""}, at(10, 0), 1000);
  const auto excess = post("/cp/api/irrigate", R"({"zone":1,"seconds":161})");
  CHECK_EQ(excess.status, 409);
  CHECK(excess.body.find("180") != std::string::npos);
  CHECK_EQ(post("/cp/api/irrigate", R"({"zone":1,"ml":161})").status, 409);
  CHECK_EQ(post("/cp/api/irrigate", R"({"zone":1,"seconds":160})").status, 200);
}

TEST_CASE("riego: el máximo y el mínimo se validan al escribir cualquiera") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona max abierta","value":180,"min_value":"0","max_value":"604800"})", ""}, at(10, 0), 1000);
  m.on_esphome_event("riego1", {"state", R"({"id":"number/Zona min abierta","value":30,"min_value":"30","max_value":"3600"})", ""}, at(10, 0), 1000);
  const auto setting = [&](const char *body) { return m.api("POST", "/cp/api/devices/setting", "", body, at(10, 0), 1000); };
  CHECK_EQ(setting(R"({"device":"riego1","entity":"number/Zona max abierta","value":29})").status, 400);
  CHECK_EQ(setting(R"({"device":"riego1","entity":"number/Zona min abierta","value":181})").status, 400);
  CHECK_EQ(setting(R"({"device":"riego1","entity":"number/Zona max abierta","value":180})").status, 200);
}

TEST_CASE("programas: POST sin prime_s en la zona conserva el cebado guardado") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50,"prime_s":[20,0,5,0]})",
                 at(10, 0), 0).status, 200);
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":4,"amount":120,"start_min":120,"every_min":120}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);
  JsonDocument doc = parse_json(m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  CHECK_EQ(doc["zones"][0]["prime_s"].as<int>(), 20);
  CHECK_EQ(doc["zones"][2]["prime_s"].as<int>(), 5);
}

TEST_CASE("POST room sin programas en el cuerpo conserva los programas guardados") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":4,"amount":120,"start_min":120,"every_min":120}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})",
                 at(10, 0), 0).status, 200);
  JsonDocument doc = parse_json(m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  CHECK_EQ(doc["zones"][0]["enabled"].as<bool>(), true);
}

TEST_CASE("POST room sin presostato ni cebado en el cuerpo conserva los guardados") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":false,"unit":"s","flow_ml_min":0,"prime_s":30,)"
      R"("blocks":[{"count":4,"amount":120,"start_min":120,"every_min":120}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/pump", "", R"({"pressure_switch":true})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})",
                 at(10, 0), 0).status, 200);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st["irrigation"]["pressure_switch"].as<bool>(), true);
  JsonDocument doc = parse_json(m.api("GET", "/cp/api/irrigation/programs", "", "", at(10, 0), 0).body);
  CHECK_EQ(doc["zones"][0]["prime_s"].as<int>(), 30);
}

TEST_CASE("riego: la zona 8 cableada se prende con POST irrigate zone 8") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
                 {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
                 {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
                 {"entity":"switch/Zona 8","key":"riego1/zona8","role":"zona8"},
                 {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})",
                 at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":8,"seconds":60})", at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 0);  // el riego reclama la válvula en su tick, no al encolar el pedido
  const auto resolution = m.room().arbiter().resolve("riego1/zona8");
  CHECK(resolution.on);
}

TEST_CASE("riego ajustes: de fábrica /state muestra flow_check_s 15, flow_min 0,5 y grace_s 120") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st["irrigation"]["flow_check_s"].as<int>(), 15);
  CHECK_NEAR(st["irrigation"]["flow_min"].as<double>(), 0.5, .001);
  CHECK_EQ(st["irrigation"]["grace_s"].as<int>(), 120);
}

TEST_CASE("riego ajustes: POST irrigation/settings parcial cambia sólo los campos que vienen") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", R"({"flow_min":2})", at(10, 0), 0).status, 200);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_NEAR(st["irrigation"]["flow_min"].as<double>(), 2.0, .001);
  CHECK_EQ(st["irrigation"]["flow_check_s"].as<int>(), 15);
  CHECK_EQ(st["irrigation"]["grace_s"].as<int>(), 120);
  // El umbral y el chequeo llegan a la config viva de Irrigation (no sólo al JSON).
  CHECK_NEAR(static_cast<double>(m.room().irrigation().config().flow_min), 2.0, .001);
  CHECK_EQ(m.room().irrigation().config().flow_check_ms, 15000U);
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", R"({"grace_s":300})", at(10, 0), 0).status, 200);
  JsonDocument st2 = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st2["irrigation"]["grace_s"].as<int>(), 300);
  CHECK_NEAR(st2["irrigation"]["flow_min"].as<double>(), 2.0, .001);
}

TEST_CASE("riego ajustes: fuera de rango responde 400 y no cambia nada") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const char *bodies[] = {R"({"flow_check_s":4})", R"({"flow_check_s":121})", R"({"flow_min":0.05})",
                          R"({"flow_min":11})",    R"({"grace_s":-1})",       R"({"grace_s":3601})",
                          // Atómico: el flow_min válido no se aplica si el grace_s de la misma llamada es inválido.
                          R"({"flow_min":2,"grace_s":3601})"};
  for (const char *body : bodies)
    CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", body, at(10, 0), 0).status, 400);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_NEAR(st["irrigation"]["flow_min"].as<double>(), 0.5, .001);
  CHECK_EQ(st["irrigation"]["flow_check_s"].as<int>(), 15);
  CHECK_EQ(st["irrigation"]["grace_s"].as<int>(), 120);
  // Control positivo: los bordes válidos sí se aceptan.
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", R"({"flow_check_s":120,"flow_min":10,"grace_s":0})",
                 at(10, 0), 0).status, 200);
}

TEST_CASE("room conserva los ajustes de riego si el cuerpo no los trae") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", R"({"flow_check_s":30,"flow_min":2,"grace_s":300})",
                 at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})",
                 at(10, 0), 0).status, 200);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st["irrigation"]["flow_check_s"].as<int>(), 30);
  CHECK_NEAR(st["irrigation"]["flow_min"].as<double>(), 2.0, .001);
  CHECK_EQ(st["irrigation"]["grace_s"].as<int>(), 300);
  // Y si el cuerpo sí los trae, POST room los aplica.
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50,"grace_s":600})",
                 at(10, 0), 0).status, 200);
  JsonDocument st2 = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st2["irrigation"]["grace_s"].as<int>(), 600);
  CHECK_EQ(st2["irrigation"]["flow_check_s"].as<int>(), 30);
}

TEST_CASE("programa: la gracia de la config decide cuándo un turno pasa a vencido") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const std::string prog =
      R"({"zones":[{"zone":1,"enabled":true,"unit":"s","flow_ml_min":0,)"
      R"("blocks":[{"count":1,"amount":60,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", prog, at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 0);
  const auto shots = m.room().program_today();
  CHECK(!shots.empty());
  if (shots.empty()) return;
  const int when = static_cast<int>(shots[0].minute) + 3;  // 3 min después del turno = 180 s
  const auto state_of_first = [&](void) {
    for (const auto &s : m.room().program_today())
      if (s.zone == 1 && s.minute == shots[0].minute) return s.state;
    return std::string("sin turno");
  };
  m.tick(at(when / 60, when % 60), 0);
  CHECK_EQ(state_of_first(), std::string("vencido"));  // 180 s >= 120 s de gracia de fábrica
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/settings", "", R"({"grace_s":300})", at(when / 60, when % 60), 0).status, 200);
  m.tick(at(when / 60, when % 60), 0);
  CHECK_EQ(state_of_first(), std::string("en curso"));  // 180 s < 300 s: el turno todavía está en la gracia y dispara
}

TEST_CASE("riego today_zones: ml por zona = segundos x caudal / 60 con caudal calibrado") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const std::string caudal =
      R"({"zones":[{"zone":1,"enabled":false,"unit":"ml","flow_ml_min":60,)"
      R"("blocks":[{"count":1,"amount":100,"start_min":0,"every_min":60}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/irrigation/programs", "", caudal, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 0);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 100);
  m.tick(at(10, 0), 1000);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 16000).body);
  CHECK_EQ(st["irrigation"]["today_zones"].size(), 1U);
  if (st["irrigation"]["today_zones"].size() != 1U) return;
  CHECK_EQ(st["irrigation"]["today_zones"][0]["zone"].as<int>(), 1);
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["s"].as<double>(), 15.0, .01);
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["ml"].as<double>(), 15.0, .01);
  CHECK_NEAR(st["irrigation"]["today"][0]["s"].as<double>(), 60.0, .01);
  CHECK(st["irrigation"]["today_zones"][0]["estimated"].as<bool>());
}

TEST_CASE("riego today_zones: sin caudal calibrado el ml de la zona es null") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 0);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st["irrigation"]["today_zones"].size(), 1U);
  if (st["irrigation"]["today_zones"].size() != 1U) return;
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["s"].as<double>(), 0.0, .01);
  CHECK(st["irrigation"]["today_zones"][0]["ml"].isNull());
}

TEST_CASE("riego today_zones: sin corridas hoy la lista queda vacía") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  JsonDocument st = parse_json(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(st["irrigation"]["today_zones"].size(), 0U);
}

TEST_CASE("riego cortado: Hoy suma el tiempo transcurrido y separa lo pedido") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto now = at(10, 0);
  const auto state = [&](uint32_t ms) { return parse_json(m.api("GET", "/cp/api/state", "", "", now, ms).body); };
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", now, 0).status, 200);
  m.tick(now, 0);
  CHECK(!state(0)["irrigation"]["confirmed"].as<bool>());
  const auto config = m.room().irrigation().config();
  const auto valve = config.zone_valves.empty() ? std::string() : config.zone_valves[0];
  if (!valve.empty()) m.room().on_device_state(valve, true, now, 100);
  m.tick(now, 1000);
  if (!config.pump.empty()) m.room().on_device_state(config.pump, true, now, 1100);
  m.tick(now, 1200);
  CHECK(state(1200)["irrigation"]["confirmed"].as<bool>());
  CHECK_EQ(m.api("POST", "/cp/api/irrigate/stop", "", "{}", now, 2000).status, 200);
  CHECK(state(2000)["irrigation"]["stopping"].as<bool>());
  m.tick(now, 2000);
  const auto st = state(2000);
  const auto run = st["irrigation"]["today"][0];
  CHECK(run["interrupted"].as<bool>());
  CHECK(run["stopped"].as<bool>());  // La cortó un «Parar» (detención), no una falla
  CHECK(run["id"].as<uint32_t>() > 0U);  // La web la reconoce por id
  CHECK_NEAR(run["s"].as<double>(), 60.0, .01);
  CHECK(run["effective_s"].as<double>() > 0.0);
  CHECK(run["effective_s"].as<double>() < 3.0);
  CHECK_NEAR(st["irrigation"]["today_zones"][0]["s"].as<double>(), run["effective_s"].as<double>(), .01);
}

TEST_CASE("estado conserva el último reporte de una salida sin usarlo como confirmación") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  const auto now = at(10, 0);
  const auto &config = m.room().irrigation().config();
  const auto key = config.pump.empty() ? config.zone_valves.front() : config.pump;
  m.room().on_device_state(key, true, now, 1000);
  m.room().on_device_unknown(key, now, 2000, "sin contacto");
  auto st = parse_json(m.api("GET", "/cp/api/state", "", "", now, 8000).body);
  for (const auto o : st["outputs"].as<JsonArrayConst>()) {
    if (o["key"].as<std::string>() != key) continue;
    CHECK(o["observed"].isNull());
    CHECK(o["reported"]["on"].isNull());
    CHECK(o["last_reported"]["on"].as<bool>());
    CHECK_EQ(o["last_reported"]["on_age_s"].as<unsigned>(), 7U);
    return;
  }
  CHECK(false);
}
