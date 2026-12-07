#include <string>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"
using namespace cp;
namespace {
constexpr int32_t kHoy = 20741;  // 2026-10-15 (días desde epoch)
std::string fases_get(Master &m) { return m.api("GET", "/cp/api/phases", "", "", cptest::at(10, 0, 0, kHoy), 1000).body; }
ApiResponse fases_post(Master &m, const std::string &path, const std::string &body) {
  return m.api("POST", path, "", body, cptest::at(10, 0, 0, kHoy), 1000);
}
JsonDocument fases_parse(const std::string &s) { JsonDocument d; CHECK(!deserializeJson(d, s)); return d; }
std::string fases_dump(JsonDocument &d) { std::string s; serializeJson(d, s); return s; }
}

TEST_CASE("fases-estado: POST ignora active si no viene: conserva la activa actual aunque no sea la primera") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(fases_post(m, "/cp/api/phases/activate", R"({"name":"flora"})").status, 200);
  const std::string antes = fases_get(m);
  JsonDocument d = fases_parse(antes);
  CHECK(d["phases"][0]["name"] != "flora");
  d.remove("active");
  CHECK_EQ(fases_post(m, "/cp/api/phases", fases_dump(d)).status, 200);
  CHECK_EQ(fases_get(m), antes);
}

TEST_CASE("fases-estado: POST sin started_on conserva el de cada fase") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(fases_post(m, "/cp/api/phases/activate", R"({"name":"flora"})").status, 200);
  const std::string antes = fases_get(m);
  JsonDocument d = fases_parse(antes);
  for (JsonObject p : d["phases"].as<JsonArray>()) p.remove("started_on");
  CHECK_EQ(fases_post(m, "/cp/api/phases", fases_dump(d)).status, 200);
  CHECK_EQ(fases_get(m), antes);
}

TEST_CASE("fases-estado: POST sin scheduled conserva la programada") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(fases_post(m, "/cp/api/phases/schedule", R"({"name":"flora","on":"2026-10-16"})").status, 200);
  const std::string antes = fases_get(m);
  JsonDocument d = fases_parse(antes);
  d.remove("scheduled");
  CHECK_EQ(fases_post(m, "/cp/api/phases", fases_dump(d)).status, 200);
  CHECK_EQ(fases_get(m), antes);
}

TEST_CASE("fases-estado: activar otra fase conserva la transición programada") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(fases_post(m, "/cp/api/phases/schedule", R"({"name":"flora","on":"2026-10-16"})").status, 200);
  CHECK_EQ(fases_post(m, "/cp/api/phases/activate", R"({"name":"secado"})").status, 200);
  JsonDocument d = fases_parse(fases_get(m));
  CHECK_EQ(d["active"].as<std::string>(), "secado");
  CHECK_EQ(d["scheduled"]["name"].as<std::string>(), "flora");
  CHECK_EQ(d["scheduled"]["on"].as<std::string>(), "2026-10-16");
}

TEST_CASE("fases-estado: activar la fase programada cancela la transición") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(fases_post(m, "/cp/api/phases/schedule", R"({"name":"flora","on":"2026-10-16"})").status, 200);
  CHECK_EQ(fases_post(m, "/cp/api/phases/activate", R"({"name":"flora"})").status, 200);
  JsonDocument d = fases_parse(fases_get(m));
  CHECK_EQ(d["active"].as<std::string>(), "flora");
  CHECK(d["scheduled"].isNull());
}
