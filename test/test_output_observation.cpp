#include <ArduinoJson.h>
#include <cmath>
#include <string>
#include <vector>
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;
namespace {
void setup(Master &m) {
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-test", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
    R"({"id":"cp-test","new_id":"nodo","kind":"potencia","links":[{"entity":"climate/Aire","key":"nodo/aire","role":"aire","protection":false},{"entity":"light/Luz","key":"nodo/luz","role":""}]})", at(10,0), 0).status, 200);
  m.take_outbox();
}
void event(Master &m, const std::string &body, uint32_t ms) {
  m.on_esphome_event("nodo", SseEvent{"state",body,""}, at(10,0), ms);
}
JsonDocument state(Master &m, uint32_t ms) {
  JsonDocument doc;
  const auto r = m.api("GET", "/cp/api/state", "", "", at(10,0), ms);
  CHECK_EQ(r.status,200);
  CHECK(!deserializeJson(doc,r.body));
  return doc;
}
JsonObjectConst output(const JsonDocument &doc, const std::string &key) {
  for (JsonObjectConst o : doc["outputs"].as<JsonArrayConst>())
    if (o["key"].as<std::string>() == key) return o;
  CHECK(false); return JsonObjectConst();
}
std::vector<HttpRequest> tick(Master &m, uint32_t ms) {
  m.tick(at(10,0),ms);
  std::vector<HttpRequest> commands;
  for (const auto &r : m.take_outbox())
    if (r.purpose == HttpRequest::Purpose::COMMAND && r.output == "nodo/aire") commands.push_back(r);
  return commands;
}
void manual(Master &m, const char *mode, float temp, uint32_t ms) {
  JsonDocument req; req["output"]="nodo/aire";req["on"]=true;req["mode"]=mode;req["temp"]=temp;
  std::string body;serializeJson(req,body);
  CHECK_EQ(m.api("POST","/cp/api/manual","",body,at(10,0),ms).status,200);
}
void traits(Master &m) {
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"24.0","min_temp":"16","max_temp":"30","step":0.5})",0);
}
}

TEST_CASE("observación: orden aceptada no fabrica modo ni objetivo reportado") {
  Master m(nullptr,nullptr,nullptr);setup(m);manual(m,"cool",24.25f,0);
  CHECK_EQ(tick(m,1000).size(),1U);
  auto doc=state(m,1000);const auto o=output(doc,"nodo/aire");
  CHECK(o["on"].as<bool>());CHECK(o["observed"].isNull());
  CHECK(o["manual_cmd"]["temp"].as<float>()==24.25f);
  CHECK(o["command"].is<JsonObjectConst>());
  CHECK_EQ(o["command"]["mode"].as<std::string>(),std::string("cool"));
  CHECK(o["command"]["temp"].as<float>()==24.25f);
  CHECK(o["effective_command"]["temp"].as<float>()==24.0f);
  CHECK(o["reported"]["mode"].isNull());CHECK(o["reported"]["temp"].isNull());
  CHECK(o["reported"]["on_age_s"].isNull());
}

TEST_CASE("observación: modo y objetivo conservan edad independiente y vencen sin inventar lecturas") {
  Master m(nullptr,nullptr,nullptr);setup(m);
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"24.0"})",1000);
  event(m,R"({"id":"climate/Aire","mode":"HEAT"})",100000);
  auto doc=state(m,181000);auto o=output(doc,"nodo/aire");
  CHECK_EQ(o["reported"]["mode"].as<std::string>(),std::string("heat"));
  CHECK(o["reported"]["temp"].as<float>()==24.0f);
  CHECK_EQ(o["reported"]["temp_age_s"].as<uint32_t>(),180U);
  CHECK_EQ(o["reported"]["mode_age_s"].as<uint32_t>(),81U);
  doc=state(m,181001);o=output(doc,"nodo/aire");
  CHECK(o["reported"]["temp"].isNull());CHECK(o["reported"]["temp_age_s"].isNull());
  CHECK_EQ(o["reported"]["mode"].as<std::string>(),std::string("heat"));
  event(m,R"({"id":"climate/Aire","mode":"HEAT","target_temperature":"26"})",182000);
  event(m,R"({"id":"climate/Aire","mode":"HEAT","target_temperature":"NA"})",183000);
  doc=state(m,183000);o=output(doc,"nodo/aire");
  CHECK(o["observed"].as<bool>());CHECK(o["reported"]["temp"].isNull());
}

