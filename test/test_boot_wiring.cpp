// Arranque y cableado: qué queda tras un reinicio con config rota o a medias.
#include <map>
#include <string>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

namespace {
using namespace cp;
using cptest::at;

struct BootStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &s, std::string &v) override {
    auto i = data.find(s);
    if (i == data.end()) return false;
    v = i->second;
    return true;
  }
  bool save(const std::string &s, const std::string &v) override { data[s] = v; return true; }
};

void seed_probe(BootStore &store) {
  store.data["devices"] = R"({"devices":[{"id":"probe","driver":"esphome","host":"192.0.2.28",
    "status":"confirmed","room":"Sala","links":[{"entity":"sensor/Humedad","key":"probe/moisture"}]}]})";
}

const char *kValidRule =
    R"({"id":"aviso","when":{"kind":"sensor","key":"probe/moisture","compare":"below","value":50,"hysteresis_pct":5},"do":[{"kind":"notify","text":"seco"}]})";

TEST_CASE("BOOT control: regla valida sola en seccion si arranca") {
  BootStore store;
  store.data["rules"] = std::string("{\"rules\":[") + kValidRule + "]}";
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto got = m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0);
  std::printf("      BOOT0 control rules=%s\n", got.body.substr(0, 160).c_str());
  CHECK(got.body.find("\"id\":\"aviso\"") != std::string::npos);
}

// Ajustes guardados ilegibles dejan la contraseña de fábrica: estos casos la mandan.
const std::string kFab = "Basic " + base64_encode("admin:canopilot");

TEST_CASE("BOOT config corrupta: una edicion posterior sobrevive al reinicio") {
  BootStore store;
  store.data["config"] = "{\"format\":\"canopilot-config\",\"versi";  // blob cortado por un corte de luz
  Master first(&store, nullptr, nullptr);
  first.begin();
  CHECK(first.registry().add_manual(DriverKind::ESPHOME, "192.0.2.28", "probe"));
  CHECK(first.registry().confirm("probe", "probe", "Sala", "clima", {{"sensor/Humedad", "probe/moisture", ""}}));
  auto saved = first.api("POST", "/cp/api/rules", "", std::string("{\"rules\":[") + kValidRule + "]}", at(10, 0), 0, kFab);
  CHECK_EQ(saved.status, 200);
  auto before = first.api("GET", "/cp/api/rules", "", "", at(10, 0), 0, kFab);
  std::printf("      BOOT1a antes del reinicio rules=%s\n", before.body.substr(0, 160).c_str());
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  auto after = restarted.api("GET", "/cp/api/rules", "", "", at(10, 0), 0, kFab);
  std::printf("      BOOT1b tras reinicio rules=%s\n", after.body.substr(0, 160).c_str());
  CHECK(after.body.find("\"id\":\"aviso\"") != std::string::npos);
}

TEST_CASE("BOOT reglas en seccion: una regla rota tira todas sin aviso") {
  BootStore store;
  store.data["rules"] = std::string("{\"rules\":[") + kValidRule + ",{\"id\":\"roto\",\"do\":[]}]}";
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto got = m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0);
  std::printf("      BOOT2 rules tras arranque=%s\n", got.body.substr(0, 160).c_str());
  CHECK(got.body.find("\"id\":\"aviso\"") != std::string::npos);
  CHECK(!m.config_errors().empty());
}

static std::string devices_json(const char *driver) {
  return std::string("{\"devices\":[{\"id\":\"riego1\",\"host\":\"127.0.0.1\",\"port\":80,\"driver\":\"esphome\",\"room\":\"Sala\",") +
         "\"status\":\"confirmed\",\"cp_node\":false,\"links\":[{\"entity\":\"switch/Bomba\",\"key\":\"riego1/bomba\",\"role\":\"bomba\"}]}," +
         "{\"id\":\"luz1\",\"host\":\"127.0.0.2\",\"port\":80,\"driver\":\"" + driver + "\",\"room\":\"Sala\"," +
         "\"status\":\"confirmed\",\"cp_node\":false,\"links\":[{\"entity\":\"switch/Luz\",\"key\":\"luz1/out\",\"role\":\"luz\"}]}]}";
}

