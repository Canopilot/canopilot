// La política se usa con datos y efectos acotados: no necesita una instancia de Master.
#include "harness.h"
#include "master_internal.h"
using namespace cp;
using namespace cp::detail;
namespace {
struct Effects : ConfigurationEffects {
  RoomSettings &room;
  MasterSettings &settings;
  DeviceRegistry &devices;
  std::vector<std::string> trace;
  bool saved{false};
  Effects(RoomSettings &r, MasterSettings &s, DeviceRegistry &d) : room(r), settings(s), devices(d) {}
  void persist_devices() override { trace.push_back("devices:" + room.id + ":" + devices.devices().front().room); }
  void persist_room() override { trace.push_back("room:" + room.id); }
  bool persist_settings() override { trace.push_back("settings:" + settings.mqtt_host); return saved; }
  void apply() override { trace.push_back("apply"); }
  void mqtt_changed() override { trace.push_back("mqtt:" + settings.mqtt_host); }
};
}
TEST_CASE("config policy: validar preserva campos omitidos y null sin tocar estado") {
  RoomSettings room, next; MasterSettings settings, proposed;
  room.point_names["punto"] = "Canopia"; room.prime_s[0] = 19;
  room.pressure_switch = true; room.flow_check_s = 20; room.flow_min = 2;
  room.grace_s = 70; room.leaf_offset_c = -2;
  room.point_slots["punto"].slot = "alto";
  room.programs[1].enabled = true;
  JsonDocument req; std::string error;
  CHECK(!deserializeJson(req, R"({"id":"nuevo","light_mode":"schedule","on_lux":300,"off_lux":100,"prime_s":null,"leaf_offset":null})"));
  CHECK(validate_room_update(req.as<JsonObjectConst>(), room, next, error));
  CHECK_EQ(next.id, "nuevo"); CHECK_EQ(room.id, "cuarto");
  CHECK_EQ(next.point_names.at("punto"), "Canopia");
  CHECK_EQ(next.point_slots.at("punto").slot, "alto");
  CHECK_EQ(next.prime_s[0], 19U); CHECK(next.programs[1].enabled);
  CHECK(next.pressure_switch); CHECK_EQ(next.flow_check_s, 20U); CHECK_NEAR(next.flow_min, 2, 0.001);
  CHECK_EQ(next.grace_s, 70U); CHECK_NEAR(next.leaf_offset_c, -2, 0.001);
  settings.telegram_token = "existing"; settings.mqtt_host = "old";
  req.clear(); req["telegram_token"] = "***"; req["alert_repeat_min"] = 25;
  CHECK(validate_settings_update(req.as<JsonObjectConst>(), settings, proposed, error));
  CHECK_EQ(proposed.telegram_token, "existing"); CHECK_EQ(proposed.mqtt_host, "old");
  CHECK_EQ(proposed.alert_repeat_min, 25U); CHECK_EQ(settings.alert_repeat_min, 0U);
}
TEST_CASE("config policy: persistir conserva orden y aplicar es un efecto explicito aun con fallo") {
  RoomSettings room, next; MasterSettings settings; DeviceRegistry devices;
  Device d; d.id = "equipo"; d.room = room.id; devices.devices_mut().push_back(d);
  d.id = "otro"; d.room = "otra-sala"; devices.devices_mut().push_back(d);
  Effects effects(room, settings, devices); next = room; next.id = "nuevo";
  persist_room_update(next, room, devices, effects);
  CHECK_EQ(effects.trace.size(), 2U);
  CHECK_EQ(effects.trace.at(0), "devices:cuarto:nuevo"); CHECK_EQ(effects.trace.at(1), "room:nuevo");
  CHECK_EQ(devices.devices().at(1).room, "otra-sala");
  effects.apply(); CHECK_EQ(effects.trace.back(), "apply"); effects.trace.clear();
  persist_room_update(next, room, devices, effects);
  CHECK_EQ(effects.trace.size(), 1U); CHECK_EQ(effects.trace.front(), "room:nuevo");
  MasterSettings proposed = settings; proposed.mqtt_host = "broker";
  effects.trace.clear(); CHECK(!persist_settings_update(proposed, settings, effects));
  CHECK_EQ(effects.trace.size(), 2U);
  CHECK_EQ(effects.trace.at(0), "mqtt:"); CHECK_EQ(effects.trace.at(1), "settings:broker");
  effects.apply(); CHECK_EQ(effects.trace.back(), "apply"); CHECK_EQ(settings.mqtt_host, "broker");
  effects.trace.clear(); effects.saved = true;
  CHECK(persist_settings_update(proposed, settings, effects));
  CHECK_EQ(effects.trace.size(), 1U); CHECK_EQ(effects.trace.front(), "settings:broker");
}
