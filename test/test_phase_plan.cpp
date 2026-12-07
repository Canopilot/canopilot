#include <ArduinoJson.h>
#include <limits>
#include <map>
#include <string>
#include "config_json.h"
#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {
struct PlanStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  size_t phase_writes{0};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    if (key == "phases") ++phase_writes;
    return true;
  }
};

WallTime when(int day, int hour = 10, int minute = 0, int second = 0) {
  int32_t first = 0; CHECK(parse_phase_date("2026-10-01", first));
  return cptest::at(hour, minute, second, first + day);
}
std::string dump(const JsonDocument &doc) { std::string body; serializeJson(doc, body); return body; }
JsonDocument get(Master &master) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, master.api("GET", "/cp/api/phases", "", "", when(0), 100).body));
  return doc;
}
JsonObject named(JsonDocument &doc, const char *name) {
  for (JsonObject row : doc["phases"].as<JsonArray>()) if (row["name"] == name) return row;
  CHECK(false); return JsonObject();
}
int post(Master &master, const std::string &body, const WallTime &wall = when(0), const char *path = "/cp/api/phases") {
  return master.api("POST", path, "", body, wall, 100).status;
}
void plan(Master &master, int duration = 2) {
  auto doc = get(master);
  doc["automatic"] = true;
  doc.remove("cycle");  // permite sembrar la pasada inicial de vege al fecharla
  auto vege = named(doc, "vege");
  vege["started_on"] = "2026-10-01";
  vege["duration_days"] = duration;
  vege["next"] = "flora";
  named(doc, "flora")["lights_on"] = "20:30";
  CHECK_EQ(post(master, dump(doc)), 200);
}
bool expired(Master &master) { return master.room().alerts().active().count("fase-vencida") != 0; }
}

TEST_CASE("plan fases: next string null y legado sin next hacen roundtrip") {
  PhaseTable table;
  Phase vege = table.active(); vege.next = "flora"; CHECK(table.upsert(vege));
  JsonDocument doc; write_phases(doc.to<JsonObject>(), table);
  CHECK_EQ(named(doc, "vege")["next"].as<std::string>(), "flora");
  CHECK(named(doc, "secado")["next"].isNull());
  PhaseTable restored; std::string error;
  CHECK(read_phases(doc.as<JsonObjectConst>(), restored, error));
  CHECK_EQ(restored.active().next, "flora");
  for (JsonObject row : doc["phases"].as<JsonArray>()) row.remove("next");
  CHECK(read_phases(doc.as<JsonObjectConst>(), restored, error));
  for (const auto &phase : restored.phases()) CHECK(phase.next.empty());
}

TEST_CASE("plan fases: patch y cliente viejo conservan next y null lo quita") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","duration_days":3}]})"), 200);
  CHECK_EQ(master.room().phases().active().next, "flora");
  auto doc = get(master);
  for (JsonObject row : doc["phases"].as<JsonArray>()) row.remove("next");
  CHECK_EQ(post(master, dump(doc)), 200);
  CHECK_EQ(master.room().phases().active().next, "flora");
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":null}]})"), 200);
  CHECK(master.room().phases().active().next.empty());
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":"flora"}]})"), 200);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":""}]})"), 200);
  CHECK(master.room().phases().active().next.empty());
}

TEST_CASE("plan fases: destino inexistente tipo invalido y ciclos rechazan atomicamente") {
  PlanStore store; Master master(&store, nullptr, nullptr); master.begin(); plan(master);
  const std::string before = dump(get(master));
  const size_t writes = store.phase_writes;
  for (const char *bad : {
      R"({"patch":true,"phases":[{"name":"vege","next":"ausente"}]})",
      R"({"patch":true,"phases":[{"name":"vege","next":7}]})",
      R"({"patch":true,"phases":[{"name":"vege","next":true}]})",
      R"({"patch":true,"phases":[{"name":"vege","next":[]}]})",
      R"({"patch":true,"phases":[{"name":"vege","next":"vege"}]})",
      R"({"patch":true,"phases":[{"name":"flora","next":"vege"}]})",
      R"({"patch":true,"phases":[{"name":"vege","next":null},{"name":"flora","next":"secado"},{"name":"secado","next":"flora"}]})"}) {
    CHECK_EQ(post(master, bad), 400);
    CHECK_EQ(dump(get(master)), before);
    CHECK_EQ(store.phase_writes, writes);
  }
  auto doc = get(master);
  JsonArray rows = doc["phases"].as<JsonArray>();
  for (size_t i = 0; i < rows.size(); ++i) if (rows[i]["name"] == "flora") { rows.remove(i); break; }
  CHECK_EQ(post(master, dump(doc)), 400);
  CHECK_EQ(dump(get(master)), before);
  CHECK_EQ(store.phase_writes, writes);
}

