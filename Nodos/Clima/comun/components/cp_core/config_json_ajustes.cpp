#include "config_json.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

#include "co2_guard.h"
#include "config_codec.h"

namespace cp {

namespace {

const Named LIGHT_MODES[] = {{"schedule", static_cast<int>(LightMode::SCHEDULE)},
                             {"sensor", static_cast<int>(LightMode::SENSOR)}};

constexpr const char *kMasked = "***";

}  // namespace

// ---- sala y ajustes ---------------------------------------------------------------------------

void write_room_settings(JsonObject root, const RoomSettings &s) {
  root["id"] = s.id;
  root["light_mode"] = to_table(static_cast<int>(s.light_mode), LIGHT_MODES, TABLE_SIZE(LIGHT_MODES));
  root["on_lux"] = s.light_thresholds.on_lux;
  root["off_lux"] = s.light_thresholds.off_lux;
  auto prime = root["prime_s"].to<JsonArray>();
  for (uint32_t seconds : s.prime_s)
    prime.add(seconds);
  root["pressure_switch"] = s.pressure_switch;
  root["flow_check_s"] = s.flow_check_s;
  root["flow_min"] = s.flow_min;
  root["grace_s"] = s.grace_s;
  root["leaf_offset"] = s.leaf_offset_c;
  if (s.light_power_key.empty()) root["light_power_key"] = nullptr;
  else root["light_power_key"] = s.light_power_key;
  root["light_power_auto"] = s.light_power_auto;
  root["light_maintenance"] = s.light_maintenance;
  if (s.lamp_height_cm > 0.0f) root["lamp_height_cm"] = s.lamp_height_cm; else root["lamp_height_cm"] = nullptr;
  if (s.lamp_height_at > 0) root["lamp_height_at"] = s.lamp_height_at; else root["lamp_height_at"] = nullptr;
  if (s.lamp_height_max_cm > 0.0f) root["lamp_height_max_cm"] = s.lamp_height_max_cm; else root["lamp_height_max_cm"] = nullptr;
  if (s.light_maintenance && s.light_maintenance_until > 0)
    root["light_maintenance_until"] = s.light_maintenance_until;
  // Programas de riego: la misma lista de zonas que la API (irrigation_program.h).
  JsonDocument programs;
  deserializeJson(programs, write_program_configuration(s.programs, s.prime_s, s.programs_by_phase, s.phase_programs));
  // programmed se guarda sólo en true: es lo raro (de fábrica ninguna zona se programó) y ahorra flash en las 8 zonas.
  // Sin el campo, la lectura deduce del contenido (dato guardado antes del campo), que en una zona de fábrica da false.
  const auto solo_programadas = [](JsonArray zones) {
    for (JsonObject zone : zones)
      if (zone["programmed"] == false) zone.remove("programmed");
  };
  solo_programadas(programs["zones"].as<JsonArray>());
  for (JsonPair phase : programs["phase_programs"].as<JsonObject>()) solo_programadas(phase.value()["zones"].as<JsonArray>());
  root["programs"] = programs["zones"];
  root["programs_by_phase"] = programs["programs_by_phase"];
  root["phase_programs"] = programs["phase_programs"];
  JsonObject point_names = root["point_names"].to<JsonObject>();
  for (const auto &entry : s.point_names)
    point_names[entry.first] = entry.second;
  JsonObject point_slots = root["point_slots"].to<JsonObject>();
  for (const auto &entry : s.point_slots) {
    JsonObject assignment = point_slots[entry.first].to<JsonObject>();
    assignment["device"] = entry.second.device;
    assignment["slot"] = entry.second.slot;
  }
}

bool read_irrigation_settings(JsonObjectConst root, RoomSettings &out, std::string &error) {
  // Se validan los tres antes de tocar `out`: si uno falla, no queda ninguno a medio aplicar.
  uint32_t flow_check_s = out.flow_check_s;
  float flow_min = out.flow_min;
  uint32_t grace_s = out.grace_s;
  if (!root["flow_check_s"].isNull()) {
    float v = 0;
    if (!finite_number(root["flow_check_s"], v) || v < 5 || v > 120) {
      error = "chequeo de flujo: segundos entre 5 y 120";
      return false;
    }
    flow_check_s = static_cast<uint32_t>(v + 0.5f);
  }
  if (!root["flow_min"].isNull()) {
    float v = 0;
    if (!finite_number(root["flow_min"], v) || v < 0.1f || v > 10) {
      error = "umbral de flujo: entre 0,1 y 10";
      return false;
    }
    flow_min = v;
  }
  if (!root["grace_s"].isNull()) {
    float v = 0;
    if (!finite_number(root["grace_s"], v) || v < 0 || v > 3600) {
      error = "gracia del programa: segundos entre 0 y 3600";
      return false;
    }
    grace_s = static_cast<uint32_t>(v + 0.5f);
  }
  out.flow_check_s = flow_check_s;
  out.flow_min = flow_min;
  out.grace_s = grace_s;
  return true;
}

bool read_room_settings(JsonObjectConst root, RoomSettings &out, std::string &error) {
  RoomSettings s;
  s.id = str(root["id"], kFactoryRoomId);
  READ_ENUM(root["light_mode"], LIGHT_MODES, LightMode, s.light_mode, "modo de luz");
  if (!finite_number(root["on_lux"], s.light_thresholds.on_lux) ||
      !finite_number(root["off_lux"], s.light_thresholds.off_lux) ||
      !(s.light_thresholds.off_lux < s.light_thresholds.on_lux)) {
    error = "umbrales de luz: el de apagar tiene que ser menor que el de prender";
    return false;
  }
  if (!valid_key(s.id)) {
    error = "sala sin id";
    return false;
  }
  if (!root["prime_s"].isNull()) {
    if (!root["prime_s"].is<JsonArrayConst>() || root["prime_s"].size() > s.prime_s.size()) {
      error = "cebado: una lista de hasta " + std::to_string(kProgramZones) + " segundos, uno por zona";
      return false;
    }
    size_t zone = 0;
    for (JsonVariantConst v : root["prime_s"].as<JsonArrayConst>()) {
      float seconds = 0;
      if (!finite_number(v, seconds) || seconds < 0 || seconds > static_cast<float>(kMaxPrimeS)) {
        error = "cebado: segundos entre 0 y 3600";
        return false;
      }
      s.prime_s[zone++] = static_cast<uint32_t>(seconds + 0.5f);
    }
  }
  if (!root["pressure_switch"].isNull()) {
    if (!root["pressure_switch"].is<bool>()) {
      error = "presostato: tiene que ser verdadero o falso";
      return false;
    }
    s.pressure_switch = root["pressure_switch"].as<bool>();
  }
  if (!read_irrigation_settings(root, s, error)) return false;
  // Sin el campo queda en 0; una config de antes lo toma del controlador de VPD (Master::migrate_leaf_offset_).
  if (!root["leaf_offset"].isNull()) {
    if (!finite_number(root["leaf_offset"], s.leaf_offset_c) || std::fabs(s.leaf_offset_c) > kMaxLeafOffsetC) {
      error = "offset de hoja: entre -15 y 15 °C";
      return false;
    }
  }
  // isNull() también es cierto si el campo no viene (config vieja): eso conserva el default.
  // null explícito no es bool: se rechaza abajo.
  if (!root["light_maintenance"].isUnbound()) {
    if (!root["light_maintenance"].is<bool>()) {
      error = "light_maintenance tiene que ser verdadero o falso";
      return false;
    }
    s.light_maintenance = root["light_maintenance"].as<bool>();
  }
  if (s.light_maintenance && root["light_maintenance_until"].is<int64_t>())
    s.light_maintenance_until = std::max<int64_t>(0, root["light_maintenance_until"].as<int64_t>());
  if (!root["light_power_key"].isUnbound() && !root["light_power_key"].isNull()) {
    if (!root["light_power_key"].is<const char *>() || !valid_key(str(root["light_power_key"]))) {
      error = "light_power_key tiene que ser una clave o null";
      return false;
    }
    s.light_power_key = str(root["light_power_key"]);
  }
  // Altura de la lámpara: null o sin el campo = sin medir / sin aviso (config vieja).
  for (const auto &field : {std::pair<const char *, float *>{"lamp_height_cm", &s.lamp_height_cm},
                            std::pair<const char *, float *>{"lamp_height_max_cm", &s.lamp_height_max_cm}}) {
    float &out = *field.second;
    out = 0.0f;
    if (root[field.first].isNull()) continue;
    if (!finite_number(root[field.first], out) || out < 0.0f || out > kMaxLampHeightCm) {
      error = std::string(field.first) + ": entre 0 y 500 cm";
      return false;
    }
  }
  s.lamp_height_at = root["lamp_height_at"].is<int64_t>() ? std::max<int64_t>(0, root["lamp_height_at"].as<int64_t>()) : 0;
  if (!root["light_power_auto"].isUnbound()) {
    if (!root["light_power_auto"].is<bool>()) {
      error = "light_power_auto tiene que ser true o false";
      return false;
    }
    s.light_power_auto = root["light_power_auto"].as<bool>();
  }
  if (!root["programs"].isNull() || !root["programs_by_phase"].isUnbound() || !root["phase_programs"].isUnbound()) {
    JsonDocument wrap;
    if (!root["programs"].isNull()) wrap["zones"] = root["programs"];
    if (!root["programs_by_phase"].isUnbound()) wrap["programs_by_phase"] = root["programs_by_phase"];
    if (!root["phase_programs"].isUnbound()) wrap["phase_programs"] = root["phase_programs"];
    std::string raw;
    serializeJson(wrap, raw);
    std::vector<uint32_t> prime_in_programs;  // el cebado vive en prime_s; acá no se pisa
    const std::string program_error = read_program_configuration(raw, s.programs, prime_in_programs,
                                                                 s.programs_by_phase, s.phase_programs);
    if (!program_error.empty()) {
      error = program_error;
      return false;
    }
  }
  if (!root["point_names"].isNull()) {
    if (!root["point_names"].is<JsonObjectConst>() || root["point_names"].size() > kMaxPointNames) {
      error = "nombres de puntos: se esperaba un objeto de hasta 64 nombres";
      return false;
    }
    for (JsonPairConst entry : root["point_names"].as<JsonObjectConst>()) {
      const std::string point = entry.key().c_str();
      if (point.empty() || point.size() + 5 > 64 || !entry.value().is<const char *>()) {
        error = "nombre de punto no válido";
        return false;
      }
      const std::string label = entry.value().as<std::string>();
      if (label.empty() || label.size() > 64 || label.find_first_not_of(" \t\r\n") == std::string::npos) {
        error = "cada nombre de punto tiene que tener contenido y hasta 64 bytes";
        return false;
      }
      s.point_names[point] = label;
    }
  }
  if (!root["point_slots"].isNull()) {
    if (!root["point_slots"].is<JsonObjectConst>() || root["point_slots"].size() > kMaxPointSlots) {
      error = "asignación de puntos: se esperaba un objeto de hasta 64 parejas";
      return false;
    }
    std::set<std::string> used_device_slots;
    for (JsonPairConst entry : root["point_slots"].as<JsonObjectConst>()) {
      const std::string point = entry.key().c_str();
      const JsonObjectConst assignment = entry.value().as<JsonObjectConst>();
      if (point.empty() || point.size() + 5 > 64 || !entry.value().is<JsonObjectConst>() ||
          !assignment["device"].is<const char *>() || !assignment["slot"].is<const char *>()) {
        error = "asignación de punto no válida";
        return false;
      }
      PointSlotAssignment slot{assignment["device"].as<std::string>(), assignment["slot"].as<std::string>()};
      if (!valid_key(slot.device) || (slot.slot != "A" && slot.slot != "B") ||
          !used_device_slots.insert(slot.device + "\n" + slot.slot).second) {
        error = "una pareja sólo puede ocupar una vez A o B por dispositivo";
        return false;
      }
      s.point_slots[point] = slot;
    }
  }
  out = s;
  return true;
}

void write_master_settings(JsonObject root, const MasterSettings &s, bool with_secrets) {
  root["telegram_token"] = with_secrets || s.telegram_token.empty() ? s.telegram_token : std::string(kMasked);
  root["telegram_chat"] = s.telegram_chat;
  root["web_password_enabled"] = s.web_password_enabled;
  root["web_password"] = with_secrets || s.web_password.empty() ? s.web_password : std::string(kMasked);
  root["mqtt_host"] = s.mqtt_host;
  root["mqtt_port"] = s.mqtt_port;
  root["mqtt_user"] = s.mqtt_user;
  root["mqtt_password"] = with_secrets || s.mqtt_password.empty() ? s.mqtt_password : std::string(kMasked);
  root["mqtt_base_topic"] = s.mqtt_base_topic;
  root["alert_repeat_min"] = s.alert_repeat_min;
  root["device_silent_min"] = s.device_silent_min;
  root["sensor_no_reading_min"] = s.sensor_no_reading_min;
  root["door_open_min"] = s.door_open_min;
  root["light_night_min"] = s.light_night_min;
  root["room_down_min"] = s.room_down_min;
  root["temp_high_c"] = s.temp_high_c;
  root["temp_low_c"] = s.temp_low_c;
  root["relative_temp_c"] = s.relative_temp_c;
  root["relative_rh_pct"] = s.relative_rh_pct;
  root["relative_co2_ppm"] = s.relative_co2_ppm;
  root["relative_sustain_min"] = s.relative_sustain_min;
  root["rh_high_pct"] = s.rh_high_pct;
  root["duty_high_pct"] = s.duty_high_pct;
  root["lamp_drop_pct"] = s.lamp_drop_pct;
  root["signal_max_age_s"] = s.signal_max_age_s;
  root["co2_rise_ppm_min"] = s.co2_rise_ppm_min;
  root["co2_max_ppm"] = s.co2_max_ppm;
  root["co2_door_min"] = s.co2_door_min;
  root["co2_flow_l_min"] = s.co2_flow_l_min;
  root["pair_diff_temp_c"] = s.pair_diff_temp_c;
  root["pair_diff_rh"] = s.pair_diff_rh;
  root["pair_diff_min"] = s.pair_diff_min;
  root["node_restarts_hour"] = s.node_restarts_hour;
  if (!s.stagger_on_s.empty()) {
    JsonObject stagger = root["stagger_on"].to<JsonObject>();
    for (const auto &entry : s.stagger_on_s)
      if (entry.second > 0) stagger[entry.first] = entry.second;
  }
  JsonObject aire = root["aire"].to<JsonObject>();
  const AireSetpointConfig &a = s.aire;
  aire["enabled"] = a.enabled;
  aire["forced_off"] = a.forced_off;
  if (a.mode != AireMode::LEGACY) aire["mode"] = to_string(a.mode);
  if (!a.equipment.device.empty()) {
    JsonObject equipment = aire["equipment"].to<JsonObject>();
    equipment["device"] = a.equipment.device;
    equipment["protocol"] = a.equipment.protocol;
    equipment["type"] = a.equipment.type;
    equipment["tested_at"] = a.equipment.tested_at;
  }
  aire["band_c"] = a.band_c;
  aire["step_min"] = a.step_min;
  aire["window_min"] = a.window_min;
  aire["door_settle_min"] = a.door_settle_min;
  aire["franja_settle_min"] = a.franja_settle_min;
  aire["learn_max_age_h"] = a.learn_max_age_h;
  aire["step_max_c"] = a.step_max_c;
  aire["min_c"] = a.min_c;
  aire["max_c"] = a.max_c;
  aire["no_response_min"] = a.no_response_min;
  if (std::isfinite(a.fixed_day_c)) aire["fixed_day_c"] = a.fixed_day_c;
  else aire["fixed_day_c"] = nullptr;
  if (std::isfinite(a.fixed_night_c)) aire["fixed_night_c"] = a.fixed_night_c;
  else aire["fixed_night_c"] = nullptr;
  aire["vpd_care"] = a.vpd_care;
  aire["healthy_c"] = a.healthy_c;
  aire["emergency_c"] = a.emergency_c;
  aire["emergency_min"] = a.emergency_min;
  aire["alarm_c"] = a.alarm_c;
  JsonArray points = aire["points"].to<JsonArray>();
  for (const auto &p : a.points) points.add(p);
}

namespace {
// Consigna del aire: cada campo presente pisa el actual; un campo ausente lo conserva. Una consigna fija en null se
// borra (vuelve al control). Fuera de rango rechaza la sección entera con el nombre del campo.
bool read_aire_settings(JsonObjectConst obj, AireSetpointConfig &out, std::string &error, bool settings_patch) {
  AireSetpointConfig a = out;
  std::set<std::string> present;
  for (JsonPairConst kv : obj) present.insert(kv.key().c_str());
  const auto fail = [&](const char *key) {
    error = std::string("aire.") + key + " fuera de rango";
    return false;
  };
  if (present.count("enabled")) {
    if (!obj["enabled"].is<bool>()) return fail("enabled");
    a.enabled = obj["enabled"].as<bool>();
    if (a.enabled && a.mode == AireMode::MANUAL) a.mode = AireMode::LEGACY;
  }
  if (present.count("forced_off")) {
    if (!obj["forced_off"].is<bool>()) return fail("forced_off");
    a.forced_off = obj["forced_off"].as<bool>();
  }
  if (present.count("vpd_care")) {
    if (!obj["vpd_care"].is<bool>()) return fail("vpd_care");
    a.vpd_care = obj["vpd_care"].as<bool>();
  }
  if (present.count("mode")) {
    const std::string mode = str(obj["mode"], "");
    if (mode == "phase") a.mode = AireMode::PHASE;
    else if (mode == "fixed") a.mode = AireMode::FIXED;
    else if (mode == "manual") a.mode = AireMode::MANUAL;
    else return fail("mode");
    if (!present.count("enabled") || a.mode == AireMode::MANUAL) a.enabled = a.mode != AireMode::MANUAL;
  }
  if (present.count("equipment")) {
    const JsonObjectConst equipment = obj["equipment"].as<JsonObjectConst>();
    if (equipment.isNull()) return fail("equipment");
    AireEquipment saved;
    saved.device = str(equipment["device"], "");
    saved.protocol = str(equipment["protocol"], "");
    saved.type = str(equipment["type"], "");
    saved.tested_at = equipment["tested_at"] | int64_t{0};
    if (saved.device.empty() || saved.device.size() > 96 || saved.protocol.empty() || saved.protocol.size() > 96 ||
        (saved.type != "Frío" && saved.type != "Frío y calor") || saved.tested_at < 0)
      return fail("equipment");
    a.equipment = std::move(saved);
  }
  const auto real = [&](const char *key, float lo, float hi, float &dst) {
    if (!present.count(key)) return true;
    const float v = obj[key].is<float>() ? obj[key].as<float>() : NAN;
    if (!(v >= lo && v <= hi)) return fail(key);
    dst = v;
    return true;
  };
  const auto whole = [&](const char *key, int lo, int hi, uint32_t &dst) {
    if (!present.count(key)) return true;
    const int v = obj[key].is<int>() ? obj[key].as<int>() : -1;
    if (v < lo || v > hi) return fail(key);
    dst = static_cast<uint32_t>(v);
    return true;
  };
  const auto fixed = [&](const char *key, float &dst) {
    if (!present.count(key)) return true;
    if (obj[key].isNull()) {
      dst = NAN;
      return true;
    }
    return finite_number(obj[key], dst) || fail(key);
  };
  if (!real("band_c", 0.1f, 2.0f, a.band_c) || !whole("step_min", 5, 240, a.step_min) ||
      !whole("window_min", 2, 60, a.window_min) || !real("step_max_c", 1.0f, 5.0f, a.step_max_c) ||
      !whole("door_settle_min", 0, 240, a.door_settle_min) || !whole("learn_max_age_h", 1, 8760, a.learn_max_age_h) ||
      !whole("franja_settle_min", 0, 240, a.franja_settle_min) || !real("healthy_c", 0.5f, 3.0f, a.healthy_c) ||
      !real("min_c", kAireFloorC, kAireMaxC, a.min_c) || !real("max_c", 18.0f, kAireMaxC, a.max_c) ||
      !whole("no_response_min", 1, kAireNoResponseMaxMin, a.no_response_min) || !fixed("fixed_day_c", a.fixed_day_c) ||
      !fixed("fixed_night_c", a.fixed_night_c) || !real("emergency_c", 25.0f, 40.0f, a.emergency_c) ||
      !whole("emergency_min", 1, 60, a.emergency_min) || !real("alarm_c", 25.5f, 45.0f, a.alarm_c))
    return false;
  // Un respaldo anterior podía tener un tope de 18–20 °C y carecer de piso configurable.
  if (!settings_patch && !present.count("min_c")) a.min_c = std::min(a.min_c, a.max_c - kAireMinSetpointGapC);
  if (a.min_c > a.max_c - kAireMinSetpointGapC) {
    error = "aire: la consigna mínima tiene que estar al menos 1 °C por debajo de la máxima";
    return false;
  }
  if (present.count("points")) {
    if (!obj["points"].is<JsonArrayConst>()) return fail("points");
    std::vector<std::string> points;
    for (JsonVariantConst p : obj["points"].as<JsonArrayConst>()) {
      const std::string v = p.is<const char *>() ? p.as<const char *>() : "";
      if (v.empty() || v.size() > 96 || points.size() >= 16) return fail("points");
      points.push_back(v);
    }
    a.points = points;
  }
  if (a.window_min > a.step_min) {
    error = "aire: la ventana de la media no puede ser más larga que el paso";
    return false;
  }
  if (a.vpd_care && a.healthy_c <= a.band_c) {
    error = "aire: la banda sana tiene que ser más ancha que el margen";
    return false;
  }
  if (a.alarm_c <= a.emergency_c) {
    error = "aire: la alarma tiene que ser más alta que la emergencia";
    return false;
  }
  if (a.mode == AireMode::FIXED && (!std::isfinite(a.fixed_day_c) || !std::isfinite(a.fixed_night_c))) {
    error = "aire: cargar la consigna fija de día y de noche";
    return false;
  }
  out = a;
  return true;
}
}  // namespace

bool read_master_settings(JsonObjectConst root, MasterSettings &out, std::string &error, bool settings_patch) {
  MasterSettings s = out;  // lo enmascarado ("***") conserva el valor que había
  const std::string token = str(root["telegram_token"], kMasked);
  if (token != kMasked)
    s.telegram_token = token;
  s.telegram_chat = str(root["telegram_chat"], s.telegram_chat.c_str());
  if (root["web_password_enabled"].is<bool>())
    s.web_password_enabled = root["web_password_enabled"].as<bool>();
  const std::string password = str(root["web_password"], kMasked);
  if (password != kMasked)
    s.web_password = password;
  for (const char *key : {"mqtt_host", "mqtt_user", "mqtt_password", "mqtt_base_topic"}) {
    if (!root[key].isNull() && !root[key].is<const char *>()) {
      error = "ajuste MQTT debe ser texto"; return false;
    }
  }
  s.mqtt_host = str(root["mqtt_host"], s.mqtt_host.c_str());
  s.mqtt_user = str(root["mqtt_user"], s.mqtt_user.c_str());
  s.mqtt_base_topic = str(root["mqtt_base_topic"], s.mqtt_base_topic.c_str());
  const std::string mqtt_password = str(root["mqtt_password"], kMasked);
  if (mqtt_password != kMasked) s.mqtt_password = mqtt_password;
  if (!root["mqtt_port"].isNull()) {
    if (!root["mqtt_port"].is<uint16_t>() || root["mqtt_port"].as<uint16_t>() == 0) {
      error = "puerto MQTT debe estar entre 1 y 65535"; return false;
    }
    s.mqtt_port = root["mqtt_port"].as<uint16_t>();
  }
  if (s.mqtt_host.size() > 253 || s.mqtt_host.find_first_of("/ \r\n\t") != std::string::npos ||
      s.mqtt_base_topic.empty() || s.mqtt_base_topic.size() > 128 ||
      s.mqtt_base_topic.front() == '/' || s.mqtt_base_topic.back() == '/' ||
      s.mqtt_base_topic.find_first_of("+#\r\n") != std::string::npos ||
      s.mqtt_user.size() > 256 || s.mqtt_password.size() > 256 ||
      (!s.mqtt_password.empty() && s.mqtt_user.empty())) {
    error = "host, credenciales o base topic MQTT no válidos"; return false;
  }
  // Avisos: si falta el campo queda el valor actual; fuera de rango (o no entero) rechaza la sección.
  const auto minutes = [&](const char *key, uint32_t lo, uint32_t hi, uint32_t &dst) {
    if (root[key].isNull()) return true;
    const int value = root[key].is<int>() ? root[key].as<int>() : -1;
    if (value < static_cast<int>(lo) || value > static_cast<int>(hi)) {
      error = std::string(key) + " fuera de rango";
      return false;
    }
    dst = static_cast<uint32_t>(value);
    return true;
  };
  if (!minutes("alert_repeat_min", 0, 120, s.alert_repeat_min) ||
      !minutes("device_silent_min", 1, 60, s.device_silent_min) ||
      !minutes("sensor_no_reading_min", 1, 120, s.sensor_no_reading_min) ||
      !minutes("door_open_min", 0, 240, s.door_open_min) ||
      !minutes("light_night_min", 0, 240, s.light_night_min) ||
      !minutes("room_down_min", 0, 10, s.room_down_min) ||
      !minutes("signal_max_age_s", 60, 600, s.signal_max_age_s) ||
      !minutes("co2_rise_ppm_min", 5, 500, s.co2_rise_ppm_min) ||
      !minutes("co2_max_ppm", 500, 5000, s.co2_max_ppm) ||
      !minutes("co2_door_min", 0, 60, s.co2_door_min) ||
      !minutes("relative_co2_ppm", 0, 5000, s.relative_co2_ppm) ||
      !minutes("relative_sustain_min", 1, 240, s.relative_sustain_min) ||
      !minutes("pair_diff_min", 1, 240, s.pair_diff_min) ||
      !minutes("node_restarts_hour", 0, 60, s.node_restarts_hour) ||
      !minutes("duty_high_pct", 0, 100, s.duty_high_pct) ||
      !minutes("lamp_drop_pct", 0, 90, s.lamp_drop_pct))
    return false;
  if (s.lamp_drop_pct != 0 && s.lamp_drop_pct < 5) {  // 0 = apagado; si no, 5-90
    error = "lamp_drop_pct fuera de rango";
    return false;
  }
  if (s.duty_high_pct != 0 && s.duty_high_pct < 50) {  // 0 = apagado; si no, 50-100
    error = "duty_high_pct fuera de rango";
    return false;
  }
  // El tope de CO2 se puede bajar, nunca subir de kCo2HardMaxPpm. Una config vieja con más (antes valía hasta 5000)
  // carga igual: queda en el tope duro.
  if (s.co2_max_ppm > static_cast<uint32_t>(kCo2HardMaxPpm)) s.co2_max_ppm = static_cast<uint32_t>(kCo2HardMaxPpm);
  const auto limit = [&](const char *key, float lo, float hi, float &dst) {
    if (root[key].isNull()) return true;
    const float value = root[key].is<float>() ? root[key].as<float>() : NAN;
    if (!(value >= lo && value <= hi)) {
      error = std::string(key) + " fuera de rango";
      return false;
    }
    dst = value;
    return true;
  };
  if (!limit("relative_temp_c", 0.0f, 50.0f, s.relative_temp_c) || !limit("co2_flow_l_min", 0.0f, 100.0f, s.co2_flow_l_min) ||
      !limit("relative_rh_pct", 0.0f, 100.0f, s.relative_rh_pct) || !limit("rh_high_pct", 0.0f, 100.0f, s.rh_high_pct) ||
      !limit("pair_diff_temp_c", 0.1f, 5.0f, s.pair_diff_temp_c) || !limit("pair_diff_rh", 0.5f, 30.0f, s.pair_diff_rh) ||
      !limit("temp_high_c", 0.0f, 50.0f, s.temp_high_c) || !limit("temp_low_c", 0.0f, 50.0f, s.temp_low_c))
    return false;
  if (s.rh_high_pct != 0.0f && s.rh_high_pct < 50.0f) {  // 0 = apagado; si no, 50-100
    error = "rh_high_pct fuera de rango";
    return false;
  }
  if (s.temp_high_c > 0.0f && s.temp_low_c > 0.0f && s.temp_high_c <= s.temp_low_c) {
    error = "la temperatura alta tiene que ser mayor que la baja";
    return false;
  }
  if (!root["aire"].isNull()) {
    if (!root["aire"].is<JsonObjectConst>()) {
      error = "aire tiene que ser un objeto";
      return false;
    }
    if (!read_aire_settings(root["aire"].as<JsonObjectConst>(), s.aire, error, settings_patch)) return false;
  }
  if (!root["stagger_on"].isUnbound()) {
    if (!root["stagger_on"].is<JsonObjectConst>() || root["stagger_on"].size() > 32) {
      error = "arranque escalonado: se esperaba un objeto";
      return false;
    }
    std::map<std::string, uint32_t> stagger;
    for (JsonPairConst entry : root["stagger_on"].as<JsonObjectConst>()) {
      const std::string role = entry.key().c_str();
      if (!valid_key(role)) {
        error = "arranque escalonado: función no válida";
        return false;
      }
      if (role == "luz" || role == "luz_sensor" || role == "bomba" || role == "flujo" ||
          is_co2_output_role(role) ||
          (role.size() == 5 && role.compare(0, 4, "zona") == 0 && role[4] >= '1' && role[4] <= '8')) {
        error = "arranque escalonado: esa función se maneja aparte";
        return false;
      }
      float seconds = 0;
      if (!finite_number(entry.value(), seconds) ||
          !(seconds == 0.0f || seconds == 30.0f || seconds == 60.0f || seconds == 120.0f || seconds == 300.0f)) {
        error = "arranque escalonado: el tiempo tiene que ser 0, 30, 60, 120 o 300 s";
        return false;
      }
      if (seconds > 0.0f) stagger.emplace(role, static_cast<uint32_t>(seconds));
    }
    s.stagger_on_s = std::move(stagger);
  }
  if (s.web_password_enabled && s.web_password.size() < 4) {
    error = "la contraseña de la web tiene que tener al menos 4 caracteres";
    return false;
  }
  out = s;
  return true;
}

}  // namespace cp
