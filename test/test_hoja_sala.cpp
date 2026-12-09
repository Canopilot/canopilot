// Offset de hoja de la sala: uno solo, vale con las luces prendidas, y una config vieja lo toma del controlador.
#include <cmath>
#include <map>
#include <string>
#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "room.h"
#include "vpd.h"

using namespace cp;
using cptest::at;

namespace {

struct Memoria : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &s, std::string &out) override {
    auto it = this->data.find(s);
    if (it == this->data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &s, const std::string &out) override {
    this->data[s] = out;
    return true;
  }
};

JsonDocument leer(Master &m, const char *path) {
  JsonDocument doc;
  CHECK(!deserializeJson(doc, m.api("GET", path, "", "", at(12, 0), 1000).body));
  return doc;
}

ControllerConfig vpd_aire(const char *id) {
  ControllerConfig c;
  c.id = id;
  c.variable = Variable::VPD;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {1.0f, 1.0f}}};
  c.band = 0.2f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}

// Un tick de la sala a esa hora con 25 °C / 60 % en clima1; devuelve el VPD con el que decidió el controlador.
float vpd_decidido(Room &r, uint32_t &ms, int hora) {
  ms += 1000;
  r.on_sensor("clima1/temp", 25.0f, ms);
  r.on_sensor("clima1/rh", 60.0f, ms);
  r.tick(at(hora, 0), ms);
  return r.controller_steps().at(0).value;
}

// Una config de antes, con el offset en el controlador de VPD y la sala sin el campo.
void config_vieja(Memoria &store, const char *controladores) {
  {
    Memoria limpia;
    Master m(&limpia, nullptr, nullptr);
    m.begin();
    JsonDocument sala = leer(m, "/cp/api/room");
    sala.remove("leaf_offset");
    serializeJson(sala, store.data["room"]);
  }
  store.data["controllers"] = controladores;
}

const char *kVieja =
    R"({"controllers":[{"id":"vpd-off","variable":"vpd","enabled":false,"leaf_offset":-3,"source":{"op":"single","points":["clima1"]},"band":0.2,"targets":[],"outputs":[{"role":"deshumidificador","direction":"lowers"}]},)"
    R"({"id":"vpd","variable":"vpd","leaf_offset":-2,"source":{"op":"single","points":["clima1"]},"band":0.2,"targets":[],"outputs":[{"role":"humidificador","direction":"lowers"}]}]})";

}  // namespace

TEST_CASE("hoja de sala: con -2 °C decide con el VPD de hoja con luz y con el del aire a oscuras") {
  cptest::FakeIo io;
  Room r(&io, nullptr, nullptr);
  RoomConfig cfg;
  cfg.roles["deshumidificador"] = {"potencia/deshumidificador"};
  cfg.controllers = {vpd_aire("vpd")};
  cfg.leaf_offset_c = -2.0f;
  r.configure(cfg);
  uint32_t ms = 0;
  // vege: luces de 06:00 a 24:00 (18/6). Al mediodía, prendidas.
  const float con_luz = vpd_decidido(r, ms, 12);
  CHECK_NEAR(r.leaf_offset_now(), -2.0, 1e-6);
  CHECK_NEAR(con_luz, vpd_leaf_kpa(25.0f, 60.0f, -2.0f), 1e-4);
  // La lectura del punto sigue siendo la del aire.
  float punto = NAN;
  CHECK(r.signals().get("clima1/vpd", ms, punto));
  CHECK_NEAR(punto, vpd_air_kpa(25.0f, 60.0f), 1e-4);
  // A las 03:00, apagadas: el offset no vale y decide con el VPD del aire.
  const float a_oscuras = vpd_decidido(r, ms, 3);
  CHECK_NEAR(r.leaf_offset_now(), 0.0, 1e-6);
  CHECK_NEAR(a_oscuras, vpd_air_kpa(25.0f, 60.0f), 1e-4);
  CHECK(con_luz < a_oscuras);  // hoja 2 °C más fría: menos VPD
}

