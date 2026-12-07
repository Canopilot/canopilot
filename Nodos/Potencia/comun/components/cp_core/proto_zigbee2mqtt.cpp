#include "proto_zigbee2mqtt.h"
#include <algorithm>

namespace cp {
namespace {
void collect(JsonArrayConst list, const std::string &prefix, unsigned depth, std::vector<ZigbeeEntity> &out) {
  if (depth > 8) return;
  for (JsonObjectConst item : list) {
    const std::string type = item["type"] | "";
    const std::string property = item["property"] | "";
    if (item["features"].is<JsonArrayConst>()) {
      collect(item["features"], type == "composite" && !property.empty() ? prefix + property + "." : prefix,
              depth + 1, out);
      continue;
    }
    if (property.empty() || prefix.size() + property.size() > 256 || out.size() >= 64) continue;
    const bool output = type == "binary" && ((item["access"] | 0) & 2);
    if (type != "numeric" && type != "binary") continue;
    // Un binary (de mando o de sólo lectura) trae value_on y value_off; un numeric no.
    if (type == "binary" && (item["value_on"].isNull() || item["value_off"].isNull() ||
                   item["value_on"].is<JsonObjectConst>() || item["value_on"].is<JsonArrayConst>() ||
                   item["value_off"].is<JsonObjectConst>() || item["value_off"].is<JsonArrayConst>())) continue;
    ZigbeeEntity e;
    e.property = prefix + property; e.output = output; e.unit = item["unit"] | "";
    if (type == "binary") {
      serializeJson(item["value_on"], e.value_on); serializeJson(item["value_off"], e.value_off);
      if (e.value_on == e.value_off) continue;
    }
    if (std::none_of(out.begin(), out.end(), [&](const auto &v) { return v.property == e.property; }))
      out.push_back(std::move(e));
  }
}
}  // namespace
std::vector<ZigbeeEntity> zigbee_exposes(JsonArrayConst exposes) {
  std::vector<ZigbeeEntity> out;
  collect(exposes, "", 0, out);
  return out;
}
JsonVariantConst zigbee_value(JsonVariantConst root, const std::string &property) {
  // También acepta propiedades planas que contienen puntos.
  if (root[property].isUnbound()) {
    size_t pos = 0;
    while (pos < property.size()) {
      const size_t end = property.find('.', pos);
      root = root[property.substr(pos, end == std::string::npos ? end : end - pos)];
      if (end == std::string::npos) break;
      pos = end + 1;
    }
    return root;
  }
  return root[property];
}
std::string zigbee_command(const ZigbeeEntity &entity, bool on) {
  JsonDocument value, doc;
  if (deserializeJson(value, on ? entity.value_on : entity.value_off)) return "";
  JsonObject target = doc.to<JsonObject>();
  size_t pos = 0;
  for (;;) {
    const size_t end = entity.property.find('.', pos);
    const std::string part = entity.property.substr(pos, end == std::string::npos ? end : end - pos);
    if (end == std::string::npos) { target[part] = value.as<JsonVariantConst>(); break; }
    target = target[part].to<JsonObject>();
    pos = end + 1;
  }
  std::string out; serializeJson(doc, out); return out;
}
bool zigbee_topic_name(const std::string &name) {
  return !name.empty() && name.size() <= 256 && name.find_first_of("+#\r\n") == std::string::npos &&
         name != "bridge" && name.compare(0, 7, "bridge/") != 0;
}
}  // namespace cp