TEST_CASE("BOOT control: dispositivo bien escrito llega a la config de la sala") {
  BootStore store;
  store.data["devices"] = devices_json("esphome");
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.room().config().output_sources.count("luz1/out"), 1u);
}

TEST_CASE("BOOT dispositivo con driver mal escrito: queda con error, sin salida y en el respaldo") {
  BootStore store;
  store.data["devices"] = devices_json("esphme");  // typo en el driver: el equipo no entra al registro
  Master m(&store, nullptr, nullptr);
  m.begin();
  std::printf("      BOOT3 outputs en config=%zu\n", m.room().config().output_sources.size());
  // Sin driver no hay link de salida.
  CHECK_EQ(m.room().config().output_sources.count("luz1/out"), 0u);
  CHECK(!m.config_errors().empty());
  auto backup = m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0);
  CHECK(backup.body.find("\"id\":\"luz1\"") != std::string::npos);
}

// ---- Pulso de CO2 y controladores opuestos al arrancar ----

static std::string calef_json() {
  return R"JSON({"id":"calef","variable":"temp","source":{"op":"single","points":["t1"]},"targets":[{"phase":"vege","day":22,"night":22}],"band":1,"outputs":[{"role":"calefactor","direction":"raises"}]})JSON";
}

static std::string aire_json(bool habilitado) {
  return std::string(R"JSON({"id":"aire","variable":"temp","source":{"op":"single","points":["t1"]},"targets":[{"phase":"vege","day":20,"night":20}],"band":1,"outputs":[{"role":"extractor","direction":"lowers"}],"enabled":)JSON") +
         (habilitado ? "true" : "false") + "}";
}

static std::string co2_json(const char *pulso_s) {
  return std::string(R"JSON({"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":1200,"night":1200}],"band":100,"outputs":[{"role":"co2_valvula","direction":"raises"}],"pulse_s":)JSON") +
         pulso_s + ",\"wait_s\":60}";
}

static std::string controllers_doc(const std::string &items) { return "{\"controllers\":[" + items + "]}"; }

static bool hay_config_error(const Master &m, const char *texto) {
  for (const auto &e : m.config_errors())
    if (e.find(texto) != std::string::npos) return true;
  return false;
}

TEST_CASE("arranque: todos los ids de dispositivo duplicados se aíslan y los demás quedan activos") {
  BootStore store;
  const auto device = [](const char *id, const char *host, const char *key) {
    return std::string(R"({"id":")") + id + R"(","host":")" + host +
           R"(","port":80,"driver":"esphome","status":"confirmed","room":"Sala","links":[{"entity":"switch/Salida","key":")" +
           key + R"(","role":"deshumidificador"}]})";
  };
  store.data["devices"] = std::string("{\"devices\":[") +
      device("duplicate", "192.168.1.10", "duplicate1/out") + "," +
      device("duplicate", "192.168.1.11", "duplicate2/out") + "," +
      device("duplicate", "192.168.1.12", "duplicate3/out") + "," +
      device("healthy", "192.168.1.13", "healthy/out") + "]}";

  Master m(&store, nullptr, nullptr);
  m.begin();
  const ApiResponse listed = m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0);
  CHECK(listed.body.find(R"("id":"duplicate")") == std::string::npos);
  CHECK(listed.body.find(R"("id":"healthy")") != std::string::npos);
  CHECK_EQ(m.room().config().output_sources.count("healthy/out"), 1U);
  CHECK_EQ(m.room().config().output_sources.count("duplicate1/out"), 0U);
  CHECK_EQ(m.room().config().output_sources.count("duplicate2/out"), 0U);
  CHECK_EQ(m.room().config().output_sources.count("duplicate3/out"), 0U);
  CHECK(hay_config_error(m, "id duplicado duplicate"));

  const ApiResponse state = m.api("GET", "/cp/api/state", "", "", at(10, 0), 0);
  CHECK(state.body.find("devices: se aislaron todos los dispositivos con id duplicado duplicate") != std::string::npos);
}

