#include <ArduinoJson.h>
#include <map>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
namespace {
struct RecordingStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  std::vector<std::string> writes;
  size_t fail_at{0};
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    writes.push_back(key); if (writes.size() == fail_at) return false;
    data[key] = value; return true;
  }
};
constexpr int32_t today = 20741;
ApiResponse request(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, std::string("/cp/api/") + path, "", body, cptest::at(10, 0, 0, today), 1000);
}
ApiResponse post(Master &m, const char *path, const std::string &body) { return request(m, "POST", path, body); }
std::string get(Master &m, const char *path) { return request(m, "GET", path).body; }
JsonDocument parse(const std::string &body) { JsonDocument d; CHECK(!deserializeJson(d, body)); return d; }
std::string dump(JsonDocument &d) { std::string s; serializeJson(d, s); return s; }
void remove_phase(JsonDocument &d, const char *name) {
  JsonArray phases = d["phases"].as<JsonArray>();
  for (size_t i = 0; i < phases.size(); ++i) if (phases[i]["name"] == name) { phases.remove(i); return; }
  CHECK(false);
}
const char *controllers = R"({"controllers":[{"id":"temp","variable":"temp","source":{"op":"single","points":["fixture"]},"band":2,"targets":[{"phase":"vege","day":25,"night":21},{"phase":"flora","day":24,"night":20}],"outputs":[{"role":"extractor","direction":"lowers"}]}]})";
void confirmar_fuente(Master &m) {
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.21", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "Sala", "clima", {{"sensor/Temperatura", "fixture/temp", ""}}));
}
void confirmar_clima(Master &m) {
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.20", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "Sala", "clima", {{"sensor/Temperatura", "clima1/temp", ""}}));
}
void seed(Master &m, RecordingStore &store, bool bundle) {
  confirmar_fuente(m);
  CHECK_EQ(post(m, "controllers", controllers).status, 200);
  if (bundle) store.data["config"] = get(m, "backup");
  store.writes.clear();
}
}

TEST_CASE("phase operations: lista valida e invalida conserva activa y rechaza sin guardar") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "phases/activate", R"({"name":"flora"})").status, 200);
  auto d = parse(get(m, "phases")); d["active"] = "vege";
  CHECK_EQ(post(m, "phases", dump(d)).status, 200);
  CHECK_EQ(parse(get(m, "phases"))["active"].as<std::string>(), "flora");
  const auto before = get(m, "phases"); store.writes.clear();
  remove_phase(d, "flora");
  CHECK_EQ(post(m, "phases", dump(d)).status, 400);
  CHECK_EQ(get(m, "phases"), before); CHECK(store.writes.empty());
  CHECK_EQ(post(m, "phases", R"({"phases":[]})").status, 400);
  CHECK_EQ(get(m, "phases"), before); CHECK(store.writes.empty());
}

TEST_CASE("phase operations: activar programar cancelar y validar fechas") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin();
  const auto before = get(m, "phases"); store.writes.clear();
  CHECK_EQ(post(m, "phases/activate", R"({"name":"ausente"})").status, 404);
  CHECK_EQ(post(m, "phases/activate", R"({"name":"flora","started_on":"2026-02-30"})").status, 400);
  CHECK_EQ(post(m, "phases/schedule", R"({"name":"flora","on":"2026-10-14"})").status, 400);
  CHECK_EQ(get(m, "phases"), before); CHECK(store.writes.empty());
  CHECK_EQ(post(m, "phases/schedule", R"({"name":"flora","on":"2026-10-16","at":"06:00"})").status, 200);
  CHECK_EQ(post(m, "phases/activate", R"({"name":"secado"})").status, 200);
  auto state = parse(get(m, "phases")); CHECK_EQ(state["scheduled"]["name"].as<std::string>(), "flora");
  CHECK_EQ(post(m, "phases/schedule", R"({"scheduled":null})").status, 200);
  CHECK(parse(get(m, "phases"))["scheduled"].isNull());
}

