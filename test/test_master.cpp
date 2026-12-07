#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <ArduinoJson.h>

#include "config_json.h"
#include "datalog.h"
#include "fakes.h"
#include "gateway.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

constexpr int64_t H = 3600;

std::vector<std::string> paths_after_tick(Master &m, uint32_t ms);

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end())
      return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

struct FailTaskStore : MemStore {
  bool fail_tasks{false};
  bool save(const std::string &section, const std::string &value) override {
    if (this->fail_tasks && section == "tasks") return false;
    return MemStore::save(section, value);
  }
};

struct FakeClock : ClockSetter {
  int64_t set_to{0};
  void set_epoch(int64_t epoch_s) override { this->set_to = epoch_s; }
};

JsonDocument parse(const std::string &body) {
  JsonDocument doc;
  deserializeJson(doc, body);
  return doc;
}

SseEvent state_event(const std::string &json) {
  SseEvent e;
  e.event = "state";
  e.data = json;
  return e;
}

// Un nodo de riego ESPHome descubierto y confirmado por la API.
void confirm_riego(Master &m, uint32_t now_ms, bool with_zone2 = false) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, now_ms);
  const std::string body = with_zone2
      ? R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
    {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
    {"entity":"switch/Zona 2","key":"riego1/zona2","role":"zona2"},
    {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})"
      : R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
    {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
    {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})";
  const ApiResponse r = m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), now_ms);
  CHECK_EQ(r.status, 200);
}

}  // namespace

TEST_CASE("tareas manuales: GET POST persiste, backup incluye tareas y guardar no ejecuta") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const std::string tasks = R"({"tasks":[{"id":"t1","name":"Ventilar","path":"manual","body":{"output":"p/vent","minutes":10,"on":true}},{"id":"t2","name":"Zona","path":"manual","body":{"output":"potencia1/extractor","minutes":5,"on":true}}]})";
  CHECK_EQ(master.api("POST", "/cp/api/tasks", "", tasks, at(10, 0), 0).status, 200);
  CHECK(master.take_outbox().empty());
  auto listed = parse(master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["tasks"].size(), 2U);
  CHECK_EQ(listed["tasks"][0]["body"]["output"].as<std::string>(), std::string("p/vent"));
  CHECK_EQ(parse(store.data["tasks"])["tasks"].size(), 2U);
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  CHECK_EQ(parse(rebooted.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body)["tasks"].size(), 2U);
  auto backup = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["tasks"]["tasks"].size(), 2U);
  MemStore restored_store;
  Master restored(&restored_store, nullptr, nullptr);
  restored.begin();
  std::string raw_backup;
  serializeJson(backup, raw_backup);
  CHECK_EQ(restored.api("POST", "/cp/api/backup", "", raw_backup, at(10, 0), 0).status, 200);
  CHECK_EQ(parse(restored.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body)["tasks"].size(), 2U);
  CHECK_EQ(restored.api("POST", "/cp/api/tasks", "", R"({"tasks":[{"id":"t1","name":"Nueva","path":"manual","body":{"output":"p/vent","minutes":10,"on":true}}]})", at(10, 0), 0).status, 200);
  CHECK_EQ(parse(restored_store.data["config"])["config"]["tasks"]["tasks"][0]["name"].as<std::string>(), std::string("Nueva"));
  Master bundle_rebooted(&restored_store, nullptr, nullptr);
  bundle_rebooted.begin();
  CHECK_EQ(parse(bundle_rebooted.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body)["tasks"][0]["name"].as<std::string>(), std::string("Nueva"));
}

TEST_CASE("atajos y tareas: persisten únicamente iconos admitidos y toleran datos anteriores o futuros") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const auto wall = at(10, 0);
  const auto shortcuts = R"({"shortcuts":[
    {"id":"a1","name":"Con icono","minutes":5,"actions":[],"icon":"mano"},
    {"id":"a2","name":"Sin icono","minutes":5,"actions":[]},
    {"id":"a3","name":"Icono futuro","minutes":5,"actions":[],"icon":"futuro"},
    {"id":"a4","name":"Tipo inválido","minutes":5,"actions":[],"icon":true}
  ]})";
  const auto tasks = R"({"tasks":[
    {"id":"t1","name":"Con icono","path":"manual","body":{"output":"p/vent","on":true},"icon":"aire"},
    {"id":"t2","name":"Sin icono","path":"irrigate","body":{"zone":1,"seconds":30}},
    {"id":"t3","name":"Icono futuro","path":"irrigate","body":{"zone":1,"seconds":30},"icon":"futuro"},
    {"id":"t4","name":"Tipo inválido","path":"irrigate","body":{"zone":1,"seconds":30},"icon":{"key":"gota"}}
  ]})";
  CHECK_EQ(master.api("POST", "/cp/api/shortcuts", "", shortcuts, wall, 0).status, 200);
  CHECK_EQ(master.api("POST", "/cp/api/tasks", "", tasks, wall, 0).status, 200);
  CHECK(master.take_outbox().empty());
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  const auto listed_shortcuts = parse(rebooted.api("GET", "/cp/api/shortcuts", "", "", wall, 0).body);
  const auto listed_tasks = parse(rebooted.api("GET", "/cp/api/tasks", "", "", wall, 0).body);
  CHECK_EQ(listed_shortcuts["shortcuts"].size(), 4U);
  CHECK_EQ(listed_tasks["tasks"].size(), 4U);
  CHECK_EQ(listed_shortcuts["shortcuts"][0]["icon"].as<std::string>(), std::string("mano"));
  CHECK_EQ(listed_tasks["tasks"][0]["icon"].as<std::string>(), std::string("aire"));
  CHECK(listed_tasks["tasks"][0]["body"]["icon"].isUnbound());
  for (int i = 1; i < 4; ++i) {
    CHECK(listed_shortcuts["shortcuts"][i]["icon"].isUnbound());
    CHECK(listed_tasks["tasks"][i]["icon"].isUnbound());
  }
  const auto backup = parse(rebooted.api("GET", "/cp/api/backup", "", "", wall, 0).body);
  CHECK_EQ(backup["config"]["shortcuts"]["shortcuts"][0]["icon"].as<std::string>(), std::string("mano"));
  CHECK_EQ(backup["config"]["tasks"]["tasks"][0]["icon"].as<std::string>(), std::string("aire"));
}

TEST_CASE("tareas manuales: respaldo legado sin tareas e inválidos/fallo no mutan") {
  FailTaskStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const std::string initial = R"({"tasks":[{"id":"t1","name":"Ventilar","path":"manual","body":{"output":"p/vent","minutes":10,"on":true}}]})";
  CHECK_EQ(master.api("POST", "/cp/api/tasks", "", initial, at(10, 0), 0).status, 200);
  const auto before = master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body;
  const auto saved = store.data["tasks"];
  CHECK_EQ(master.api("POST", "/cp/api/tasks", "", R"({"tasks":[{"id":"t1","name":"A","path":"manual","body":{"output":"p/a","on":true}},{"id":"t1","name":"B","path":"manual","body":{"output":"p/b","on":false}}]})", at(10, 0), 0).status, 400);
  CHECK_EQ(master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body, before);
  store.fail_tasks = true;
  CHECK_EQ(master.api("POST", "/cp/api/tasks", "", R"({"tasks":[{"id":"t2","name":"Otra","path":"manual","body":{"output":"p/otro","minutes":5,"on":false}}]})", at(10, 0), 0).status, 503);
  CHECK_EQ(master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body, before);
  CHECK_EQ(store.data["tasks"], saved);

  auto legacy = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  legacy["config"].as<JsonObject>().remove("tasks");
  std::string legacy_body; serializeJson(legacy, legacy_body);
  MemStore old_store;
  Master old_master(&old_store, nullptr, nullptr);
  old_master.begin();
  CHECK_EQ(old_master.api("POST", "/cp/api/backup", "", legacy_body, at(10, 0), 0).status, 200);
  CHECK_EQ(parse(old_master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body)["tasks"].size(), 0U);
}

TEST_CASE("tareas irrigate: valida zona y medida, y guardar no riega") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const auto post = [&](const std::string &body) {
    return master.api("POST", "/cp/api/tasks", "", body, at(10, 0), 0).status;
  };
  CHECK_EQ(post(R"({"tasks":[{"id":"r1","name":"Regar","path":"irrigate","body":{"zone":2,"seconds":30}}]})"), 200);
  const auto saved = parse(master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0).body);
  CHECK_EQ(saved["tasks"][0]["body"]["zone"].as<int>(), 2);
  CHECK_EQ(saved["tasks"][0]["body"]["seconds"].as<int>(), 30);
  CHECK_EQ(post(R"({"tasks":[{"id":"r2","name":"Zona 9","path":"irrigate","body":{"zone":9,"seconds":30}}]})"), 400);
  CHECK_EQ(post(R"({"tasks":[{"id":"r3","name":"Sin medida","path":"irrigate","body":{"zone":2}}]})"), 400);
  CHECK_EQ(post(R"({"tasks":[{"id":"r4","name":"Doble","path":"irrigate","body":{"zone":2,"seconds":30,"ml":500}}]})"), 400);
  CHECK(!master.room().irrigation().running());
}

TEST_CASE("tareas irrigate: el master rechaza riego editado o borrado después de listar") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  confirm_riego(master, 0);
  const auto post = [&](const char *path, const std::string &body) {
    return master.api("POST", path, "", body, at(10, 0), 0);
  };
  const std::string old = R"({"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":30}})";
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[)" + old + "]}").status, 200);
  const auto listed = master.api("GET", "/cp/api/tasks", "", "", at(10, 0), 0);
  CHECK_EQ(parse(listed.body)["tasks"][0]["body"]["seconds"].as<int>(), 30);
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[{"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":45}}]})").status, 200);
  const auto changed = post("/cp/api/tasks/run", R"({"task":)" + old + "}");
  CHECK_EQ(master.room().irrigation().queued(), 0U);
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[]})").status, 200);
  const auto removed = post("/cp/api/tasks/run", R"({"task":)" + old + "}");
  CHECK_EQ(master.room().irrigation().queued(), 0U);
  CHECK_EQ(changed.status, 409);
  CHECK_EQ(removed.status, 409);
  CHECK_EQ(parse(changed.body)["campo"].as<std::string>(), "task");
  CHECK_EQ(parse(removed.body)["campo"].as<std::string>(), "task");
}

TEST_CASE("tareas irrigate: el master admite una tarea de riego vigente sin modificarla") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  confirm_riego(master, 0);
  const auto post = [&](const char *path, const std::string &body) {
    return master.api("POST", path, "", body, at(10, 0), 0);
  };
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[{"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":30}}]})").status, 200);
  const auto saved = store.data.at("tasks");
  const std::string run = R"({"task":{"id":"r","name":"Regar","path":"irrigate","body":{"seconds":30,"zone":1}}})";
  CHECK_EQ(post("/cp/api/tasks/run", run).status, 200);
  CHECK_EQ(master.room().irrigation().queued(), 1U);
  const auto busy = post("/cp/api/tasks/run", run);
  CHECK_EQ(busy.status, 409);
  CHECK(parse(busy.body)["campo"].isUnbound());
  CHECK_EQ(parse(busy.body)["error"].as<std::string>(), std::string("ya hay un riego en curso"));
  CHECK_EQ(master.room().irrigation().queued(), 1U);
  CHECK_EQ(store.data.at("tasks"), saved);
}

TEST_CASE("tareas manuales: el master verifica manual y aplica minutos sólo al pedido") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  confirm_riego(master, 0);
  const auto post = [&](const char *path, const std::string &body) {
    return master.api("POST", path, "", body, at(10, 0), 0);
  };
  const std::string task = R"({"id":"m","name":"Zona","path":"manual","body":{"output":"riego1/zona1","on":false,"minutes":10}})";
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[)" + task + "]}").status, 200);
  const auto saved = store.data.at("tasks");
  const auto stale = post("/cp/api/tasks/run", R"({"task":{"id":"m","name":"Zona","path":"manual","body":{"output":"riego1/zona1","on":true,"minutes":10}},"minutes":7})");
  CHECK_EQ(master.room().arbiter().resolve("riego1/zona1").duration_ms, 0U);
  CHECK_EQ(stale.status, 409);
  CHECK_EQ(post("/cp/api/tasks/run", R"({"task":)" + task + R"(,"minutes":1.5})").status, 400);
  CHECK_EQ(post("/cp/api/tasks/run", R"({"task":)" + task + R"(,"minutes":7})").status, 200);
  CHECK_EQ(master.room().arbiter().resolve("riego1/zona1").duration_ms, 7U * 60000U);
  CHECK_EQ(master.room().arbiter().resolve("riego1/zona1").on, false);
  CHECK_EQ(store.data.at("tasks"), saved);
}

TEST_CASE("tareas manuales: la tarea manual de CO2 por tasks/run respeta el tope de 5 min") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const auto post = [&](const char *path, const std::string &body) {
    return master.api("POST", path, "", body, at(10, 0), 0);
  };
  CHECK_EQ(post("/cp/api/devices/add", R"({"id":"s","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(post("/cp/api/devices/confirm", R"({"id":"s","kind":"potencia","links":[{"entity":"switch/Out","key":"p/out"},{"entity":"switch/Co2","key":"p/co2"}]})").status, 200);
  const std::string task = R"({"id":"co2","name":"CO2","path":"manual","body":{"output":"p/co2","on":true,"minutes":5}})";
  CHECK_EQ(post("/cp/api/tasks", R"({"tasks":[)" + task + "]}").status, 200);
  CHECK_EQ(post("/cp/api/tasks/run", R"({"task":)" + task + R"(,"minutes":6})").status, 400);
  CHECK_EQ(master.room().arbiter().resolve("p/co2").on, false);
  CHECK_EQ(master.room().arbiter().resolve("p/co2").duration_ms, 0U);
  CHECK_EQ(post("/cp/api/tasks/run", R"({"task":)" + task + R"(,"minutes":5})").status, 200);
  CHECK_EQ(master.room().arbiter().resolve("p/co2").on, true);
  CHECK_EQ(master.room().arbiter().resolve("p/co2").duration_ms, 300000U);
}

TEST_CASE("vistas del gráfico: el master las guarda para todos los dispositivos, enteras y fuera del respaldo") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(parse(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["views"].size(), 0U);
  const std::string views = R"({"views":[{"id":"v1","nombre":"Clima","puntos":["clima"],"keys":["clima/temp","clima/rh"],"hours":24},)"
                            R"({"id":"v2","nombre":"Fija","keys":[],"eventos":["luz"],"range":{"mode":"fixed","from":100,"to":200}}]})";
  CHECK_EQ(master.api("POST", "/cp/api/views", "", views, at(10, 0), 0).status, 200);
  const auto listed = parse(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["views"].size(), 2U);
  // Lo que la web guarda vuelve entero: el master no conoce los campos de una vista más allá de id, nombre y keys.
  CHECK_EQ(listed["views"][0]["puntos"][0].as<std::string>(), std::string("clima"));
  CHECK_EQ(listed["views"][1]["range"]["to"].as<int>(), 200);
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  CHECK_EQ(parse(rebooted.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["views"][1]["nombre"].as<std::string>(), std::string("Fija"));
  // Una preferencia de pantalla no es configuración del cuarto: ni respaldo ni evento de cambio.
  CHECK(parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body)["config"]["views"].isUnbound());

  const auto before = master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body;
  const std::string grande(1100, 'x');
  std::string once = R"({"views":[)";
  for (int i = 0; i < 11; ++i) once += std::string(i ? "," : "") + R"({"id":"o)" + std::to_string(i) + R"(","nombre":"O","keys":[]})";
  once += "]}";
  for (const std::string &bad : {
           std::string(R"({"views":{}})"),
           std::string(R"({"views":[{"id":"a","nombre":"A","keys":[]},{"id":"a","nombre":"B","keys":[]}]})"),
           std::string(R"({"views":[{"id":"a","nombre":"  ","keys":[]}]})"),
           std::string(R"({"views":[{"id":"","nombre":"A","keys":[]}]})"),
           std::string(R"({"views":[{"id":"a","nombre":"A","keys":"clima/temp"}]})"),
           std::string(R"({"views":[{"id":"a","nombre":"A","keys":[3]}]})"),
           std::string(R"({"views":[{"id":"a","nombre":"A","keys":[],"nota":")") + grande + R"("}]})",
           once}) {
    CHECK_EQ(master.api("POST", "/cp/api/views", "", bad, at(10, 0), 0).status, 400);
    CHECK_EQ(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body, before);
  }
  // El almacén que no guarda tampoco cambia lo que se ve.
  struct : MemStore {
    bool save(const std::string &, const std::string &) override { return false; }
  } broken;
  Master sin_disco(&broken, nullptr, nullptr);
  sin_disco.begin();
  CHECK_EQ(sin_disco.api("POST", "/cp/api/views", "", views, at(10, 0), 0).status, 503);
  CHECK_EQ(parse(sin_disco.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["views"].size(), 0U);
}

TEST_CASE("pantalla: objeto opaco compartido, persistido y de hasta 2048 bytes") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK(parse(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["pantalla"].isUnbound());
  const std::string body = R"({"views":[{"id":"a","nombre":"A","keys":[]}],"pantalla":{"portada":{"visibles":["aire"],"orden":["aire"]},"salidas":[],"futuro":{"enabled":true,"n":42}}})";
  const auto saved = parse(master.api("POST", "/cp/api/views", "", body, at(10, 0), 0).body);
  CHECK(saved["ok"].as<bool>());
  CHECK(saved["pantalla"]["futuro"]["enabled"].as<bool>());
  CHECK_EQ(saved["pantalla"]["futuro"]["n"].as<int>(), 42);
  CHECK_EQ(master.api("POST", "/cp/api/views", "", R"({"pantalla":{"salidas":["otra"]}})", at(10, 0), 0).status, 200);
  const auto screen_response = master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body;
  const auto screen_only = parse(screen_response);
  CHECK(screen_only["views"] == saved["views"]);
  CHECK_EQ(master.api("POST", "/cp/api/views", "", "{}", at(10, 0), 0).status, 200);
  CHECK_EQ(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body, screen_response);
  CHECK_EQ(master.api("POST", "/cp/api/views", "", body, at(10, 0), 0).status, 200);
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  CHECK(parse(rebooted.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["pantalla"] == saved["pantalla"]);
  const auto backup = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK(backup["config"]["pantalla"].isUnbound());
  CHECK(backup["config"]["views"].isUnbound());
  // Los clientes que sólo guardaban vistas no borran la pantalla.
  const auto old_client = parse(master.api("POST", "/cp/api/views", "", R"({"views":[]})", at(10, 0), 0).body);
  CHECK(old_client["pantalla"] == saved["pantalla"]);
  for (const std::string bad : {"null", "[]", "true", "42", "\"texto\""}) {
    CHECK_EQ(master.api("POST", "/cp/api/views", "", "{\"views\":[],\"pantalla\":" + bad + "}", at(10, 0), 0).status, 400);
  }
  const std::string exact = "{\"x\":\"" + std::string(2040, 'x') + "\"}";
  CHECK_EQ(exact.size(), 2048U);
  CHECK_EQ(master.api("POST", "/cp/api/views", "", "{\"views\":[],\"pantalla\":" + exact + "}", at(10, 0), 0).status, 200);
  const auto before = master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body;
  const auto disk_before = store.data;
  const std::string too_big = "{\"views\":[{\"id\":\"b\",\"nombre\":\"B\",\"keys\":[]}],\"pantalla\":{\"x\":\"" + std::string(2041, 'x') + "\"}}";
  CHECK_EQ(master.api("POST", "/cp/api/views", "", too_big, at(10, 0), 0).status, 400);
  CHECK_EQ(master.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body, before);
  CHECK(store.data == disk_before);
  // Un fallo de disco tampoco publica una pantalla que no se guardó.
  struct : MemStore {
    bool save(const std::string &, const std::string &) override { return false; }
  } broken;
  Master no_disk(&broken, nullptr, nullptr);
  no_disk.begin();
  CHECK_EQ(no_disk.api("POST", "/cp/api/views", "", body, at(10, 0), 0).status, 503);
  CHECK(parse(no_disk.api("GET", "/cp/api/views", "", "", at(10, 0), 0).body)["pantalla"].isUnbound());
}

TEST_CASE("backup: puerto explícito inválido se rechaza sin alterar config ni store") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(master.api("POST", "/cp/api/devices/add", "",
                      R"({"driver":"tasmota","host":"192.168.1.40","port":8080,"id":"enchufe1"})",
                      at(10, 0), 0).status, 200);
  const std::string before = master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body;
  const auto saved_state = store.data;

  for (const std::string bad_port : {"65536", "0", "\"8080\""}) {
    auto backup = parse(before);
    const auto value = parse("{\"port\":" + bad_port + "}");
    backup["config"]["devices"]["devices"][0]["port"] = value["port"];
    std::string body;
    serializeJson(backup, body);
    CHECK_EQ(master.api("POST", "/cp/api/backup", "", body, at(10, 0), 0).status, 400);
    CHECK(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body == before);
    CHECK(store.data == saved_state);
  }
}

TEST_CASE("backup: puerto ausente legado usa 80 y acepta ambos límites válidos") {
  for (const int requested_port : {-1, 1, 65535}) {
    MemStore store;
    Master master(&store, nullptr, nullptr);
    master.begin();
    auto backup = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
    JsonObject device = backup["config"]["devices"]["devices"].to<JsonArray>().add<JsonObject>();
    device["id"] = "tasmota1";
    device["driver"] = "tasmota";
    device["host"] = "192.168.1.41";
    device["name"] = "";
    device["cp_node"] = false;
    device["status"] = "new";
    device["room"] = "";
    device["kind"] = "";
    device["links"].to<JsonArray>();
    if (requested_port >= 0) device["port"] = requested_port;
    std::string body;
    serializeJson(backup, body);
    CHECK_EQ(master.api("POST", "/cp/api/backup", "", body, at(10, 0), 0).status, 200);

    const auto restored = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
    CHECK_EQ(restored["config"]["devices"]["devices"][0]["port"].as<int>(),
             requested_port < 0 ? 80 : requested_port);
  }
}

TEST_CASE("BOOT dispositivos: puerto explícito roto se informa y se aísla") {
  MemStore store;
  store.data["devices"] = R"({"devices":[
    {"id":"malo","driver":"tasmota","host":"192.168.1.41","port":65536,"links":[]},
    {"id":"bueno","driver":"tasmota","host":"192.168.1.42","port":8080,"links":[]}
  ]})";
  Master master(&store, nullptr, nullptr);
  master.begin();

  const auto devices = parse(master.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(devices["devices"].size(), 1U);
  CHECK(devices["devices"][0]["id"] == "bueno");
  CHECK(!master.config_errors().empty());
  if (!master.config_errors().empty()) CHECK(master.config_errors().back().find("puerto") != std::string::npos);
}

namespace {

std::string named_controller_body(const std::string &name) {
  JsonDocument doc = parse(R"({"controllers":[{"id":"hr","variable":"rh",
    "source":{"op":"average","points":["clima1"]},"band":5,
    "targets":[{"phase":"vege","day":60,"night":60}],
    "outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})");
  doc["controllers"][0]["name"] = name;
  std::string body;
  serializeJson(doc, body);
  return body;
}

ApiResponse post_named_controller(Master &master, const std::string &name) {
  if (master.registry().find("clima1") == nullptr) {
    CHECK(master.registry().add_manual(DriverKind::ESPHOME, "192.0.2.25", "clima1"));
    CHECK(master.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/HR", "clima1/rh", ""}}));
  }
  return master.api("POST", "/cp/api/controllers", "", named_controller_body(name), at(10, 0), 0);
}

JsonDocument get_named_controllers(Master &master) {
  const auto response = master.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0);
  CHECK_EQ(response.status, 200);
  return parse(response.body);
}

}  // namespace

TEST_CASE("nombre-control: POST GET y reinicio conservan el nombre recortado") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(post_named_controller(master, "  Humedad del clima  ").status, 200);
  auto doc = get_named_controllers(master);
  CHECK_EQ(doc["controllers"][0]["name"].as<std::string>(), std::string("Humedad del clima"));
  CHECK_EQ(doc["controllers"][0]["id"].as<std::string>(), std::string("hr"));
  CHECK_EQ(parse(store.data["controllers"])["controllers"][0]["name"].as<std::string>(),
           std::string("Humedad del clima"));
  Master again(&store, nullptr, nullptr);
  again.begin();
  CHECK_EQ(get_named_controllers(again)["controllers"][0]["name"].as<std::string>(),
           std::string("Humedad del clima"));
}