TEST_CASE("arranque: un duplicado con driver inválido también aísla el ID válido homónimo") {
  BootStore store;
  const std::string good =
      R"({"id":"mixed","host":"192.168.1.10","port":80,"driver":"esphome","status":"confirmed","room":"Sala","links":[{"entity":"switch/Salida","key":"mixed/out","role":"deshumidificador"}]})";
  const std::string bad =
      R"({"id":"mixed","host":"192.168.1.11","port":80,"driver":"unknown","status":"confirmed","room":"Sala","links":[]})";
  store.data["devices"] = std::string("{\"devices\":[") + good + "," + bad + "]}";

  Master m(&store, nullptr, nullptr);
  m.begin();
  const ApiResponse listed = m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0);
  CHECK(listed.body.find(R"("id":"mixed")") == std::string::npos);
  CHECK_EQ(m.room().config().output_sources.count("mixed/out"), 0U);
  CHECK(hay_config_error(m, "id duplicado mixed"));
}
TEST_CASE("BOOT CO2 con pulso de 700 s en la seccion: se carga recortado a 600 y el aviso va a config_errors") {
  BootStore store;
  store.data["controllers"] = controllers_doc(co2_json("700") + "," + calef_json());
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto got = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0);
  CHECK(got.body.find("\"id\":\"co2\"") != std::string::npos);
  CHECK(got.body.find("\"id\":\"calef\"") != std::string::npos);
  CHECK(got.body.find("\"pulse_s\":600") != std::string::npos);
  CHECK(got.body.find("\"pulse_s\":700") == std::string::npos);
  CHECK(hay_config_error(m, "600 s"));
}

TEST_CASE("BOOT CO2 con pulso de 700 s en el respaldo: el arranque cae a secciones, recorta y no pierde el controlador") {
  BootStore store;
  store.data["devices"] = R"JSON({"devices":[{"id":"extr1","host":"127.0.0.3","port":80,"driver":"esphome","room":"Sala","status":"confirmed","cp_node":false,"links":[{"entity":"switch/Extractor","key":"extr1/out","role":"extractor"}]},{"id":"gas","host":"127.0.0.4","port":80,"driver":"esphome","room":"Sala","status":"confirmed","cp_node":false,"links":[{"entity":"sensor/CO2","key":"co2a/co2","role":""},{"entity":"sensor/T","key":"t1/temp","role":""}]}]})JSON";  // El POST de CO2 exige un equipo con rol extractor y un sensor de CO2
  Master first(&store, nullptr, nullptr);
  first.begin();
  auto saved = first.api("POST", "/cp/api/controllers", "", controllers_doc(co2_json("30") + "," + calef_json()), at(10, 0), 0);
  CHECK_EQ(saved.status, 200);
  std::string backup = first.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body;
  const std::string viejo = "\"pulse_s\":30";
  const size_t pos = backup.find(viejo);
  CHECK(pos != std::string::npos);
  if (pos != std::string::npos) backup.replace(pos, viejo.size(), "\"pulse_s\":700");
  store.data["config"] = backup;  // el respaldo guardado con 700 s: restore_ lo rechaza y el arranque va por secciones
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  auto got = restarted.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0);
  CHECK(got.body.find("\"id\":\"co2\"") != std::string::npos);
  CHECK(got.body.find("\"id\":\"calef\"") != std::string::npos);
  CHECK(got.body.find("\"pulse_s\":600") != std::string::npos);
  CHECK(got.body.find("\"pulse_s\":700") == std::string::npos);
  CHECK(hay_config_error(restarted, "600 s"));
}

