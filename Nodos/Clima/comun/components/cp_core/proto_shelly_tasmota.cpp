#include "proto_shelly_tasmota.h"

#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <limits>

#include <ArduinoJson.h>

#include "proto_esphome.h"

namespace cp {

namespace {

float number_or_nan(JsonVariantConst v) { return v.is<float>() && !v.is<bool>() ? v.as<float>() : NAN; }

bool power_text(const char *s, bool &on) {
  const std::string t = s == nullptr ? "" : s;
  if (t == "ON" || t == "on" || t == "1") { on = true; return true; }
  if (t == "OFF" || t == "off" || t == "0") { on = false; return true; }
  return false;
}

// Junta las hojas numéricas con su ruta: {"SHT3X":{"Temperature":74.8}} -> "SHT3X.Temperature".
void collect_numbers(JsonVariantConst v, const std::string &path, std::vector<TasmotaReading> &out) {
  if (v.is<JsonObjectConst>()) {
    for (JsonPairConst kv : v.as<JsonObjectConst>()) {
      const std::string key = kv.key().c_str();
      collect_numbers(kv.value(), path.empty() ? key : path + "." + key, out);
    }
  } else if (v.is<JsonArrayConst>()) {
    size_t i = 0;
    for (JsonVariantConst item : v.as<JsonArrayConst>())
      collect_numbers(item, path + "[" + std::to_string(i++) + "]", out);
  } else if (v.is<float>() && !v.is<bool>()) {
    out.push_back(TasmotaReading{path, v.as<float>()});
  }
}

}  // namespace

namespace {

ShellySwitchStatus switch_status_from(JsonVariantConst base, int fallback_id) {
  ShellySwitchStatus st;
  st.id = base["id"].is<int>() ? base["id"].as<int>() : fallback_id;
  if (!base["output"].is<bool>())
    return st;
  st.output = base["output"].as<bool>();
  st.apower_w = number_or_nan(base["apower"]);
  st.voltage_v = number_or_nan(base["voltage"]);
  st.current_a = number_or_nan(base["current"]);
  st.energy_wh = number_or_nan(base["aenergy"]["total"]);
  st.ok = true;
  return st;
}

}  // namespace

ShellySwitchStatus parse_shelly_switch_status(const std::string &json) {
  JsonDocument doc;
  if (deserializeJson(doc, json))
    return ShellySwitchStatus{};
  // Por HTTP GET llega el objeto; por el frame RPC completo, adentro de "result".
  const JsonVariantConst root = doc.as<JsonVariantConst>();
  return switch_status_from(root["result"].is<JsonObjectConst>() ? root["result"] : root, 0);
}

bool parse_shelly_switch_id(const std::string &suffix, int &id) {
  if (suffix.empty())
    return false;
  int parsed = 0;
  for (const char c : suffix) {
    if (c < '0' || c > '9')
      return false;
    const int digit = c - '0';
    if (parsed > (std::numeric_limits<int>::max() - digit) / 10)
      return false;
    parsed = parsed * 10 + digit;
  }
  id = parsed;
  return true;
}

std::vector<ShellySwitchStatus> parse_shelly_status(const std::string &json) {
  std::vector<ShellySwitchStatus> out;
  JsonDocument doc;
  if (deserializeJson(doc, json))
    return out;
  JsonVariantConst root = doc.as<JsonVariantConst>();
  if (root["result"].is<JsonObjectConst>())
    root = root["result"];
  if (!root.is<JsonObjectConst>())
    return out;
  for (JsonPairConst kv : root.as<JsonObjectConst>()) {
    const std::string key = kv.key().c_str();
    if (key.compare(0, 7, "switch:") != 0)
      continue;
    int id = 0;
    if (!parse_shelly_switch_id(key.substr(7), id))
      continue;
    auto st = switch_status_from(kv.value(), id);
    const auto value = kv.value();
    const auto started = value["timer_started_at"];
    const auto duration = value["timer_duration"];
    const auto unix_time = root["sys"]["unixtime"];
    const std::string timer_type = value["timer_type"] | "";
    if (st.ok && st.output && duration.is<double>() && (timer_type.empty() || timer_type == "toggle_after") &&
        duration.as<double>() > 0 && duration.as<double>() * 1000.0 <= UINT32_MAX) {
      const double seconds = duration.as<double>();
      const double elapsed = started.is<double>() && started.as<double>() > 0 && unix_time.is<int64_t>() &&
                                     unix_time.as<int64_t>() > 0
                                 ? std::max(0.0, unix_time.as<int64_t>() - started.as<double>())
                                 : 0.0;
      const double left_ms = (seconds - elapsed) * 1000.0;
      if (std::isfinite(left_ms) && left_ms > 0 && left_ms <= UINT32_MAX)
        st.toggle_after_left_ms = static_cast<uint32_t>(std::ceil(left_ms));
    }
    out.push_back(st);
  }
  return out;
}

std::string shelly_get_status_url(int id) { return "/rpc/Switch.GetStatus?id=" + std::to_string(id); }

std::string shelly_status_url() { return "/rpc/Shelly.GetStatus"; }

std::string shelly_set_url(int id, bool on, uint32_t toggle_after_s) {
  std::string url = "/rpc/Switch.Set?id=" + std::to_string(id) + "&on=" + (on ? "true" : "false");
  if (on && toggle_after_s > 0) url += "&toggle_after=" + std::to_string(toggle_after_s);
  return url;
}

TasmotaSensors parse_tasmota_status_sns(const std::string &json) {
  TasmotaSensors out;
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc["StatusSNS"].is<JsonObjectConst>())
    return out;
  const JsonObjectConst sns = doc["StatusSNS"].as<JsonObjectConst>();
  if (sns["TempUnit"].is<const char *>())
    out.temp_unit = sns["TempUnit"].as<const char *>();
  collect_numbers(sns, "", out.readings);
  out.ok = true;
  return out;
}

bool parse_tasmota_power(const std::string &json, std::vector<bool> &relays) {
  relays.clear();
  const auto states = parse_tasmota_outputs(json);
  for (const auto &st : states) {
    if (!st.known || st.relay != static_cast<int>(relays.size()) + 1) { relays.clear(); return false; }
    relays.push_back(st.on);
  }
  return !relays.empty();
}

std::vector<TasmotaPowerStatus> parse_tasmota_outputs(const std::string &json) {
  std::vector<TasmotaPowerStatus> out;
  JsonDocument doc;
  if (deserializeJson(doc, json))
    return out;
  const JsonVariantConst root = doc.as<JsonVariantConst>();
  for (const JsonVariantConst base : {root["StatusSTS"], root}) {
    if (!base["POWER"].isUnbound()) {
      TasmotaPowerStatus st;
      st.known = power_text(base["POWER"].as<const char *>(), st.on);
      out.push_back(st); return out;
    }
    for (int i = 1; i <= 32; i++) {
      const JsonVariantConst leaf = base["POWER" + std::to_string(i)];
      if (leaf.isUnbound()) continue;
      TasmotaPowerStatus st; st.relay = i;
      st.known = power_text(leaf.as<const char *>(), st.on);
      out.push_back(st);
    }
    if (!out.empty()) return out;
  }
  return out;
}

std::string tasmota_command_url(const std::string &command) { return "/cm?cmnd=" + url_encode_segment(command); }

std::string tasmota_power_url(int relay, bool on) {
  return tasmota_command_url("Power" + std::to_string(relay) + (on ? " On" : " Off"));
}

}  // namespace cp
