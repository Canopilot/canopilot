#include "proto_esphome.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <ArduinoJson.h>

namespace cp {

void SseParser::feed(const char *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    const char c = data[i];
    if (c == '\n') {
      if (this->last_was_cr_) {  // el \n de un \r\n ya cerró la línea
        this->last_was_cr_ = false;
        continue;
      }
      this->line_(this->line_buf_);
      this->line_buf_.clear();
    } else if (c == '\r') {
      this->line_(this->line_buf_);
      this->line_buf_.clear();
      this->last_was_cr_ = true;
      continue;
    } else {
      this->line_buf_.push_back(c);
    }
    this->last_was_cr_ = false;
  }
}

unsigned long sse_reconnect_delay_ms(unsigned long server_retry_ms, uint32_t failures) {
  const unsigned long base = server_retry_ms > 0 ? server_retry_ms : kSseDefaultRetryMs;
  const unsigned long cap = base > kSseMaxBackoffMs ? base : kSseMaxBackoffMs;
  // base << failures sin desbordar: si ya no cabe bajo el tope, vale el tope.
  if (failures >= 32 || base > (cap >> failures))
    return cap;
  return base << failures;
}

void SseParser::line_(const std::string &line) {
  if (this->first_line_) {
    this->first_line_ = false;
    if (line.compare(0, 3, "\xEF\xBB\xBF") == 0)
      return this->line_(line.substr(3));
  }
  if (line.empty()) {
    if (this->has_data_ && this->handler_)
      this->handler_(this->current_);
    this->current_ = SseEvent{};
    this->has_data_ = false;
    return;
  }
  if (line[0] == ':')
    return;  // comentario

  const size_t colon = line.find(':');
  const std::string field = colon == std::string::npos ? line : line.substr(0, colon);
  std::string value = colon == std::string::npos ? std::string() : line.substr(colon + 1);
  if (!value.empty() && value[0] == ' ')
    value.erase(0, 1);

  if (field == "event") {
    this->current_.event = value;
  } else if (field == "data") {
    if (this->has_data_)
      this->current_.data.push_back('\n');
    this->current_.data += value;
    this->has_data_ = true;
  } else if (field == "id") {
    this->current_.id = value;
  } else if (field == "retry") {
    char *stop = nullptr;
    const unsigned long ms = strtoul(value.c_str(), &stop, 10);
    if (!value.empty() && stop != nullptr && *stop == '\0')
      this->retry_ms_ = ms;
  }
}