TEST_CASE("plan fases: reemplazo cambia enlaces juntos y lector no muta ante error") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":"secado"},{"name":"secado","next":"flora"}]})"), 200);
  CHECK_EQ(master.room().phases().active().next, "secado");
  auto doc = get(master);
  named(doc, "flora")["next"] = "vege";
  PhaseTable table = master.room().phases(); std::string error;
  CHECK(!read_phases(doc.as<JsonObjectConst>(), table, error));
  CHECK_EQ(table.active().next, "secado");
  CHECK(table.find("flora")->next.empty());
}

TEST_CASE("plan fases: avanza en fecha limite y minuto del encendido nuevo") {
  cptest::FakeLog log; Master master(nullptr, &log, nullptr); master.begin(); plan(master);
  master.tick(when(1, 23, 59, 59), 1000);
  CHECK_EQ(master.room().phases().active().name, "vege");
  master.tick(when(2, 20, 29, 59), 2000);
  CHECK_EQ(master.room().phases().active().name, "vege");
  master.tick(when(2, 20, 30), 3000);
  CHECK_EQ(master.room().phases().active().name, "flora");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-03");
  CHECK_EQ(master.room().phases().cycle().back().started_on, "2026-10-03");
  size_t transitions = 0;
  for (const auto &record : log.records) if (record.kind == LogKind::EVENT && record.id == "fase" && record.value == "flora") {
    CHECK_EQ(record.cause, "plan"); ++transitions;
  }
  CHECK_EQ(transitions, 1U);
  master.tick(when(2, 20, 31), 4000);
  CHECK_EQ(master.room().phases().cycle().size(), 2U);
}

TEST_CASE("plan fases: secado y luz 24h usan referencia horaria aunque no haya flanco") {
  for (const int minutes : {0, 1440}) {
    Master master(nullptr, nullptr, nullptr); master.begin();
    auto doc = get(master);
    doc["automatic"] = true;
    auto vege = named(doc, "vege");
    vege["started_on"] = "2026-10-01"; vege["duration_days"] = 1; vege["next"] = "secado";
    auto drying = named(doc, "secado"); drying["light_minutes"] = minutes; drying["lights_on"] = "00:00";
    CHECK_EQ(post(master, dump(doc)), 200);
    master.tick(when(0, 23, 59, 59), 1000);
    CHECK_EQ(master.room().phases().active().name, "vege");
    master.tick(when(1, 0), 2000);
    CHECK_EQ(master.room().phases().active().name, "secado");
    CHECK_EQ(master.room().phases().active().started_on, "2026-10-02");
  }
}

TEST_CASE("plan fases: sin duracion sin inicio o sin reloj no inventa avance ni aviso") {
  for (const int missing : {0, 1, 2}) {
    Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
    auto doc = get(master);
    if (missing == 0) named(doc, "vege")["duration_days"] = nullptr;
    if (missing == 1) named(doc, "vege")["started_on"] = nullptr;
    CHECK_EQ(post(master, dump(doc)), 200);
    master.tick(missing == 2 ? WallTime{} : when(100), 1000);
    CHECK_EQ(master.room().phases().active().name, "vege");
    CHECK(!expired(master));
  }
}

TEST_CASE("plan fases: catchup conserva fechas teoricas limpia anclas y guarda una vez") {
  PlanStore store; Master master(&store, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"flora","duration_days":3,"next":"secado"}]})"), 200);
  auto flora = *master.room().phases().find("flora");
  flora.day_ramp.temp.anchor = RampAnchor{2, 26};
  CHECK(master.room().phases().upsert(flora));
  auto secado = *master.room().phases().find("secado");
  secado.day_ramp.temp.anchor = RampAnchor{2, 22};
  CHECK(master.room().phases().upsert(secado));
  const size_t writes = store.phase_writes;
  master.tick(when(10), 1000);
  CHECK_EQ(master.room().phases().active().name, "secado");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-06");
  CHECK_EQ(master.room().phases().find("flora")->started_on, "2026-10-03");
  CHECK(!master.room().phases().find("flora")->day_ramp.temp.anchor);
  CHECK(!master.room().phases().active().day_ramp.temp.anchor);
  CHECK_EQ(master.room().phases().cycle().size(), 3U);
  CHECK_EQ(master.room().phases().cycle()[1].started_on, "2026-10-03");
  CHECK_EQ(store.phase_writes, writes + 1);
}