TEST_CASE("nombre-control: archivo legado sin name carga y devuelve nombre vacio") {
  MemStore store;
  store.data["controllers"] = R"({"controllers":[{"id":"hr","variable":"rh",
    "source":{"op":"average","points":[]},"band":5,"outputs":[]}]})";
  Master master(&store, nullptr, nullptr);
  master.begin();
  auto doc = get_named_controllers(master);
  CHECK_EQ(doc["controllers"].size(), 1U);
  CHECK_EQ(doc["controllers"][0]["id"].as<std::string>(), std::string("hr"));
  CHECK(doc["controllers"][0]["name"].is<const char *>());
  CHECK_EQ(doc["controllers"][0]["name"].as<std::string>(), std::string(""));
}

TEST_CASE("nombre-control: 41 caracteres rechaza con 400 sin modificar lo guardado") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(post_named_controller(master, "Clima").status, 200);
  const auto saved = store.data["controllers"];
  const auto response = post_named_controller(master, std::string(41, 'x'));
  CHECK_EQ(response.status, 400);
  CHECK_EQ(parse(response.body)["error"].as<std::string>(),
           std::string("el nombre del controlador tiene que tener hasta 40 caracteres"));
  CHECK_EQ(store.data["controllers"], saved);
  CHECK_EQ(get_named_controllers(master)["controllers"][0]["name"].as<std::string>(), std::string("Clima"));
}

TEST_CASE("nombre-control: vacio y 40 caracteres UTF-8 se aceptan despues de trim") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  for (const auto &name : {std::string(""), std::string("   ")}) {
    CHECK_EQ(post_named_controller(master, name).status, 200);
    auto doc = get_named_controllers(master);
    CHECK(doc["controllers"][0]["name"].is<const char *>());
    CHECK_EQ(doc["controllers"][0]["name"].as<std::string>(), std::string(""));
  }
  std::string name;
  for (int i = 0; i < 40; ++i) name += "á";
  CHECK_EQ(post_named_controller(master, "  " + name + "  ").status, 200);
  CHECK_EQ(get_named_controllers(master)["controllers"][0]["name"].as<std::string>(), name);
  CHECK_EQ(post_named_controller(master, name + "á").status, 400);
}

TEST_CASE("nombre-control: alerta usa nombre y mantiene clave por id") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  CHECK_EQ(post_named_controller(master, "Humedad del clima").status, 200);
  master.tick(at(10, 0), 1000);
  master.tick(at(10, 1), 1000 + kDefaultControllerNoDataGraceMs);
  const auto &alerts = master.room().alerts().active();
  CHECK_EQ(alerts.count("sin-dato:hr"), 1U);
  if (alerts.count("sin-dato:hr"))
    CHECK_EQ(alerts.at("sin-dato:hr").text,
             std::string("Controlador Humedad del clima sin dato válido: apagó sus salidas"));
}

TEST_CASE("nombre-control: alerta sin nombre usa la variable, nunca el id") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  CHECK_EQ(post_named_controller(master, "").status, 200);
  master.tick(at(10, 0), 1000);
  master.tick(at(10, 1), 1000 + kDefaultControllerNoDataGraceMs);
  const auto &alerts = master.room().alerts().active();
  CHECK_EQ(alerts.count("sin-dato:hr"), 1U);
  if (alerts.count("sin-dato:hr"))
    CHECK_EQ(alerts.at("sin-dato:hr").text,
             std::string("Controlador Humedad sin dato válido: apagó sus salidas"));
}

TEST_CASE("nombre-control: causa visible incluye nombre sin cambiar reclamante ni prefijo") {
  JsonDocument doc = parse(named_controller_body("Humedad del clima"));
  RoomConfig cfg;
  std::string error;
  CHECK(read_controllers(doc.as<JsonObjectConst>(), cfg.controllers, error));
  if (cfg.controllers.empty()) return;
  cfg.controllers[0].source.points = {"clima1"};
  cfg.roles["deshumidificador"] = {"potencia1/deshumidificador"};
  cptest::FakeIo io;
  cptest::FakeLog log;
  Room room(&io, nullptr, &log);
  room.configure(cfg);
  room.on_sensor("clima1/rh", 90, 0);
  room.tick(at(10, 0), 1000);
  const auto resolution = room.arbiter().resolve("potencia1/deshumidificador");
  CHECK_EQ(resolution.claimant, std::string("controlador:hr"));
  CHECK_EQ(resolution.cause, std::string("controlador:hr (demand) Humedad del clima"));
  CHECK_EQ(io.sent.size(), 1U);
  if (!io.sent.empty()) CHECK_EQ(io.sent[0].cause, resolution.cause);
  bool logged = false;
  for (const auto &r : log.records) {
    if (r.kind == LogKind::ACTION && r.id == "potencia1/deshumidificador") {
      logged = true;
      CHECK_EQ(r.cause, std::string("controlador:hr (demand) Humedad del clima"));
    }
  }
  CHECK(logged);
}

TEST_CASE("dos salidas con el mismo rol: el controlador prende los dos deshumidificadores juntos") {
  JsonDocument doc = parse(named_controller_body("Humedad del clima"));
  RoomConfig cfg;
  std::string error;
  CHECK(read_controllers(doc.as<JsonObjectConst>(), cfg.controllers, error));
  if (cfg.controllers.empty()) return;
  cfg.controllers[0].source.points = {"clima1"};
  cfg.roles["deshumidificador"] = {"potencia1/salida6", "potencia1/salida9"};
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.configure(cfg);
  room.on_sensor("clima1/rh", 90, 0);
  room.tick(at(10, 0), 1000);
  std::set<std::string> prendidas;
  for (const auto &c : io.sent)
    if (c.on) prendidas.insert(c.output);
  CHECK((prendidas == std::set<std::string>{"potencia1/salida6", "potencia1/salida9"}));
  CHECK_EQ(room.arbiter().resolve("potencia1/salida9").claimant, std::string("controlador:hr"));
}

TEST_CASE("alta: lo descubierto queda nuevo y no recibe órdenes ni latido; se lee en sólo lectura") {
  DeviceRegistry reg;
  DeviceGateway gw(&reg);
  CHECK(reg.discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0));
  CHECK(!reg.discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 1000));  // ya estaba
  CHECK(reg.discovered(DriverKind::SHELLY, "192.168.1.30", "shellyplus1pm-abc", false, 0));
  Device *d = reg.find("cp-riego");
  CHECK(d != nullptr);
  if (d == nullptr)
    return;
  d->links = {{"switch/Bomba", "riego1/bomba", "bomba"}};  // aunque tenga links, sin confirmar no manda

  Command cmd;
  cmd.output = "riego1/bomba";
  cmd.on = true;
  HttpRequest req;
  CHECK(!gw.build_command(cmd, req));
  const auto new_due = gw.due(0);
  for (const auto &r : new_due) {
    CHECK(r.purpose == HttpRequest::Purpose::POLL);  // ni latido ni orden
    CHECK_EQ(r.method, std::string("GET"));
  }
  CHECK_EQ(new_due.size(), 1U);  // el Shelly nuevo se lee para mostrar sus entidades
  CHECK_EQ(gw.esphome_streams().size(), 1U);  // igual se escucha: así se ven sus entidades para el alta

  CHECK(reg.confirm("cp-riego", "riego1", "cuarto", "riego", {{"switch/Bomba", "riego1/bomba", "bomba"}}));
  CHECK(gw.build_command(cmd, req));
  CHECK_EQ(req.method, std::string("POST"));
  CHECK_EQ(req.path, std::string("/switch/Bomba/turn_on"));
  const auto due = gw.due(0);
  CHECK_EQ(due.size(), 1U);
  if (!due.empty()) {
    CHECK_EQ(due[0].path, std::string("/cp/hb"));
  }
}

TEST_CASE("alta manual M4: ids repetidos reciben sufijo numérico y la edición sólo acepta otro id único") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"driver":"tasmota","host":"192.168.1.70","id":"Clima"})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"driver":"tasmota","host":"192.168.1.71","id":"Clima"})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"driver":"tasmota","host":"192.168.1.72","id":"Clima"})", at(10, 0), 0).status,
           200);

  auto devices = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(devices["devices"].size(), 3U);
  CHECK(devices["devices"][0]["id"] == "clima");
  CHECK(devices["devices"][1]["id"] == "clima2");
  CHECK(devices["devices"][2]["id"] == "clima3");

  const ApiResponse duplicate = m.api("POST", "/cp/api/devices/confirm", "",
      R"({"id":"clima2","new_id":"clima","kind":"clima","links":[]})", at(10, 0), 0);
  CHECK_EQ(duplicate.status, 404);
  const ApiResponse renamed = m.api("POST", "/cp/api/devices/confirm", "",
      R"({"id":"clima2","new_id":"interior","kind":"clima","links":[]})", at(10, 0), 0);
  CHECK_EQ(renamed.status, 200);
  devices = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK(devices["devices"][1]["id"] == "interior");
  CHECK(devices["devices"][1]["host"] == "192.168.1.71");
}

TEST_CASE("alta: un nombre repetido de otro host se bloquea mientras el equipo responde; callado, cambia de IP") {
  DeviceRegistry reg;
  CHECK(reg.discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0));
  CHECK(!reg.discovered(DriverKind::ESPHOME, "192.168.1.99", "cp-riego", true, 179000));  // respondió hace 179 s: se bloquea
  Device *d = reg.find("cp-riego");
  CHECK(d != nullptr);
  if (d == nullptr)
    return;
  CHECK_EQ(d->host, std::string("192.168.1.20"));
  CHECK_EQ(reg.devices().size(), 1U);
  CHECK(!reg.discovered(DriverKind::ESPHOME, "192.168.1.99", "cp-riego", true, 180000));  // callado 180 s: era el mismo, cambió de IP
  CHECK_EQ(reg.find("cp-riego")->host, std::string("192.168.1.99"));
}

TEST_CASE("alta: un nombre repetido avisa una vez por host y no mueve al equipo que ya está") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.99", "cp-riego", true, 1000);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.99", "cp-riego", true, 2000);
  CHECK_EQ(m.registry().find("cp-riego")->host, std::string("192.168.1.20"));
  const auto &active = m.room().alerts().active();
  CHECK_EQ(active.size(), 1U);
  const auto found = active.find("nombre-repetido:192.168.1.99:cp-riego");
  CHECK(found != active.end());
  if (found != active.end())
    CHECK_EQ(found->second.text, std::string("Nombre repetido: cp-riego en 192.168.1.99, ya está en 192.168.1.20"));
  CHECK_EQ(m.room().alerts().history().size(), 1U);
}

TEST_CASE("alta manual: un nombre repetido ya anunciado por otro equipo se rechaza con el aviso") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  const ApiResponse rejected = m.api("POST", "/cp/api/devices/add", "",
      R"({"driver":"esphome","host":"192.168.1.99","id":"cp-riego"})", at(10, 0), 0);
  CHECK_EQ(rejected.status, 400);
  CHECK(rejected.body.find("Nombre repetido: cp-riego en 192.168.1.99, ya está en 192.168.1.20") != std::string::npos);
  CHECK_EQ(m.registry().devices().size(), 1U);
}

TEST_CASE("alta: el descubrimiento tiene límite de tasa y tope") {
  DeviceRegistry reg;
  int added = 0;
  for (int i = 0; i < 1000; i++)
    added += reg.discovered(DriverKind::ESPHOME, "10.0.0." + std::to_string(i), "n" + std::to_string(i), false, 0);
  CHECK_EQ(added, static_cast<int>(kMaxNewPerMinute));
  added = 0;
  for (uint32_t minute = 1; minute <= 20; minute++) {
    for (int i = 0; i < 100; i++)
      added += reg.discovered(DriverKind::ESPHOME, "10.1." + std::to_string(minute) + "." + std::to_string(i), "", false,
                             minute * 60000U);
  }
  CHECK_EQ(reg.devices().size(), kMaxDevices);
}

TEST_CASE("drivers: órdenes a ESPHome, Shelly y Tasmota con sus URLs") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.21", "potencia1");
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("potencia1", "", "cuarto", "potencia",
              {{"switch/Salida 1", "potencia1/deshumidificador", "deshumidificador"},
               {"light/Luces dim", "potencia1/dim", ""},
               {"climate/Aire", "potencia1/aire", ""}});
  reg.confirm("enchufe1", "", "cuarto", "extractor", {{"switch:0", "enchufe1/extractor", "extractor"}});
  reg.confirm("tasmota1", "", "cuarto", "humidificador", {{"POWER2", "tasmota1/humi", "humidificador"}});
  DeviceGateway gw(&reg);
  HttpRequest r;

  Command sw;
  sw.output = "potencia1/deshumidificador";
  sw.on = false;
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.path, std::string("/switch/Salida%201/turn_off"));

  Command dim;
  dim.output = "potencia1/dim";
  dim.kind = CommandKind::DIM;
  dim.level_pct = 40.0f;
  dim.ramp_ms = 15U * 60U * 1000U;
  CHECK(gw.build_command(dim, r));
  CHECK_EQ(r.path, std::string("/light/Luces%20dim/turn_on?brightness=102&transition=900"));
  dim.level_pct = 0.0f;
  CHECK(gw.build_command(dim, r));
  CHECK_EQ(r.path, std::string("/light/Luces%20dim/turn_off?transition=900"));

  Command ir;
  ir.output = "potencia1/aire";
  ir.kind = CommandKind::IR;
  ir.ir_mode = "cool";
  ir.ir_temp_c = 24.0f;
  CHECK(gw.build_command(ir, r));
  CHECK_EQ(r.path, std::string("/climate/Aire/set?mode=COOL&target_temperature=24"));

  sw.output = "enchufe1/extractor";
  sw.on = true;
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.method, std::string("GET"));
  CHECK_EQ(r.path, std::string("/rpc/Switch.Set?id=0&on=true"));

  sw.output = "tasmota1/humi";
  CHECK(gw.build_command(sw, r));
  CHECK_EQ(r.path, std::string("/cm?cmnd=PulseTime2"));
  HttpRequest next;
  CHECK(gw.continue_tasmota_pulse(r, R"({"PulseTime2":{"Set":0,"Remaining":0}})", next));
  CHECK_EQ(next.path, std::string("/cm?cmnd=Power2%20On"));

  sw.output = "no-existe/x";
  CHECK(!gw.build_command(sw, r));
}

