#include <algorithm>
#include <string>

#include <ArduinoJson.h>

#include "config_json.h"
#include "devices.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

TEST_CASE("entity units: se guardan por equipo y se actualizan sin duplicar entidades") {
  DeviceRegistry reg;
  CHECK(reg.add_manual(DriverKind::ESPHOME, "192.0.2.1", "clima"));
  CHECK(reg.add_manual(DriverKind::ESPHOME, "192.0.2.2", "otro"));
  reg.saw_entity("clima", "sensor/Temperatura", "°F");
  reg.saw_entity("otro", "sensor/Temperatura", "°F");
  reg.saw_entity("clima", "sensor/Temperatura", "°C");
  reg.saw_entity("clima", "sensor/Temperatura");  // un evento sin uom conserva la unidad
  reg.saw_entity("clima", "switch/Bomba");
  reg.saw_entity("clima", "", "ppm");
  reg.saw_entity("ausente", "sensor/CO2", "ppm");

  const Device *clima = reg.find("clima");
  CHECK_EQ(clima->seen_entities.size(), 2U);
  CHECK_EQ(clima->entity_units.size(), 1U);
  CHECK_EQ(clima->entity_units.at("sensor/Temperatura"), std::string("°C"));
  CHECK_EQ(reg.find("otro")->entity_units.at("sensor/Temperatura"), std::string("°F"));
  CHECK(clima->entity_units.count("switch/Bomba") == 0);

  CHECK(reg.confirm("clima", "clima", "cuarto", "clima", {}));
  CHECK_EQ(reg.find("clima")->entity_units.at("sensor/Temperatura"), std::string("°C"));
}

TEST_CASE("entity units: tope de 64 permite unidades tardias y cambios en entidades existentes") {
  DeviceRegistry reg;
  CHECK(reg.add_manual(DriverKind::ESPHOME, "192.0.2.1", "clima"));
  reg.saw_entity("clima", "sensor/0");
  for (int i = 1; i < 70; ++i)
    reg.saw_entity("clima", "sensor/" + std::to_string(i), "°C");
  reg.saw_entity("clima", "sensor/0", "ppm");
  reg.saw_entity("clima", "sensor/1", "°F");
  reg.saw_entity("clima", "sensor/0");

  const Device *d = reg.find("clima");
  CHECK_EQ(d->seen_entities.size(), 64U);
  CHECK_EQ(d->entity_units.size(), 64U);
  CHECK_EQ(d->entity_units.at("sensor/0"), std::string("ppm"));
  CHECK_EQ(d->entity_units.at("sensor/1"), std::string("°F"));
  CHECK(d->entity_units.count("sensor/64") == 0);
  CHECK(std::find(d->seen_entities.begin(), d->seen_entities.end(), "sensor/64") == d->seen_entities.end());
}

TEST_CASE("entity units: SSE de ESPHome publica uom junto a seen antes del alta") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  CHECK(master.registry().add_manual(DriverKind::ESPHOME, "192.0.2.1", "clima"));
  const char *events[] = {
      R"({"id":"sensor/Temperatura","value":24,"uom":"°C"})",
      R"({"id":"sensor/Clima/Temperatura SHT30","value":75,"uom":"°F"})",
      R"({"id":"sensor-co2","value":600,"uom":"ppm"})",
      R"({"id":"sensor/luz","name_id":"sensor/Luz","value":300,"uom":"lx"})",
      R"({"id":"sensor/Humedad","value":60,"uom":"%"})",
      R"({"id":"switch/Bomba","value":false})",
      R"({"id":"sensor/Temperatura","value":25})"};
  for (const char *body : events)
    master.on_esphome_event("clima", SseEvent{"state", body, ""}, at(12, 0), 1000);

  const ApiResponse response = master.api("GET", "/cp/api/devices", "", "", at(12, 0), 1000);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  const JsonObjectConst d = doc["devices"][0].as<JsonObjectConst>();
  CHECK(d["status"] == "new");
  CHECK_EQ(d["seen"].size(), 6U);
  CHECK_EQ(d["units"].size(), 5U);
  CHECK(d["units"]["sensor/Temperatura"] == "°C");
  CHECK(d["units"]["sensor/Clima/Temperatura SHT30"] == "°F");
  CHECK(d["units"]["sensor-co2"] == "ppm");
  CHECK(d["units"]["sensor/Luz"] == "lx");
  CHECK(d["units"]["sensor/Humedad"] == "%");
  CHECK_EQ(d["links"].size(), 0U);
}

TEST_CASE("entity units: JSON publico escapa nombres y unidades; respaldo omite datos observados") {
  DeviceRegistry reg;
  CHECK(reg.add_manual(DriverKind::ESPHOME, "192.0.2.1", "clima"));
  const std::string entity = "sensor/Temperatura \"SHT30\"\\clima";
  const std::string unit = "unidad \"x\"\\y";
  reg.saw_entity("clima", entity, unit);

  JsonDocument doc;
  write_devices(doc.to<JsonObject>(), reg.devices(), false);
  std::string serialized;
  serializeJson(doc, serialized);
  JsonDocument parsed;
  CHECK(!deserializeJson(parsed, serialized));
  CHECK_EQ(parsed["devices"][0]["seen"][0].as<std::string>(), entity);
  CHECK_EQ(parsed["devices"][0]["units"][entity].as<std::string>(), unit);

  JsonDocument backup;
  write_devices(backup.to<JsonObject>(), reg.devices(), true);
  CHECK(backup["devices"][0]["seen"].isUnbound());
  CHECK(backup["devices"][0]["units"].isUnbound());

  reg.add_manual(DriverKind::ESPHOME, "192.0.2.2", "vacio");
  write_devices(doc.to<JsonObject>(), reg.devices(), false);
  CHECK(doc["devices"][1]["units"].is<JsonObject>());
  CHECK_EQ(doc["devices"][1]["units"].size(), 0U);
}
