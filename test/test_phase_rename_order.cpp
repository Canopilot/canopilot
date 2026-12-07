// Fases: renombrar cambia el nombre en todo lo que la nombra, de una vez; el orden lo elige el usuario y se guarda.
#include <map>
#include <string>
#include <ArduinoJson.h>
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {
constexpr int32_t kHoy = 20741;  // 2026-10-15
const WallTime kCuando = cptest::at(10, 0, 0, kHoy);

struct Memory : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &value) override {
    auto it = data.find(key); if (it == data.end()) return false;
    value = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};

ApiResponse call(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, path, "", body, kCuando, 1000);
}
JsonDocument get(Master &m, const char *path) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, call(m, "GET", path).body));
  return doc;
}
std::string dump(const JsonDocument &doc) { std::string out; serializeJson(doc, out); return out; }
// Claves de config del store que cambiaron (vacío = nada se escribió distinto). «clock» es la hora que el master
// guarda en la primera llamada con hora válida, no config.
std::string changed(const std::map<std::string, std::string> &before, const std::map<std::string, std::string> &after) {
  std::string out;
  for (const auto &kv : after) {
    if (kv.first == "clock") continue;
    auto it = before.find(kv.first); if (it == before.end() || it->second != kv.second) out += kv.first + ",";
  }
  for (const auto &kv : before) if (kv.first != "clock" && !after.count(kv.first)) out += kv.first + ",";
  return out;
}
std::string names(Master &m) {
  std::string out;
  const auto doc = get(m, "/cp/api/phases");
  for (JsonObjectConst p : doc["phases"].as<JsonArrayConst>()) out += p["name"].as<std::string>() + ",";
  return out;
}
JsonObjectConst phase_named(const JsonDocument &doc, const char *name) {
  for (JsonObjectConst p : doc["phases"].as<JsonArrayConst>()) if (p["name"] == name) return p;
  return JsonObjectConst();
}

// vege activa con flora de siguiente, flora programada, un ambiente con objetivo en flora, una regla que la usa en la
// condición y en la acción, y un programa de riego propio de flora.
void preparar(Master &m) {
  m.begin();
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.20", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/Temperatura", "clima1/temp", ""}}));
  CHECK_EQ(call(m, "POST", "/cp/api/phases", R"({"patch":true,"phases":[{"name":"vege","duration_days":20,"next":"flora"},{"name":"flora","next":"secado"}]})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/activate", R"({"name":"vege","started_on":"2026-10-01"})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/schedule", R"({"name":"flora","on":"2026-10-20"})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/controllers", R"({"controllers":[{"id":"clima","name":"Clima","variable":"temp","enabled":true,"band":2,"source":{"op":"average","points":["clima1"]},"targets":[{"phase":"vege","day":24,"night":20},{"phase":"flora","day":26,"night":21}]}]})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/rules", R"({"rules":[{"id":"r1","when":{"kind":"every","minutes":1},"if":[{"kind":"phase","phase":"flora"}],"do":[{"kind":"target","controller":"clima","phase":"flora","day":22}]}]})").status, 200);
  auto programs = get(m, "/cp/api/irrigation/programs");
  programs["programs_by_phase"] = true;
  programs["zones"][0]["flow_ml_min"] = 60;
  programs["phase_programs"]["flora"]["zones"] = programs["zones"];
  auto zone = programs["phase_programs"]["flora"]["zones"][0];
  zone["enabled"] = true; zone["unit"] = "ml";
  zone["blocks"][0]["amount"] = 100;
  CHECK_EQ(call(m, "POST", "/cp/api/irrigation/programs", dump(programs)).status, 200);
}

// Lo que tiene que decir «Floración» y no «flora» después de renombrar.
void sin_flora(Master &m) {
  const auto phases = get(m, "/cp/api/phases");
  CHECK_EQ(names(m), "vege,Floración,secado,");
  CHECK_EQ(phases["active"].as<std::string>(), "vege");
  CHECK_EQ(phase_named(phases, "vege")["next"].as<std::string>(), "Floración");
  CHECK_EQ(phases["scheduled"]["name"].as<std::string>(), "Floración");
  CHECK_EQ(phase_named(phases, "Floración")["next"].as<std::string>(), "secado");
  const auto controllers = get(m, "/cp/api/controllers");
  CHECK_EQ(controllers["controllers"][0]["targets"][1]["phase"].as<std::string>(), "Floración");
  CHECK_NEAR(controllers["controllers"][0]["targets"][1]["day"].as<float>(), 26.0f, 0.001f);
  const auto rules = get(m, "/cp/api/rules");
  CHECK_EQ(rules["rules"][0]["if"][0]["phase"].as<std::string>(), "Floración");
  CHECK_EQ(rules["rules"][0]["do"][0]["phase"].as<std::string>(), "Floración");
  const auto programs = get(m, "/cp/api/irrigation/programs");
  CHECK(programs["phase_programs"]["flora"].isNull());
  CHECK_NEAR(programs["phase_programs"]["Floración"]["zones"][0]["blocks"][0]["amount"].as<float>(), 100.0f, 0.001f);
  CHECK(dump(get(m, "/cp/api/phases")).find("\"flora\"") == std::string::npos);
}
}  // namespace