TEST_CASE("plan fases: catchup se detiene en fase sin duracion aun con siguiente") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"flora","duration_days":null,"next":"secado"}]})"), 200);
  master.tick(when(50), 1000);
  CHECK_EQ(master.room().phases().active().name, "flora");
  CHECK(!expired(master));
}

TEST_CASE("plan fases: reinicio conserva plan y recupera vencimientos desde el calendario") {
  PlanStore store;
  {
    Master master(&store, nullptr, nullptr); master.begin(); plan(master);
    CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"flora","duration_days":3,"next":"secado"}]})"), 200);
  }
  Master restarted(&store, nullptr, nullptr); restarted.begin();
  CHECK_EQ(restarted.room().phases().active().next, "flora");
  restarted.tick(when(8), 1000);
  CHECK_EQ(restarted.room().phases().active().name, "secado");
  CHECK_EQ(restarted.room().phases().active().started_on, "2026-10-06");
  Master again(&store, nullptr, nullptr); again.begin(); again.tick(when(8), 2000);
  CHECK_EQ(again.room().phases().active().name, "secado");
  CHECK_EQ(again.room().phases().cycle().size(), 3U);
}

TEST_CASE("plan fases: scheduled suspende automatico y retoma cadena del destino al disparar") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"flora","duration_days":2,"next":"secado"}]})"), 200);
  CHECK_EQ(post(master, R"({"name":"flora","on":"2026-10-05","at":"08:15"})", when(0), "/cp/api/phases/schedule"), 200);
  master.tick(when(3), 1000);
  CHECK_EQ(master.room().phases().active().name, "vege"); CHECK(!expired(master));
  master.tick(when(4, 8, 14, 59), 2000);
  CHECK_EQ(master.room().phases().active().name, "vege");
  master.tick(when(4, 8, 15), 3000);
  CHECK_EQ(master.room().phases().active().name, "flora");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-05");
  CHECK(master.room().phases().scheduled_name().empty());
  master.tick(when(6, 6), 4000);
  CHECK_EQ(master.room().phases().active().name, "secado");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-07");
}

TEST_CASE("plan fases: scheduled atrasado recupera tambien los eslabones ya vencidos") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"flora","duration_days":2,"next":"secado"}]})"), 200);
  CHECK_EQ(post(master, R"({"name":"flora","on":"2026-10-05"})", when(0), "/cp/api/phases/schedule"), 200);
  master.tick(when(20), 1000);
  CHECK_EQ(master.room().phases().active().name, "secado");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-07");
}

TEST_CASE("plan fases: sin next conserva fase avisa a su hora y se limpia al corregir") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":null,"lights_on":"18:45"}]})"), 200);
  master.tick(when(2, 18, 44, 59), 1000); CHECK(!expired(master));
  master.tick(when(2, 18, 45), 2000); CHECK(expired(master));
  CHECK_EQ(master.room().phases().active().name, "vege");
  const auto &event = master.room().alerts().active().at("fase-vencida");
  CHECK_EQ(event.epoch_s, when(2, 18, 45).epoch_s);
  CHECK_EQ(event.ref, "fases\nvege\nnext");
  const size_t history = master.room().alerts().history().size();
  master.tick(when(2, 18, 46), 3000);
  CHECK_EQ(master.room().alerts().history().size(), history);
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","duration_days":10}]})", when(2)), 200);
  master.tick(when(2, 19), 4000); CHECK(!expired(master));
  CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","duration_days":2,"next":"flora"}]})", when(2)), 200);
  master.tick(when(2, 20, 30), 5000);
  CHECK_EQ(master.room().phases().active().name, "flora"); CHECK(!expired(master));
}

TEST_CASE("plan fases: aviso se limpia al activar otra fase o quitar duracion") {
  for (const bool activate : {false, true}) {
    Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
    CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","next":null}]})"), 200);
    master.tick(when(3), 1000); CHECK(expired(master));
    if (activate)
      CHECK_EQ(post(master, R"({"name":"flora"})", when(3), "/cp/api/phases/activate"), 200);
    else
      CHECK_EQ(post(master, R"({"patch":true,"phases":[{"name":"vege","duration_days":null}]})", when(3)), 200);
    master.tick(when(3), 2000); CHECK(!expired(master));
  }
}

TEST_CASE("plan fases: duracion enorme y fecha maxima no desbordan ni inventan fechas") {
  for (const bool maximum_date : {false, true}) {
    Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
    auto doc = get(master);
    auto vege = named(doc, "vege");
    vege["duration_days"] = maximum_date ? 1 : std::numeric_limits<int32_t>::max();
    if (maximum_date) vege["started_on"] = "9999-12-31";
    CHECK_EQ(post(master, dump(doc)), 200);
    int32_t last = 0; CHECK(parse_phase_date("9999-12-31", last));
    master.tick(cptest::at(23, 59, 59, last), 1000);
    CHECK_EQ(master.room().phases().active().name, "vege"); CHECK(!expired(master));
    CHECK_EQ(master.room().phases().cycle().size(), 1U);
  }
}

