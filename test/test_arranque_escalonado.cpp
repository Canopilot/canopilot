// Arranque escalonado: tiempo mínimo entre ON de salidas de la misma función.
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "config_json.h"
#include "harness.h"
#include "room_sim.h"

using namespace cp;
using cptest::Sim;

namespace {

uint32_t starts_in(const Room &room, const std::string &key, uint32_t now_ms) {
  for (const auto &view : room.output_views(now_ms))
    if (view.key == key) return view.starts_in_s;
  return 0;
}

void pedir(Sim &sim, const std::string &key, bool on) {
  sim.room.manual(key, on, sim.ms());
}

void armar(Sim &sim, std::map<std::string, std::vector<std::string>> roles, std::map<std::string, uint32_t> espera_s) {
  RoomConfig config;
  config.roles = std::move(roles);
  sim.room.configure(config);
  sim.room.set_stagger(std::move(espera_s));
}

}  // namespace

TEST_CASE("escalonado: dos de la misma funcion, la segunda arranca al cumplirse el tiempo y en orden") {
  Sim sim;
  armar(sim, {{"deshumidificador", {"pot1/dh", "pot2/dh", "pot3/dh"}}}, {{"deshumidificador", 30}});
  pedir(sim, "pot1/dh", true);
  pedir(sim, "pot2/dh", true);
  pedir(sim, "pot3/dh", true);
  sim.start_at(0);
  CHECK_EQ(sim.when("pot1/dh", true), static_cast<int64_t>(0));
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(-1));
  CHECK_EQ(sim.when("pot3/dh", true), static_cast<int64_t>(-1));
  CHECK_EQ(starts_in(sim.room, "pot2/dh", sim.ms()), 30u);
  CHECK_EQ(starts_in(sim.room, "pot3/dh", sim.ms()), 60u);

  sim.run_until(29);
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(-1));
  CHECK_EQ(starts_in(sim.room, "pot2/dh", sim.ms()), 1u);

  sim.run_until(30);
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(30));
  CHECK_EQ(sim.when("pot3/dh", true), static_cast<int64_t>(-1));

  sim.run_until(60);
  CHECK_EQ(sim.when("pot3/dh", true), static_cast<int64_t>(60));
  CHECK_EQ(starts_in(sim.room, "pot2/dh", sim.ms()), 0u);
}

TEST_CASE("escalonado: el OFF sale en el tick y si el ON se suelta antes no se manda") {
  Sim sim;
  armar(sim, {{"deshumidificador", {"pot1/dh", "pot2/dh"}}}, {{"deshumidificador", 30}});
  pedir(sim, "pot1/dh", true);
  pedir(sim, "pot2/dh", true);
  sim.start_at(0);
  CHECK_EQ(sim.when("pot1/dh", true), static_cast<int64_t>(0));
  pedir(sim, "pot1/dh", false);
  sim.room.manual_release("pot2/dh");
  sim.run_until(1);
  CHECK_EQ(sim.when("pot1/dh", false), static_cast<int64_t>(1));
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(-1));
  CHECK_EQ(starts_in(sim.room, "pot2/dh", sim.ms()), 0u);
}

TEST_CASE("escalonado: 0 no cambia el arranque") {
  Sim sim;
  armar(sim, {{"deshumidificador", {"pot1/dh", "pot2/dh"}}}, {{"deshumidificador", 0}});
  pedir(sim, "pot1/dh", true);
  pedir(sim, "pot2/dh", true);
  sim.start_at(0);
  CHECK_EQ(sim.when("pot1/dh", true), static_cast<int64_t>(0));
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(0));
  CHECK_EQ(starts_in(sim.room, "pot1/dh", sim.ms()), 0u);
  CHECK_EQ(starts_in(sim.room, "pot2/dh", sim.ms()), 0u);
}

TEST_CASE("escalonado: funciones distintas no se esperan, aunque esten en equipos distintos") {
  Sim sim;
  armar(sim, {{"deshumidificador", {"pot1/dh", "pot2/dh"}}, {"extractor", {"aire1/ext"}}},
        {{"deshumidificador", 30}, {"extractor", 30}});
  pedir(sim, "pot1/dh", true);
  pedir(sim, "pot2/dh", true);
  pedir(sim, "aire1/ext", true);
  sim.start_at(0);
  CHECK_EQ(sim.when("pot1/dh", true), static_cast<int64_t>(0));
  CHECK_EQ(sim.when("aire1/ext", true), static_cast<int64_t>(0));
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(-1));
  sim.run_until(30);
  CHECK_EQ(sim.when("pot2/dh", true), static_cast<int64_t>(30));
}

TEST_CASE("escalonado: el ajuste se persiste, 0 no se guarda y lo de fuera se rechaza") {
  MasterSettings s;
  std::string error;
  JsonDocument doc;
  CHECK(!deserializeJson(doc, R"({"stagger_on":{"deshumidificador":30,"extractor":0}})"));
  CHECK(read_master_settings(doc.as<JsonObjectConst>(), s, error));
  CHECK_EQ(s.stagger_on_s.size(), 1u);
  CHECK_EQ(s.stagger_on_s["deshumidificador"], 30u);

  JsonDocument escrito;
  write_master_settings(escrito.to<JsonObject>(), s, false);
  CHECK_EQ(escrito["stagger_on"]["deshumidificador"].as<int>(), 30);
  CHECK(escrito["stagger_on"]["extractor"].isNull());

  JsonDocument viejo;
  CHECK(!deserializeJson(viejo, R"({"mqtt_port":1883})"));
  CHECK(read_master_settings(viejo.as<JsonObjectConst>(), s, error));
  CHECK_EQ(s.stagger_on_s["deshumidificador"], 30u);

  JsonDocument malo;
  CHECK(!deserializeJson(malo, R"({"stagger_on":{"deshumidificador":45}})"));
  CHECK(!read_master_settings(malo.as<JsonObjectConst>(), s, error));
  CHECK(error.find("300") != std::string::npos);
  CHECK_EQ(s.stagger_on_s["deshumidificador"], 30u);

  JsonDocument luz;
  CHECK(!deserializeJson(luz, R"({"stagger_on":{"luz":30}})"));
  CHECK(!read_master_settings(luz.as<JsonObjectConst>(), s, error));
  CHECK(error.find("aparte") != std::string::npos);
  CHECK_EQ(s.stagger_on_s["deshumidificador"], 30u);
}
