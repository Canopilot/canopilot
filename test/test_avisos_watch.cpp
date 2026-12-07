// Watch distingue off (apagado en Ajustes) de unavailable (configurado, no se puede evaluar ahora, con su motivo).
// Watch cubre todos los avisos que evalúa el master; notify.local_only nombra los controles que no salen por Telegram.
// El master publica el aviso de DIM sin relé (links[].warning) y el código del bloqueo de una orden (command.block).
// Impediment no viaja cuando es null; GET /alerts?history=0 no serializa el historial.
#include <string>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
constexpr uint32_t kRaT0 = 1000000U;
JsonDocument ra_alerts(Master &m, uint32_t ms, const WallTime &wall = at(10, 0), const std::string &query = "") {
  JsonDocument d;
  deserializeJson(d, m.api("GET", "/cp/api/alerts", query, "", wall, ms).body);
  return d;
}
JsonObjectConst ra_watch(const JsonDocument &d, const char *id) {
  for (JsonObjectConst w : d["watch"].as<JsonArrayConst>())
    if (std::string(w["id"] | "") == id) return w;
  return JsonObjectConst();
}
}  // namespace

TEST_CASE("avisos: la luz de noche configurada que no se puede evaluar es unavailable con su motivo, no off") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"light_night_min":10})", at(10, 0), 0).status, 200);
  JsonDocument sin_hora = ra_alerts(m, kRaT0, WallTime{});
  JsonObjectConst w = ra_watch(sin_hora, "light_night");
  CHECK_EQ(std::string(w["state"] | ""), "unavailable");
  CHECK_EQ(std::string(w["reason"] | ""), "no_clock");
  CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"cuarto","light_mode":"sensor","on_lux":100,"off_lux":50})", at(10, 0), 0).status, 200);
  JsonDocument sensor = ra_alerts(m, kRaT0);
  w = ra_watch(sensor, "light_night");
  CHECK_EQ(std::string(w["state"] | ""), "unavailable");
  CHECK_EQ(std::string(w["reason"] | ""), "light_mode");
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"light_night_min":0})", at(10, 0), 0).status, 200);
  JsonDocument apagado = ra_alerts(m, kRaT0);
  w = ra_watch(apagado, "light_night");
  CHECK_EQ(std::string(w["state"] | ""), "off");
  CHECK(w["reason"].isUnbound());
}

TEST_CASE("avisos: watch lista los avisos sin ajuste que el master evalúa") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-clima", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-clima","new_id":"clima1","room":"cuarto","kind":"clima","links":[
                 {"entity":"sensor/Temperatura","key":"clima1/temp","role":""}]})", at(10, 0), 0).status, 200);
  m.room().on_sensor("clima1/temp", 25.0f, kRaT0, at(10, 0));
  const JsonDocument d = ra_alerts(m, kRaT0 + 1000U);
  CHECK_EQ(std::string(ra_watch(d, "device_silent")["state"] | ""), "on");
  CHECK_EQ(std::string(ra_watch(d, "no_reading")["state"] | ""), "on");
  CHECK_EQ(std::string(ra_watch(d, "failures")["state"] | ""), "on");
}

TEST_CASE("avisos: notify.local_only nombra el corte por puerta, que sólo queda en el registro") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  JsonDocument d = ra_alerts(m, kRaT0);
  CHECK(d["notify"]["local_only"].is<JsonArrayConst>());
  CHECK_EQ(d["notify"]["local_only"].size(), 0U);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"co2_door_min":1})", at(10, 0), 0).status, 200);
  RoomConfig cfg;
  cfg.roles["co2_valvula"] = {"gas1/valvula"};
  cfg.roles["puerta"] = {"clima1/puerta"};
  m.room().configure(cfg);
  d = ra_alerts(m, kRaT0);
  CHECK_EQ(d["notify"]["local_only"].size(), 1U);
  CHECK_EQ(std::string(d["notify"]["local_only"][0] | ""), "door_cut");
  CHECK_EQ(std::string(ra_watch(d, "co2_no_rise")["state"] | ""), "on");
}

TEST_CASE("avisos: ?history=0 devuelve watch, notify y controls sin el historial") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.room().alerts().raise("prueba", "Aviso de prueba", kRaT0);
  m.room().alerts().clear("prueba", kRaT0 + 1U);
  JsonDocument con = ra_alerts(m, kRaT0 + 10U);
  CHECK(con["history"].size() > 0U);
  JsonDocument sin = ra_alerts(m, kRaT0 + 10U, at(10, 0), "history=0");
  CHECK(sin["history"].isUnbound());
  CHECK(sin["watch"].is<JsonArrayConst>());
  CHECK(sin["notify"].is<JsonObjectConst>());
  CHECK(sin["controls"].is<JsonArrayConst>());
}

TEST_CASE("equipos: impediment no viaja en null y el DIM de luz sin relé lleva el aviso del master") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.40", "cp-pot", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-pot","new_id":"pot1","room":"cuarto","kind":"potencia","links":[
                 {"entity":"light/Luces dim","key":"pot1/dim","role":"luz"},
                 {"entity":"switch/Salida 2","key":"pot1/extractor","role":"extractor"}]})", at(10, 0), 0).status, 200);
  const auto link = [&](const std::string &key) {
    JsonDocument d;
    deserializeJson(d, m.api("GET", "/cp/api/devices", "", "", at(10, 0), 100).body);
    JsonDocument out;
    for (JsonObjectConst dev : d["devices"].as<JsonArrayConst>())
      for (JsonObjectConst l : dev["links"].as<JsonArrayConst>())
        if (std::string(l["key"] | "") == key) out.set(l);
    return out;
  };
  JsonDocument ext = link("pot1/extractor");
  CHECK(!ext.isNull());
  CHECK(ext["impediment"].isUnbound());
  CHECK(ext["warning"].isUnbound());
  JsonDocument dim = link("pot1/dim");
  CHECK_EQ(std::string(dim["warning"] | ""), "no_power_relay");
}

TEST_CASE("luces/salidas: la orden bloqueada lleva el código del master en command.block") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
                 {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
                 {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}]})", at(10, 0), 0).status, 200);
  m.room().manual("riego1/bomba", true, 1000);
  m.tick(at(10, 0), 1000);
  JsonDocument s;
  deserializeJson(s, m.api("GET", "/cp/api/state", "", "", at(10, 0), 1100).body);
  bool vista = false;
  const JsonArrayConst outputs = s["outputs"].as<JsonArrayConst>();
  for (JsonObjectConst o : outputs) {
    if (std::string(o["key"] | "") != "riego1/bomba") continue;
    vista = true;
    CHECK_EQ(std::string(o["command"]["block"] | ""), "pump_no_valve");
  }
  CHECK(vista);
}