TEST_CASE("plan fases: suma dias del calendario en bisiesto y hasta fecha maxima valida") {
  for (const char *start : {"2028-02-28", "2026-12-31", "9999-12-30"}) {
    Master master(nullptr, nullptr, nullptr); master.begin(); plan(master, 1);
    auto doc = get(master); named(doc, "vege")["started_on"] = start;
    CHECK_EQ(post(master, dump(doc)), 200);
    int32_t day = 0; CHECK(parse_phase_date(start, day));
    master.tick(cptest::at(20, 29, 59, day + 1), 1000);
    CHECK_EQ(master.room().phases().active().name, "vege");
    master.tick(cptest::at(20, 30, 0, day + 1), 2000);
    CHECK_EQ(master.room().phases().active().name, "flora");
    CHECK_EQ(master.room().phases().active().started_on, phase_date(day + 1));
  }
}

TEST_CASE("plan fases: cancelar scheduled reanuda el plan vencido") {
  Master master(nullptr, nullptr, nullptr); master.begin(); plan(master);
  CHECK_EQ(post(master, R"({"name":"secado","on":"2026-10-30"})", when(0), "/cp/api/phases/schedule"), 200);
  master.tick(when(10), 1000);
  CHECK_EQ(master.room().phases().active().name, "vege");
  CHECK_EQ(post(master, R"({"scheduled":null})", when(10), "/cp/api/phases/schedule"), 200);
  master.tick(when(10), 2000);
  CHECK_EQ(master.room().phases().active().name, "flora");
  CHECK_EQ(master.room().phases().active().started_on, "2026-10-03");
}

TEST_CASE("plan fases: arranque legado mantiene duracion sin inferir enlaces") {
  PlanStore store;
  {
    Master master(&store, nullptr, nullptr); master.begin(); plan(master);
    auto doc = get(master);
    for (JsonObject row : doc["phases"].as<JsonArray>()) row.remove("next");
    store.data["phases"] = dump(doc);
  }
  Master restarted(&store, nullptr, nullptr); restarted.begin();
  CHECK_EQ(restarted.room().phases().active().duration_days, 2);
  CHECK(restarted.room().phases().active().next.empty());
  restarted.tick(when(4), 1000);
  CHECK_EQ(restarted.room().phases().active().name, "vege");
  CHECK(expired(restarted));
}

TEST_CASE("plan fases: tabla corrupta por otra via no puede encerrar el tick") {
  cptest::FakeLog log; Master master(nullptr, &log, nullptr); master.begin(); plan(master, 1);
  auto flora = *master.room().phases().find("flora");
  flora.next = "vege"; flora.duration_days = 1;
  CHECK(master.room().phases().upsert(flora));
  master.tick(when(30), 1000);
  size_t changes = 0;
  for (const auto &record : log.records) if (record.kind == LogKind::EVENT && record.id == "fase") ++changes;
  CHECK_EQ(changes, master.room().phases().phases().size());
}

TEST_CASE("plan fases: historial corrupto al arrancar avisa y conserva la tabla valida") {
  for (const char *bad_cycle : {"null", "7", R"([{"phase":"vege","started_on":"2026-02-30"}])",
                               R"([{"phase":"","started_on":"2026-10-01"}])"}) {
    PlanStore store;
    {
      Master master(&store, nullptr, nullptr); master.begin(); plan(master);
      auto doc = get(master);
      JsonDocument corrupt; CHECK(!deserializeJson(corrupt, bad_cycle));
      doc["cycle"].set(corrupt.as<JsonVariantConst>());
      store.data["phases"] = dump(doc);
    }
    Master restarted(&store, nullptr, nullptr); restarted.begin();
    CHECK_EQ(restarted.room().phases().active().name, "vege");
    CHECK_EQ(restarted.room().phases().active().next, "flora");
    CHECK_EQ(restarted.room().phases().active().duration_days, 2);
    CHECK_EQ(restarted.room().phases().cycle().size(), 1U);
    CHECK_EQ(restarted.room().phases().cycle().front().started_on, "2026-10-01");
    bool reported = false;
    for (const auto &error : restarted.config_errors())
      reported = reported || error.find("historial de fases descartado") != std::string::npos;
    CHECK(reported);
  }
}
