#pragma once
#include <ArduinoJson.h>
#include "devices.h"

namespace cp {
std::vector<ZigbeeEntity> zigbee_exposes(JsonArrayConst exposes);
JsonVariantConst zigbee_value(JsonVariantConst root, const std::string &property);
std::string zigbee_command(const ZigbeeEntity &entity, bool on);
bool zigbee_topic_name(const std::string &name);
}  // namespace cp
