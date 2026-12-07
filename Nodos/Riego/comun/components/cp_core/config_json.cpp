#include "config_json.h"
#include "config_json_internal.h"

#include <cstdio>

#include "config_codec.h"

namespace cp {

namespace config_json_detail {

// ---- utilidades ---------------------------------------------------------------------------------

// "06:30" -> 390. false si no es HH:MM válido.
bool parse_hhmm(JsonVariantConst v, int32_t &minutes) {
  if (!v.is<const char *>())
    return false;
  int h = -1;
  int m = -1;
  char extra = 0;
  if (sscanf(v.as<const char *>(), "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59)
    return false;
  minutes = h * 60 + m;
  return true;
}

std::string hhmm(int32_t minutes) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%02d:%02d", static_cast<int>(minutes / 60), static_cast<int>(minutes % 60));
  return buf;
}

}  // namespace config_json_detail

const char *to_string(Variable variable) {
  return to_table(static_cast<int>(variable), VARIABLES, TABLE_SIZE(VARIABLES));
}
const char *to_string(SourceOp op) { return to_table(static_cast<int>(op), SOURCE_OPS, TABLE_SIZE(SOURCE_OPS)); }

}  // namespace cp