EsphomeState parse_esphome_state(const std::string &json) {
  EsphomeState st;
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonObjectConst>())
    return st;

  std::string ident;
  if (doc["name_id"].is<const char *>()) {
    ident = doc["name_id"].as<const char *>();
  } else if (doc["id"].is<const char *>()) {
    ident = doc["id"].as<const char *>();
  } else {
    return st;
  }

  const size_t slash = ident.find('/');
  if (slash != std::string::npos) {
    st.domain = ident.substr(0, slash);
    const std::string rest = ident.substr(slash + 1);
    const size_t second = rest.find('/');
    if (second == std::string::npos) {
      st.name = rest;
    } else {
      st.device = rest.substr(0, second);
      st.name = rest.substr(second + 1);
    }
  } else {
    const size_t dash = ident.find('-');
    if (dash == std::string::npos)
      return st;
    st.domain = ident.substr(0, dash);
    st.legacy_id = ident;
  }

  if (doc["state"].is<const char *>())
    st.state = doc["state"].as<const char *>();
  if (doc["option"].is<JsonArrayConst>()) {
    st.options_present = true;
    for (JsonVariantConst option : doc["option"].as<JsonArrayConst>())
      if (option.is<const char *>()) st.options.emplace_back(option.as<const char *>());
  }
  const JsonVariantConst value = doc["value"];
  if (value.is<const char *>()) st.value_text = value.as<const char *>();
  if (doc["current_version"].is<const char *>()) st.current_version = doc["current_version"].as<const char *>();
  if (value.is<bool>()) {
    st.has_value = true;
    st.value = value.as<bool>() ? 1.0f : 0.0f;
  } else if (value.is<float>()) {
    st.has_value = true;
    st.value = value.as<float>();
  } else if (st.domain == "number" && value.is<const char *>()) {
    // ESPHome 2026.8 manda el valor de un number como texto ("600"); "NA" (sin estado) no es un valor.
    const char *text = value.as<const char *>();
    char *end = nullptr;
    const float f = strtof(text, &end);
    if (end != text && *end == '\0' && std::isfinite(f)) {
      st.has_value = true;
      st.value = f;
    }
  }
  st.brightness_present = !doc["brightness"].isUnbound();
  if (doc["brightness"].is<int>()) {
    st.has_brightness = true;
    st.brightness = doc["brightness"].as<int>();
  }
  if (doc["mode"].is<const char *>())
    st.mode = doc["mode"].as<const char *>();
  // ESPHome manda min_temp y max_temp como texto ("30") y step como número.
  const auto number = [](JsonVariantConst v) -> float {
    if (v.is<float>())
      return v.as<float>();
    if (v.is<const char *>()) {
      const char *text = v.as<const char *>();
      char *end = nullptr;
      const float f = strtof(text, &end);
      if (end != text)
        return f;
    }
    return NAN;
  };
  // La consigna reportada puede ser texto. Un prefijo numérico/NA/null no confirma un valor.
  st.target_present = !doc["target_temperature"].isUnbound();
  const JsonVariantConst target = doc["target_temperature"];
  if (target.is<float>()) {
    const float value = target.as<float>();
    if (std::isfinite(value)) st.target_temperature = value;
  } else if (target.is<const char *>()) {
    const char *text = target.as<const char *>();
    char *end = nullptr;
    const float value = strtof(text, &end);
    if (end != text && *end == '\0' && std::isfinite(value)) st.target_temperature = value;
  }
  st.min_temp = number(doc["min_temp"]);
  st.max_temp = number(doc["max_temp"]);
  st.temp_step = number(doc["step"]);
  st.min_value = number(doc["min_value"]);
  st.max_value = number(doc["max_value"]);
  if (doc["uom"].is<const char *>())
    st.unit = doc["uom"].as<const char *>();
  if (doc["entity_category"].is<int>())
    st.entity_category = doc["entity_category"].as<int>();
  st.ok = true;
  return st;
}

std::string url_encode_segment(const std::string &segment) {
  static const char HEX[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(segment.size() * 3);
  for (unsigned char c : segment) {
    const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                            c == '.' || c == '_' || c == '~';
    if (unreserved) {
      out.push_back(static_cast<char>(c));
    } else {
      out.push_back('%');
      out.push_back(HEX[c >> 4]);
      out.push_back(HEX[c & 0x0F]);
    }
  }
  return out;
}

std::string esphome_action_url(const std::string &domain, const std::string &name, const std::string &action,
                               const std::string &device) {
  std::string url = "/" + domain + "/";
  if (!device.empty())
    url += url_encode_segment(device) + "/";
  url += url_encode_segment(name);
  if (!action.empty())
    url += "/" + action;
  return url;
}

std::string esphome_number_set_url(const std::string &name, float value, const std::string &device) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%g", static_cast<double>(value));
  return esphome_action_url("number", name, "set", device) + "?value=" + url_encode_segment(buf);
}

std::string esphome_light_on_url(const std::string &name, int brightness, float transition_s) {
  if (brightness < 0)
    brightness = 0;
  if (brightness > 255)
    brightness = 255;
  std::string url = esphome_action_url("light", name, "turn_on") + "?brightness=" + std::to_string(brightness);
  const std::string transition = esphome_transition_param(transition_s);
  if (!transition.empty())
    url += "&" + transition;
  return url;
}

std::string esphome_transition_param(float transition_s) {
  if (!(transition_s > 0.0f))
    return "";
  // ESPHome lee transition como entero sin signo: "79.8" lo descarta y usa su transición por defecto.
  const long seconds = std::lround(transition_s);
  return "transition=" + std::to_string(seconds < 1 ? 1 : seconds);
}

}  // namespace cp