TEST_CASE("hoja de sala: una config vieja toma el offset del primer controlador de VPD habilitado y lo guarda") {
  Memoria store;
  config_vieja(store, kVieja);
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_NEAR(leer(m, "/cp/api/room")["leaf_offset"].as<float>(), -2.0, 1e-6);  // el deshabilitado (-3) no cuenta
  CHECK(leer(m, "/cp/api/controllers")["controllers"][1]["leaf_offset"].isNull());  // el del controlador ya no sale
  m.tick(at(12, 0), 2000);  // la migración se guarda en el primer tick
  JsonDocument guardada;
  CHECK(!deserializeJson(guardada, store.data["room"]));
  CHECK_NEAR(guardada["leaf_offset"].as<float>(), -2.0, 1e-6);
  // Después de guardada, la sala manda: un controlador viejo con otro offset ya no la cambia.
  store.data["controllers"] =
      R"({"controllers":[{"id":"vpd","variable":"vpd","leaf_offset":-5,"source":{"op":"single","points":["clima1"]},"band":0.2,"targets":[],"outputs":[{"role":"humidificador","direction":"lowers"}]}]})";
  Master otra(&store, nullptr, nullptr);
  otra.begin();
  CHECK_NEAR(leer(otra, "/cp/api/room")["leaf_offset"].as<float>(), -2.0, 1e-6);
}

TEST_CASE("hoja de sala: sin controlador de VPD habilitado la migración deja 0") {
  Memoria store;
  config_vieja(store, R"({"controllers":[{"id":"vpd-off","variable":"vpd","enabled":false,"leaf_offset":-3,"source":{"op":"single","points":["clima1"]},"band":0.2,"targets":[],"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})");
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_NEAR(leer(m, "/cp/api/room")["leaf_offset"].as<float>(), 0.0, 1e-6);
}

TEST_CASE("hoja de sala: Cuando y Si por VPD usan hoja con luz y aire sin offset o a oscuras") {
  for (float offset : {-2.0f, 0.0f}) {
    for (int hora : {12, 3, -1}) {
      for (const std::string punto : {"clima/sobre", "virtual"}) {
        cptest::FakeNotifier avisos;
        Room r(nullptr, &avisos, nullptr);
        RoomConfig cfg;
        cfg.leaf_offset_c = offset;
        cfg.virtuals = {{"virtual", {SourceOp::MIN, {"clima/sobre"}}, false, ""}};
        Rule cuando;
        cuando.id = "cuando";
        cuando.trigger.kind = TriggerKind::SENSOR;
        cuando.trigger.key = punto + "/vpd";
        cuando.trigger.compare = Compare::BELOW;
        cuando.trigger.value = 1.0f;
        Action aviso;
        aviso.kind = ActionKind::NOTIFY;
        aviso.text = "cuando";
        cuando.actions = {aviso};
        Rule si;
        si.id = "si";
        si.trigger.kind = TriggerKind::INTERVAL;
        si.trigger.every_ms = 1000;
        Condition condicion;
        condicion.kind = ConditionKind::SENSOR;
        condicion.key = cuando.trigger.key;
        condicion.compare = Compare::BELOW;
        condicion.value = 1.0f;
        si.conditions = {condicion};
        aviso.text = "si";
        si.actions = {aviso};
        cfg.rules = {cuando, si};
        r.configure(cfg);
        // Con 30 % HR, ambos VPD superan 1 kPa: queda una base sin cruce.
        r.on_sensor("clima/sobre/temp", 25.0f, 1000);
        r.on_sensor("clima/sobre/rh", 30.0f, 1000);
        r.tick(hora < 0 ? cptest::no_time() : at(hora, 0), 1000);
        CHECK(avisos.texts.empty());
        // Con 60 % HR, sólo el VPD de hoja con -2 °C baja de 1 kPa.
        r.on_sensor("clima/sobre/rh", 60.0f, 2000);
        r.tick(hora < 0 ? cptest::no_time() : at(hora, 0, 1), 2000);
        const bool hoja = offset != 0.0f && hora == 12;
        CHECK_EQ(avisos.texts.size(), hoja ? 2U : 0U);
        if (hoja) {
          CHECK_EQ(avisos.texts[0], std::string("cuando"));
          CHECK_EQ(avisos.texts[1], std::string("si"));
        }
        // No se cambia el VPD publicado del punto: sigue siendo el del aire.
        float publicado = NAN;
        CHECK(r.signals().get(punto + "/vpd", 2000, publicado));
        CHECK_NEAR(publicado, vpd_air_kpa(25.0f, 60.0f), 1e-4);
        // Una entrada sin dato invalida la condición, incluso en el virtual.
        avisos.texts.clear();
        r.on_sensor("clima/sobre/rh", NAN, 3000);
        r.tick(hora < 0 ? cptest::no_time() : at(hora, 0, 2), 3000);
        CHECK(avisos.texts.empty());
      }
    }
  }
}