TEST_CASE("fases renombrar: cambia el nombre en tabla, plan, transición, objetivos, reglas y riego, y se guarda") {
  Memory store;
  Master m(&store, nullptr, nullptr);
  preparar(m);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"flora","to":"  Floración "})").status, 200);
  sin_flora(m);
  CHECK(m.config_errors().empty());
  Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  sin_flora(reboot);
  CHECK(reboot.config_errors().empty());
}

TEST_CASE("fases renombrar: la activa sigue activa con su ciclo, su inicio y su nivel temporal") {
  Memory store;
  Master m(&store, nullptr, nullptr);
  preparar(m);
  const auto antes = get(m, "/cp/api/state");
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"vege","to":"Vegetativo"})").status, 200);
  const auto phases = get(m, "/cp/api/phases");
  CHECK_EQ(phases["active"].as<std::string>(), "Vegetativo");
  CHECK_EQ(phase_named(phases, "Vegetativo")["started_on"].as<std::string>(), "2026-10-01");
  CHECK_EQ(phases["cycle"].size(), 1U);
  CHECK_EQ(phases["cycle"][0]["phase"].as<std::string>(), "Vegetativo");
  CHECK_EQ(get(m, "/cp/api/controllers")["controllers"][0]["targets"][0]["phase"].as<std::string>(), "Vegetativo");
  const auto despues = get(m, "/cp/api/state");
  CHECK_EQ(despues["phase"].as<std::string>(), "Vegetativo");
  CHECK_EQ(despues["phase_progress"]["day"].as<int>(), antes["phase_progress"]["day"].as<int>());
  // El ciclo en curso sigue editable: su última pasada es la activa.
  CHECK_EQ(call(m, "POST", "/cp/api/cycle", dump([&] { JsonDocument d; d["entries"].set(phases["cycle"]); return d; }())).status, 200);
}

TEST_CASE("fases renombrar: vacío, repetido o inexistente se rechaza sin tocar nada") {
  Memory store;
  Master m(&store, nullptr, nullptr);
  preparar(m);
  const auto saved = store.data;
  const auto before = call(m, "GET", "/cp/api/phases").body;
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"flora","to":"   "})").status, 400);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"flora"})").status, 400);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"flora","to":"secado"})").status, 409);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"nada","to":"Otra"})").status, 404);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"flora","to":")" + std::string(65, 'x') + R"("})").status, 400);
  CHECK_EQ(changed(saved, store.data), "");
  CHECK_EQ(call(m, "GET", "/cp/api/phases").body, before);
  CHECK_EQ(get(m, "/cp/api/limits")["fase_nombre_max"].as<int>(), 64);
}

TEST_CASE("fases renombrar: las notas viejas conservan el nombre de entonces") {
  Memory store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  preparar(m);
  CHECK_EQ(call(m, "POST", "/cp/api/note", R"({"text":"antes"})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/rename", R"({"from":"vege","to":"Vegetativo"})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/note", R"({"text":"después"})").status, 200);
  const auto notes = get(m, "/cp/api/notes");
  std::string fases;
  for (JsonObjectConst n : notes["notes"].as<JsonArrayConst>()) fases += n["phase"].as<std::string>() + ",";
  CHECK(fases.find("vege,") != std::string::npos);
  CHECK(fases.find("Vegetativo,") != std::string::npos);
}

TEST_CASE("fases orden: subir y bajar se guarda, la activa no cambia y sobrevive al reinicio") {
  Memory store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(call(m, "POST", "/cp/api/phases", R"({"advanced":true})").status, 200);
  CHECK_EQ(names(m), "vege,flora,Flora tardía,secado,");
  CHECK_EQ(call(m, "POST", "/cp/api/phases/activate", R"({"name":"flora"})").status, 200);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({"names":["Flora tardía","vege","secado","flora"]})").status, 200);
  CHECK_EQ(names(m), "Flora tardía,vege,secado,flora,");
  CHECK_EQ(get(m, "/cp/api/phases")["active"].as<std::string>(), "flora");
  Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  CHECK_EQ(names(reboot), "Flora tardía,vege,secado,flora,");
  CHECK_EQ(get(reboot, "/cp/api/phases")["active"].as<std::string>(), "flora");
}

TEST_CASE("fases orden: una lista que no es la tabla se rechaza sin tocar nada") {
  Memory store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const auto saved = store.data;
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({"names":["secado","vege"]})").status, 409);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({"names":["secado","vege","vege"]})").status, 409);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({"names":["secado","vege","otra"]})").status, 409);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({"names":["secado","vege",3]})").status, 400);
  CHECK_EQ(call(m, "POST", "/cp/api/phases/order", R"({})").status, 400);
  CHECK_EQ(changed(saved, store.data), "");
  CHECK_EQ(names(m), "vege,flora,secado,");
}
