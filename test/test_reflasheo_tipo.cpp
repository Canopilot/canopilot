// El master recuerda con qué tipo de firmware (proyecto) conoció a un equipo confirmado, para que la web pueda
// avisar si lo reflashean con otro en la misma IP.
#include <ArduinoJson.h>
#include <map>
#include <string>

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

HttpRequest latido(Master &m, uint32_t now_ms) {
  HttpRequest hb;
  m.tick(at(10, 0), now_ms);
  for (const auto &r : m.take_outbox())
    if (r.purpose == HttpRequest::Purpose::HEARTBEAT) hb = r;
  return hb;
}

std::string fw(const char *proyecto) { return std::string(R"({"ok":true,"fw":{"project":")") + proyecto + R"(","version":"1.0.0"}})"; }

// {project, known_project} del primer equipo, como los ve la web.
std::pair<std::string, std::string> firmware_de(Master &m) {
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/devices", "", "", at(10, 0), 5000).body);
  JsonVariantConst f = doc["devices"][0]["firmware"];
  return {f["project"] | "", f["known_project"] | ""};
}
}  // namespace

TEST_CASE("equipos: el master recuerda el proyecto de firmware con que vio al equipo y lo conserva si lo reflashean") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-clima", true, 0);
  // Se confirma por la API sin kind (el alta de un Clima no lo manda) y antes de la primera respuesta del latido.
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"cp-clima","new_id":"clima2","room":"cuarto","links":[]})",
                 at(10, 0), 500).status, 200);
  HttpRequest hb = latido(m, 1000);
  CHECK_EQ(hb.device, std::string("clima2"));
  m.on_response(hb, 200, fw("canopilot.clima"), at(10, 0), 4000);
  CHECK_EQ(firmware_de(m).first, std::string("canopilot.clima"));
  CHECK_EQ(firmware_de(m).second, std::string("canopilot.clima"));  // aprendido en la primera respuesta
  // Reflasheado con el firmware de Potencia en la misma IP: lo vivo cambia, lo conocido no.
  m.on_response(hb, 200, fw("canopilot.potencia"), at(10, 0), 5000);
  CHECK_EQ(firmware_de(m).first, std::string("canopilot.potencia"));
  CHECK_EQ(firmware_de(m).second, std::string("canopilot.clima"));
  // Sobrevive al reinicio del master: lo conocido sale de lo guardado, no de lo que el equipo diga ahora.
  Master rebooted(&store, nullptr, nullptr);
  rebooted.begin();
  HttpRequest hb2 = latido(rebooted, 1000);
  CHECK_EQ(hb2.device, std::string("clima2"));
  rebooted.on_response(hb2, 200, fw("canopilot.potencia"), at(10, 0), 4000);
  CHECK_EQ(firmware_de(rebooted).first, std::string("canopilot.potencia"));
  CHECK_EQ(firmware_de(rebooted).second, std::string("canopilot.clima"));
  // Reasignar guarda el equipo otra vez (confirm): desde ahí su tipo conocido es el que dice hoy.
  CHECK_EQ(rebooted.api("POST", "/cp/api/devices/confirm", "", R"({"id":"clima2","room":"cuarto","kind":"potencia","links":[]})",
                        at(10, 0), 5000).status, 200);
  CHECK_EQ(firmware_de(rebooted).second, std::string("canopilot.potencia"));
  // Un latido sin "fw" (firmware viejo) no borra lo conocido.
  rebooted.on_response(hb2, 200, R"({"ok":true})", at(10, 0), 6000);
  rebooted.on_response(hb2, 200, fw("canopilot.potencia"), at(10, 0), 7000);
  CHECK_EQ(firmware_de(rebooted).second, std::string("canopilot.potencia"));
}
