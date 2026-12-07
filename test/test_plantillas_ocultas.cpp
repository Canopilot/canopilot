// Reglas y atajos de fábrica nombran salidas que una sala nueva no tiene: quedan como plantillas ocultas.
// No salen por GET /rules ni /shortcuts mientras estén sin tocar y falte algo que usan; guardar el resto las conserva y
// aparecen solas cuando existe todo lo que usan.
#include <map>
#include <ArduinoJson.h>

#include "harness.h"
#include "configured_store.h"
#include "fakes.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &value) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    value = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

struct Link { const char *entity, *key, *role; };

std::string get(Master &m, const char *path) { return m.api("GET", path, "", "", at(12, 0), 0).body; }
int post(Master &m, const char *path, const std::string &body) { return m.api("POST", path, "", body, at(12, 0), 0).status; }

// Confirma el nodo de potencia con exactamente estas salidas.
void confirm_power(Master &master, const std::vector<Link> &links) {
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.10", "cp-potencia", false, 0);
  JsonDocument doc;
  doc["id"] = "cp-potencia";
  doc["kind"] = "potencia";
  auto list = doc["links"].to<JsonArray>();
  for (const auto &l : links) {
    auto link = list.add<JsonObject>();
    link["entity"] = l.entity; link["key"] = l.key;
    if (l.role[0] != '\0') link["role"] = l.role;
  }
  std::string body;
  serializeJson(doc, body);
  CHECK_EQ(post(master, "/cp/api/devices/confirm", body), 200);
}

void confirm_sensor(Master &master) {
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.11", "clima1", false, 0);
  CHECK_EQ(post(master, "/cp/api/devices/confirm",
      R"({"id":"clima1","kind":"clima","links":[{"entity":"sensor/Lux","key":"clima1/bh1750_23/lux"}]})"), 200);
}

const Link kLamparas{"switch/Lamparas", "cp-potencia/lamparas", ""};
const Link kDim{"light/Luces dim", "cp-potencia/luces_dim", "luz"};
const Link kExtractor{"switch/Extractor", "cp-potencia/extractor", "extractor"};
const Link kVentilador{"switch/Ventilador", "cp-potencia/ventilador", "ventilador"};
// Sin rol «co2»: ese rol exige que el equipo publique «CO2 tope por hora». La clave que termina en /co2 es salida de CO2 igual.
const Link kCo2{"switch/CO2", "cp-potencia/co2", ""};

// Los ids de la lista de la API, en orden y separados por coma.
std::string ids(Master &master, const char *path, const char *list) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, get(master, path)));
  std::string out;
  for (JsonObject item : doc[list].as<JsonArray>()) out += (out.empty() ? "" : ",") + item["id"].as<std::string>();
  return out;
}

// La configuración que se guarda en el almacén (lo que GET ya no devuelve entera).
JsonDocument saved(Master &master, const char *section) {
  JsonDocument backup, out;
  CHECK(!deserializeJson(backup, get(master, "/cp/api/backup")));
  out.set(backup["config"][section]);
  return out;
}

const char *kPropia = R"({"rules":[{"id":"aviso","name":"Aviso","enabled":false,"when":{"kind":"light","light":"off"},"do":[{"kind":"notify","text":"x"}]}]})";
const char *kAtajoPropio = R"({"shortcuts":[{"id":"mio","name":"Mio","minutes":10,"actions":[{"target":"luz","do":"off"}]}]})";
}  // namespace

TEST_CASE("plantillas ocultas: una sala nueva no lista reglas ni atajos de fábrica") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string(""));
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string(""));
  JsonDocument state;
  CHECK(!deserializeJson(state, get(master, "/cp/api/state")));
  CHECK_EQ(state["config_errors"].size(), 0U);
}

TEST_CASE("plantillas ocultas: aparecen solas cuando existe todo lo que usan") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string(""));
  confirm_power(master, {kDim, kLamparas});
  // Lámparas antes del día sólo usa Lámparas; Fuga de luz espera además el sensor de luz.
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string("lamparas-antes-del-dia"));
  confirm_sensor(master);
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string("fuga-de-luz,lamparas-antes-del-dia"));
  // Atajos: «Fumigar» nombra CO₂, extractor, ventilador y luz; «Estoy en el cuarto» sólo CO₂.
  confirm_power(master, {kDim, kLamparas, kExtractor, kVentilador});
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string(""));
  confirm_power(master, {kDim, kLamparas, kExtractor, kCo2});
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string("presencia"));
  confirm_power(master, {kDim, kLamparas, kExtractor, kVentilador, kCo2});
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string("presencia,fumigar"));
  // Con la salida a mano vuelven a esconderse: no son lo que el usuario guardó.
  confirm_power(master, {kDim, kLamparas, kExtractor, kVentilador});
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string(""));
}