TEST_CASE("hoja de sala: GET fases deriva humedad con offset sólo de día y conserva los objetivos") {
  Memoria store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  for (float offset : {-2.0f, 0.0f, 2.0f}) {
    JsonDocument sala = leer(m, "/cp/api/room");
    sala["leaf_offset"] = offset;
    std::string body;
    serializeJson(sala, body);
    CHECK_EQ(m.api("POST", "/cp/api/room", "", body, at(12, 0), 1000).status, 200);
    // GET fases describe las dos franjas aunque ahora esté oscuro.
    m.tick(at(3, 0), 2000);
    JsonDocument fases = leer(m, "/cp/api/phases");
    for (JsonObject fase : fases["phases"].as<JsonArray>()) {
      for (const char *franja : {"day", "night"}) {
        JsonObject sp = fase[franja];
        const float t = sp["temp"].as<float>();
        const float off = std::string(franja) == "day" ? offset : 0.0f;
        if (!sp["vpd"].isNull()) {
          const float rh = sp["derived_rh"].as<float>();
          CHECK(!sp["derived_rh"].isNull());
          CHECK_NEAR(vpd_leaf_kpa(t, rh, off), sp["vpd"].as<float>(), 0.002);
        } else {
          CHECK_NEAR(sp["derived_vpd"].as<float>(), vpd_leaf_raw_kpa(t, sp["rh"].as<float>(), off), 0.0051);
        }
      }
    }
    body.clear();
    serializeJson(fases, body);
    CHECK_EQ(m.api("POST", "/cp/api/phases", "", body, at(12, 0), 3000).status, 200);
    CHECK_NEAR(m.room().phases().find("vege")->day.vpd_kpa, 1.1, 1e-6);
    // El respaldo también describe las fases con el offset de la sala.
    JsonDocument respaldo = leer(m, "/cp/api/backup");
    CHECK_NEAR(respaldo["config"]["phases"]["phases"][0]["day"]["derived_rh"].as<float>(),
               fases["phases"][0]["day"]["derived_rh"].as<float>(), 1e-6);
  }
}

TEST_CASE("hoja de sala: POST room valida de -15 a 15 °C y sin el campo conserva el que había") {
  Memoria store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  JsonDocument sala = leer(m, "/cp/api/room");
  sala["leaf_offset"] = -1.5;
  std::string body;
  serializeJson(sala, body);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", body, at(12, 0), 1000).status, 200);
  CHECK_NEAR(leer(m, "/cp/api/room")["leaf_offset"].as<float>(), -1.5, 1e-6);
  // /state dice el offset con el que se decide ahora: el de la sala con luz (vege: 06:00 a 24:00), 0 a oscuras.
  m.tick(at(12, 0), 2000);
  CHECK_NEAR(leer(m, "/cp/api/state")["leaf_offset_now"].as<float>(), -1.5, 1e-6);
  m.tick(at(3, 0), 3000);
  CHECK_NEAR(leer(m, "/cp/api/state")["leaf_offset_now"].as<float>(), 0.0, 1e-6);
  sala.remove("leaf_offset");
  body.clear();
  serializeJson(sala, body);
  CHECK_EQ(m.api("POST", "/cp/api/room", "", body, at(12, 0), 1000).status, 200);
  CHECK_NEAR(leer(m, "/cp/api/room")["leaf_offset"].as<float>(), -1.5, 1e-6);
  for (float malo : {16.0f, -15.5f}) {
    sala["leaf_offset"] = malo;
    body.clear();
    serializeJson(sala, body);
    CHECK_EQ(m.api("POST", "/cp/api/room", "", body, at(12, 0), 1000).status, 400);
  }
  CHECK_NEAR(leer(m, "/cp/api/room")["leaf_offset"].as<float>(), -1.5, 1e-6);
}
