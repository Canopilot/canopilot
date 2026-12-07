#include <string>

#include <ArduinoJson.h>

#include "config_json.h"
#include "harness.h"
#include "irrigation_program.h"

using namespace cp;

TEST_CASE("config: write_room_settings y read_room_settings conservan el programa de la zona 2") {
  RoomSettings in;
  in.programs[1].enabled = true;
  in.programs[1].unit = ShotUnit::ML;
  in.programs[1].flow_ml_min = 60.0f;
  in.programs[1].blocks = {ProgramBlock{3, 150.0f, 90, 60}};

  JsonDocument doc;
  write_room_settings(doc.to<JsonObject>(), in);

  RoomSettings out;
  std::string error;
  CHECK(read_room_settings(doc.as<JsonObjectConst>(), out, error));
  CHECK_EQ(error, std::string(""));
  CHECK_EQ(out.programs[1].enabled, true);
  CHECK(out.programs[1].unit == ShotUnit::ML);
  CHECK_NEAR(out.programs[1].flow_ml_min, 60.0, 0.001);
  CHECK_EQ(out.programs[1].blocks.size(), 1U);
  CHECK_EQ(out.programs[1].blocks[0].count, 3);
  CHECK_NEAR(out.programs[1].blocks[0].amount, 150.0, 0.001);
  CHECK_EQ(out.programs[1].blocks[0].start_min, 90);
  CHECK_EQ(out.programs[1].blocks[0].every_min, 60);
  CHECK_EQ(out.programs[0].enabled, false);
}

TEST_CASE("config: una config guardada con 4 zonas carga y completa a 8, apagadas y con cebado 0") {
  std::string programs = "[";
  for (int z = 1; z <= 4; z++)
    programs += std::string(z > 1 ? "," : "") + "{\"zone\":" + std::to_string(z) + ",\"enabled\":" +
                (z == 1 ? "true" : "false") + ",\"unit\":\"s\",\"blocks\":[{\"count\":1,\"amount\":60,\"start_min\":0,"
                "\"every_min\":60}]}";
  programs += "]";
  const std::string saved = R"({"id":"cuarto","light_mode":"schedule","on_lux":300,"off_lux":100,"prime_s":[20,0,5,0],"programs":)" +
                            programs + "}";
  JsonDocument doc;
  CHECK(deserializeJson(doc, saved) == DeserializationError::Ok);
  RoomSettings out;
  std::string error;
  CHECK(read_room_settings(doc.as<JsonObjectConst>(), out, error));
  CHECK_EQ(error, std::string(""));
  CHECK_EQ(out.prime_s.size(), 8U);
  CHECK_EQ(out.programs.size(), 8U);
  if (out.prime_s.size() != 8U || out.programs.size() != 8U) return;
  CHECK_EQ(out.prime_s[0], 20U);
  CHECK_EQ(out.prime_s[2], 5U);
  CHECK(out.programs[0].enabled);
  for (size_t z = 4; z < 8; z++) {
    CHECK_EQ(out.prime_s[z], 0U);
    CHECK(!out.programs[z].enabled);
  }
}