TEST_CASE("observación: cambio COOL a HEAT fallido se reafirma con plazos vigentes y termina al confirmar") {
  Master m(nullptr,nullptr,nullptr);setup(m);traits(m);manual(m,"cool",24,0);
  CHECK_EQ(tick(m,1000).size(),1U);
  manual(m,"heat",27.25f,1000);auto commands=tick(m,2000);CHECK_EQ(commands.size(),1U);
  if (!commands.empty()) {
    CHECK_EQ(commands[0].path,std::string("/climate/Aire/set?mode=HEAT&target_temperature=27.5"));
    m.on_response(commands[0],500,"",at(10,0),2100);
  }
  CHECK(tick(m,3000).empty());CHECK(tick(m,7999).empty());
  commands=tick(m,8000);CHECK_EQ(commands.size(),1U);
  if (!commands.empty()) CHECK_EQ(commands[0].path,std::string("/climate/Aire/set?mode=HEAT&target_temperature=27.5"));
  CHECK(tick(m,37999).empty());CHECK_EQ(tick(m,38000).size(),1U);
  event(m,R"({"id":"climate/Aire","mode":"HEAT","target_temperature":"27.5"})",39000);
  CHECK(tick(m,40000).empty());CHECK(tick(m,80000).empty());
}

TEST_CASE("observación: compara consigna normalizada y detecta cambio de objetivo con modo igual") {
  Master m(nullptr,nullptr,nullptr);setup(m);traits(m);manual(m,"cool",27.25f,0);
  CHECK_EQ(tick(m,1000).size(),1U);
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"27.5"})",2000);
  CHECK(tick(m,3000).empty());CHECK(tick(m,8000).empty());
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"26.5"})",9000);
  CHECK(tick(m,9000).empty());CHECK(tick(m,13999).empty());CHECK_EQ(tick(m,14000).size(),1U);
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"27.5"})",15000);
  CHECK(tick(m,46000).empty());
  manual(m,"cool",35,47000);auto commands=tick(m,47000);CHECK_EQ(commands.size(),1U);
  if (!commands.empty()) CHECK_EQ(commands[0].path,std::string("/climate/Aire/set?mode=COOL&target_temperature=30"));
  event(m,R"({"id":"climate/Aire","mode":"COOL","target_temperature":"30"})",48000);
  CHECK(tick(m,49000).empty());CHECK(tick(m,80000).empty());
}

TEST_CASE("observación: objetivo ausente o ilegible no provoca reintento ciego") {
  Master m(nullptr,nullptr,nullptr);setup(m);manual(m,"heat",26,0);
  CHECK_EQ(tick(m,1000).size(),1U);
  event(m,R"({"id":"climate/Aire","mode":"HEAT"})",2000);
  CHECK(tick(m,3000).empty());CHECK(tick(m,8000).empty());CHECK(tick(m,40000).empty());
  for(const auto &bad : {"\"24x\"","null","true","{}","\"NA\""}) {
    event(m,std::string("{\"id\":\"climate/Aire\",\"mode\":\"HEAT\",\"target_temperature\":")+bad+"}",41000);
    auto doc=state(m,41000);auto o=output(doc,"nodo/aire");
    CHECK(o["observed"].as<bool>());CHECK(o["reported"]["temp"].isNull());
  }
  CHECK(tick(m,46000).empty());CHECK(tick(m,90000).empty());
}

TEST_CASE("observación: brillo real separado de orden y desconocido o vencido conserva estado honesto") {
  Master m(nullptr,nullptr,nullptr);setup(m);
  event(m,R"({"id":"light/Luz","state":"ON","brightness":128})",1000);
  auto doc=state(m,2000);auto o=output(doc,"nodo/luz");
  CHECK(o["command"].isNull());CHECK(o["observed"].as<bool>());
  CHECK(std::fabs(o["reported"]["level"].as<float>()-128.0f*100.0f/255.0f)<0.0001f);
  CHECK_EQ(o["reported"]["level_age_s"].as<uint32_t>(),1U);
  event(m,R"({"id":"light/Luz","state":"ON"})",100000);
  doc=state(m,181001);o=output(doc,"nodo/luz");CHECK(o["reported"]["level"].isNull());
  CHECK(o["observed"].as<bool>());
  event(m,R"({"id":"light/Luz","state":"ON","brightness":300})",182000);
  doc=state(m,182000);o=output(doc,"nodo/luz");CHECK(o["reported"]["level"].isNull());
}
