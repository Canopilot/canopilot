// Un POST con patch aplica sólo lo que viene. Sin patch, la tabla sigue entera.
#include <string>
#include <ArduinoJson.h>
#include "harness.h"
#include "fakes.h"
#include "master.h"
#include "room.h"

using namespace cp;

namespace {
constexpr int32_t kHoy = 20741;  // 2026-10-15
const WallTime kCuando = cptest::at(10, 0, 0, kHoy);

ApiResponse post_api(Master &m, const char *path, const std::string &body) {
  return m.api("POST", path, "", body, kCuando, 1000);
}
std::string get_api(Master &m, const char *path) {
  return m.api("GET", path, "", "", kCuando, 1000).body;
}
JsonDocument parse(const std::string &body) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, body));
  return doc;
}
JsonObject phase_named(JsonDocument &doc, const char *name) {
  for (JsonObject phase : doc["phases"].as<JsonArray>())
    if (phase["name"] == name) return phase;
  return JsonObject();
}
JsonObject controller_named(JsonDocument &doc, const char *id) {
  for (JsonObject controller : doc["controllers"].as<JsonArray>())
    if (controller["id"] == id) return controller;
  return JsonObject();
}

// Deja vege con horario, rampa y nivel, flora activa y secado programado.
void preparar(Master &m) {
  m.begin();
  RoomConfig config = m.room().config();
  config.dimmable_outputs.insert("p/dim");
  m.room().configure(config);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  JsonObject vege = phase_named(doc, "vege");
  CHECK(!vege.isNull());
  vege["light_minutes"] = 1080;
  vege["duration_days"] = 12;
  vege["light_pct"] = 40;
  vege["day"]["temp"] = 25.2;
  vege["day"]["final"]["temp"] = 23.1;
  vege["day"]["final"]["vpd"] = 1.4;
  JsonObject flora = phase_named(doc, "flora");
  flora["day"]["temp"] = 24;
  std::string body;
  serializeJson(doc, body);
  CHECK_EQ(post_api(m, "/cp/api/phases", body).status, 200);
  CHECK_EQ(post_api(m, "/cp/api/phases/activate", R"({"name":"flora"})").status, 200);
  CHECK_EQ(post_api(m, "/cp/api/phases/schedule", R"({"name":"secado","on":"2026-10-16"})").status, 200);
}

void preparar_co2(Master &m) {
  m.begin();
  const char *body =
      R"({"controllers":[{"id":"a","name":"Inyección","variable":"co2","enabled":false,"source":{"op":"single","points":[]},"targets":[{"phase":"vege","day":1000,"night":800}],"band":100,"pulse_s":5,"wait_s":120,"co2_night":false},{"id":"b","name":"Respaldo","variable":"co2","enabled":false,"source":{"op":"single","points":[]},"targets":[{"phase":"vege","day":900,"night":700}],"band":100,"pulse_s":5,"wait_s":150,"co2_night":true}]})";
  CHECK_EQ(post_api(m, "/cp/api/controllers", body).status, 200);
}
}

TEST_CASE("parcial: un patch de horas no pisa clima, rampa, nivel, fase activa ni programación") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  const auto antes = get_api(m, "/cp/api/phases");
  auto respuesta = post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_minutes":1020}]})");
  CHECK_EQ(respuesta.status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  JsonObject vege = phase_named(doc, "vege");
  CHECK_EQ(vege["light_minutes"].as<int>(), 1020);
  CHECK_NEAR(vege["day"]["temp"].as<float>(), 25.2, 0.001);
  CHECK_EQ(vege["duration_days"].as<int>(), 12);
  CHECK_NEAR(vege["day"]["final"]["temp"].as<float>(), 23.1, 0.001);
  CHECK_NEAR(vege["day"]["final"]["vpd"].as<float>(), 1.4, 0.001);
  CHECK_EQ(vege["light_pct"].as<int>(), 40);
  CHECK_EQ(doc["active"].as<std::string>(), "flora");
  CHECK_EQ(doc["scheduled"]["name"].as<std::string>(), "secado");
  CHECK_EQ(doc["scheduled"]["on"].as<std::string>(), "2026-10-16");
  CHECK_EQ(doc["phases"].size(), parse(antes)["phases"].size());
  CHECK_NEAR(phase_named(doc, "flora")["day"]["temp"].as<float>(), 24, 0.001);
}

TEST_CASE("parcial: un patch de clima no pisa las horas ni el final que no manda") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_minutes":1020}]})").status, 200);
  auto respuesta = post_api(m, "/cp/api/phases",
      R"({"patch":true,"phases":[{"name":"vege","day":{"temp":27,"vpd":1.1}}]})");
  CHECK_EQ(respuesta.status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  JsonObject vege = phase_named(doc, "vege");
  CHECK_EQ(vege["light_minutes"].as<int>(), 1020);
  CHECK_NEAR(vege["day"]["temp"].as<float>(), 27, 0.001);
  CHECK_NEAR(vege["day"]["vpd"].as<float>(), 1.1, 0.001);
  CHECK_EQ(vege["duration_days"].as<int>(), 12);
  CHECK_NEAR(vege["day"]["final"]["temp"].as<float>(), 23.1, 0.001);
  CHECK_EQ(vege["light_pct"].as<int>(), 40);
  CHECK_EQ(doc["active"].as<std::string>(), "flora");
  CHECK_EQ(doc["scheduled"]["name"].as<std::string>(), "secado");
}

TEST_CASE("parcial: un patch de otra fase no toca la que no nombra") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"flora","light_minutes":600}]})").status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  CHECK_EQ(phase_named(doc, "flora")["light_minutes"].as<int>(), 600);
  CHECK_EQ(phase_named(doc, "vege")["light_minutes"].as<int>(), 1080);
  CHECK_NEAR(phase_named(doc, "vege")["day"]["temp"].as<float>(), 25.2, 0.001);
  CHECK_EQ(doc["active"].as<std::string>(), "flora");
}