TEST_CASE("drivers: un canal Shelly con sufijo no decimal no genera una orden") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  CHECK(reg.confirm("enchufe1", "", "cuarto", "extractor", {{"switch:1x", "enchufe1/extractor", ""}}));
  DeviceGateway gw(&reg);
  Command sw;
  sw.output = "enchufe1/extractor";
  sw.kind = CommandKind::SWITCH;
  sw.on = true;
  HttpRequest request;
  CHECK(!gw.build_command(sw, request));
}

TEST_CASE("drivers: estados que llegan de ESPHome, Shelly y Tasmota entran al cuarto") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  DeviceRegistry reg;
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.22", "clima1");
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("clima1", "", "cuarto", "clima",
              {{"sensor/Temperatura", "clima1/temp", ""}, {"sensor/Humedad", "clima1/rh", ""}});
  reg.confirm("enchufe1", "", "cuarto", "extractor",
              {{"switch:0", "enchufe1/extractor", "extractor"}, {"switch:0/energy", "enchufe1/energia", ""}});
  reg.confirm("tasmota1", "", "cuarto", "clima2", {{"SHT3X.Temperature", "tasmota1/temp", ""}});
  DeviceGateway gw(&reg);
  const WallTime w = at(12, 0);

  gw.on_esphome_event("clima1", state_event(R"({"id":"sensor/Temperatura","state":"24.5 °C","value":24.5})"), room, w,
                      1000);
  gw.on_esphome_event("clima1", state_event(R"({"id":"sensor/Presion","state":"1013 hPa","value":1013})"), room, w, 1000);
  gw.on_shelly_status("enchufe1", R"({"id":0,"output":true,"apower":30.5,"aenergy":{"total":11.679}})", room, w, 1000);
  gw.on_tasmota_status("tasmota1", R"({"StatusSNS":{"SHT3X":{"Temperature":77.0,"Humidity":50.0},"TempUnit":"F"}})",
                       room, w, 1000);

  float v = 0.0f;
  CHECK(room.signals().get("clima1/temp", 1000, v));
  CHECK_NEAR(v, 24.5, 1e-4);
  CHECK(room.signals().get("enchufe1/energia", 1000, v));
  CHECK_NEAR(v, 11.679, 1e-3);
  CHECK(room.signals().get("tasmota1/temp", 1000, v));
  CHECK_NEAR(v, 25.0, 1e-3);  // 77 °F
  // La entidad sin atar se ve para el alta, pero no entra al cuarto.
  const Device *clima = reg.find("clima1");
  bool seen = false;
  for (const auto &e : clima->seen_entities)
    seen = seen || e == "sensor/Presion";
  CHECK(seen);
}

TEST_CASE("drivers: latido cada 30 s y sondeo cada 10 s tolerando la vuelta de millis (T22)") {
  DeviceRegistry reg;
  reg.discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("cp-riego", "", "cuarto", "riego", {});
  reg.confirm("tasmota1", "", "cuarto", "x", {{"POWER1", "tasmota1/r1", ""}});
  DeviceGateway gw(&reg);
  const uint32_t start = 0xFFFFFFFFU - 25000U;
  int heartbeats = 0;
  int polls = 0;
  for (uint32_t s = 0; s <= 60; s++) {
    for (const auto &r : gw.due(start + s * 1000U)) {
      heartbeats += r.purpose == HttpRequest::Purpose::HEARTBEAT;
      polls += r.purpose == HttpRequest::Purpose::POLL;
      if (r.purpose == HttpRequest::Purpose::POLL)
        gw.poll_done(r.device, true);  // el Tasmota contesta
    }
  }
  CHECK_EQ(heartbeats, 3);  // 0, 30 y 60 s
  CHECK_EQ(polls, 7 * 2);   // Status 10 y 11 cada 10 s: 0..60
}

TEST_CASE("config: reglas, controladores, fases y dispositivos van y vuelven por JSON") {
  const std::string rules_json = R"({"rules":[{"id":"pre-luz","name":"Riego antes de la luz","enabled":true,
    "when":{"kind":"light","light":"on","offset_min":-60},
    "if":[{"kind":"phase","phase":"flora"},{"kind":"between","from":"22:00","to":"06:00"}],
    "do":[{"kind":"switch","output":"potencia1/extractor","minutes":5,"on":true},{"kind":"notify","text":"regando"}]}]})";
  JsonDocument doc;
  CHECK(!deserializeJson(doc, rules_json));
  std::vector<Rule> rules;
  std::string error;
  CHECK(read_rules(doc.as<JsonObjectConst>(), rules, error));
  CHECK_EQ(rules.size(), 1U);
  CHECK(rules[0].trigger.kind == TriggerKind::LIGHT);
  CHECK_EQ(rules[0].trigger.offset_min, -60);
  CHECK_EQ(rules[0].conditions[1].from_min, 22 * 60);
  CHECK_EQ(rules[0].actions[0].duration_ms, 5U * 60U * 1000U);

  JsonDocument out;
  write_rules(out.to<JsonObject>(), rules);
  std::vector<Rule> again;
  CHECK(read_rules(out.as<JsonObjectConst>(), again, error));
  CHECK_EQ(again.size(), 1U);
  CHECK(same_trigger(again[0].trigger, rules[0].trigger));
  CHECK_EQ(again[0].actions[1].text, std::string("regando"));

  // Un campo imposible rechaza la sección con un mensaje en español.
  JsonDocument bad;
  deserializeJson(bad, R"({"rules":[{"id":"r","when":{"kind":"time","at":"25:00"},"do":[{"kind":"notify","text":"x"}]}]})");
  CHECK(!read_rules(bad.as<JsonObjectConst>(), rules, error));
  CHECK(error.find("HH:MM") != std::string::npos);
  deserializeJson(bad, R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":[]},"band":"ancha","outputs":[]}]})");
  std::vector<ControllerConfig> ctrls;
  CHECK(!read_controllers(bad.as<JsonObjectConst>(), ctrls, error));
  CHECK(error.find("banda") != std::string::npos);

  PhaseTable phases;
  JsonDocument ph;
  write_phases(ph.to<JsonObject>(), phases);
  PhaseTable back;
  CHECK(read_phases(ph.as<JsonObjectConst>(), back, error));
  CHECK_EQ(back.phases().size(), 3U);
  CHECK_EQ(back.find("flora")->light_minutes, 12 * 60);

  std::vector<Device> devices(1);
  devices[0].id = "riego1";
  devices[0].host = "192.168.1.20";
  devices[0].status = DeviceStatus::CONFIRMED;
  devices[0].password = "secreto";
  devices[0].links = {{"switch/Bomba", "riego1/bomba", "bomba"}};
  JsonDocument dv;
  write_devices(dv.to<JsonObject>(), devices, true);
  std::vector<Device> dback;
  CHECK(read_devices(dv.as<JsonObjectConst>(), dback, error));
  CHECK_EQ(dback[0].links[0].role, std::string("bomba"));
  CHECK_EQ(dback[0].password, std::string("secreto"));
  JsonDocument public_view;
  write_devices(public_view.to<JsonObject>(), devices, false);
  std::string text;
  serializeJson(public_view, text);
  CHECK(text.find("secreto") == std::string::npos);  // la API no expone contraseñas
}

TEST_CASE("ciclo: el historial guarda 32 pasadas; la 33 descarta la más vieja") {
  PhaseTable table;
  for (int i = 1; i <= 33; i++)
    table.add_cycle_entry(CycleEntry{"p" + std::to_string(i), ""});
  CHECK_EQ(table.cycle().size(), kMaxCycleEntries);
  CHECK_EQ(table.cycle().front().phase, std::string("p2"));
  CHECK_EQ(table.cycle().back().phase, std::string("p33"));
}

TEST_CASE("ciclo: al cargar sin historial siembra la pasada de la activa si tiene fecha") {
  PhaseTable src;
  Phase flora = *src.find("flora");
  flora.started_on = "2026-09-01";
  CHECK(src.upsert(flora));
  CHECK(src.activate("flora"));
  JsonDocument doc;
  write_phases(doc.to<JsonObject>(), src);
  doc.as<JsonObject>().remove("cycle");
  std::string error;
  PhaseTable back;
  CHECK(read_phases(doc.as<JsonObjectConst>(), back, error));
  CHECK_EQ(back.cycle().size(), 1U);
  CHECK_EQ(back.cycle()[0].phase, std::string("flora"));
  CHECK_EQ(back.cycle()[0].started_on, std::string("2026-09-01"));

  // Activa sin fecha: no hay pasada que sembrar.
  PhaseTable undated;
  JsonDocument undated_doc;
  write_phases(undated_doc.to<JsonObject>(), undated);
  undated_doc.as<JsonObject>().remove("cycle");
  PhaseTable none;
  CHECK(read_phases(undated_doc.as<JsonObjectConst>(), none, error));
  CHECK(none.cycle().empty());
}

TEST_CASE("ciclo: el respaldo va y vuelve con sus pasadas y las fechas desconocidas") {
  PhaseTable src;
  src.add_cycle_entry(CycleEntry{"vege", ""});
  src.add_cycle_entry(CycleEntry{"flora", "2026-09-01"});
  JsonDocument doc;
  write_phases(doc.to<JsonObject>(), src);
  CHECK(doc["cycle"][0]["started_on"].isNull());
  CHECK_EQ(doc["cycle"][1]["started_on"].as<std::string>(), std::string("2026-09-01"));
  std::string error;
  PhaseTable back;
  CHECK(read_phases(doc.as<JsonObjectConst>(), back, error));
  CHECK_EQ(back.cycle().size(), 2U);
  CHECK_EQ(back.cycle()[0].phase, std::string("vege"));
  CHECK(back.cycle()[0].started_on.empty());
  CHECK_EQ(back.cycle()[1].started_on, std::string("2026-09-01"));

  // Un body sin cycle conserva el historial de la tabla.
  doc.as<JsonObject>().remove("cycle");
  PhaseTable kept = src;
  CHECK(read_phases(doc.as<JsonObjectConst>(), kept, error));
  CHECK_EQ(kept.cycle().size(), 2U);
}

TEST_CASE("ciclo: /state da inicio, día y semana, y días por pasada") {
  auto day_of = [](const char *date) { int32_t d = 0; parse_phase_date(date, d); return d; };
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-09-01"});
  m.room().phases().add_cycle_entry(CycleEntry{"flora", "2026-09-15"});
  m.room().phases().add_cycle_entry(CycleEntry{"secado", "2026-10-01"});
  auto state = parse(m.api("GET", "/cp/api/state", "", "", at(12, 0, 0, day_of("2026-10-05")), 0).body);
  CHECK_EQ(state["cycle"]["started_on"].as<std::string>(), std::string("2026-09-01"));
  CHECK_EQ(state["cycle"]["day"].as<int>(), 35);
  CHECK_EQ(state["cycle"]["week"].as<int>(), 5);
  CHECK_EQ(state["cycle"]["entries"][0]["days"].as<int>(), 14);
  CHECK_EQ(state["cycle"]["entries"][1]["days"].as<int>(), 16);
  CHECK_EQ(state["cycle"]["entries"][2]["days"].as<int>(), 5);

  // Sin reloj: day y week quedan null; las pasadas se cuentan por fecha, y la última no.
  auto blind = parse(m.api("GET", "/cp/api/state", "", "", cptest::no_time(), 0).body);
  CHECK(blind["cycle"]["day"].isNull());
  CHECK(blind["cycle"]["week"].isNull());
  CHECK_EQ(blind["cycle"]["entries"][0]["days"].as<int>(), 14);
  CHECK(blind["cycle"]["entries"][2]["days"].isNull());

  // Pasadas sin fecha: days queda null en la que no sabe cuándo termina, y en la última.
  MemStore other;
  Master undated(&other, nullptr, nullptr);
  undated.begin();
  undated.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-09-01"});
  undated.room().phases().add_cycle_entry(CycleEntry{"flora", ""});
  auto partial = parse(undated.api("GET", "/cp/api/state", "", "", at(12, 0, 0, day_of("2026-10-05")), 0).body);
  CHECK_EQ(partial["cycle"]["day"].as<int>(), 35);
  CHECK(partial["cycle"]["entries"][0]["days"].isNull());
  CHECK(partial["cycle"]["entries"][1]["days"].isNull());
}

static int32_t ciclo_day(const char *date) {
  int32_t day = 0;
  parse_phase_date(date, day);
  return day;
}

TEST_CASE("ciclo: activar una fase suma su pasada; activar la ya activa no suma") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  CHECK_EQ(m.room().phases().cycle().back().phase, std::string("flora"));
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-01"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora"})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  // Reactivar la activa sin fecha la re-fecha a hoy; secado también es hoy, así que esa pasada de 0 días se reemplaza.
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"secado"})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  CHECK_EQ(m.room().phases().cycle().back().phase, std::string("secado"));
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-08"));
}

TEST_CASE("ciclo: dos cambios de fase el mismo día no dejan una pasada de 0 días") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"secado"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"vege"})", wall, 0).status, 200);
  const auto &entries = m.room().phases().cycle();
  CHECK_EQ(entries.size(), 2U);
  if (entries.size() == 2U) {
    CHECK_EQ(entries[0].phase, std::string("flora"));
    CHECK_EQ(entries[0].started_on, std::string("2026-10-01"));
    CHECK_EQ(entries[1].phase, std::string("vege"));
    CHECK_EQ(entries[1].started_on, std::string("2026-10-08"));
  }
  // Ida y vuelta a la misma fase el mismo día: flora sigue desde su pasada, sin una entrada repetida.
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora"})", wall, 0).status, 200);
  CHECK_EQ(entries.size(), 1U);
  if (entries.size() == 1U) CHECK_EQ(entries[0].started_on, std::string("2026-10-01"));
}

TEST_CASE("fases: POST /cp/api/phases ignora active y scheduled del cuerpo") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10","at":"06:00"})", wall, 0).status, 200);
  JsonDocument doc;
  const ApiResponse current = m.api("GET", "/cp/api/phases", "", "", wall, 0);
  CHECK_EQ(current.status, 200);
  CHECK(!deserializeJson(doc, current.body));
  doc["active"] = "flora";
  doc["scheduled"]["name"] = "flora";
  doc["scheduled"]["on"] = "2026-10-09";
  std::string body;
  serializeJson(doc, body);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", body, wall, 0).status, 200);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  CHECK_EQ(m.room().phases().scheduled_name(), std::string("secado"));
  CHECK_EQ(m.room().phases().scheduled_on(), std::string("2026-10-10"));
  CHECK_EQ(m.room().phases().scheduled_at(), std::string("06:00"));
  doc["active"] = "ghost";
  body.clear();
  serializeJson(doc, body);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", body, wall, 0).status, 200);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  doc["scheduled"] = nullptr;
  body.clear();
  serializeJson(doc, body);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", body, wall, 0).status, 200);
  CHECK_EQ(m.room().phases().scheduled_name(), std::string("secado"));
}

TEST_CASE("ciclo: activar con new_cycle reinicia el historial con esa sola pasada") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"secado","started_on":"2026-10-05","new_cycle":true})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  CHECK_EQ(m.room().phases().cycle().back().phase, std::string("secado"));
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-05"));
}

TEST_CASE("ciclo: sin hora válida, new_cycle y POST /cp/api/cycle new dan 409 y no mutan") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","new_cycle":true})", cptest::no_time(), 0).status, 409);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", cptest::no_time(), 0).status, 409);
  CHECK(m.room().phases().cycle().empty());
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
}

TEST_CASE("ciclo: POST /cp/api/cycle new reinicia con hoy o con la fecha pedida; la futura da 400") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-08"));
  CHECK_EQ(m.room().phases().active().started_on, std::string("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true,"started_on":"2026-10-03"})", wall, 0).status, 200);
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-03"));
  CHECK_EQ(m.room().phases().active().started_on, std::string("2026-10-03"));
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true,"started_on":"2026-10-09"})", wall, 0).status, 400);
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-03"));
}

TEST_CASE("ciclo: POST /cp/api/cycle entries reemplaza el historial, admite fase borrada y sincroniza la activa") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"entries":[{"phase":"vege","started_on":"2026-09-01"},{"phase":"borrada","started_on":"2026-09-20"},{"phase":"flora","started_on":"2026-10-02"}]})", wall, 0).status, 200);
  const auto &cycle = m.room().phases().cycle();
  CHECK_EQ(cycle.size(), 3U);
  CHECK_EQ(cycle[1].phase, std::string("borrada"));
  CHECK_EQ(cycle.back().phase, std::string("flora"));
  CHECK_EQ(cycle.back().started_on, std::string("2026-10-02"));
  CHECK_EQ(m.room().phases().active().started_on, std::string("2026-10-02"));
}

TEST_CASE("ciclo: POST /cp/api/cycle entries rechaza lo inválido con 400 y no muta") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  std::string many = R"({"entries":[)";
  for (int i = 0; i < 33; i++) many += i ? R"(,{"phase":"flora","started_on":"2026-10-01"})" : R"({"phase":"flora","started_on":"2026-10-01"})";
  many += "]}";
  const std::vector<std::string> bad = {
      R"({"entries":[{"phase":"flora","started_on":"2026-10-09"}]})",                                          // fecha futura
      R"({"entries":[{"phase":"vege","started_on":"2026-10-05"},{"phase":"flora","started_on":"2026-10-02"}]})",  // desordenada
      R"({"entries":[{"phase":"flora","started_on":"2026-10-01"},{"phase":"vege","started_on":"2026-10-02"}]})",  // última no activa
      R"({"entries":[]})",                                                                                       // vacío
      many,                                                                                                      // 33 pasadas
      R"({"entries":[{"phase":"","started_on":"2026-10-01"}]})",                                                 // nombre vacío
      R"({"entries":[{"phase":"flora","started_on":"2026-13-01"}]})",                                            // fecha inválida
      R"({"entries":[{"phase":"flora"}]})",                                                                      // sin fecha
      R"({})"};                                                                                                  // sin new ni entries
  for (const std::string &body : bad)
    CHECK_EQ(m.api("POST", "/cp/api/cycle", "", body, wall, 0).status, 400);
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  CHECK_EQ(m.room().phases().cycle().back().phase, std::string("flora"));
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-01"));
  CHECK_EQ(m.room().phases().active().started_on, std::string("2026-10-01"));
}

