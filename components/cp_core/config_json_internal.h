#pragma once

#include <cstdint>
#include <string>

#include <ArduinoJson.h>

namespace cp {
namespace config_json_detail {

bool parse_hhmm(JsonVariantConst v, int32_t &minutes);
std::string hhmm(int32_t minutes);

}  // namespace config_json_detail
}  // namespace cp