TEST_CASE("phase operations: editar y reiniciar ciclo valida antes de mutar y archiva") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(post(m, "phases/activate", R"({"name":"flora","started_on":"2026-10-01"})").status, 200);
  const auto before = get(m, "phases"); store.writes.clear();
  CHECK_EQ(post(m, "cycle", R"({"entries":[{"phase":"vege","started_on":"2026-10-10"},{"phase":"flora","started_on":"2026-10-01"}]})").status, 400);
  CHECK_EQ(post(m, "cycle", R"({"entries":[{"phase":"vege","started_on":"2026-10-01"}]})").status, 400);
  CHECK_EQ(get(m, "phases"), before); CHECK(store.writes.empty());
  CHECK_EQ(post(m, "cycle", R"({"entries":[{"phase":"vege","started_on":"2026-09-01"},{"phase":"flora","started_on":"2026-10-01"}]})").status, 200);
  CHECK_EQ(post(m, "cycle", R"({"new":true,"started_on":"2026-10-15"})").status, 200);
  CHECK(store.data.count("ciclo-1") == 1U);
  auto phases = parse(get(m, "phases")); CHECK_EQ(phases["cycle"].size(), 1U);
  Master reboot(&store, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "phases"), get(m, "phases"));
}

TEST_CASE("phase operations: referencias impiden borrar fase y controller sin mutacion") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin(); seed(m, store, false);
  CHECK_EQ(post(m, "rules", R"({"rules":[{"id":"ref","when":{"kind":"every","minutes":1},"if":[{"kind":"phase","phase":"flora"}],"do":[{"kind":"target","controller":"temp","day":22}]}]})").status, 200);
  const auto old_phases = get(m, "phases"), old_ctrl = get(m, "controllers"); store.writes.clear();
  auto phases = parse(old_phases); remove_phase(phases, "flora");
  auto p = post(m, "phases", dump(phases)); CHECK_EQ(p.status, 409); CHECK(p.body.find("ref") != std::string::npos);
  auto c = post(m, "controllers", R"({"controllers":[]})"); CHECK_EQ(c.status, 409); CHECK(c.body.find("ref") != std::string::npos);
  CHECK_EQ(get(m, "phases"), old_phases); CHECK_EQ(get(m, "controllers"), old_ctrl); CHECK(store.writes.empty());
}

TEST_CASE("controller operations: valido invalido y fallo de guardado con reboot") {
  for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore store; Master initial(&store, nullptr, nullptr); initial.begin(); seed(initial, store, bundle);
    Master m(&store, nullptr, nullptr); m.begin();
    const auto before = get(m, "controllers"); store.writes.clear();
    CHECK_EQ(post(m, "controllers", R"({"controllers":[{"id":"x","variable":"rh","source":{"op":"single","points":[]},"band":5}]})").status, 400);
    CHECK_EQ(get(m, "controllers"), before); CHECK(store.writes.empty());
    store.fail_at = fail ? 1 : 0;
    auto result = post(m, "controllers", R"({"controllers":[]})"); CHECK_EQ(result.status, fail ? 500 : 200);
    if (fail) CHECK_EQ(parse(result.body)["error"].as<std::string>(), "Aplicado, pero no se pudo guardar controllers: rige hasta que el master reinicie");
    CHECK_EQ(store.writes.size(), 1U); CHECK_EQ(store.writes[0], bundle ? "config" : "controllers");
    CHECK_EQ(parse(get(m, "controllers"))["controllers"].size(), 0U);
    Master reboot(&store, nullptr, nullptr); reboot.begin();
    CHECK_EQ(parse(get(reboot, "controllers"))["controllers"].size(), fail ? 1U : 0U);
  }
}