// Un pulso de CO2 que redondea a 0 ms no corta nada; no se carga ni se guarda.
TEST_CASE("BOOT CO2 barrido de pulse_s: ningun controlador de CO2 queda cargado con pulso fuera de (0, 600]") {
  const char *casos[] = {"700", "600.5", "600.0000001", "601", "1e39", "100000", R"RAW("45")RAW", "-5", "0", "0.0004", "true", "null", "600", "60", "30", "5"};
  for (const char *c : casos) {
    BootStore store;
    store.data["controllers"] = controllers_doc(co2_json(c));
    Master m(&store, nullptr, nullptr);
    m.begin();
    const std::string got = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body;
    if (got.find("\"id\":\"co2\"") == std::string::npos) continue;  // rechazado: no hay controlador que revisar
    JsonDocument d;
    CHECK(!deserializeJson(d, got));
    const float ps = d["controllers"][0]["pulse_s"].as<float>();
    CHECK(ps > 0.0f);
    CHECK(ps <= 600.0f);
  }
}

TEST_CASE("BOOT CO2 con pulso de 0.0004 s en el POST: se rechaza con 400 y no queda guardado") {
  BootStore store;
  store.data["devices"] = R"JSON({"devices":[{"id":"extr1","host":"127.0.0.3","port":80,"driver":"esphome","room":"Sala","status":"confirmed","cp_node":false,"links":[{"entity":"switch/Extractor","key":"extr1/out","role":"extractor"}]}]})JSON";
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto saved = m.api("POST", "/cp/api/controllers", "", controllers_doc(co2_json("0.0004")), at(10, 0), 0);
  CHECK_EQ(saved.status, 400);
  const std::string got = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body;
  CHECK(got.find("\"id\":\"co2\"") == std::string::npos);
}

// Persistencia: un blob guardado a mano con 0.0004 no vuelve al reiniciar como controlador de CO2 con pulso 0.
TEST_CASE("BOOT CO2 con pulso de 0.0004 s en el blob guardado: tras reiniciar no hay controlador de CO2 con pulso_s <= 0 ni pulse_ms == 0") {
  BootStore store;
  store.data["controllers"] = controllers_doc(co2_json("0.0004"));
  Master first(&store, nullptr, nullptr);
  first.begin();
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  for (const auto &c : restarted.room().config().controllers) {
    if (c.variable != Variable::CO2) continue;
    CHECK(c.pulse_ms != 0);
  }
  const std::string got = restarted.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0).body;
  if (got.find("\"variable\":\"co2\"") == std::string::npos) return;  // no quedo ningun controlador de CO2
  JsonDocument d;
  CHECK(!deserializeJson(d, got));
  CHECK(d["controllers"][0]["pulse_s"].as<float>() > 0.0f);
}

TEST_CASE("BOOT controladores opuestos en la seccion: se cargan los dos y el par va a config_errors") {
  BootStore store;
  store.data["controllers"] = controllers_doc(calef_json() + "," + aire_json(true));
  Master m(&store, nullptr, nullptr);
  m.begin();
  auto got = m.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0);
  CHECK(got.body.find("\"id\":\"calef\"") != std::string::npos);
  CHECK(got.body.find("\"id\":\"aire\"") != std::string::npos);
  CHECK(hay_config_error(m, "se pisan"));
}