TEST_CASE("ciclo: la transición programada suma una pasada y no reinicia el ciclo") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.room().phases().set_automatic(true);
  m.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-10-01"});
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10"})", at(10, 0, 0, ciclo_day("2026-10-08")), 0).status, 200);
  m.tick(at(10, 0, 0, ciclo_day("2026-10-09")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
  m.tick(at(10, 0, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("secado"));
  CHECK_EQ(m.room().phases().cycle().size(), 2U);
  CHECK_EQ(m.room().phases().cycle().back().phase, std::string("secado"));
  CHECK_EQ(m.room().phases().cycle().back().started_on, std::string("2026-10-10"));
}

TEST_CASE("ciclo: la transición programada con hora cambia a esa hora, no a medianoche") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.room().phases().set_automatic(true);
  m.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-10-01"});
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10","at":"06:00"})", at(10, 0, 0, ciclo_day("2026-10-08")), 0).status, 200);
  m.tick(at(0, 0, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  m.tick(at(5, 59, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  m.tick(at(6, 0, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("secado"));
  CHECK_EQ(m.room().phases().cycle().size(), 2U);
}

TEST_CASE("ciclo: la transición programada sin hora arranca a la hora de encendido de la fase nueva") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.room().phases().set_automatic(true);
  m.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-10-01"});
  Phase secado = *m.room().phases().find("secado");
  secado.lights_on_minute = 7 * 60 + 30;
  CHECK(m.room().phases().upsert(secado));
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10"})", at(10, 0, 0, ciclo_day("2026-10-08")), 0).status, 200);
  m.tick(at(7, 29, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("vege"));
  m.tick(at(7, 30, 0, ciclo_day("2026-10-10")), 0);
  CHECK_EQ(m.room().phases().active().name, std::string("secado"));
}

TEST_CASE("ciclo: la programación con hora rechaza la hora ya pasada o mal escrita y guarda la válida") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime now = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-08","at":"09:59"})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-08","at":"10:00"})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-09","at":"6:00"})", now, 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-09","at":"24:00"})", now, 0).status, 400);
  CHECK(m.room().phases().scheduled_name().empty());
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-08","at":"11:00"})", now, 0).status, 200);
  CHECK_EQ(m.room().phases().scheduled_on(), std::string("2026-10-08"));
}

TEST_CASE("ciclo: la hora programada va y vuelve con el respaldo; sin hora no escribe la clave") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.room().phases().add_cycle_entry(CycleEntry{"vege", "2026-10-01"});
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10","at":"06:00"})", at(10, 0, 0, ciclo_day("2026-10-08")), 0).status, 200);
  JsonDocument doc;
  write_phases(doc.to<JsonObject>(), m.room().phases());
  CHECK_EQ(doc["scheduled"]["at"].as<std::string>(), std::string("06:00"));
  std::string error;
  PhaseTable back;
  CHECK(read_phases(doc.as<JsonObjectConst>(), back, error));
  JsonDocument again;
  write_phases(again.to<JsonObject>(), back);
  CHECK_EQ(again["scheduled"]["at"].as<std::string>(), std::string("06:00"));
  CHECK_EQ(again["scheduled"]["on"].as<std::string>(), std::string("2026-10-10"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-10"})", at(10, 0, 0, ciclo_day("2026-10-08")), 0).status, 200);
  JsonDocument sin_hora;
  write_phases(sin_hora.to<JsonObject>(), m.room().phases());
  CHECK(sin_hora["scheduled"]["at"].isNull());
}

TEST_CASE("ciclo: la hora de transición es HH:MM estricta y sin hora usa el encendido de la fase nueva") {
  int32_t minute = -1;
  CHECK(parse_phase_time("06:00", minute));
  CHECK_EQ(minute, 360);
  CHECK(parse_phase_time("23:59", minute));
  CHECK_EQ(minute, 1439);
  minute = -1;
  CHECK(!parse_phase_time("6:00", minute));
  CHECK(!parse_phase_time("24:00", minute));
  CHECK(!parse_phase_time("12:60", minute));
  CHECK(!parse_phase_time("06:0a", minute));
  CHECK(!parse_phase_time("", minute));
  CHECK_EQ(minute, -1);
  CHECK_EQ(scheduled_minute("", 450), 450);
  CHECK_EQ(scheduled_minute("07:15", 450), 435);
}

// Registro de notas por día, como el SD: lo que se appendea vuelve por read_day en su línea CSV.
struct NoteLog : cp::DataLog {
  std::vector<cp::LogRecord> records;
  void append(const cp::LogRecord &record) override { this->records.push_back(record); }
  bool read_day(int32_t day, const ReadCallback &callback) override {
    for (const auto &r : this->records)
      if (r.day == day) callback(cp::csv_line(r, "cuarto"));
    return true;
  }
};

// Hora local de Argentina (UTC-3) con epoch real: la línea CSV del registro guarda la zona, y el epoch de
// at() (arbitrario) la dejaría fuera de rango.
static WallTime arg_at(int32_t hh, int32_t day) {
  WallTime w = at(hh, 0, 0, day);
  w.epoch_s = static_cast<int64_t>(day) * 86400 + hh * 3600 + 3 * 3600;
  return w;
}

TEST_CASE("ciclo: Ciclo nuevo archiva el ciclo cerrado como ciclo-1 con sus pasadas y su rango") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"secado","started_on":"2026-10-05"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", wall, 0).status, 200);
  CHECK_EQ(store.data.count("ciclo-1"), 1U);
  auto list = parse(m.api("GET", "/cp/api/cycle/archive", "", "", wall, 0).body);
  CHECK_EQ(list["ciclos"].size(), 1U);
  CHECK_EQ(list["ciclos"][0]["n"].as<int>(), 1);
  CHECK_EQ(list["ciclos"][0]["inicio"].as<std::string>(), std::string("2026-10-01"));
  CHECK_EQ(list["ciclos"][0]["fin"].as<std::string>(), std::string("2026-10-08"));
  CHECK_EQ(list["ciclos"][0]["dias"].as<int>(), 7);
  auto one = parse(m.api("GET", "/cp/api/cycle/archive", "n=1", "", wall, 0).body);
  CHECK_EQ(one["pasadas"].size(), 2U);
  CHECK_EQ(one["pasadas"][0]["fase"].as<std::string>(), std::string("flora"));
  CHECK_EQ(one["pasadas"][0]["hasta"].as<std::string>(), std::string("2026-10-05"));
  CHECK_EQ(one["pasadas"][0]["dias"].as<int>(), 4);
  CHECK_EQ(one["pasadas"][1]["fase"].as<std::string>(), std::string("secado"));
  CHECK_EQ(one["pasadas"][1]["hasta"].as<std::string>(), std::string("2026-10-08"));
  CHECK_EQ(one["pasadas"][1]["dias"].as<int>(), 3);
  CHECK_EQ(m.api("GET", "/cp/api/cycle/archive", "n=2", "", wall, 0).status, 404);
  CHECK_EQ(m.api("GET", "/cp/api/cycle/archive", "n=0", "", wall, 0).status, 400);
  // El historial vivo sigue con la sola pasada del ciclo nuevo.
  CHECK_EQ(m.room().phases().cycle().size(), 1U);
}

TEST_CASE("ciclo: sin pasadas no archiva, y dos Ciclo nuevo el mismo día no guardan un ciclo vacío") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK(m.room().phases().cycle().empty());
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", wall, 0).status, 200);
  CHECK_EQ(store.data.count("ciclo-1"), 0U);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", wall, 0).status, 200);
  CHECK_EQ(store.data.count("ciclo-1"), 0U);
  CHECK_EQ(store.data.count("ciclo-2"), 0U);
  CHECK_EQ(parse(m.api("GET", "/cp/api/cycle/archive", "", "", wall, 0).body)["ciclos"].size(), 0U);
}

TEST_CASE("ciclo: terminar archiva y persiste vacio manual sin agenda ni reactivacion al reiniciar") {
  MemStore store; Master m(&store, nullptr, nullptr); m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  m.on_discovered(DriverKind::ESPHOME, "10.0.0.1", "dimmer", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"dimmer","links":[{"entity":"light/Luz","key":"dimmer/luz","role":"luz","dimmable":true}]})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases", "", R"({"patch":true,"automatic":true,"gradient":true,"phases":[{"name":"flora","duration_days":10,"next":"secado","light_pct":65}]})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/phases/schedule", "", R"({"name":"secado","on":"2026-10-09"})", wall, 0).status, 200);
  const Phase before = m.room().phases().active();
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"end":true})", wall, 0).status, 200);
  CHECK_EQ(store.data.count("ciclo-1"), 1U);
  auto archived = parse(store.data["ciclo-1"]);
  CHECK_EQ(archived["inicio"].as<std::string>(), "2026-10-01");
  CHECK_EQ(archived["fin"].as<std::string>(), "2026-10-08");
  CHECK_EQ(archived["dias"].as<int>(), 7);
  CHECK_EQ(archived["pasadas"][0]["fase"].as<std::string>(), "flora");
  CHECK(m.room().phases().cycle().empty());
  CHECK(m.room().phases().active().started_on.empty());
  CHECK(!m.room().phases().automatic());
  CHECK(m.room().phases().gradient());
  CHECK(m.room().phases().scheduled_name().empty());
  Master reboot(&store, nullptr, nullptr); reboot.begin();
  CHECK(reboot.room().phases().cycle().empty());
  CHECK(reboot.room().phases().active().started_on.empty());
  CHECK(!reboot.room().phases().automatic());
  CHECK(reboot.room().phases().gradient());
  CHECK(reboot.room().phases().scheduled_name().empty());
  const Phase &after = reboot.room().phases().active();
  CHECK_EQ(after.name, before.name); CHECK_EQ(after.light_pct, before.light_pct);
  CHECK_EQ(after.light_minutes, before.light_minutes); CHECK_EQ(after.lights_on_minute, before.lights_on_minute);
  CHECK_EQ(after.duration_days, before.duration_days); CHECK_EQ(after.next, before.next);
  CHECK_NEAR(after.day.temp_c, before.day.temp_c, 0.001); CHECK_NEAR(after.night.temp_c, before.night.temp_c, 0.001);
  const WallTime later = at(10, 0, 0, ciclo_day("2026-11-08"));
  reboot.tick(later, 1000);
  CHECK_EQ(reboot.room().phases().active().name, "flora"); CHECK(reboot.room().phases().cycle().empty());
  CHECK_EQ(reboot.api("POST", "/cp/api/phases", "", R"({"automatic":true})", later, 1000).status, 200);
  reboot.tick(later, 2000);
  CHECK_EQ(reboot.room().phases().active().name, "flora"); CHECK(reboot.room().phases().cycle().empty());
}

TEST_CASE("ciclo: terminar sin reloj rechaza atomico y sin ciclo no inventa archivo") {
  MemStore store; Master m(&store, nullptr, nullptr); m.begin();
  const WallTime wall = at(10, 0, 0, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", wall, 0).status, 200);
  const auto before = m.api("GET", "/cp/api/phases", "", "", wall, 0).body;
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"end":true})", cptest::no_time(), 0).status, 409);
  CHECK_EQ(m.api("GET", "/cp/api/phases", "", "", wall, 0).body, before);
  CHECK_EQ(store.data.count("ciclo-1"), 0U);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"end":true,"new":true})", wall, 0).status, 400);
  CHECK_EQ(m.api("GET", "/cp/api/phases", "", "", wall, 0).body, before);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"end":true})", wall, 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"end":true})", wall, 0).status, 200);
  CHECK_EQ(store.data.count("ciclo-2"), 0U);
  MemStore empty; Master no_cycle(&empty, nullptr, nullptr); no_cycle.begin();
  CHECK_EQ(no_cycle.api("POST", "/cp/api/cycle", "", R"({"end":true})", wall, 0).status, 200);
  CHECK(no_cycle.room().phases().cycle().empty()); CHECK(no_cycle.room().phases().active().started_on.empty());
  CHECK_EQ(empty.data.count("ciclo-1"), 0U);
}

TEST_CASE("ciclo: el archivo guarda las notas del rango y deja fuera las de antes del inicio") {
  MemStore store;
  NoteLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/phases/activate", "", R"({"name":"flora","started_on":"2026-10-01"})", at(10, 0, 0, ciclo_day("2026-10-01")), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/note", "", R"({"text":"antes del ciclo","actor":"usuario"})", arg_at(10, ciclo_day("2026-09-20")), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/note", "", R"({"text":"riego ok","actor":"usuario"})", arg_at(10, ciclo_day("2026-10-03")), 0).status, 200);
  const WallTime close = arg_at(10, ciclo_day("2026-10-08"));
  CHECK_EQ(m.api("POST", "/cp/api/cycle", "", R"({"new":true})", close, 0).status, 200);
  auto one = parse(m.api("GET", "/cp/api/cycle/archive", "n=1", "", close, 0).body);
  CHECK_EQ(one["notas"].size(), 1U);
  CHECK_EQ(one["notas"][0]["texto"].as<std::string>(), std::string("riego ok"));
  CHECK_EQ(one["notas"][0]["fecha"].as<std::string>(), std::string("2026-10-03"));
}

TEST_CASE("co2: pulse_s por encima de 600 s se rechaza al leer; 60 y 600 s entran") {
  // Techo del «CO2 pulso máximo» del nodo (1-600 s).
  JsonDocument doc;
  std::vector<ControllerConfig> list;
  std::string error;
  deserializeJson(doc, R"({"controllers":[{"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":1200,"night":1200}],"band":100,"outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":700,"wait_s":60}]})");
  CHECK(!read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK(error.find("600") != std::string::npos);
  CHECK(list.empty());

  deserializeJson(doc, R"({"controllers":[{"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":1200,"night":1200}],"band":100,"outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":600,"wait_s":60}]})");
  CHECK(read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK_EQ(list.size(), 1U);
  CHECK_EQ(list[0].pulse_ms, 600000U);

  deserializeJson(doc, R"({"controllers":[{"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":1200,"night":1200}],"band":100,"outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":60,"wait_s":60}]})");
  CHECK(read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK_EQ(list[0].pulse_ms, 60000U);
}

TEST_CASE("controller wait_s conversion preserves uint32 range") {
  JsonDocument doc;
  std::vector<ControllerConfig> list;
  std::string error;
  deserializeJson(doc, R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}],"wait_s":3000000}]})");
  CHECK(read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK_EQ(list.size(), 1U);
  if (list.size() == 1) CHECK_EQ(list[0].wait_ms, 3000000000U);

  deserializeJson(doc, R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}],"wait_s":4300000}]})");
  list.clear();
  error.clear();
  CHECK(!read_controllers(doc.as<JsonObjectConst>(), list, error));
  CHECK(error.find("espera") != std::string::npos);
  CHECK(list.empty());
}

TEST_CASE("datos: línea CSV con causa, escape y archivo por día") {
  LogRecord r;
  r.time_valid = true;
  r.day = 20709;  // 2026-09-13
  r.sec_of_day = 5 * 3600 + 1;
  r.epoch_s = static_cast<int64_t>(r.day) * 86400 + r.sec_of_day + 10800;
  r.kind = LogKind::ACTION;
  r.id = "riego1/bomba";
  r.value = "on";
  r.cause = "riego:zona1 regla:pre-luz";
  CHECK_EQ(csv_line(r, "cuarto"), std::string("2026-09-13T05:00:01-03:00,cuarto,action,riego1/bomba,on,riego:zona1 regla:pre-luz,,,"));
  r.cause = "texto, con \"comillas\"";
  CHECK_EQ(csv_line(r, "cuarto"),
           std::string("2026-09-13T05:00:01-03:00,cuarto,action,riego1/bomba,on,\"texto, con \"\"comillas\"\"\",,,"));
  r.time_valid = false;
  CHECK(csv_line(r, "cuarto").compare(0, 8, ",cuarto,") == 0);
  CHECK_EQ(daily_file_name(20709), std::string("/sd/cp/2026-09-13.csv"));
  CHECK_EQ(civil_from_days(0).year, 1970);
}

TEST_CASE("master: master recién flasheado arranca de fábrica y responde el estado") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  m.tick(cptest::no_time(), 1000);
  const ApiResponse r = m.api("GET", "/cp/api/state", "", "", cptest::no_time(), 1000);
  CHECK_EQ(r.status, 200);
  JsonDocument doc = parse(r.body);
  CHECK(!doc["time"]["valid"].as<bool>());
  CHECK_EQ(std::string(doc["phase"].as<const char *>()), std::string("vege"));
  // En la gracia de arranque (60 s sin hora) el horario no decide: la luz es desconocida, no apagada.
  CHECK_EQ(std::string(doc["light"]["state"].as<const char *>()), std::string("unknown"));
  CHECK_EQ(doc["light"]["next_on_s"].as<int>(), -1);
  CHECK(m.take_outbox().empty());
  m.tick(cptest::no_time(), 61000);
  doc = parse(m.api("GET", "/cp/api/state", "", "", cptest::no_time(), 61000).body);
  CHECK_EQ(std::string(doc["light"]["state"].as<const char *>()), std::string("off"));
}

TEST_CASE("master: deja «master,arranque» una vez por arranque, con la primera hora válida") {
  MemStore store;
  cptest::FakeLog log;
  const auto arranques = [&log] {
    int n = 0;
    for (const auto &r : log.records) n += r.kind == LogKind::EVENT && r.id == "master" && r.value == "arranque";
    return n;
  };
  {
    Master m(&store, &log, nullptr);
    m.begin();
    m.tick(cptest::no_time(), 1000);
    CHECK_EQ(arranques(), 0);  // sin hora no hay cuándo
    m.tick(cptest::at(10, 0), 2000);
    m.tick(cptest::at(10, 1), 62000);
    CHECK_EQ(arranques(), 1);
  }
  Master otro(&store, &log, nullptr);
  otro.begin();
  otro.tick(cptest::at(11, 0), 1000);
  CHECK_EQ(arranques(), 2);
  for (const auto &r : log.records)
    if (r.id == "master") CHECK_EQ(r.cause, std::string("dev"));  // la versión: los tests no la definen
}

