// Utilidades de lectura y escritura JSON que comparten los codecs de configuración.
// Cada .cpp que las incluye queda con su propia copia: no son API.
#pragma once
#include <cmath>
#include <string>

#include <ArduinoJson.h>

#include "controller.h"

namespace cp {
namespace {

inline std::string str(JsonVariantConst v, const char *fallback = "") {
  return v.is<const char *>() ? std::string(v.as<const char *>()) : std::string(fallback);
}

inline bool finite_number(JsonVariantConst v, float &out) {
  if (!v.is<float>() || v.is<bool>())
    return false;
  out = v.as<float>();
  return std::isfinite(out);
}

inline void put_float_or_null(JsonObject obj, const char *key, float v) {
  if (std::isfinite(v)) {
    obj[key] = v;
  } else {
    obj[key] = nullptr;
  }
}

struct Named {
  const char *name;
  int value;
};

inline bool from_table(const std::string &text, const Named *table, size_t n, int &out) {
  for (size_t i = 0; i < n; i++) {
    if (text == table[i].name) {
      out = table[i].value;
      return true;
    }
  }
  return false;
}

inline const char *to_table(int value, const Named *table, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (table[i].value == value)
      return table[i].name;
  }
  return "?";
}

#define TABLE_SIZE(t) (sizeof(t) / sizeof((t)[0]))

const Named VARIABLES[] = {{"temp", static_cast<int>(Variable::TEMP)},
                           {"rh", static_cast<int>(Variable::RH)},
                           {"vpd", static_cast<int>(Variable::VPD)},
                           {"co2", static_cast<int>(Variable::CO2)},
                           {"lux", static_cast<int>(Variable::LUX)}};
const Named SOURCE_OPS[] = {{"single", static_cast<int>(SourceOp::SINGLE)},
                            {"average", static_cast<int>(SourceOp::AVERAGE)},
                            {"min", static_cast<int>(SourceOp::MIN)},
                            {"max", static_cast<int>(SourceOp::MAX)},
                            {"diff", static_cast<int>(SourceOp::DIFF)},
                            {"first", static_cast<int>(SourceOp::FIRST)}};

#define READ_ENUM(json, table, type, target, what)                            \
  do {                                                                        \
    int value_ = 0;                                                           \
    if (!from_table(str(json), table, TABLE_SIZE(table), value_)) {           \
      error = std::string(what) + " no válido: \"" + str(json) + "\"";        \
      return false;                                                           \
    }                                                                         \
    target = static_cast<type>(value_);                                       \
  } while (0)

inline bool valid_key(const std::string &key) { return !key.empty() && key.size() <= 64; }

}  // namespace
}  // namespace cp