TEST_CASE("BOOT controladores opuestos en el respaldo: se cargan los dos y el par va a config_errors") {
  BootStore store;
  Master first(&store, nullptr, nullptr);
  first.begin();
  // Fuente confirmada: el POST también comprueba la magnitud por catálogo.
  Device sensor; sensor.id = "t1"; sensor.driver = DriverKind::ESPHOME; sensor.status = DeviceStatus::CONFIRMED;
  sensor.room = "Sala"; sensor.host = "127.0.0.5"; sensor.links = {{"sensor/T", "t1/temp", ""}};
  first.registry().replace_all({sensor});
  // Al guardar el par se acepta porque el aire está deshabilitado; el respaldo lo vuelve a habilitar.
  auto saved = first.api("POST", "/cp/api/controllers", "", controllers_doc(calef_json() + "," + aire_json(false)), at(10, 0), 0);
  CHECK_EQ(saved.status, 200);
  std::string backup = first.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body;
  const std::string apagado = "\"enabled\":false";
  const size_t pos = backup.find(apagado);
  CHECK(pos != std::string::npos);
  if (pos != std::string::npos) backup.replace(pos, apagado.size(), "\"enabled\":true");
  store.data["config"] = backup;
  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  auto got = restarted.api("GET", "/cp/api/controllers", "", "", at(10, 0), 0);
  CHECK(got.body.find("\"id\":\"calef\"") != std::string::npos);
  CHECK(got.body.find("\"id\":\"aire\"") != std::string::npos);
  CHECK(hay_config_error(restarted, "se pisan"));
}

TEST_CASE("BOOT /cp/api/state trae version: \"dev\" sin CP_VERSION (el sim la define con tools/version.sh)") {
  BootStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  const ApiResponse state = m.api("GET", "/cp/api/state", "", "", at(10, 0), 0);
  CHECK(state.body.find(R"("version":"dev")") != std::string::npos);
}

// Respaldo de un master recién hecho, con una regla, en el formato que se pida.
static std::string backup_with_rule(int format) {
  BootStore scratch;
  seed_probe(scratch);
  Master m(&scratch, nullptr, nullptr);
  m.begin();
  m.api("POST", "/cp/api/rules", "", std::string("{\"rules\":[") + kValidRule + "]}", at(10, 0), 0);
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body);
  doc["version"] = format;
  std::string out;
  serializeJson(doc, out);
  return out;
}

static bool has_error(const Master &m, const std::string &text) {
  for (const auto &e : m.config_errors())
    if (e.find(text) != std::string::npos) return true;
  return false;
}

TEST_CASE("BOOT config guardada de un formato más nuevo: no se carga ni se pisa") {
  BootStore store;
  store.data["config"] = backup_with_rule(2);  // la dejó un master más nuevo; se volvió al binario anterior
  const std::string guardada = store.data["config"];
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK(m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0, kFab).body.find("\"id\":\"aviso\"") == std::string::npos);
  CHECK(has_error(m, "más nueva"));
  const ApiResponse edit = m.api("POST", "/cp/api/rules", "", "{\"rules\":[]}", at(10, 0), 0, kFab);
  CHECK_EQ(edit.status, 500);
  CHECK(edit.body.find("más nueva") != std::string::npos);
  CHECK_EQ(store.data["config"], guardada);
}

TEST_CASE("BOOT secciones sueltas de un formato más nuevo: no se cargan ni se pisan") {
  BootStore store;
  store.data["formato"] = "{\"version\":2}";
  store.data["rules"] = std::string("{\"rules\":[") + kValidRule + "]}";
  const std::string guardadas = store.data["rules"];
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK(m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0).body.find("\"id\":\"aviso\"") == std::string::npos);
  CHECK(has_error(m, "más nueva"));
  CHECK_EQ(m.api("POST", "/cp/api/rules", "", "{\"rules\":[]}", at(10, 0), 0).status, 500);
  CHECK_EQ(store.data["rules"], guardadas);
}

TEST_CASE("BOOT secciones sueltas sin formato: son del 1 y cargan") {
  BootStore store;
  seed_probe(store);
  store.data["formato"] = "{\"version\":1}";
  store.data["rules"] = std::string("{\"rules\":[") + kValidRule + "]}";
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK(m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0).body.find("\"id\":\"aviso\"") != std::string::npos);
  CHECK(m.config_errors().empty());
}