TEST_CASE("master: alta por la API, orden manual, volver a automático y persistencia") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  uint32_t ms = 1000;
  confirm_riego(m, ms);
  CHECK(store.data.count("devices") == 1);

  // Riego no acepta un ON sin plazo. Un minuto alcanza para ver la orden y volver a automático.
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":1})", at(10, 0), ms).status, 200);
  m.tick(at(10, 0, 1), ms += 1000);
  bool sent = false;
  for (const auto &r : m.take_outbox())
    sent = sent || (r.path == "/switch/Zona%201/turn_on" && r.host == "192.168.1.20");
  CHECK(sent);
  JsonDocument st = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0, 1), ms).body);
  bool manual = false;
  for (JsonObjectConst o : st["outputs"].as<JsonArrayConst>())
    manual = manual || (std::string(o["key"].as<const char *>()) == "riego1/zona1" && o["manual"].as<bool>() &&
                        std::string(o["owner"].as<const char *>()) == "manual");
  CHECK(manual);

  CHECK_EQ(m.api("POST", "/cp/api/auto", "", R"({"output":"riego1/zona1"})", at(10, 0, 2), ms).status, 200);
  m.tick(at(10, 0, 2), ms += 1000);
  bool off = false;
  for (const auto &r : m.take_outbox())
    off = off || r.path == "/switch/Zona%201/turn_off";
  CHECK(off);

  // Otro master que arranca con lo guardado conoce el dispositivo confirmado.
  Master again(&store, &log, nullptr);
  again.begin();
  const Device *d = again.registry().find("riego1");
  CHECK(d != nullptr && d->status == DeviceStatus::CONFIRMED && d->links.size() == 3U);
}

TEST_CASE("master: una orden manual a un sensor no crea una salida fantasma") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m, 1000);

  const ApiResponse response = m.api("POST", "/cp/api/manual", "",
                                     R"({"output":"riego1/flujo","on":true})", at(10, 0), 1000);
  CHECK_EQ(response.status, 404);
  CHECK(!m.room().arbiter().resolve("riego1/flujo").known);
}

TEST_CASE("luz sin hora: la API rechaza un ON manual y publica el plazo monotono") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.20", "potencia1", true, 1000);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/rele","role":"luz"}]})",
                 at(23, 59, 57), 1000).status, 200);
  m.tick(at(23, 59, 57), 1000);
  const WallTime lost = cptest::no_time();
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/rele","on":true})", lost, 1500).status, 409);
  m.tick(lost, 2000);
  auto during = parse(m.api("GET", "/cp/api/state", "", "", lost, 2000).body);
  CHECK_EQ(during["light"]["state"].as<std::string>(), std::string("on"));
  CHECK_EQ(during["light"]["next_on_s"].as<int>(), -1);
  CHECK_EQ(during["light"]["next_off_s"].as<int>(), 2);
  auto between = parse(m.api("GET", "/cp/api/state", "", "", lost, 3000).body);
  CHECK_EQ(between["light"]["next_off_s"].as<int>(), 1);
  m.tick(lost, 4000);
  auto after = parse(m.api("GET", "/cp/api/state", "", "", lost, 4000).body);
  CHECK_EQ(after["light"]["state"].as<std::string>(), std::string("off"));
  CHECK_EQ(after["light"]["next_off_s"].as<int>(), -1);
  m.tick(at(2, 0, 0, 1), 5000);
  const Resolution resolved = m.room().arbiter().resolve("potencia1/rele");
  CHECK(resolved.known && !resolved.on && resolved.owner != Owner::MANUAL);
}

TEST_CASE("backend: devices/add distingue puerto omitido de puerto explícito inválido") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();

  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"id":"default","driver":"tasmota","host":"192.0.2.40"})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"default","kind":"medidor","links":[]})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"id":"custom","driver":"tasmota","host":"192.0.2.41","port":8080})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"id":"lower","driver":"tasmota","host":"192.0.2.46","port":1})", at(10, 0), 0).status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"id":"upper","driver":"tasmota","host":"192.0.2.47","port":65535})", at(10, 0), 0).status,
           200);

  const auto before = m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body;
  const std::string persisted_before = store.data["devices"];
  const auto defaults = parse(before);
  CHECK_EQ(defaults["devices"].size(), 4U);
  if (defaults["devices"].size() == 4U) {
    CHECK_EQ(defaults["devices"][0]["port"].as<int>(), 80);
    CHECK_EQ(defaults["devices"][1]["port"].as<int>(), 8080);
    CHECK_EQ(defaults["devices"][2]["port"].as<int>(), 1);
    CHECK_EQ(defaults["devices"][3]["port"].as<int>(), 65535);
  }
  const auto pending_before = m.take_outbox();

  for (const auto &invalid : {std::string(R"({"id":"zero","driver":"tasmota","host":"192.0.2.42","port":0})"),
                              std::string(R"({"id":"string","driver":"tasmota","host":"192.0.2.43","port":"8080"})"),
                              std::string(R"({"id":"range","driver":"tasmota","host":"192.0.2.44","port":65536})"),
                              std::string(R"({"id":"null","driver":"tasmota","host":"192.0.2.45","port":null})"),
                              std::string(R"({"id":"negative","driver":"tasmota","host":"192.0.2.48","port":-1})"),
                              std::string(R"({"id":"boolean","driver":"tasmota","host":"192.0.2.49","port":true})"),
                              std::string(R"({"id":"float","driver":"tasmota","host":"192.0.2.50","port":8080.5})")}) {
    CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", invalid, at(10, 0), 0).status, 400);
    CHECK_EQ(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body, before);
    CHECK_EQ(store.data["devices"], persisted_before);
    CHECK(m.take_outbox().empty());
  }
  CHECK(pending_before.empty());
}

TEST_CASE("equipos: confirmar cambia host y puerto, conserva los enlaces y rechaza host vacío, puerto inválido o choque") {
  MemStore store;
  store.data["devices"] = R"({"devices":[
    {"id":"riego","driver":"tasmota","host":"192.0.2.60","port":80,"status":"new","links":[]},
    {"id":"otro","driver":"tasmota","host":"192.0.2.61","port":8080,"status":"new","links":[]},
    {"id":"luz","driver":"zigbee2mqtt","host":"0x00158d0001","port":1883,"status":"new","links":[],"exposes":[]}
  ]})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  const std::string head =
      R"({"id":"riego","kind":"riego","links":[{"entity":"POWER1","key":"riego/bomba","role":"bomba"}])";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", head + "}", at(10, 0), 0).status, 200);
  const std::string before = m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body;
  const std::string persisted_before = store.data["devices"];
  for (const auto &extra : {std::string(R"("host":"")"), std::string(R"("host":"192.0.2.70","port":0)"),
                            std::string(R"("host":"192.0.2.70","port":65536)"),
                            std::string(R"("host":"192.0.2.70","port":"8080")"), std::string(R"("host":7)"),
                            std::string(R"("host":"192.0.2.61","port":8080)")}) {
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", head + "," + extra + "}", at(10, 0), 0).status, 400);
  }
  CHECK_EQ(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body, before);
  CHECK_EQ(store.data["devices"], persisted_before);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"luz","kind":"luz","links":[],"host":"0x00158d0002"})", at(10, 0), 0)
               .status,
           400);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"luz","kind":"luz","links":[],"host":"0x00158d0001","port":1883})", at(10, 0), 0)
               .status,
           200);

  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", head + R"(,"host":"192.0.2.70","port":8081})", at(10, 0), 0)
               .status,
           200);
  auto after = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(after["devices"][0]["host"].as<std::string>(), "192.0.2.70");
  CHECK_EQ(after["devices"][0]["port"].as<int>(), 8081);
  CHECK_EQ(after["devices"][0]["links"].size(), 1U);
  CHECK_EQ(after["devices"][0]["links"][0]["key"].as<std::string>(), "riego/bomba");
  CHECK(store.data["devices"].find("192.0.2.70") != std::string::npos);

  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", head + R"(,"host":"192.0.2.71"})", at(10, 0), 0).status, 200);
  after = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(after["devices"][0]["host"].as<std::string>(), "192.0.2.71");
  CHECK_EQ(after["devices"][0]["port"].as<int>(), 8081);
}

TEST_CASE("backend: devices/remove borra registros new e offline por id y conserva el resto") {
  MemStore store;
  store.data["devices"] = R"({"devices":[
    {"id":"incompleto","driver":"tasmota","host":"192.0.2.50","port":80,"status":"new","links":[]},
    {"id":"offline","driver":"zigbee2mqtt","host":"zigbee2mqtt/offline","port":80,"status":"new","links":[],"exposes":[]},
    {"id":"retenido","driver":"driver-que-no-existe","host":"192.0.2.52","port":80,"status":"new","user":"visible-user","password":"secret-retained-password","links":[]}
  ]})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto listed = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["devices"].size(), 2U);
  CHECK(m.registry().find("incompleto") != nullptr && m.registry().find("incompleto")->links.empty());
  CHECK(m.registry().find("offline") != nullptr && m.registry().find("offline")->status == DeviceStatus::NEW);
  CHECK(m.registry().find("retenido") == nullptr);
  CHECK(listed["retained"].is<JsonArray>());
  CHECK_EQ(listed["retained"].size(), 1U);
  if (listed["retained"].size() == 1U) {
    CHECK_EQ(listed["retained"][0]["id"].as<std::string>(), std::string("retenido"));
    CHECK_EQ(listed["retained"][0]["reason"].as<std::string>(), std::string("driver desconocido"));
    CHECK_EQ(listed["retained"][0].as<JsonObjectConst>().size(), 2U);
  }
  CHECK(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body.find("secret-retained-password") ==
        std::string::npos);
  CHECK(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body.find("visible-user") ==
        std::string::npos);
  auto backup = parse(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["devices"]["devices"].size(), 3U);

  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"offline"})", at(10, 0), 0).status, 200);
  listed = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["devices"].size(), 1U);
  backup = parse(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["devices"]["devices"].size(), 2U);

  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"incompleto"})", at(10, 0), 0).status, 200);
  CHECK_EQ(parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body)["devices"].size(), 0U);
  backup = parse(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["devices"]["devices"].size(), 1U);
  CHECK_EQ(backup["config"]["devices"]["devices"][0]["id"].as<std::string>(), std::string("retenido"));

  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"retenido"})", at(10, 0), 0).status, 200);
  CHECK_EQ(parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body)["devices"].size(), 0U);
  CHECK_EQ(parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body)["retained"].size(), 0U);
  CHECK_EQ(parse(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body)["config"]["devices"]["devices"].size(), 0U);
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  CHECK_EQ(parse(restarted.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body)["devices"].size(), 0U);
  CHECK_EQ(parse(restarted.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body)["config"]["devices"]["devices"].size(),
           0U);
  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"retenido"})", at(10, 0), 0).status, 404);
}

TEST_CASE("backend: remover id conocido también elimina su versión retained oculta") {
  MemStore store;
  store.data["devices"] = R"({"devices":[
    {"id":"colision","driver":"driver-que-no-existe","host":"192.0.2.60","port":80,"status":"new","password":"secret-collision","links":[]}
  ]})";
  Master m(&store, nullptr, nullptr);
  m.begin();

  auto listed = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["retained"].size(), 1U);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "",
                 R"({"id":"colision","driver":"tasmota","host":"192.0.2.61"})", at(10, 0), 0).status,
           200);
  listed = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(listed["devices"].size(), 1U);
  CHECK(!listed["retained"].is<JsonArray>() || listed["retained"].size() == 0U);
  CHECK(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body.find("secret-collision") ==
        std::string::npos);

  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"colision"})", at(10, 0), 0).status, 200);
  auto backup = parse(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["devices"]["devices"].size(), 0U);
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  CHECK_EQ(parse(restarted.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body)["devices"].size(), 0U);
  CHECK_EQ(parse(restarted.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body)
               ["config"]["devices"]["devices"].size(),
           0U);
}

TEST_CASE("master: reglas por la API se validan") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  uint32_t ms = 1000;
  confirm_riego(m, ms);
  const ApiResponse bad = m.api("POST", "/cp/api/rules", "", R"({"rules":[{"id":"x","when":{"kind":"every"},"do":[]}]})",
                                at(4, 0), ms);
  CHECK_EQ(bad.status, 400);
  CHECK(parse(bad.body)["error"].is<const char *>());
  CHECK_EQ(m.api("GET", "/cp/api/nada", "", "", at(5, 0), ms).status, 404);
}

TEST_CASE("master: POST /cp/api/rules con acción regar responde 400, el riego se programa en Riego") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  uint32_t ms = 1000;
  confirm_riego(m, ms);
  const std::string rules = R"({"rules":[{"id":"pre-luz","when":{"kind":"light","light":"on","offset_min":-60},
    "do":[{"kind":"irrigate","zone":1,"minutes":5}]}]})";
  const ApiResponse response = m.api("POST", "/cp/api/rules", "", rules, at(4, 0), ms);
  CHECK_EQ(response.status, 400);
  CHECK(response.body.find("el riego se programa en Riego") != std::string::npos);
  CHECK(store.data.count("rules") == 0);
}

TEST_CASE("master: una regla guardada con regar se carga sin esa acción, el resto sigue y el aviso va a config_errors") {
  MemStore store;
  store.data["rules"] = R"({"rules":[{"id":"pre-luz","when":{"kind":"light","light":"on","offset_min":-60},
    "do":[{"kind":"irrigate","zone":1,"minutes":5},{"kind":"switch","output":"potencia1/extractor","minutes":5,"on":true}]}]})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  JsonDocument rules = parse(m.api("GET", "/cp/api/rules", "", "", at(4, 0), 1000).body);
  CHECK_EQ(rules["rules"].size(), 1U);
  CHECK_EQ(rules["rules"][0]["do"].size(), 1U);
  CHECK(std::string(rules["rules"][0]["do"][0]["output"] | "") == "potencia1/extractor");
  bool reported = false;
  for (const auto &e : m.config_errors())
    reported = reported || e.find("regla pre-luz: se quitó la acción regar") != std::string::npos;
  CHECK(reported);
}

TEST_CASE("master: un ESPHome nuevo se sondea en /cp/node para saber si lleva cp_node") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.25", "cp-clima", false, 0);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  if (out.size() != 1U)
    return;
  CHECK(out[0].purpose == HttpRequest::Purpose::PROBE);
  CHECK_EQ(out[0].path, std::string("/cp/node"));
  m.on_response(out[0], 200, R"({"mode":"normal","outputs":0})", at(10, 0), 0);
  CHECK(m.registry().find("cp-clima")->cp_node);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.25", "cp-clima", false, 1000);  // ya estaba: no se re-sondea
  CHECK(m.take_outbox().empty());
}

TEST_CASE("master: el alta guarda usuario y contraseña del equipo; Shelly va con digest y la API no la muestra") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::SHELLY, "192.168.1.30", "shellyplus1pm-abc", false, 0);
  const std::string body = R"({"id":"shellyplus1pm-abc","new_id":"enchufe1","kind":"extractor","user":"admin",
    "password":"clave-shelly","links":[{"entity":"switch:0","key":"enchufe1/extractor","role":"extractor"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 0).status, 200);
  const Device *d = m.registry().find("enchufe1");
  CHECK(d != nullptr && d->user == "admin" && d->password == "clave-shelly");
  CHECK(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body.find("clave-shelly") == std::string::npos);
  // Volver a confirmar con "***" no borra la contraseña.
  const std::string again = R"({"id":"enchufe1","kind":"extractor","password":"***",
    "links":[{"entity":"switch:0","key":"enchufe1/extractor","role":"extractor"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", again, at(10, 0), 0).status, 200);
  CHECK_EQ(m.registry().find("enchufe1")->password, std::string("clave-shelly"));

  DeviceGateway gw(&m.registry());
  Command cmd;
  cmd.output = "enchufe1/extractor";
  cmd.on = true;
  HttpRequest r;
  CHECK(gw.build_command(cmd, r));
  CHECK(r.digest);
  CHECK_EQ(r.user, std::string("admin"));
}

TEST_CASE("master: el sostenido de rampa sigue la Rampa luces que mostró el nodo de la luz") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.31", "clima", false, 0);
  const std::string confirm = R"({"id":"clima","room":"cuarto","kind":"potencia","user":"admin","password":"secret","links":[
    {"entity":"light/Luz","key":"clima/luz","role":"luz","dimmable":true,"apagar_sin_dueno":false},
    {"entity":"switch/Lampara","key":"clima/lampara"},
    {"entity":"sensor/Lux","key":"clima/lux"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", confirm, at(10, 0), 0).status, 200);
  m.on_esphome_event("clima", state_event(
      R"({"id":"number/Rampa luces","name":"Rampa luces","state":"300 s","value":300,
          "min_value":"5","max_value":"3600","step":"1","uom":"s","entity_category":1})"),
      at(10, 0), 1000);
  const std::string rule = R"({"rules":[{"id":"fuga","when":{"kind":"sensor","key":"clima/lux","compare":"above","value":1000,"sustain_ramp":true},"do":[{"kind":"switch","output":"clima/lampara","on":false}]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/rules", "", rule, at(10, 0), 1001).status, 200);
  int apagados = 0;
  for (int s = 0; s <= 230; s++) {
    const uint32_t ms = 2000U + static_cast<uint32_t>(s) * 1000U;
    if (s == 200)  // el nodo baja la rampa a 60 s: el sostenido pasa a 2 min, y ya están cumplidos
      m.on_esphome_event("clima", state_event(
          R"({"id":"number/Rampa luces","name":"Rampa luces","state":"60 s","value":60,
              "min_value":"5","max_value":"3600","step":"1","uom":"s","entity_category":1})"),
          at(10, 0), ms);
    m.on_esphome_event("clima", state_event(s < 60 ? R"({"id":"sensor/Lux","state":"500 lx","value":500})"
                                                    : R"({"id":"sensor/Lux","state":"1500 lx","value":1500})"),
                       at(10, 0), ms);
    m.tick(at(10, 0), ms);
    for (const auto &r : m.take_outbox())
      if (r.output == "clima/lampara" && r.path.find("turn_off") != std::string::npos) apagados++;
    if (s == 199) CHECK_EQ(apagados, 0);  // cruzó a los 60 s: con 300 s de rampa el sostenido es 6 min
    if (s == 205) CHECK_EQ(apagados, 1);  // con 60 s de rampa, 2 min: ya cumplidos al bajar la rampa
  }
}