TEST_CASE("phase operations: poda objetivos y caracteriza guardados parciales en secciones y bundle") {
  for (bool bundle : {false, true}) for (size_t fail : {size_t{0}, size_t{1}, size_t{2}}) {
    RecordingStore store; Master initial(&store, nullptr, nullptr); initial.begin(); seed(initial, store, bundle);
    Master m(&store, nullptr, nullptr); m.begin(); auto phases = parse(get(m, "phases")); remove_phase(phases, "flora");
    store.writes.clear(); store.fail_at = fail;
    auto response = post(m, "phases", dump(phases)); CHECK_EQ(response.status, fail ? 500 : 200);
    CHECK_EQ(store.writes.size(), 2U);
    CHECK_EQ(store.writes[0], bundle ? "config" : "phases"); CHECK_EQ(store.writes[1], bundle ? "config" : "controllers");
    CHECK_EQ(parse(get(m, "controllers"))["controllers"][0]["targets"].size(), 1U);
    Master reboot(&store, nullptr, nullptr); reboot.begin();
    auto saved_phases = parse(get(reboot, "phases")); bool flora = false;
    for (JsonObject p : saved_phases["phases"].as<JsonArray>()) if (p["name"] == "flora") flora = true;
    CHECK_EQ(flora, !bundle && fail == 1);
    CHECK_EQ(parse(get(reboot, "controllers"))["controllers"][0]["targets"].size(), !bundle && fail == 2 ? 2U : 1U);
  }
}

TEST_CASE("phase operations: cada accion aplicada sobrevive solo si guarda en secciones y bundle") {
  struct Operation { const char *path; const char *body; bool archive; };
  const Operation ops[] = {
    {"phases/activate", R"({"name":"secado","started_on":"2026-10-10"})", false},
    {"phases/schedule", R"({"name":"secado","on":"2026-10-17"})", false},
    {"phases/schedule", R"({"scheduled":null})", false},
    {"cycle", R"({"entries":[{"phase":"vege","started_on":"2026-09-01"},{"phase":"flora","started_on":"2026-10-02"}]})", false},
    {"cycle", R"({"new":true,"started_on":"2026-10-15"})", true},
    {"cycle", R"({"end":true})", true},
    {"phases/activate", R"({"name":"secado","started_on":"2026-10-15","new_cycle":true})", true},
  };
  for (const auto &op : ops) for (bool bundle : {false, true}) for (bool fail : {false, true}) {
    RecordingStore store; Master initial(&store, nullptr, nullptr); initial.begin();
    CHECK_EQ(post(initial, "phases/activate", R"({"name":"flora","started_on":"2026-10-01"})").status, 200);
    CHECK_EQ(post(initial, "phases/schedule", R"({"name":"secado","on":"2026-10-16"})").status, 200);
    if (bundle) store.data["config"] = get(initial, "backup");
    Master m(&store, nullptr, nullptr); m.begin();
    const auto before = get(m, "phases"); store.writes.clear(); store.fail_at = fail ? (op.archive ? 2 : 1) : 0;
    const auto response = post(m, op.path, op.body);
    CHECK_EQ(response.status, fail ? 500 : 200);
    if (fail) CHECK_EQ(parse(response.body)["error"].as<std::string>(), "Aplicado, pero no se pudo guardar phases: rige hasta que el master reinicie");
    CHECK_EQ(store.writes.size(), op.archive ? 2U : 1U);
    CHECK_EQ(store.writes.back(), bundle ? "config" : "phases");
    const auto after = get(m, "phases"); CHECK(after != before);
    CHECK_EQ(parse(after)["active"].as<std::string>(), m.room().phases().active().name);
    CHECK_EQ(parse(after)["cycle"].size(), m.room().phases().cycle().size());
    Master reboot(&store, nullptr, nullptr); reboot.begin();
    // Secciones y bundle conservan la tabla completa, incluidas todas las pasadas guardadas.
    CHECK_EQ(get(reboot, "phases"), fail ? before : after);
    CHECK_EQ(reboot.room().phases().active().name, fail ? "flora" : m.room().phases().active().name);
  }
}

TEST_CASE("phase operations: fallo de archivo rechaza ciclo nuevo antes de mutar") {
  for (bool bundle : {false, true}) for (int operation : {0, 1, 2}) {
    RecordingStore store; Master m(&store, nullptr, nullptr); m.begin();
    CHECK_EQ(post(m, "phases/activate", R"({"name":"flora","started_on":"2026-10-01"})").status, 200);
    if (bundle) store.data["config"] = get(m, "backup");
    const auto before = get(m, "phases"); store.writes.clear(); store.fail_at = 1;
    const auto response = operation == 1 ? post(m, "phases/activate", R"({"name":"secado","started_on":"2026-10-15","new_cycle":true})")
                                   : post(m, "cycle", operation == 2 ? R"({"end":true})" : R"({"new":true,"started_on":"2026-10-15"})");
    CHECK_EQ(response.status, 503); CHECK_EQ(parse(response.body)["error"].as<std::string>(), "no se pudo archivar el ciclo");
    CHECK_EQ(store.writes.size(), 1U); CHECK_EQ(store.writes[0], "ciclo-1");
    CHECK_EQ(get(m, "phases"), before); CHECK_EQ(m.room().phases().active().name, "flora");
    Master reboot(&store, nullptr, nullptr); reboot.begin(); CHECK_EQ(get(reboot, "phases"), before);
  }
}