TEST_CASE("RESPALDO de un formato más nuevo: lo rechaza diciendo por qué; uno del suyo destraba el guardado") {
  BootStore store;
  store.data["config"] = backup_with_rule(2);
  Master m(&store, nullptr, nullptr);
  m.begin();
  const ApiResponse newer = m.api("POST", "/cp/api/backup", "", backup_with_rule(2), at(10, 0), 0, kFab);
  CHECK_EQ(newer.status, 400);
  CHECK(newer.body.find("más nueva") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/backup", "", backup_with_rule(1), at(10, 0), 0, kFab).status, 200);
  CHECK(m.api("GET", "/cp/api/rules", "", "", at(10, 0), 0, kFab).body.find("\"id\":\"aviso\"") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/rules", "", "{\"rules\":[]}", at(10, 0), 0, kFab).status, 200);
  JsonDocument saved;
  deserializeJson(saved, store.data["config"]);
  CHECK_EQ(saved["version"].as<int>(), 1);
}

// Hasta la 0.9.1 la sala de fábrica se llamaba «cuarto»: arranca como «Sala» y sus equipos la siguen.
static std::string luz_en(const std::string &room) {
  return R"({"devices":[{"id":"luz1","host":"127.0.0.2","port":80,"driver":"esphome","room":")" + room +
         R"(","status":"confirmed","cp_node":false,"links":[{"entity":"switch/Luz","key":"luz1/out","role":"luz"}]}]})";
}

TEST_CASE("BOOT sala de fábrica guardada como «cuarto»: arranca como «Sala», con sus equipos, y se guarda") {
  BootStore store;
  store.data["room"] = R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})";
  store.data["devices"] = luz_en("cuarto");
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK(m.config_errors().empty());
  CHECK_EQ(m.room().config().id, std::string("Sala"));
  CHECK_EQ(m.room().config().output_sources.count("luz1/out"), 1u);
  m.tick(at(10, 0), 0);
  CHECK(store.data["room"].find("\"id\":\"Sala\"") != std::string::npos);
  CHECK(store.data["devices"].find("\"room\":\"Sala\"") != std::string::npos);
}

TEST_CASE("BOOT sin sala guardada: los equipos de «cuarto» pasan a la sala de fábrica") {
  BootStore store;
  store.data["devices"] = luz_en("cuarto");
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.room().config().id, std::string("Sala"));
  m.tick(at(10, 0), 0);
  CHECK_EQ(store.data["devices"].find("\"room\":\"cuarto\""), std::string::npos);
  CHECK(store.data["devices"].find("\"room\":\"Sala\"") != std::string::npos);
}

TEST_CASE("BOOT una sala con otro nombre no se lleva a los equipos de «cuarto»") {
  BootStore store;
  store.data["room"] = R"({"id":"carpa1","light_mode":"schedule","on_lux":100,"off_lux":50})";
  store.data["devices"] = luz_en("cuarto");
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.room().config().id, std::string("carpa1"));
  CHECK(m.api("GET", "/cp/api/backup", "", "", at(10, 0), 0).body.find("\"room\":\"cuarto\"") != std::string::npos);
  m.tick(at(10, 0), 0);
  CHECK_EQ(store.data["devices"], luz_en("cuarto"));
}

TEST_CASE("BOOT respaldo completo con la sala «cuarto»: arranca como «Sala», con sus equipos") {
  BootStore viejo;
  viejo.data["devices"] = luz_en("Sala");
  Master antes(&viejo, nullptr, nullptr);
  antes.begin();
  CHECK_EQ(antes.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"schedule","on_lux":100,"off_lux":50})",
                     at(10, 0), 0).status, 200);
  const ApiResponse backup = antes.api("GET", "/cp/api/backup", "", "", at(10, 0), 0);
  CHECK_EQ(backup.status, 200);
  CHECK(backup.body.find("\"room\":\"cuarto\"") != std::string::npos);
  BootStore store;
  store.data["config"] = backup.body;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.room().config().id, std::string("Sala"));
  CHECK_EQ(m.room().config().output_sources.count("luz1/out"), 1u);
}

}  // namespace
