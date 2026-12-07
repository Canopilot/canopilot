// Helpers de representación y parámetros; no dependen del estado de Master.
#pragma once
#include <cstdint>
#include <string>
#include <ArduinoJson.h>

namespace cp {
namespace detail {
std::string to_json(const JsonDocument &doc);
std::string query_param(const std::string &query, const std::string &name, bool *present = nullptr);
bool unsigned_number(const std::string &s, uint64_t &out, uint64_t max);
bool signed_number(const std::string &s, int64_t &out);
}  // namespace detail
}  // namespace cp