TEST_CASE("master: renombrar equipo conserva policy de links y ajustes ESPHome recibidos") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.31", "clima", false, 0);
  const std::string initial = R"({"id":"clima","room":"cuarto","kind":"potencia","user":"admin","password":"secret","links":[
    {"entity":"light/Luz","key":"clima/luz","role":"","apagar_sin_dueno":false},
    {"entity":"climate/Aire","key":"clima/aire","role":"aire","protection":false},
    {"entity":"sensor/Temperatura","key":"clima/temp"},
    {"entity":"sensor/Humedad","key":"clima/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", initial, at(10, 0), 0).status, 200);
  m.on_esphome_event("clima", state_event(
      R"({"id":"number/Zona max","name":"Zona max","state":"120 s","value":120,
          "min_value":"0","max_value":"600","step":"1","uom":"s","entity_category":1})"),
      at(10, 0), 1000);
  m.on_esphome_event("clima", state_event(
      R"({"id":"climate/Aire","name":"Aire","state":"OFF","min_temp":"18","max_temp":"28","step":0.5})"),
      at(10, 0), 1001);
  JsonDocument controller = parse(R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"band":5,"targets":[{"phase":"vege","day":60,"night":60}],"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})");
  std::string controller_body;
  serializeJson(controller, controller_body);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", controller_body, at(10, 0), 1002).status, 200);

  const std::string rename = R"({"id":"clima","new_id":"clima2","kind":"potencia","links":[
    {"entity":"light/Luz","key":"clima2/luz","role":""},
    {"entity":"climate/Aire","key":"clima2/aire","role":"aire"},
    {"entity":"sensor/Temperatura","key":"clima2/temp"},
    {"entity":"sensor/Humedad","key":"clima2/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", rename, at(10, 0), 1003).status, 200);

  const Device *renamed = m.registry().find("clima2");
  CHECK(renamed != nullptr);
  if (renamed == nullptr)
    return;
  CHECK_EQ(renamed->host, std::string("192.168.1.31"));
  CHECK_EQ(renamed->name, std::string("clima"));  // el nombre mDNS sigue técnico; sólo cambia el ID elegido
  CHECK_EQ(renamed->room, std::string("cuarto"));
  CHECK_EQ(renamed->kind, std::string("potencia"));
  CHECK(renamed->status == DeviceStatus::CONFIRMED);
  CHECK_EQ(renamed->user, std::string("admin"));
  CHECK_EQ(renamed->password, std::string("secret"));
  CHECK(!renamed->cp_node);
  CHECK_EQ(renamed->links.size(), 4U);
  if (!renamed->links.empty())
    CHECK(!renamed->links[0].apagar_sin_dueno);
  const auto saved = parse(store.data["config"]);
  CHECK_EQ(saved["config"]["devices"]["devices"][0]["id"].as<std::string>(), "clima2");
  CHECK_EQ(saved["config"]["devices"]["devices"][0]["links"][0]["apagar_sin_dueno"].as<bool>(), false);
  auto controllers = parse(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 1003).body);
  CHECK_EQ(controllers["controllers"][0]["source"]["points"][0].as<std::string>(), std::string("clima2"));
  CHECK_EQ(saved["config"]["controllers"]["controllers"][0]["source"]["points"][0].as<std::string>(), "clima2");

  const auto devices = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 1001).body);
  CHECK_EQ(devices["devices"].size(), 1U);
  if (devices["devices"].size() == 1U) {
    CHECK_EQ(devices["devices"][0]["settings"].size(), 1U);
    if (devices["devices"][0]["settings"].size() == 1U) {
      CHECK_EQ(std::string(devices["devices"][0]["settings"][0]["entity"].as<const char *>()),
               std::string("number/Zona max"));
      CHECK_EQ(std::string(devices["devices"][0]["settings"][0]["name"].as<const char *>()), std::string("Zona max"));
      CHECK_EQ(devices["devices"][0]["settings"][0]["value"].as<double>(), 120.0);
      CHECK_EQ(devices["devices"][0]["settings"][0]["min"].as<double>(), 0.0);
      CHECK_EQ(devices["devices"][0]["settings"][0]["max"].as<double>(), 600.0);
      CHECK_EQ(devices["devices"][0]["settings"][0]["step"].as<double>(), 1.0);
      CHECK_EQ(std::string(devices["devices"][0]["settings"][0]["unit"].as<const char *>()), std::string("s"));
      CHECK(devices["devices"][0]["settings"][0]["config"].as<bool>());
    }
  }
  CHECK_EQ(m.api("POST", "/cp/api/devices/setting", "",
                 R"({"device":"clima2","entity":"number/Zona max","value":300})", at(10, 0), 1002)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "",
                 R"({"output":"clima2/aire","on":true,"mode":"cool","temp":17.1})", at(10, 0), 1004)
               .status,
           200);
  m.take_outbox();  // descarta el probe cp_node enviado al confirmar el rename
  const auto command_paths = paths_after_tick(m, 1005);
  CHECK(command_paths.size() == 1U);
  CHECK(command_paths[0].find("/climate/Aire/set?mode=COOL&target_temperature=18") != std::string::npos);
}

TEST_CASE("nombres de puntos: SHT A/B se guardan como rótulos sin cambiar identidad ni referencias") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht", false, 0);
  const std::string device = R"({"id":"modulo-sht","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_B.Humidity","key":"sht-b/rh"},{"entity":"SHT_A.Temperature","key":"sht-a/temp"},
    {"entity":"SHT_B.Temperature","key":"sht-b/temp"},{"entity":"SHT_A.Humidity","key":"sht-a/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", device, at(10, 0), 0).status, 200);
  const auto slots = parse(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).body);
  CHECK_EQ(slots["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(slots["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));
  const std::string controller = R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":["sht-a","sht-b"]},"band":5,"targets":[{"phase":"vege","day":60,"night":60}],"outputs":[]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", controller, at(10, 0), 0).status, 200);

  CHECK_EQ(m.api("POST", "/cp/api/point-name", "", R"({"point":"sht-a","name":"Clima arriba"})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-name", "", R"({"point":"sht-b","name":"Clima abajo"})", at(10, 0), 0).status, 200);

  const auto devices = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(devices["devices"][0]["id"].as<std::string>(), std::string("clima1"));
  std::set<std::string> device_keys;
  for (JsonObjectConst link : devices["devices"][0]["links"].as<JsonArrayConst>())
    device_keys.insert(link["key"].as<std::string>());
  const std::set<std::string> expected_keys = {"sht-a/temp", "sht-a/rh", "sht-b/temp", "sht-b/rh"};
  CHECK(device_keys == expected_keys);
  const auto controllers = parse(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body);
  CHECK_EQ(controllers["controllers"][0]["source"]["points"][0].as<std::string>(), std::string("sht-a"));
  CHECK_EQ(controllers["controllers"][0]["source"]["points"][1].as<std::string>(), std::string("sht-b"));
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_names"]["sht-a"].as<std::string>(), std::string("Clima arriba"));
  CHECK_EQ(state["point_names"]["sht-b"].as<std::string>(), std::string("Clima abajo"));
  CHECK_EQ(state["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(state["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));

  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})", at(10, 0), 0).status, 200);
  const auto saved_room = parse(store.data["room"]);
  CHECK_EQ(saved_room["point_names"]["sht-a"].as<std::string>(), std::string("Clima arriba"));
  CHECK_EQ(saved_room["point_names"]["sht-b"].as<std::string>(), std::string("Clima abajo"));
  CHECK_EQ(saved_room["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(saved_room["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  const auto restored = parse(restarted.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(restored["point_names"]["sht-a"].as<std::string>(), std::string("Clima arriba"));
  CHECK_EQ(restored["point_names"]["sht-b"].as<std::string>(), std::string("Clima abajo"));
  CHECK_EQ(restored["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(restored["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));
  const std::string reordered = R"({"id":"clima1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Humidity","key":"sht-a/rh"},{"entity":"SHT_B.Temperature","key":"sht-b/temp"},
    {"entity":"SHT_A.Temperature","key":"sht-a/temp"},{"entity":"SHT_B.Humidity","key":"sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", reordered, at(10, 0), 0).status, 200);
  const auto slots_after_reconfirm = parse(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).body);
  CHECK_EQ(slots_after_reconfirm["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(slots_after_reconfirm["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));
  const auto after_reconfirm = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(after_reconfirm["point_names"]["sht-a"].as<std::string>(), std::string("Clima arriba"));
  CHECK_EQ(after_reconfirm["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(after_reconfirm["point_slots"]["sht-b"]["slot"].as<std::string>(), std::string("B"));
  CHECK_EQ(m.api("POST", "/cp/api/point-name", "", R"({"point":"sht-a","name":"   "})", at(10, 0), 0).status, 200);
  const auto cleared = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(cleared["point_names"]["sht-a"].isNull());
  CHECK_EQ(cleared["point_slots"]["sht-a"]["slot"].as<std::string>(), std::string("A"));
}

TEST_CASE("nombres de puntos: A/B se asignan por equipo con dos parejas confirmadas") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht-1", false, 0);
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.26", "modulo-sht-2", false, 0);
  const std::string clima1 = R"({"id":"modulo-sht-1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_B.Humidity","key":"clima1/sht-b/rh"},{"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},
    {"entity":"SHT_B.Temperature","key":"clima1/sht-b/temp"},{"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"}]})";
  const std::string clima2 = R"({"id":"modulo-sht-2","new_id":"clima2","kind":"clima","links":[
    {"entity":"SHT_B.Temperature","key":"clima2/sht-b/temp"},{"entity":"SHT_A.Humidity","key":"clima2/sht-a/rh"},
    {"entity":"SHT_A.Temperature","key":"clima2/sht-a/temp"},{"entity":"SHT_B.Humidity","key":"clima2/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima1, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima2, at(10, 0), 0).status, 200);
  const auto response = m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0);
  CHECK_EQ(response.status, 200);
  const auto result = parse(response.body);
  const auto slots = result["point_slots"];
  for (const auto &expected : std::vector<std::tuple<std::string, std::string, std::string>>{
           {"clima1/sht-a", "clima1", "A"}, {"clima1/sht-b", "clima1", "B"},
           {"clima2/sht-a", "clima2", "A"}, {"clima2/sht-b", "clima2", "B"}}) {
    CHECK_EQ(slots[std::get<0>(expected)]["device"].as<std::string>(), std::get<1>(expected));
    CHECK_EQ(slots[std::get<0>(expected)]["slot"].as<std::string>(), std::get<2>(expected));
  }
  CHECK_EQ(m.api("POST", "/cp/api/point-name", "", R"({"point":"clima1/sht-a","name":"Clima arriba"})", at(10, 0), 0).status, 200);
  const std::string clima1_reordenado = R"({"id":"clima1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"},{"entity":"SHT_B.Temperature","key":"clima1/sht-b/temp"},
    {"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},{"entity":"SHT_B.Humidity","key":"clima1/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima1_reordenado, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 200);
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_slots"]["clima1/sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(state["point_slots"]["clima1/sht-b"]["slot"].as<std::string>(), std::string("B"));
  CHECK_EQ(state["point_slots"]["clima2/sht-a"]["slot"].as<std::string>(), std::string("A"));
  CHECK_EQ(state["point_slots"]["clima2/sht-b"]["slot"].as<std::string>(), std::string("B"));
  CHECK_EQ(state["point_names"]["clima1/sht-a"].as<std::string>(), std::string("Clima arriba"));
}

TEST_CASE("nombres de puntos: una pareja por equipo no se combina para inventar A/B") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht-1", false, 0);
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.26", "modulo-sht-2", false, 0);
  const std::string clima1 = R"({"id":"modulo-sht-1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},{"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"}]})";
  const std::string clima2 = R"({"id":"modulo-sht-2","new_id":"clima2","kind":"clima","links":[
    {"entity":"SHT_B.Temperature","key":"clima2/sht-b/temp"},{"entity":"SHT_B.Humidity","key":"clima2/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima1, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima2, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 409);
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_slots"].size(), 0U);
}

TEST_CASE("nombres de puntos: un prefijo compartido por equipos queda sin asignar") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht-1", false, 0);
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.26", "modulo-sht-2", false, 0);
  const std::string temp = R"({"id":"modulo-sht-1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT.Temperature","key":"shared-sht/temp"}]})";
  const std::string rh = R"({"id":"modulo-sht-2","new_id":"clima2","kind":"clima","links":[
    {"entity":"SHT.Humidity","key":"shared-sht/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", temp, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", rh, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 409);
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_slots"].size(), 0U);
}

TEST_CASE("nombres de puntos: una colisión persistida no se pisa ni reemplaza el nombre") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht", false, 0);
  const std::string device = R"({"id":"modulo-sht","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},{"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"},
    {"entity":"SHT_B.Temperature","key":"clima1/sht-b/temp"},{"entity":"SHT_B.Humidity","key":"clima1/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", device, at(10, 0), 0).status, 200);
  const std::string room = R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50,
    "point_names":{"clima1/sht-a":"Elegido"},
    "point_slots":{"clima1/sht-a":{"device":"otro","slot":"A"}}})";
  CHECK_EQ(m.api("POST", "/cp/api/room", "", room, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 200);
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_names"]["clima1/sht-a"].as<std::string>(), std::string("Elegido"));
  CHECK_EQ(state["point_slots"]["clima1/sht-a"]["device"].as<std::string>(), std::string("otro"));
  CHECK(state["point_slots"]["clima1/sht-b"].isNull());
}

TEST_CASE("nombres de puntos: no se empareja TEMP y RH de prefijos distintos") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.26", "modulo-sht", false, 0);
  const std::string device = R"({"id":"modulo-sht","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"sht-a/temp"},{"entity":"SHT_B.Humidity","key":"sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", device, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 409);
  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(state["point_slots"].size(), 0U);
}

TEST_CASE("master: con la contraseña activa, la credencial correcta entra (Basic admin:clave)") {
  // Vectores de RFC 4648 §10.
  CHECK_EQ(base64_encode(""), std::string(""));
  CHECK_EQ(base64_encode("f"), std::string("Zg=="));
  CHECK_EQ(base64_encode("fo"), std::string("Zm8="));
  CHECK_EQ(base64_encode("foo"), std::string("Zm9v"));
  CHECK_EQ(base64_encode("foobar"), std::string("Zm9vYmFy"));

  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK(m.authorized(""));  // apagada de fábrica (decisión 101)
  m.api("POST", "/cp/api/settings", "", R"({"web_password_enabled":true,"web_password":"clave123"})", at(10, 0), 0);
  const std::string good = "Basic " + base64_encode("admin:clave123");
  CHECK(!m.authorized(""));
  CHECK(!m.authorized("Basic " + base64_encode("admin:otra")));
  CHECK_EQ(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0, good).status, 200);
  CHECK_EQ(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0, "Basic YWRtaW46b3RyYQ==").status, 401);
}

TEST_CASE("master: hora desde el celular sólo si no hay hora, y Telegram por HTTPS") {
  MemStore store;
  FakeClock clock;
  Master m(&store, nullptr, &clock);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/time", "", R"({"epoch":1757757600})", at(10, 0), 0).status, 200);
  CHECK_EQ(clock.set_to, 0);  // ya tenía hora
  CHECK_EQ(m.api("POST", "/cp/api/time", "", R"({"epoch":1757757600})", cptest::no_time(), 0).status, 200);
  CHECK_EQ(clock.set_to, 1757757600LL);

  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"123:ABC","telegram_chat":"-100"})", at(10, 0), 0)
               .status,
           200);
  const JsonDocument shown = parse(m.api("GET", "/cp/api/settings", "", "", at(10, 0), 0).body);
  CHECK_EQ(std::string(shown["telegram_token"].as<const char *>()), std::string("***"));
  HttpRequest tg;
  CHECK(telegram_request(m.settings(), "Sin señal de clima1", tg));
  CHECK(tg.https);
  CHECK_EQ(tg.host, std::string("api.telegram.org"));
  CHECK_EQ(tg.path, std::string("/bot123:ABC/sendMessage"));
  CHECK_EQ(std::string(parse(tg.body)["text"].as<const char *>()), std::string("Sin señal de clima1"));
}

TEST_CASE("irrigation: pausa conserva restante y cola; manual con riego en curso o encolado responde 409") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_riego(m, 0, true);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.24", "cp-potencia", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[
                   {"entity":"switch/Deshumidificador","key":"potencia1/deshumidificador","role":"deshumidificador","protection":false}]})",
                 at(10, 0), 0).status,
           200);
  m.take_outbox();
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":300})", at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 0);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 1000);
  m.tick(at(10, 0), 1000);
  CHECK_EQ(std::string(m.room().irrigation().stage()), std::string("pumping"));

  const ApiResponse pump = m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/bomba","on":true})",
                                 at(10, 0), 1000);
  const ApiResponse valve = m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":false})",
                                  at(10, 0), 1000);
  CHECK_EQ(pump.status, 409);
  CHECK(pump.body.find("Parar riego") != std::string::npos);
  CHECK_EQ(valve.status, 409);
  const ApiResponse extend = m.api("POST", "/cp/api/manual/extend", "",
                                   R"({"key":"riego1/bomba","minutes":1})", at(10, 0), 1000);
  CHECK_EQ(extend.status, 409);
  CHECK(extend.body.find("Parar riego") != std::string::npos);
  const ApiResponse automatic = m.api("POST", "/cp/api/auto", "", R"({"output":"riego1/bomba"})",
                                      at(10, 0), 1000);
  CHECK_EQ(automatic.status, 409);
  CHECK(automatic.body.find("Parar riego") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/deshumidificador","on":true})", at(10, 0), 1000)
               .status,
           200);

  CHECK_EQ(m.api("POST", "/cp/api/irrigate/pause", "", "{}", at(10, 0), 1000).status, 202);
  auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 1000).body);
  CHECK(state["irrigation"]["stage"] == "pause_requested");
  const auto frozen = state["irrigation"]["remaining_s"].as<int>();
  m.tick(at(10, 0), 2000);
  CHECK_EQ(std::string(m.room().irrigation().stage()), std::string("pausing"));
  CHECK_EQ(m.room().irrigation().remaining_ms(2000), frozen * 1000);
  m.room().on_device_state("riego1/bomba", false, at(10, 0), 2000);
  m.tick(at(10, 0), 3000);
  m.room().on_device_state("riego1/zona1", false, at(10, 0), 3000);
  m.tick(at(10, 0), 4000);
  state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 4000).body);
  CHECK(state["irrigation"]["stage"] == "paused");
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), frozen);
  // Sin enqueue por API: con riego en pausa, un pedido manual responde 409 y no se encola.
  const auto manual2 = m.api("POST", "/cp/api/irrigate", "", R"({"zone":2,"seconds":120})", at(10, 0), 4000);
  CHECK_EQ(manual2.status, 409);
  CHECK(manual2.body.find("ya hay un riego en curso") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate/resume", "", "{}", at(10, 0), 4000).status, 202);
  state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 4000).body);
  CHECK(state["irrigation"]["stage"] == "resume_requested");
  m.tick(at(10, 0), 5000);
  m.room().on_device_state("riego1/zona1", true, at(10, 0), 5000);
  m.tick(at(10, 0), 6000);
  state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 6000).body);
  CHECK(state["irrigation"]["stage"] == "pumping");
  CHECK_EQ(state["irrigation"]["zone"].as<int>(), 1);
  CHECK_EQ(state["irrigation"]["remaining_s"].as<int>(), frozen);
}

// ---- Lo que la web necesita del master ----

namespace {

struct FakeWifi : WifiSaver {
  std::string ssid, password;
  int calls{0};
  void save_wifi(const std::string &s, const std::string &p) override {
    this->ssid = s;
    this->password = p;
    this->calls++;
  }
};

struct NoSdLog : cptest::FakeLog {
  bool ready() const override { return false; }
};

void confirm_aire(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[
                   {"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false},
                   {"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador","protection":false},
                   {"entity":"sensor/Consumo","key":"potencia1/consumo"}]})",
                 at(10, 0), 0)
               .status,
           200);
  m.take_outbox();
}