TEST_CASE("plantillas ocultas: guardar lo visible las conserva para cuando existan") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  CHECK_EQ(post(master, "/cp/api/rules", kPropia), 200);
  CHECK_EQ(post(master, "/cp/api/shortcuts", kAtajoPropio), 200);
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string("aviso"));
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string("mio"));
  CHECK(master.config_errors().empty());
  confirm_power(master, {kDim, kLamparas, kExtractor, kVentilador, kCo2});
  confirm_sensor(master);
  CHECK_EQ(ids(master, "/cp/api/rules", "rules"), std::string("aviso,fuga-de-luz,lamparas-antes-del-dia"));
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string("mio,presencia,fumigar"));
  JsonDocument rules;
  CHECK(!deserializeJson(rules, get(master, "/cp/api/rules")));
  for (JsonObject r : rules["rules"].as<JsonArray>()) CHECK(r["enabled"] == false);
  CHECK(master.config_errors().empty());
}

TEST_CASE("plantillas ocultas: con el tope de atajos ocupado por los propios no se guardan de más") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  const std::string cuatro = R"({"shortcuts":[)" + [] {
    std::string s;
    for (int i = 1; i <= 4; ++i)
      s += std::string(i > 1 ? "," : "") + R"({"id":"a)" + std::to_string(i) + R"(","name":"A","minutes":5,"actions":[{"target":"luz","do":"off"}]})";
    return s;
  }() + "]}";
  CHECK_EQ(post(master, "/cp/api/shortcuts", cuatro), 200);
  CHECK_EQ(ids(master, "/cp/api/shortcuts", "shortcuts"), std::string("a1,a2,a3,a4"));
  MemStore reloaded;
  reloaded.data["shortcuts"] = store.data["shortcuts"];
  Master reboot(&reloaded, nullptr, nullptr);
  reboot.begin();
  CHECK(reboot.config_errors().empty());
  CHECK_EQ(ids(reboot, "/cp/api/shortcuts", "shortcuts"), std::string("a1,a2,a3,a4"));
}

TEST_CASE("plantillas ocultas: sólo la plantilla sin tocar se esconde, también ya guardada") {
  MemStore base;
  Master fresh(&base, nullptr, nullptr);
  fresh.begin();
  const JsonDocument rules = saved(fresh, "rules"), shortcuts = saved(fresh, "shortcuts");
  CHECK_EQ(rules["rules"].size(), 2U);          // el respaldo guarda las dos plantillas aunque no se vean
  CHECK_EQ(shortcuts["shortcuts"].size(), 2U);

  // Guardadas sin la marca de fábrica (ya pasaron por una edición): siguen sin tocar, siguen ocultas.
  JsonDocument untouched;
  untouched.set(rules);
  untouched.remove("factory_defaults");
  MemStore a;
  serializeJson(untouched, a.data["rules"]);
  serializeJson(shortcuts, a.data["shortcuts"]);
  Master same(&a, nullptr, nullptr);
  same.begin();
  CHECK_EQ(ids(same, "/cp/api/rules", "rules"), std::string(""));
  CHECK_EQ(ids(same, "/cp/api/shortcuts", "shortcuts"), std::string(""));

  // Tocadas (otro nombre, otra duración): son del usuario y se muestran aunque les falten salidas.
  JsonDocument edited;
  edited.set(untouched);
  edited["rules"][0]["name"] = "Mi fuga";
  JsonDocument edited_shortcuts;
  edited_shortcuts.set(shortcuts);
  edited_shortcuts["shortcuts"][1]["minutes"] = 31;
  MemStore b;
  serializeJson(edited, b.data["rules"]);
  serializeJson(edited_shortcuts, b.data["shortcuts"]);
  Master mine(&b, nullptr, nullptr);
  mine.begin();
  CHECK_EQ(ids(mine, "/cp/api/rules", "rules"), std::string("fuga-de-luz"));
  CHECK_EQ(ids(mine, "/cp/api/shortcuts", "shortcuts"), std::string("fumigar"));
}

TEST_CASE("plantillas ocultas: el respaldo las conserva aunque la API no las muestre") {
  MemStore store;
  Master master(&store, nullptr, nullptr);
  master.begin();
  JsonDocument backup;
  CHECK(!deserializeJson(backup, get(master, "/cp/api/backup")));
  CHECK_EQ(backup["config"]["rules"]["rules"].size(), 2U);
  CHECK_EQ(backup["config"]["shortcuts"]["shortcuts"].size(), 2U);
  // Y GET /rules sigue diciendo que son las de fábrica: la web no las ve, el master sí.
  JsonDocument listed;
  CHECK(!deserializeJson(listed, get(master, "/cp/api/rules")));
  CHECK(listed["factory_defaults"] == true);
}