TEST_CASE("controller operations: choque directo y heredado se rechaza sin aplicar ni guardar") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin();
  const char *conflict = R"({"controllers":[{"id":"calef","variable":"temp","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":22,"night":22}],"band":1,"outputs":[{"role":"calefactor","direction":"raises"}]},{"id":"aire","variable":"temp","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":20,"night":20}],"band":1,"outputs":[{"role":"extractor","direction":"lowers"}]}]})";
  confirmar_clima(m);
  get(m, "controllers"); store.writes.clear(); const auto before = get(m, "controllers");
  auto bad = post(m, "controllers", conflict); CHECK_EQ(bad.status, 400); CHECK(bad.body.find("se pisan") != std::string::npos);
  CHECK_EQ(get(m, "controllers"), before); CHECK(store.writes.empty());
  auto doc = parse(conflict); auto list = doc["controllers"].as<JsonArray>();
  list[1]["targets"].as<JsonArray>().clear();
  // Banda centrada (±0,5): el calefactor queda debajo de lo que el aire hereda de cada fase (vege 25/21, flora 25/20,
  // secado 18), así esta config vale; bajar vege de día a 20 la pisa.
  list[0]["targets"][0]["day"] = 20.5; list[0]["targets"][0]["night"] = 20.5;
  auto flora = list[0]["targets"].as<JsonArray>().add<JsonObject>(); flora["phase"] = "flora"; flora["day"] = 20; flora["night"] = 20;
  auto secado = list[0]["targets"].as<JsonArray>().add<JsonObject>(); secado["phase"] = "secado"; secado["day"] = 18; secado["night"] = 18;
  CHECK_EQ(post(m, "controllers", dump(doc)).status, 200); CHECK_EQ(m.room().controllers().size(), 2U);
  auto phases = parse(get(m, "phases")); auto old = get(m, "phases");
  for (JsonObject phase : phases["phases"].as<JsonArray>()) if (phase["name"] == "vege") phase["day"]["temp"] = 20;
  store.writes.clear(); bad = post(m, "phases", dump(phases));
  CHECK_EQ(bad.status, 400); CHECK(bad.body.find("se pisan") != std::string::npos);
  CHECK_EQ(get(m, "phases"), old); CHECK(store.writes.empty());
  const Phase *vege = m.room().phases().find("vege"); CHECK(vege != nullptr); if (vege) CHECK_NEAR(vege->day.temp_c, 25, 0.001);
}

TEST_CASE("controller operations: CO2 que sube exige sensor enlazado") {
  RecordingStore store; Master m(&store, nullptr, nullptr); m.begin(); get(m, "controllers"); store.writes.clear();
  const auto before = get(m, "controllers");
  const char *gas = R"({"controllers":[{"id":"gas","variable":"co2","source":{"op":"single","points":["p"]},"targets":[{"phase":"vege","day":1000,"night":1000}],"band":50,"outputs":[{"role":"co2","direction":"raises"}],"pulse_s":5,"wait_s":5}]})";
  auto response = post(m, "controllers", gas); CHECK_EQ(response.status, 400); CHECK(response.body.find("sensor de CO2") != std::string::npos);
  CHECK_EQ(get(m, "controllers"), before); CHECK(store.writes.empty());
  CHECK_EQ(post(m, "devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(post(m, "devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"sensor/CO2","key":"p/co2","role":""}]})").status, 200);
  CHECK_EQ(post(m, "controllers", gas).status, 200); CHECK_EQ(m.room().controllers().size(), 1U);
}