std::vector<std::string> paths_after_tick(Master &m, uint32_t ms) {
  m.tick(at(10, 0), ms);
  std::vector<std::string> paths;
  for (const auto &r : m.take_outbox())
    paths.push_back(r.path);
  return paths;
}

}  // namespace

TEST_CASE("web: el aire se maneja a mano en frío, calor o apagado, con temperatura; nunca con un prender genérico") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_aire(m);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool"})", at(10, 0), 0).status,
           400);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool","temp":23})",
                 at(10, 0), 0)
               .status,
           200);
  auto paths = paths_after_tick(m, 1000);
  CHECK(paths.size() == 1U && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=23");
  // Cambiar a calor con el aire prendido le llega igual.
  m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"heat","temp":26})", at(10, 0), 1000);
  paths = paths_after_tick(m, 2000);
  CHECK(paths.size() == 1U && paths[0] == "/climate/Aire/set?mode=HEAT&target_temperature=26");
  m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":false})", at(10, 0), 2000);
  paths = paths_after_tick(m, 3000);
  CHECK(paths.size() == 1U && paths[0] == "/climate/Aire/set?mode=OFF");
  // Un relé común sigue con prender y apagar.
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/deshumidificador","on":true})", at(10, 0), 3000).status, 200);
}

// El temp de /manual sigue el rango plausible de cp_core (kTempMinC..kTempMaxC, signal_table.h). Fuera, 400; en el borde, 200.
TEST_CASE("/manual: temp fuera del rango plausible de cp_core da 400") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_aire(m);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool","temp":85})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool","temp":-11})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool","temp":80})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"cool","temp":-10})", at(10, 0), 0).status, 200);
}

TEST_CASE("web: el estado lista las salidas atadas aunque todavía no tengan órdenes, y marca el aire") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  confirm_aire(m);
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  std::map<std::string, bool> outputs;
  for (JsonObjectConst o : doc["outputs"].as<JsonArrayConst>())
    outputs[o["key"].as<std::string>()] = o["climate"].as<bool>();
  CHECK_EQ(outputs.size(), 2U);  // el sensor de consumo no es una salida
  CHECK(outputs.count("potencia1/aire") && outputs["potencia1/aire"]);
  CHECK(outputs.count("potencia1/deshumidificador") && !outputs["potencia1/deshumidificador"]);
}

TEST_CASE("web: el estado avisa si no hay SD y la hora inválida se ve") {
  cptest::FakeLog with_sd;
  NoSdLog no_sd;
  Master a(nullptr, &with_sd, nullptr);
  Master b(nullptr, &no_sd, nullptr);
  Master c(nullptr, nullptr, nullptr);
  JsonDocument doc;
  deserializeJson(doc, a.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(doc["sd"].as<bool>());
  CHECK(doc["time"]["valid"].as<bool>());
  deserializeJson(doc, b.api("GET", "/cp/api/state", "", "", cptest::no_time(), 0).body);
  CHECK(!doc["sd"].as<bool>());
  CHECK(!doc["time"]["valid"].as<bool>());
  deserializeJson(doc, c.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(!doc["sd"].as<bool>());
}

TEST_CASE("web: la red WiFi se valida y se guarda con save_wifi") {
  Master m(nullptr, nullptr, nullptr);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"clave123"})", at(10, 0), 0).status, 501);
  FakeWifi wifi;
  m.set_wifi_saver(&wifi);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"","password":"clave123"})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"corta"})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", std::string(R"({"ssid":")") + std::string(33, 'x') + R"(","password":""})",
                 at(10, 0), 0)
               .status,
           400);
  CHECK_EQ(wifi.calls, 0);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"clave123"})", at(10, 0), 0).status, 200);
  CHECK_EQ(wifi.calls, 1);
  CHECK_EQ(wifi.ssid, std::string("casa"));
  CHECK_EQ(wifi.password, std::string("clave123"));
  // Sin clave la red es abierta: se rechaza salvo que se pida con open:true; con clave, open no se acepta.
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"abierta","password":""})", at(10, 0), 0).status, 400);
  CHECK_EQ(wifi.calls, 1);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"abierta","password":"","open":true})", at(10, 0), 0).status, 200);
  CHECK_EQ(wifi.password, std::string(""));
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"clave123","open":true})", at(10, 0), 0).status, 400);
  // Largo de la clave: 1 a 7 y más de 63 se rechazan; 63 entra.
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"1234567"})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", std::string(R"({"ssid":"casa","password":")") + std::string(64, 'x') + R"("})",
                 at(10, 0), 0)
               .status,
           400);
  CHECK_EQ(m.api("POST", "/cp/api/wifi", "", std::string(R"({"ssid":"casa","password":")") + std::string(63, 'x') + R"("})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(wifi.calls, 3);
}

TEST_CASE("web: el estado dice de qué variable es cada controlador, para poner la unidad") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.26", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima",
      {{"sensor/T", "clima1/temp", ""}, {"sensor/HR", "clima1/rh", ""}}));
  const std::string body =
      R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[]},)"
      R"({"id":"vpd","variable":"vpd","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":1.1,"night":1.1}],"band":0.2,"outputs":[]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", body, at(10, 0), 0).status, 200);
  m.tick(at(10, 0), 1000);
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 0), 1000).body);
  JsonArray ctrls = doc["controllers"].as<JsonArray>();
  CHECK_EQ(static_cast<int>(ctrls.size()), 2);
  CHECK_EQ(std::string(ctrls[0]["id"].as<const char *>()), std::string("hr"));
  CHECK_EQ(std::string(ctrls[0]["variable"] | "falta"), std::string("rh"));
  CHECK_EQ(std::string(ctrls[1]["variable"] | "falta"), std::string("vpd"));
}

namespace {

std::string telegram_body(Master &m, uint32_t now_ms) {
  return m.api("GET", "/cp/api/telegram", "", "", at(10, 0), now_ms).body;
}

void configure_telegram(Master &m, const std::string &token, const std::string &chat = "-100") {
  m.api("POST", "/cp/api/settings", "", R"({"telegram_token":")" + token + R"(","telegram_chat":")" + chat + R"("})",
        at(10, 0), 0);
}

// Manda una prueba y devuelve el pedido que salió hacia Telegram.
HttpRequest send_telegram_test(Master &m, uint32_t now_ms) {
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), now_ms).status, 200);
  auto out = m.take_outbox();
  CHECK_EQ(static_cast<int>(out.size()), 1);
  CHECK(out[0].purpose == HttpRequest::Purpose::TELEGRAM);
  return out[0];
}

const char *const kTelegramOk = R"({"ok":true,"result":{"message_id":7}})";

}  // namespace

TEST_CASE("web: probar Telegram avisa si falta el token o el chat, y no manda nada") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 0).status, 400);
  m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"123:SECRET"})", at(10, 0), 0);
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 0).status, 400);
  CHECK(m.take_outbox().empty());
  JsonDocument doc;
  deserializeJson(doc, telegram_body(m, 0));
  CHECK(!doc["configured"].as<bool>());
  CHECK(doc["last"].isNull());
  CHECK(doc["test"].isNull());
}

TEST_CASE("web: probar Telegram manda el aviso y cuenta cómo salió, sin filtrar el token") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const HttpRequest req = send_telegram_test(m, 1000);
  JsonDocument doc;
  deserializeJson(doc, telegram_body(m, 2000));
  CHECK(doc["configured"].as<bool>());
  CHECK(doc["pending"].as<bool>());
  CHECK(doc["last"].isNull());
  CHECK(doc["test"].isNull());

  // Telegram rechaza el token y, mal educado, lo repite en la descripción: no sale.
  m.on_response(req, 401, R"({"ok":false,"error_code":401,"description":"Unauthorized: bad token 123:SECRET"})", at(10, 0),
                3000);
  const std::string body = telegram_body(m, 5000);
  CHECK(body.find("SECRET") == std::string::npos);
  deserializeJson(doc, body);
  CHECK(!doc["pending"].as<bool>());
  CHECK(!doc["test"]["ok"].as<bool>());
  CHECK_EQ(doc["test"]["status"].as<int>(), 401);
  CHECK_EQ(std::string(doc["test"]["detail"].as<const char *>()), std::string("Unauthorized: bad token ***"));
  CHECK_EQ(doc["test"]["age_s"].as<int>(), 2);
  CHECK_EQ(std::string(doc["last"]["detail"].as<const char *>()), std::string("Unauthorized: bad token ***"));

  const HttpRequest ok_req = send_telegram_test(m, 6000);
  deserializeJson(doc, telegram_body(m, 6100));
  CHECK(doc["pending"].as<bool>());
  CHECK(doc["test"].isNull());  // la prueba nueva todavía no tiene resultado: el de la vieja no vale
  m.on_response(ok_req, 200, kTelegramOk, at(10, 0), 6500);
  deserializeJson(doc, telegram_body(m, 7000));
  CHECK(doc["test"]["ok"].as<bool>());
  CHECK_EQ(std::string(doc["test"]["detail"].as<const char *>()), std::string(""));

  // Sin red no hay respuesta: se dice, y la prueba que nadie contestó deja de figurar como pendiente.
  const HttpRequest lost = send_telegram_test(m, 8000);
  deserializeJson(doc, telegram_body(m, 8500));
  CHECK(doc["pending"].as<bool>());
  deserializeJson(doc, telegram_body(m, 30000));
  CHECK(!doc["pending"].as<bool>());
  m.on_response(lost, -1, "", at(10, 0), 31000);
  deserializeJson(doc, telegram_body(m, 31000));
  CHECK(!doc["test"]["ok"].as<bool>());
  CHECK(std::string(doc["test"]["detail"].as<const char *>()).find("conexión") != std::string::npos);
}

TEST_CASE("web: el aviso real de una alerta también deja su resultado en Telegram, pero no cierra la prueba") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const HttpRequest test = send_telegram_test(m, 500);
  CHECK(m.room().alerts().raise("fixture", "alerta de verdad", 600));
  m.tick(at(10, 0), 5600);  // el aviso sale al cerrar su lote (5 s)
  const auto queued = m.take_outbox();
  CHECK_EQ(queued.size(), size_t{1});
  const HttpRequest alert = queued.at(0);
  m.on_response(alert, 400, R"({"ok":false,"description":"Bad Request: chat not found"})", at(10, 0), 1000);
  JsonDocument doc;
  deserializeJson(doc, telegram_body(m, 1000));
  CHECK(!doc["last"]["ok"].as<bool>());
  CHECK_EQ(std::string(doc["last"]["detail"].as<const char *>()), std::string("Bad Request: chat not found"));
  // la respuesta de otro aviso no completa la prueba en vuelo
  CHECK(doc["pending"].as<bool>());
  CHECK(doc["test"].isNull());
  m.on_response(test, 200, kTelegramOk, at(10, 0), 2000);
  deserializeJson(doc, telegram_body(m, 2000));
  CHECK(!doc["pending"].as<bool>());
  CHECK(doc["test"]["ok"].as<bool>());
}

TEST_CASE("web: la respuesta de una prueba vieja no completa la prueba nueva") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const HttpRequest first = send_telegram_test(m, 1000);
  const HttpRequest second = send_telegram_test(m, 2000);
  m.on_response(first, 200, kTelegramOk, at(10, 0), 3000);
  JsonDocument doc;
  deserializeJson(doc, telegram_body(m, 3000));
  CHECK(doc["pending"].as<bool>());
  CHECK(doc["test"].isNull());
  m.on_response(second, 401, R"({"ok":false,"description":"Unauthorized"})", at(10, 0), 4000);
  deserializeJson(doc, telegram_body(m, 4000));
  CHECK(!doc["pending"].as<bool>());
  CHECK_EQ(doc["test"]["status"].as<int>(), 401);
}

TEST_CASE("web: el token que se cambió mientras la prueba estaba en vuelo tampoco sale") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "111:OLDTOKEN");
  const HttpRequest req = send_telegram_test(m, 1000);
  configure_telegram(m, "222:NEWTOKEN");
  m.on_response(req, 401, R"({"ok":false,"description":"bad token 111:OLDTOKEN or 222:NEWTOKEN"})", at(10, 0), 2000);
  const std::string body = telegram_body(m, 2000);
  CHECK(body.find("OLDTOKEN") == std::string::npos);
  CHECK(body.find("NEWTOKEN") == std::string::npos);
  CHECK(body.find("bad token ***") != std::string::npos);
}

TEST_CASE("web: un 200 de Telegram sin ok:true no cuenta como aviso llegado") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const char *const bodies[] = {"", "<html>portal cautivo</html>", R"({"ok":false,"description":"Forbidden: bot was blocked"})",
                                R"({"result":{}})"};
  for (const char *b : bodies) {
    const HttpRequest req = send_telegram_test(m, 1000);
    m.on_response(req, 200, b, at(10, 0), 2000);
    JsonDocument doc;
    deserializeJson(doc, telegram_body(m, 2000));
    CHECK(!doc["test"]["ok"].as<bool>());
    CHECK(std::string(doc["test"]["detail"].as<const char *>()).size() > 0);
  }
  const HttpRequest req = send_telegram_test(m, 3000);
  m.on_response(req, 200, R"({"ok":false,"description":"Forbidden: bot was blocked"})", at(10, 0), 3500);
  JsonDocument doc;
  deserializeJson(doc, telegram_body(m, 3500));
  CHECK_EQ(std::string(doc["test"]["detail"].as<const char *>()), std::string("Forbidden: bot was blocked"));
}

TEST_CASE("web: el detalle de Telegram no se corta en medio de un carácter UTF-8") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const HttpRequest req = send_telegram_test(m, 1000);

  JsonDocument response;
  response["ok"] = false;
  response["description"] = std::string(119, 'x') + "\xC3\xA9";
  std::string body;
  serializeJson(response, body);
  m.on_response(req, 401, body, at(10, 0), 2000);

  JsonDocument result;
  deserializeJson(result, telegram_body(m, 2000));
  CHECK_EQ(std::string(result["last"]["detail"].as<const char *>()), std::string(119, 'x'));
}

TEST_CASE("web: el master ESP32 no imprime el token ni pierde la respuesta de Telegram") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  const HttpRequest req = send_telegram_test(m, 1000);
  CHECK(request_label(req).find("SECRET") == std::string::npos);
  CHECK(request_label(req).find("telegram") != std::string::npos);
  HttpRequest cmd;
  cmd.device = "riego1";
  cmd.path = "/switch/Bomba/turn_on";
  CHECK_EQ(request_label(cmd), std::string("riego1 /switch/Bomba/turn_on"));
  CHECK(wants_response(HttpRequest::Purpose::TELEGRAM));
  CHECK(wants_response(HttpRequest::Purpose::POLL));
  CHECK(wants_response(HttpRequest::Purpose::PROBE));
  CHECK(!wants_response(HttpRequest::Purpose::COMMAND));
  CHECK(wants_response(HttpRequest::Purpose::HEARTBEAT));  // trae el firmware del nodo
}

TEST_CASE("equipos: el firmware que dice el nodo al contestar el latido sale en devices, sin contar como contacto") {
  Master m(nullptr, nullptr, nullptr);
  m.registry().discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-clima", true, 0);
  m.registry().confirm("cp-clima", "clima1", "cuarto", "clima", {});
  m.tick(at(10, 0), 1000);
  HttpRequest hb;
  for (const auto &r : m.take_outbox())
    if (r.purpose == HttpRequest::Purpose::HEARTBEAT) hb = r;
  CHECK_EQ(hb.device, std::string("clima1"));
  const auto equipo = [&m]() {
    JsonDocument doc, out;
    deserializeJson(doc, m.api("GET", "/cp/api/devices", "", "", at(10, 0), 5000).body);
    out.set(doc["devices"][0]);
    return out;
  };
  const auto antes = equipo();
  CHECK(antes["firmware"].isNull());
  m.on_response(hb, 200, R"({"ok":true,"fw":{"project":"canopilot.clima","version":"1.0.0","esphome":"2026.8.2","built":1793052012}})",
                at(10, 0), 4000);
  const auto con = equipo();
  CHECK_EQ(con["firmware"]["project"].as<std::string>(), std::string("canopilot.clima"));
  CHECK_EQ(con["firmware"]["version"].as<std::string>(), std::string("1.0.0"));
  CHECK_EQ(con["firmware"]["esphome"].as<std::string>(), std::string("2026.8.2"));
  CHECK_EQ(con["firmware"]["built"].as<int64_t>(), static_cast<int64_t>(1793052012));
  // El latido no es contacto: la edad del último contacto no cambia.
  CHECK_EQ(con["last_seen_age_s"].as<std::string>(), antes["last_seen_age_s"].as<std::string>());
  // Una respuesta de otro host no es de este equipo, y una sin "fw" es un firmware anterior: se olvida.
  HttpRequest otro = hb;
  otro.host = "192.168.1.99";
  m.on_response(otro, 200, R"({"ok":true})", at(10, 0), 4100);
  CHECK(!equipo()["firmware"].isNull());
  m.on_response(hb, 200, R"({"ok":true})", at(10, 0), 4200);
  CHECK(equipo()["firmware"].isNull());
}

TEST_CASE("web: el estado dice si este master maneja el WiFi") {
  Master m(nullptr, nullptr, nullptr);
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(doc["wifi"].is<bool>());
  CHECK(!doc["wifi"].as<bool>());
  FakeWifi wifi;
  m.set_wifi_saver(&wifi);
  deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK(doc["wifi"].as<bool>());
}

TEST_CASE("web: probar Telegram con un texto manda ese texto, con {hora} y las lecturas resueltas") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", R"({"text":"Hace calor a las {hora}: {clima/temp}"})", at(10, 0), 1000).status, 200);
  auto out = m.take_outbox();
  CHECK_EQ(static_cast<int>(out.size()), 1);
  if (out.size() != 1) return;
  JsonDocument doc;
  deserializeJson(doc, out[0].body);
  CHECK_EQ(std::string(doc["text"] | "falta"), std::string("Hace calor a las 10:00: —"));
  // Sin texto (o vacío) sigue mandando el aviso de prueba de siempre.
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", R"({"text":""})", at(10, 0), 2000).status, 200);
  out = m.take_outbox();
  CHECK_EQ(static_cast<int>(out.size()), 1);
  if (out.size() != 1) return;
  deserializeJson(doc, out[0].body);
  CHECK(std::string(doc["text"] | "").find("aviso de prueba") != std::string::npos);
  // Un texto que no es texto o que no entra en un mensaje es un error, y no manda nada.
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", R"({"text":5})", at(10, 0), 3000).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", R"({"text":")" + std::string(1500, 'x') + R"("})", at(10, 0), 3000).status, 400);
  CHECK(m.take_outbox().empty());
}

TEST_CASE("web: el límite Telegram cuenta caracteres y acepta 501 letras de dos bytes") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  configure_telegram(m, "123:SECRET");
  std::string text;
  for (int i = 0; i < 501; ++i)
    text += "\xC3\xA1";
  JsonDocument payload;
  payload["text"] = text;
  std::string body;
  serializeJson(payload, body);

  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", body, at(10, 0), 1000).status, 200);
  CHECK_EQ(m.take_outbox().size(), 1U);

  text.clear();
  for (int i = 0; i < 1001; ++i)
    text += "\xC3\xA1";
  payload["text"] = text;
  body.clear();
  serializeJson(payload, body);
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", body, at(10, 0), 2000).status, 400);
  CHECK(m.take_outbox().empty());
}

