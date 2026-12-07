#include <ArduinoJson.h>
#include <string>
#include <vector>
#include "config_json.h"
#include "controller.h"
#include "harness.h"
using namespace cp;
namespace {
// Un controlador de una variable con la banda dada (texto JSON tal cual). CO2 lleva pulso y espera, como en los tests de CO2.
std::string config(const std::string &variable, const std::string &band) {
  std::string target = variable == "co2" ? R"("day":1200)"
                     : variable == "rh"  ? R"("day":55,"night":50)"
                     : variable == "vpd" ? R"("day":1.0,"night":0.9)"
                     : R"("day":24,"night":20)";
  std::string extra = variable == "co2" ? R"("pulse_s":5,"wait_s":120,)" : "";
  return R"({"controllers":[{"id":"x","variable":")" + variable + R"(","source":{"op":"single","points":["x"]},)" + extra +
         R"("targets":[{"phase":"vege",)" + target + R"(}],"band":)" + band + R"(,"outputs":[]}]})";
}
struct Loaded {
  bool ok;
  float band;
  bool piso;
};
// Lee la config como lo hace el master y escribe la salida de /controllers para ver la marca band_piso.
Loaded load(const std::string &json) {
  JsonDocument d;
  CHECK(!deserializeJson(d, json));
  std::vector<ControllerConfig> list;
  std::string error;
  const bool ok = read_controllers(d.as<JsonObjectConst>(), list, error);
  JsonDocument out;
  write_controllers(out.to<JsonObject>(), list);
  std::string text;
  serializeJson(out, text);
  return {ok, list.empty() ? -1.0f : list[0].band, text.find("\"band_piso\":true") != std::string::npos};
}
}
TEST_CASE("piso de banda: banda por debajo del piso se sube y queda marcada") {
  struct Case {
    const char *var;
    const char *band;
    float expect;
  };
  for (const Case c : {Case{"rh", "0.1", 5.0f}, Case{"vpd", "0.1", 0.2f}, Case{"temp", "1.5", 2.0f}, Case{"co2", "50", 100.0f}}) {
    const Loaded r = load(config(c.var, c.band));
    CHECK(r.ok);
    CHECK_NEAR(r.band, c.expect, 1e-4f);
    CHECK(r.piso);
  }
}
TEST_CASE("piso de banda: banda 0 o negativa en config vieja carga con el piso, no es error") {
  for (const char *band : {"0", "-3"}) {
    const Loaded r = load(config("rh", band));
    CHECK(r.ok);
    CHECK_NEAR(r.band, 5.0f, 1e-4f);
    CHECK(r.piso);
  }
}
TEST_CASE("piso de banda: banda igual o mayor al piso queda igual y sin marca") {
  struct Case {
    const char *var;
    const char *band;
    float expect;
  };
  for (const Case c : {Case{"rh", "5", 5.0f}, Case{"rh", "12", 12.0f}, Case{"vpd", "0.5", 0.5f}, Case{"temp", "3", 3.0f}, Case{"co2", "100", 100.0f}}) {
    const Loaded r = load(config(c.var, c.band));
    CHECK(r.ok);
    CHECK_NEAR(r.band, c.expect, 1e-4f);
    CHECK(!r.piso);
  }
}
TEST_CASE("piso de banda: banda que no es numero sigue siendo error") {
  const Loaded r = load(config("rh", "\"ancha\""));
  CHECK(!r.ok);
}
