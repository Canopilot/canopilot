// Aire único: un climate/ de ESPHome con rol Aire lo maneja la página Aire, no un ambiente.
#include <ArduinoJson.h>
#include <map>
#include <string>
#include <vector>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

constexpr const char *kDump =
    R"({"id":"climate/Aire","name":"Aire","modes":["OFF","COOL","HEAT"],"max_temp":"30","min_temp":"16","step":0.5,"mode":"OFF","target_temperature":"26"})";

struct Climate {
  MemStore store;
  Master m{&store, nullptr, nullptr};
  uint32_t ms{1000};
  int second{0};
  std::vector<std::string> paths;

  explicit Climate(const std::string &saved_controllers = "") {
    if (!saved_controllers.empty()) this->store.data["controllers"] = saved_controllers;
    this->m.begin();
    this->m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, this->ms);
    this->m.on_discovered(DriverKind::ESPHOME, "192.168.1.22", "cp-clima", false, this->ms);
    CHECK_EQ(post("devices/confirm",
                  R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})")
                 .status,
             200);
    CHECK_EQ(post("devices/confirm",
                  R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})")
                 .status,
             200);
    event("potencia1", kDump);
    this->m.take_outbox();
  }
  WallTime wall() const { return at(10, this->second / 60, this->second % 60); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return this->m.api("POST", "/cp/api/" + path, "", body, wall(), this->ms);
  }
  JsonDocument get(const std::string &path) {
    JsonDocument d;
    CHECK(!deserializeJson(d, this->m.api("GET", "/cp/api/" + path, "", "", wall(), this->ms).body));
    return d;
  }
  void event(const char *device, const std::string &data) {
    SseEvent e;
    e.event = "state";
    e.data = data;
    this->m.on_esphome_event(device, e, wall(), this->ms);
  }
  void run(int seconds, float temp_c) {
    char value[96];
    snprintf(value, sizeof(value), R"({"id":"sensor/Temperatura","state":"%g °C","value":%g})",
             static_cast<double>(temp_c), static_cast<double>(temp_c));
    for (int s = 0; s < seconds; s++) {
      this->ms += 1000;
      this->second++;
      event("clima1", value);
      this->m.tick(wall(), this->ms);
      for (const auto &r : this->m.take_outbox())
        if (r.device == "potencia1" && r.purpose == HttpRequest::Purpose::COMMAND) this->paths.push_back(r.path);
    }
  }
  std::string alert_text(const char *key) {
    const auto d = get("alerts");
    for (JsonObjectConst x : d["active"].as<JsonArrayConst>())
      if (x["key"] == key) return x["text"] | "";
    return "";
  }
};

}  // namespace

TEST_CASE("aire único: un climate/ con rol Aire lo maneja la página Aire, asumido y con los límites del equipo") {
  Climate c;
  CHECK_EQ(c.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":23.5,"fixed_night_c":23.5}})").status, 200);
  c.run(5, 30.0f);
  CHECK(!c.paths.empty() && c.paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=23.5");
  const auto st = c.get("state");
  CHECK_EQ(st["aire"]["output"].as<std::string>(), std::string("potencia1/aire"));
  JsonObjectConst eq = st["aire"]["equipment"];
  CHECK_EQ(eq["via"].as<std::string>(), std::string("climate"));
  CHECK(eq["assumed"].as<bool>());
  CHECK(!eq["assistant"].as<bool>());
  CHECK_NEAR(eq["min_c"].as<float>(), 16.0, 1e-4);
  CHECK_NEAR(eq["max_c"].as<float>(), 30.0, 1e-4);
  CHECK_NEAR(eq["step_c"].as<float>(), 0.5, 1e-4);
  // El equipo por IR no tiene asistente: confirmar un protocolo no corresponde.
  CHECK_EQ(c.post("aire/equipment", R"({"device":"potencia1","protocol":"Midea IR","type":"Frío","tested":true})").status,
           409);
}

TEST_CASE("aire único: un ambiente guardado con rol aire carga y no reclama ni publica el aire") {
  Climate c(R"({"controllers":[{"id":"temp","variable":"temp","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":24,"night":24}],"band":2,"outputs":[{"role":"aire","direction":"lowers"}]}]})");
  c.run(5, 30.0f);
  CHECK_EQ(c.get("controllers")["controllers"].size(), 1U);
  CHECK(!c.m.room().arbiter().has_claim("potencia1/aire", Owner::CONTROLLER, "controlador:temp"));
  const auto st = c.get("state");
  CHECK(st["controllers"][0]["takes"]["aire"].isNull());
  // La única orden al aire es la de la página Aire, siempre en frío.
  for (const auto &p : c.paths) CHECK(p.find("mode=COOL") != std::string::npos);
}

TEST_CASE("aire único: con nodo Aire y climate/, maneja el nodo y el aviso nombra al climate/") {
  Climate c;
  CHECK_EQ(c.post("devices/add", R"({"id":"aire1","driver":"esphome","host":"127.0.0.7"})").status, 200);
  CHECK_EQ(c.post("devices/confirm", R"({"id":"aire1","kind":"aire","links":[
    {"entity":"switch/Aire","key":"aire1/aire","role":"aire","apagar_sin_dueno":false}]})").status, 200);
  c.event("aire1",
          R"({"id":"number/Consigna","name":"Consigna","state":"25 °C","value":25,"min_value":"17","max_value":"30","step":"1","mode":1,"uom":"°C"})");
  c.run(5, 25.0f);
  const auto st = c.get("state");
  CHECK_EQ(st["aire"]["output"].as<std::string>(), std::string("aire1/aire"));
  CHECK_EQ(st["aire"]["equipment"]["via"].as<std::string>(), std::string("nodo"));
  const std::string text = c.alert_text("aire:varios");
  CHECK(text.find("«aire1/aire»") != std::string::npos);
  CHECK(text.find("Quedan sin control: «potencia1/aire»") != std::string::npos);
  for (const auto &p : c.paths) CHECK(p.find("/climate/Aire/") == std::string::npos);
}

TEST_CASE("aire único: Manual del climate/ sale por /manual con modo y consigna; al soltarlo vuelve la página Aire") {
  Climate c;
  CHECK_EQ(c.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":24,"fixed_night_c":24}})").status, 200);
  c.run(3, 30.0f);
  c.paths.clear();
  CHECK_EQ(c.post("manual", R"({"output":"potencia1/aire","on":true,"mode":"heat","temp":21})").status, 200);
  c.run(5, 30.0f);
  CHECK(!c.paths.empty() && c.paths[0] == "/climate/Aire/set?mode=HEAT&target_temperature=21");
  // Mientras dura el manual, la página Aire no lo pisa con su consigna.
  for (const auto &p : c.paths) CHECK(p != "/climate/Aire/set?mode=COOL&target_temperature=24");
  c.paths.clear();
  CHECK_EQ(c.post("auto", R"({"output":"potencia1/aire"})").status, 200);
  c.run(5, 30.0f);
  CHECK(!c.paths.empty() && c.paths.back() == "/climate/Aire/set?mode=COOL&target_temperature=24");
}