namespace {

// Dos controladores sobre la misma variable (temp), un objetivo por fase, un solo punto de fuente.
std::string two_controllers_body(const std::string &id_a, const std::string &role_a, const std::string &dir_a,
                                 float target_a, float band_a, const std::string &id_b, const std::string &role_b,
                                 const std::string &dir_b, float target_b, float band_b) {
  JsonDocument doc;
  JsonArray list = doc["controllers"].to<JsonArray>();
  const struct {
    std::string id, role, dir;
    float target, band;
  } items[] = {{id_a, role_a, dir_a, target_a, band_a}, {id_b, role_b, dir_b, target_b, band_b}};
  for (const auto &it : items) {
    JsonObject c = list.add<JsonObject>();
    c["id"] = it.id;
    c["variable"] = "temp";
    c["source"]["op"] = "single";
    c["source"]["points"].add("clima1");
    JsonObject t = c["targets"].add<JsonObject>();
    t["phase"] = "vege";
    t["day"] = it.target;
    t["night"] = it.target;
    c["band"] = it.band;
    JsonObject o = c["outputs"].add<JsonObject>();
    o["role"] = it.role;
    o["direction"] = it.dir;
  }
  std::string body;
  serializeJson(doc, body);
  return body;
}

}  // namespace

TEST_CASE("controladores: calefactor 22 banda 1 y aire 20 banda 1 sobre la temperatura se rechazan al guardar") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.27", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/T", "clima1/temp", ""}}));
  // Caso: calefactor (sube T) y aire (baja T) con bandas que se pisan.
  const std::string pisan =
      two_controllers_body("calef", "calefactor", "raises", 22.0f, 1.0f, "aire", "extractor", "lowers", 20.0f, 1.0f);
  const ApiResponse rechazo = m.api("POST", "/cp/api/controllers", "", pisan, at(10, 0), 0);
  CHECK_EQ(rechazo.status, 400);
  CHECK(rechazo.body.find("se pisan") != std::string::npos);
  CHECK(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body.find("\"aire\"") == std::string::npos);

  // Opuestos bien separados (calefactor 22 y aire 26, banda total 1): no pisan, se aceptan.
  const std::string separados =
      two_controllers_body("calef", "calefactor", "raises", 22.0f, 1.0f, "aire", "extractor", "lowers", 26.0f, 1.0f);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", separados, at(10, 0), 0).status, 200);

  // Dos del mismo sentido (dos calefactores 22 y 20, banda total 1) no son opuestos: se aceptan.
  const std::string mismo_sentido =
      two_controllers_body("c1", "calefactor", "raises", 22.0f, 1.0f, "c2", "calefactor2", "raises", 20.0f, 1.0f);
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", mismo_sentido, at(10, 0), 0).status, 200);
}

TEST_CASE("fases: editar un objetivo heredado no deja pisarse dos controladores") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.27", "clima1"));
  CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/T", "clima1/temp", ""}}));
  // Ya no es válido empezar un grado por encima del aire nocturno: ambos cruzan su banda completa.
  std::string controllers = two_controllers_body("calef", "calefactor", "raises", 21.0f, 1.0f,
                                                  "aire", "extractor", "lowers", 25.0f, 1.0f);
  JsonDocument controller_doc;
  CHECK(!deserializeJson(controller_doc, controllers));
  JsonArray configs = controller_doc["controllers"].as<JsonArray>();
  JsonArray heater_targets = configs[0]["targets"].as<JsonArray>();
  JsonObject flora = heater_targets.add<JsonObject>();
  flora["phase"] = "flora"; flora["day"] = 20; flora["night"] = 20;
  JsonObject secado = heater_targets.add<JsonObject>();
  secado["phase"] = "secado"; secado["day"] = 18; secado["night"] = 18;
  configs[1]["targets"].as<JsonArray>().clear();
  controllers.clear();
  serializeJson(controller_doc, controllers);
  const ApiResponse stored = m.api("POST", "/cp/api/controllers", "", controllers, at(10, 0), 0);
  if (stored.status != 200)
    std::printf("controladores iniciales: %s\n", stored.body.c_str());
  CHECK_EQ(stored.status, 200);

  JsonDocument phases;
  const ApiResponse current = m.api("GET", "/cp/api/phases", "", "", at(10, 0), 0);
  CHECK_EQ(current.status, 200);
  CHECK(!deserializeJson(phases, current.body));
  JsonArray list = phases["phases"].as<JsonArray>();
  bool found_vege = false;
  for (JsonObject phase : list) {
    if (phase["name"] == "vege") {
      found_vege = true;
      CHECK_NEAR(phase["day"]["temp"].as<double>(), 25.0, 1e-6);
      phase["day"]["temp"] = 20.0;
    }
  }
  CHECK(found_vege);
  std::string body;
  serializeJson(phases, body);
  const ApiResponse response = m.api("POST", "/cp/api/phases", "", body, at(10, 0), 0);
  CHECK_EQ(response.status, 400);
  CHECK(response.body.find("se pisan") != std::string::npos);
  const Phase *vege = m.room().phases().find("vege");
  CHECK(vege != nullptr);
  if (vege != nullptr) CHECK_NEAR(vege->day.temp_c, 25.0, 1e-6);
}

TEST_CASE("clock wrap: hora estimada avanza y conserva SNTP y reinicio") {
  MemStore store;
  Master empty(&store, nullptr, nullptr);
  empty.begin();
  CHECK(!parse(empty.api("GET", "/cp/api/state", "", "", cptest::no_time(), 1234).body)["time"]["valid"].as<bool>());
  store.data["clock"] = R"({"epoch":1700000000,"offset":0})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  const uint32_t before_ms = UINT32_MAX - 499U;
  const uint32_t after_ms = before_ms + 1000U;
  auto before = parse(m.api("GET", "/cp/api/state", "", "", cptest::no_time(), before_ms).body);
  auto after = parse(m.api("GET", "/cp/api/state", "", "", cptest::no_time(), after_ms).body);
  CHECK_EQ(after_ms, 500U);
  CHECK(before["time"]["valid"].as<bool>() && before["time"]["est"].as<bool>());
  CHECK(after["time"]["valid"].as<bool>() && after["time"]["est"].as<bool>());
  CHECK_EQ(after["time"]["epoch"].as<int64_t>(), before["time"]["epoch"].as<int64_t>() + 1);
  const WallTime real = at(10, 0);
  auto sync = parse(m.api("GET", "/cp/api/state", "", "", real, after_ms + 1000U).body);
  CHECK(sync["time"]["valid"].as<bool>() && !sync["time"]["est"].as<bool>());
  CHECK_EQ(sync["time"]["epoch"].as<int64_t>(), real.epoch_s);
  auto missing = parse(m.api("GET", "/cp/api/state", "", "", cptest::no_time(), after_ms + 2000U).body);
  CHECK(!missing["time"]["valid"].as<bool>());
  CHECK_EQ(parse(store.data["clock"])["epoch"].as<int64_t>(), real.epoch_s);
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  auto restart = parse(rebooted.api("GET", "/cp/api/state", "", "", cptest::no_time(), 1500U).body);
  CHECK(restart["time"]["valid"].as<bool>() && restart["time"]["est"].as<bool>());
  CHECK_EQ(restart["time"]["epoch"].as<int64_t>(), real.epoch_s + 1);
}

TEST_CASE("source freshness: cambiar entidad invalida dato y VPD; renombrar conserva lectura") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.70", "original", false, 0);
  const auto confirm = [&](const std::string &body, uint32_t ms) {
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), ms).status, 200);
  };
  confirm(R"({"id":"original","new_id":"equipo","links":[{"entity":"sensor/Temp A","key":"clima/temp"},{"entity":"sensor/HR A","key":"clima/rh"}]})", 0);
  m.room().on_sensor("clima/temp", 20, 1000, at(10, 0));
  m.room().on_sensor("clima/rh", 60, 1000, at(10, 0));
  m.tick(at(10, 0), 1000);
  float value = 0;
  CHECK(m.room().signals().get("clima/vpd", 1001, value));
  confirm(R"({"id":"equipo","new_id":"otro_nombre","links":[{"entity":"sensor/Temp A","key":"clima/temp"},{"entity":"sensor/HR A","key":"clima/rh"}]})", 1001);
  CHECK(m.room().signals().get("clima/temp", 1001, value));
  CHECK_NEAR(value, 20, .001);
  confirm(R"({"id":"otro_nombre","links":[{"entity":"sensor/Temp B","key":"clima/temp"},{"entity":"sensor/HR A","key":"clima/rh"}]})", 1002);
  CHECK(!m.room().signals().get("clima/temp", 1002, value));
  CHECK(!m.room().signals().get("clima/vpd", 1002, value));
  CHECK(m.room().signals().get("clima/rh", 1002, value));
  m.room().on_sensor("clima/temp", 25, 1003, at(10, 0));
  m.tick(at(10, 0), 1003);
  CHECK(m.room().signals().get("clima/temp", 1003, value));
  CHECK_NEAR(value, 25, .001);
  CHECK(m.room().signals().get("clima/vpd", 1003, value));
}

TEST_CASE("source freshness: reasignar clave a otro dispositivo exige lectura nueva") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.70", "primero", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"primero","links":[{"entity":"sensor/Temp","key":"clima/temp"}]})", at(10, 0), 0).status, 200);
  m.room().on_sensor("clima/temp", 20, 1000, at(10, 0));
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"primero","links":[]})", at(10, 0), 1001).status, 200);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.71", "segundo", false, 1001);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"segundo","links":[{"entity":"sensor/Temp","key":"clima/temp"}]})", at(10, 0), 1002).status, 200);
  float value = 0;
  CHECK(!m.room().signals().get("clima/temp", 1002, value));
  m.room().on_sensor("clima/temp", 25, 1003, at(10, 0));
  CHECK(m.room().signals().get("clima/temp", 1003, value));
  CHECK_NEAR(value, 25, .001);
}

TEST_CASE("nombres de puntos: renombrar el id conserva slots, nombre y source") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.25", "modulo-sht-1", false, 0);
  m.on_discovered(DriverKind::TASMOTA, "192.168.1.26", "modulo-sht-2", false, 0);
  const std::string clima1 = R"({"id":"modulo-sht-1","new_id":"clima1","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},{"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"},
    {"entity":"SHT_B.Temperature","key":"clima1/sht-b/temp"},{"entity":"SHT_B.Humidity","key":"clima1/sht-b/rh"}]})";
  const std::string clima2 = R"({"id":"modulo-sht-2","new_id":"clima2","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"clima2/sht-a/temp"},{"entity":"SHT_A.Humidity","key":"clima2/sht-a/rh"},
    {"entity":"SHT_B.Temperature","key":"clima2/sht-b/temp"},{"entity":"SHT_B.Humidity","key":"clima2/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima1, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", clima2, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 200);
  const std::string controller = R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":["clima1/sht-a","clima1/sht-b"]},"band":5,"targets":[{"phase":"vege","day":60,"night":60}],"outputs":[]}]})";
  CHECK_EQ(m.api("POST", "/cp/api/controllers", "", controller, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-name", "", R"({"point":"clima1/sht-a","name":"Clima arriba"})", at(10, 0), 0).status, 200);

  // new_id renombra el equipo; las keys que identifican los puntos quedan iguales.
  const std::string renamed = R"({"id":"clima1","new_id":"clima1-renombrado","kind":"clima","links":[
    {"entity":"SHT_A.Temperature","key":"clima1/sht-a/temp"},{"entity":"SHT_A.Humidity","key":"clima1/sht-a/rh"},
    {"entity":"SHT_B.Temperature","key":"clima1/sht-b/temp"},{"entity":"SHT_B.Humidity","key":"clima1/sht-b/rh"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", renamed, at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/point-slots", "", "{}", at(10, 0), 0).status, 200);

  const auto devices = parse(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  bool found = false;
  std::set<std::string> links;
  for (JsonObjectConst device : devices["devices"].as<JsonArrayConst>()) {
    if (device["id"].as<std::string>() != "clima1-renombrado") continue;
    found = true;
    for (JsonObjectConst link : device["links"].as<JsonArrayConst>())
      links.insert(link["key"].as<std::string>() + "|" + link["entity"].as<std::string>());
  }
  CHECK(found);
  const std::set<std::string> expected_links = {
      "clima1/sht-a/temp|SHT_A.Temperature", "clima1/sht-a/rh|SHT_A.Humidity",
      "clima1/sht-b/temp|SHT_B.Temperature", "clima1/sht-b/rh|SHT_B.Humidity"};
  CHECK(links == expected_links);

  const auto state = parse(m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  for (const auto &expected : std::vector<std::tuple<std::string, std::string, std::string>>{
           {"clima1/sht-a", "clima1-renombrado", "A"}, {"clima1/sht-b", "clima1-renombrado", "B"},
           {"clima2/sht-a", "clima2", "A"}, {"clima2/sht-b", "clima2", "B"}}) {
    CHECK_EQ(state["point_slots"][std::get<0>(expected)]["device"].as<std::string>(), std::get<1>(expected));
    CHECK_EQ(state["point_slots"][std::get<0>(expected)]["slot"].as<std::string>(), std::get<2>(expected));
  }
  CHECK_EQ(state["point_names"]["clima1/sht-a"].as<std::string>(), std::string("Clima arriba"));
  const auto controllers = parse(m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body);
  CHECK_EQ(controllers["controllers"][0]["source"]["points"][0].as<std::string>(), std::string("clima1/sht-a"));
  CHECK_EQ(controllers["controllers"][0]["source"]["points"][1].as<std::string>(), std::string("clima1/sht-b"));

  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  const auto restored = parse(restarted.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  CHECK_EQ(restored["point_slots"]["clima1/sht-a"]["device"].as<std::string>(), std::string("clima1-renombrado"));
  CHECK_EQ(restored["point_names"]["clima1/sht-a"].as<std::string>(), std::string("Clima arriba"));
  const auto restored_controllers = parse(restarted.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body);
  CHECK_EQ(restored_controllers["controllers"][0]["source"]["points"][0].as<std::string>(), std::string("clima1/sht-a"));
}

TEST_CASE("baja: un equipo dado de baja no vuelve como nuevo con su anuncio mDNS") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK(m.registry().find("cp-clima") == nullptr);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 1000);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 300000);  // callado un rato: igual no vuelve
  CHECK(m.registry().devices().empty());
}

TEST_CASE("baja: el alta a mano con un nombre dado de baja lo saca de la lista") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK(m.registry().decommissioned("cp-clima"));
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"esphome","host":"192.168.1.31","id":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK(!m.registry().decommissioned("cp-clima"));
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.31", "cp-clima", true, 1000);
  CHECK_EQ(m.registry().find("cp-clima")->host, std::string("192.168.1.31"));
}

TEST_CASE("baja: volver a agregar saca el nombre de la lista y el anuncio lo trae como nuevo") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/remove", "", R"({"id":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restore", "", R"({"name":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restore", "", R"({"name":"cp-clima"})", at(10, 0), 0).status, 404);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 1000);
  const Device *d = m.registry().find("cp-clima");
  CHECK(d != nullptr);
  if (d != nullptr)
    CHECK(d->status == DeviceStatus::NEW);
}

TEST_CASE("baja: la lista de dados de baja sobrevive al reinicio y al respaldo") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  master.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/remove", "", R"({"id":"cp-clima"})", at(10, 0), 0).status, 200);
  CHECK_EQ(parse(store.data["devices"])["dados_de_baja"].size(), 1U);
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  CHECK(rebooted.registry().decommissioned("cp-clima"));
  rebooted.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 1000);
  CHECK(rebooted.registry().devices().empty());
  auto backup = parse(master.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  CHECK_EQ(backup["config"]["devices"]["dados_de_baja"].size(), 1U);
  MemStore restored_store;
  Master restored(&restored_store, nullptr, nullptr);
  restored.begin();
  std::string raw_backup;
  serializeJson(backup, raw_backup);
  CHECK_EQ(restored.api("POST", "/cp/api/backup", "", raw_backup, at(10, 0), 0).status, 200);
  CHECK(restored.registry().decommissioned("cp-clima"));
}

TEST_CASE("baja: un zigbee dado de baja no vuelve con el anuncio del bridge y un alta por nombre sí") {
  DeviceRegistry reg;
  reg.decommission("zb-luz");
  CHECK(reg.decommissioned("zb-luz"));
  CHECK(!reg.discovered(DriverKind::ZIGBEE2MQTT, "0x00158d0001", "zb-luz", false, 0, 1883));
  CHECK(reg.devices().empty());
  CHECK(reg.add_manual(DriverKind::ESPHOME, "192.168.1.40", "zb-luz"));
  CHECK(!reg.decommissioned("zb-luz"));
}

TEST_CASE("equipos: reiniciar desde la tarjeta manda el reinicio de cada driver; sin respuesta igual; Zigbee, nuevo o inexistente no") {
  MemStore store;
  store.data["devices"] = R"({"devices":[
    {"id":"nodo","driver":"esphome","host":"192.0.2.80","port":80,"status":"confirmed","links":[]},
    {"id":"shelly","driver":"shelly","host":"192.0.2.81","port":80,"status":"confirmed","links":[]},
    {"id":"tasmota","driver":"tasmota","host":"192.0.2.82","port":80,"status":"confirmed","links":[]},
    {"id":"luz","driver":"zigbee2mqtt","host":"0x00158d0001","port":1883,"status":"confirmed","links":[],"exposes":[]},
    {"id":"nuevo","driver":"tasmota","host":"192.0.2.83","port":80,"status":"new","links":[]}
  ]})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.take_outbox();
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"nodo"})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"shelly"})", at(10, 0), 0).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"tasmota"})", at(10, 0), 0).status, 200);
  const auto out = m.take_outbox();
  std::vector<std::string> sent;
  for (const auto &r : out)
    if (r.purpose == HttpRequest::Purpose::COMMAND) sent.push_back(r.device + " " + r.method + " " + r.path);
  CHECK_EQ(sent.size(), 3U);
  if (sent.size() == 3) {
    CHECK_EQ(sent[0], std::string("nodo POST /button/Reiniciar/press"));
    CHECK_EQ(sent[1], std::string("shelly GET /rpc/Shelly.Reboot"));
    CHECK_EQ(sent[2], std::string("tasmota GET /cm?cmnd=Restart%201"));
  }
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"luz"})", at(10, 0), 0).status, 400);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"nuevo"})", at(10, 0), 0).status, 409);
  CHECK_EQ(m.api("POST", "/cp/api/devices/restart", "", R"({"id":"fantasma"})", at(10, 0), 0).status, 404);
  CHECK(m.take_outbox().empty());
}