TEST_CASE("parcial: el mismo campo queda con el último patch") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_minutes":900}]})").status, 200);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_minutes":1020}]})").status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  CHECK_EQ(phase_named(doc, "vege")["light_minutes"].as<int>(), 1020);
  CHECK_NEAR(phase_named(doc, "vege")["day"]["temp"].as<float>(), 25.2, 0.001);
}

TEST_CASE("parcial: omitir el nivel lo conserva y null lo borra") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_minutes":1020}]})").status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/phases"));
  CHECK_EQ(phase_named(doc, "vege")["light_pct"].as<int>(), 40);
  CHECK_EQ(post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","light_pct":null}]})").status, 200);
  doc = parse(get_api(m, "/cp/api/phases"));
  CHECK(phase_named(doc, "vege")["light_pct"].isUnbound() || phase_named(doc, "vege")["light_pct"].isNull());
  CHECK_EQ(phase_named(doc, "vege")["light_minutes"].as<int>(), 1020);
}

TEST_CASE("parcial: una fase desconocida no cambia nada") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  const auto antes = get_api(m, "/cp/api/phases");
  auto respuesta = post_api(m, "/cp/api/phases", R"({"patch":true,"phases":[{"name":"no-esta","light_minutes":1}]})");
  CHECK_EQ(respuesta.status, 404);
  CHECK(respuesta.body.find("no existe esa fase") != std::string::npos);
  CHECK_EQ(get_api(m, "/cp/api/phases"), antes);
}

TEST_CASE("parcial: sin patch, una fase incompleta sigue siendo 400") {
  Master m(nullptr, nullptr, nullptr);
  preparar(m);
  const auto antes = get_api(m, "/cp/api/phases");
  auto respuesta = post_api(m, "/cp/api/phases", R"({"phases":[{"name":"vege","light_minutes":1020}]})");
  CHECK_EQ(respuesta.status, 400);
  CHECK_EQ(get_api(m, "/cp/api/phases"), antes);
}

TEST_CASE("parcial: el patch de un ambiente no pisa a los otros ni la noche ni el pulso") {
  Master m(nullptr, nullptr, nullptr);
  preparar_co2(m);
  auto respuesta = post_api(m, "/cp/api/controllers",
      R"({"patch":true,"controllers":[{"id":"a","targets":[{"phase":"vege","day":1150,"night":800}]}]})");
  CHECK_EQ(respuesta.status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/controllers"));
  CHECK_EQ(doc["controllers"].size(), 2U);
  JsonObject a = controller_named(doc, "a");
  CHECK_NEAR(a["targets"][0]["day"].as<float>(), 1150, 0.001);
  CHECK_NEAR(a["targets"][0]["night"].as<float>(), 800, 0.001);
  CHECK_NEAR(a["pulse_s"].as<float>(), 5, 0.001);
  CHECK_NEAR(a["wait_s"].as<float>(), 120, 0.001);
  CHECK(a["co2_night"] == false);
  CHECK_EQ(a["name"].as<std::string>(), "Inyección");
  JsonObject b = controller_named(doc, "b");
  CHECK_NEAR(b["targets"][0]["day"].as<float>(), 900, 0.001);
  CHECK_NEAR(b["targets"][0]["night"].as<float>(), 700, 0.001);
  CHECK(b["co2_night"] == true);
  CHECK_NEAR(b["pulse_s"].as<float>(), 5, 0.001);
  CHECK_NEAR(b["wait_s"].as<float>(), 150, 0.001);
}

TEST_CASE("parcial: un objetivo de día vacío borra el día y conserva la noche") {
  Master m(nullptr, nullptr, nullptr);
  preparar_co2(m);
  auto respuesta = post_api(m, "/cp/api/controllers",
      R"({"patch":true,"controllers":[{"id":"a","targets":[{"phase":"vege","night":800}]}]})");
  CHECK_EQ(respuesta.status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/controllers"));
  JsonObject target = controller_named(doc, "a")["targets"][0];
  CHECK(target["day"].isNull());
  CHECK_NEAR(target["night"].as<float>(), 800, 0.001);
  CHECK_EQ(doc["controllers"].size(), 2U);
}

TEST_CASE("parcial: un controlador desconocido no cambia la lista") {
  Master m(nullptr, nullptr, nullptr);
  preparar_co2(m);
  const auto antes = get_api(m, "/cp/api/controllers");
  auto respuesta = post_api(m, "/cp/api/controllers",
      R"({"patch":true,"controllers":[{"id":"no-esta","targets":[{"phase":"vege","day":1}]}]})" );
  CHECK_EQ(respuesta.status, 404);
  CHECK(respuesta.body.find("no existe ese controlador") != std::string::npos);
  CHECK_EQ(get_api(m, "/cp/api/controllers"), antes);
}

TEST_CASE("parcial: sin patch, la lista de ambientes sigue reemplazándose entera") {
  Master m(nullptr, nullptr, nullptr);
  preparar_co2(m);
  auto respuesta = post_api(m, "/cp/api/controllers",
      R"({"controllers":[{"id":"b","name":"Respaldo","variable":"co2","enabled":false,"source":{"op":"single","points":[]},"targets":[{"phase":"vege","day":900,"night":700}],"band":100,"pulse_s":5,"wait_s":150,"co2_night":true}]})");
  CHECK_EQ(respuesta.status, 200);
  JsonDocument doc = parse(get_api(m, "/cp/api/controllers"));
  CHECK_EQ(doc["controllers"].size(), 1U);
  CHECK_EQ(doc["controllers"][0]["id"].as<std::string>(), "b");
}
