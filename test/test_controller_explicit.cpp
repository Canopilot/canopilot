#include <ArduinoJson.h>
#include <cmath>
#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
using namespace cp;
namespace {
const char *fixture=R"({"controllers":[{"id":"fixture","variable":"rh","source":{"op":"single","points":["fixture"]},"targets":[{"phase":"vege","day":55,"night":50}],"band":5,"outputs":[]}]})";
void base(JsonDocument &d) { CHECK(!deserializeJson(d, fixture)); }
bool read(JsonDocument &d, std::vector<ControllerConfig> &list, std::string &error) { return read_controllers(d.as<JsonObjectConst>(),list,error); }
ApiResponse save(Master &m, JsonDocument &d) {
  if (m.registry().find("fixture") == nullptr) CHECK(m.registry().add_manual(DriverKind::ESPHOME, "127.0.0.1", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "cuarto", "clima",
                            {{"sensor/Temperatura", "fixture/temp", ""}, {"sensor/Humedad", "fixture/rh", ""}}));
  std::string b;serializeJson(d,b);return m.api("POST","/cp/api/controllers","",b,cptest::at(10,0),1000);
}
std::string current(Master &m) { return m.api("GET","/cp/api/controllers","","",cptest::at(10,0),1000).body; }
template<typename Variant> void set(Variant dst,const char *json) { JsonDocument v;CHECK(!deserializeJson(v,json));dst.set(v); }
}
TEST_CASE("controladores: tiempos presentes invalidos se rechazan sin reemplazar configuracion") {
  for (const char *field:{"pulse_s","wait_s"}) {
    for (const char *bad:{"-1","null","true",R"("5")","{}","[]","1e100"}) {
      Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(d);CHECK_EQ(save(m,d).status,200);const auto before=current(m);
      set(d["controllers"][0][field],bad);CHECK(!d["controllers"][0][field].isUnbound());CHECK_EQ(save(m,d).status,400);CHECK_EQ(current(m),before);
    }
  }
  JsonDocument d;base(d);d["controllers"][0]["pulse_s"]=0;std::vector<ControllerConfig> list;std::string error;
  CHECK(!read(d,list,error));CHECK(list.empty());
}
TEST_CASE("co2 proporcional: pulse_max_s va de 0 a 600 s y no menos que el pulso") {
  const char *co2=R"({"controllers":[{"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":1200}],"band":100,"outputs":[],"pulse_s":5,"wait_s":120}]})";
  for (const char *bad:{"-1","600.5","3","null",R"("20")"}) {
    JsonDocument d;CHECK(!deserializeJson(d,co2));set(d["controllers"][0]["pulse_max_s"],bad);
    std::vector<ControllerConfig> list;std::string error;CHECK(!read(d,list,error));
  }
  for (const char *good:{"0","5","20","30","60","600"}) {
    JsonDocument d;CHECK(!deserializeJson(d,co2));set(d["controllers"][0]["pulse_max_s"],good);
    std::vector<ControllerConfig> list;std::string error;CHECK(read(d,list,error));CHECK_EQ(list.size(),1u);
  }
  JsonDocument d;CHECK(!deserializeJson(d,co2));d["controllers"][0]["pulse_max_s"]=20;
  std::vector<ControllerConfig> list;std::string error;CHECK(read(d,list,error));CHECK_EQ(list[0].pulse_max_ms,20000u);
  JsonDocument out;write_controllers(out.to<JsonObject>(),list);
  CHECK_NEAR(out["controllers"][0]["pulse_max_s"].as<float>(),20.0,1e-6);
}
TEST_CASE("co2 de noche: co2_night ausente es false, booleano ida y vuelta, otro tipo se rechaza") {
  const char *co2=R"({"controllers":[{"id":"co2","variable":"co2","source":{"op":"single","points":["co2a"]},"targets":[{"phase":"vege","day":800}],"band":100,"outputs":[],"pulse_s":5,"wait_s":120}]})";
  {
    JsonDocument d;CHECK(!deserializeJson(d,co2));std::vector<ControllerConfig> list;std::string error;
    CHECK(read(d,list,error));CHECK(!list[0].co2_night);
    JsonDocument out;write_controllers(out.to<JsonObject>(),list);CHECK(out["controllers"][0]["co2_night"].is<bool>());CHECK(!out["controllers"][0]["co2_night"].as<bool>());
  }
  for (const char *bad:{"1","null",R"("true")","{}"}) {
    JsonDocument d;CHECK(!deserializeJson(d,co2));set(d["controllers"][0]["co2_night"],bad);
    std::vector<ControllerConfig> list;std::string error;CHECK(!read(d,list,error));
  }
  JsonDocument d;CHECK(!deserializeJson(d,co2));d["controllers"][0]["co2_night"]=true;
  std::vector<ControllerConfig> list;std::string error;CHECK(read(d,list,error));CHECK(list[0].co2_night);
  JsonDocument out;write_controllers(out.to<JsonObject>(),list);CHECK(out["controllers"][0]["co2_night"].as<bool>());
  // Un controlador que no es de CO2 no lo escribe.
  JsonDocument r;base(r);std::vector<ControllerConfig> l2;CHECK(read(r,l2,error));
  JsonDocument o2;write_controllers(o2.to<JsonObject>(),l2);CHECK(o2["controllers"][0]["co2_night"].isUnbound());
}
TEST_CASE("controladores: objetivo explicito mal tipado no se transforma en herencia") {
  for (const char *field:{"day","night"}) {
    for (const char *bad:{"true",R"("55")","{}","[]","1e100"}) {
      Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(d);CHECK_EQ(save(m,d).status,200);const auto before=current(m);
      set(d["controllers"][0]["targets"][0][field],bad);CHECK_EQ(save(m,d).status,400);CHECK_EQ(current(m),before);
    }
  }
  for (const char *bad:{"null","true","{}",R"(["vege"])","[null]"}) {
    JsonDocument d;base(d);set(d["controllers"][0]["targets"],bad);std::vector<ControllerConfig> list;std::string error;
    CHECK(!read(d,list,error));CHECK(list.empty());
  }
}
TEST_CASE("controladores: objetivos T HR VPD respetan los limites ya publicados por el editor") {
  struct Edge {const char *variable;float invalid;};
  for (const Edge edge: {Edge{"temp",-0.1f},Edge{"temp",50.1f},Edge{"rh",0.0f},Edge{"rh",100.1f},Edge{"vpd",0.0f},Edge{"vpd",5.1f}}) {
    for (const char *field:{"day","night"}) {
      JsonDocument d;base(d);auto c=d["controllers"][0];c["variable"]=edge.variable;c["targets"][0]["day"]=2;c["targets"][0]["night"]=2;c["targets"][0][field]=edge.invalid;
      std::vector<ControllerConfig> list(1);list[0].id="conservar";std::string error;
      CHECK(!read(d,list,error));CHECK_EQ(list.size(),1U);CHECK_EQ(list[0].id,std::string("conservar"));
    }
  }
}
TEST_CASE("controladores: ausencias null de herencia limites y tiempos validos conservan contrato") {
  struct Edge {const char *variable;float lo;float hi;};
  for (const Edge edge:{Edge{"temp",0,50},Edge{"rh",1,100},Edge{"vpd",0.01f,5},Edge{"rh",40,40}}) {
    JsonDocument d;base(d);auto c=d["controllers"][0];c["variable"]=edge.variable;c["targets"][0]["day"]=edge.lo;c["targets"][0]["night"]=edge.hi;
    std::vector<ControllerConfig> list;std::string error;CHECK(read(d,list,error));CHECK_EQ(list.size(),1U);if(list.empty())continue;
    CHECK_NEAR(list[0].targets[0].target.day,edge.lo,0.001);CHECK_NEAR(list[0].targets[0].target.night,edge.hi,0.001);
    CHECK_EQ(list[0].pulse_ms,5000U);CHECK_EQ(list[0].wait_ms,120000U);
    c["targets"][0]["day"]=nullptr;c["targets"][0].remove("night");c["pulse_s"]=0.5;c["wait_s"]=0;
    CHECK(read(d,list,error));CHECK(std::isnan(list[0].targets[0].target.day));CHECK(std::isnan(list[0].targets[0].target.night));
    CHECK_EQ(list[0].pulse_ms,500U);CHECK_EQ(list[0].wait_ms,0U);
    c.remove("targets");CHECK(read(d,list,error));CHECK(list[0].targets.empty());
  }
}
