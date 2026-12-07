#include <map>
#include <string>

#include <ArduinoJson.h>

#include "datalog.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "profile.h"
#include "proto_esphome.h"

using namespace cp;

namespace {

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &value) override {
    const auto found = data.find(section);
    if (found == data.end()) return false;
    value = found->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    data[section] = value;
    return true;
  }
};

struct Disk : DataLog {
  std::map<int32_t, std::vector<std::string>> rows;
  void append(const LogRecord &record) override { rows[record.day].push_back(csv_line(record, "cuarto")); }
  bool read_day(int32_t day, const ReadCallback &fn) override {
    for (const auto &row : rows[day]) fn(row);
    return true;
  }
  void sample(const WallTime &t, const char *key, const char *value) {
    LogRecord record;
    record.time_valid = true;
    record.epoch_s = t.epoch_s;
    record.day = t.day;
    record.sec_of_day = t.sec_of_day;
    record.id = key;
    record.value = value;
    record.kind = LogKind::SENSOR;
    append(record);
  }
};

WallTime wall_at(int32_t day, int sec) { return {true, int64_t(day) * 86400 + sec + 10800, sec, day}; }

JsonDocument get_data(Master &master, const char *query, const WallTime &wall) {
  const auto response = master.api("GET", "/cp/api/data", query, "", wall, 1000);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  return doc;
}

bool has_key(JsonDocument &doc, const char *key) {
  for (JsonVariantConst item : doc["keys"].as<JsonArrayConst>())
    if (item.as<std::string>() == key) return true;
  return false;
}

bool catalog_row(JsonDocument &doc, const char *key, const char *point, const char *variable, const char *label, const char *unit) {
  for (JsonObjectConst item : doc["catalog"].as<JsonArrayConst>()) {
    if (item["key"].as<std::string>() != key) continue;
    CHECK_EQ(item["point"].as<std::string>(), std::string(point));
    CHECK_EQ(item["variable"].as<std::string>(), std::string(variable));
    CHECK_EQ(item["label"].as<std::string>(), std::string(label));
    CHECK_EQ(item["unit"].as<std::string>(), std::string(unit));
    return true;
  }
  return false;
}

}  // namespace

TEST_CASE("catalogo de graficos: clima sin virtual, historial intacto y clave vieja") {
  const int32_t day = days_from_civil(2026, 10, 10);
  const auto now = wall_at(day, 12 * 3600);
  MemStore store;
  Disk disk;
  disk.sample(wall_at(day, 11 * 3600), "retirado/temp", "24");
  disk.sample(wall_at(day, 11 * 3600), "libre", "1");
  Master master(&store, &disk, nullptr);
  master.begin();
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.30", "clima3", false, 0);
  const auto confirmed = master.api("POST", "/cp/api/devices/confirm", "",
                                     R"({"id":"clima3","room":"cuarto","links":[
                                       {"entity":"sensor/T1","key":"clima3/sht3x_44/temp","label":"Aire"},
                                       {"entity":"sensor/H1","key":"clima3/sht3x_44/rh","label":"Aire"},
                                       {"entity":"sensor/T2","key":"clima3/sht3x_45/temp"},
                                       {"entity":"sensor/P","key":"clima3/presion"},
                                       {"entity":"sensor/Bat","key":"clima3/bateria"},
                                       {"entity":"sensor/CO2suelto","key":"clima3/canal-co2","label":"CO2 suelto"}]})",
                                     now, 0);
  CHECK_EQ(confirmed.status, 200);
  CHECK_EQ(master.api("POST", "/cp/api/point-name", "", R"({"point":"clima3/sht3x_45","name":"Aire"})", now, 0).status, 200);
  master.registry().saw_entity("clima3", "sensor/T1", "°F");
  master.registry().saw_entity("clima3", "sensor/P", "hPa");
  master.registry().saw_entity("clima3", "sensor/Bat", "%");
  master.registry().saw_entity("clima3", "sensor/CO2suelto", "ppm");

  auto list = get_data(master, "", now);
  CHECK_EQ(list["keys"].size(), 0U);
  CHECK_EQ(list["catalog"].size(), 4U);
  CHECK(catalog_row(list, "clima3/sht3x_44/temp", "clima3/sht3x_44", "temp", "Aire", "°F"));
  CHECK(catalog_row(list, "clima3/sht3x_44/rh", "clima3/sht3x_44", "rh", "Aire", "%"));
  CHECK(catalog_row(list, "clima3/sht3x_45/temp", "clima3/sht3x_45", "temp", "Aire", "°C"));
  CHECK(catalog_row(list, "clima3/canal-co2", "clima3/canal-co2", "co2", "CO2 suelto", "ppm"));
  for (JsonObjectConst item : list["catalog"].as<JsonArrayConst>()) {
    const std::string key = item["key"].as<std::string>();
    CHECK(key != "clima3/presion");
    CHECK(key != "clima3/bateria");
    CHECK(key != "retirado/temp");
    CHECK(key != "libre");
    CHECK(item["variable"].as<std::string>() != "vpd");
  }

  auto week = get_data(master, "hours=168", now);
  CHECK(has_key(week, "retirado/temp"));
  CHECK(has_key(week, "libre"));
  CHECK_EQ(week["keys"].size(), 2U);
  CHECK_EQ(week["catalog"].size(), 4U);
  CHECK(!catalog_row(week, "retirado/temp", "", "", "", ""));
  CHECK(!catalog_row(week, "libre", "", "", "", ""));

  JsonDocument reading;
  reading["id"] = "sensor/T1";
  reading["value"] = 21.5;
  std::string body;
  serializeJson(reading, body);
  master.on_esphome_event("clima3", SseEvent{"state", body, ""}, wall_at(day, 2), 2000);
  master.tick(wall_at(day, 60), 60000);
  auto serie = get_data(master, "key=clima3/sht3x_44/temp", wall_at(day, 60));
  CHECK(serie["catalog"].isNull());
  CHECK_EQ(serie["key"].as<std::string>(), std::string("clima3/sht3x_44/temp"));
  CHECK(serie["samples"].size() >= 1U);
  auto old = get_data(master, "key=libre", wall_at(day, 60));
  CHECK(old["catalog"].isNull());
  CHECK_EQ(old["key"].as<std::string>(), std::string("libre"));
  CHECK_EQ(old["samples"].size(), 0U);
}
