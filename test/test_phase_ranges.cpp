#include <ArduinoJson.h>
#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "vpd.h"
using namespace cp;
namespace {
ApiResponse save(Master &m,JsonDocument &d) { std::string b;serializeJson(d,b);return m.api("POST","/cp/api/phases","",b,cptest::at(10,0),1000); }
std::string current(Master &m) { return m.api("GET","/cp/api/phases","","",cptest::at(10,0),1000).body; }
void base(Master &m,JsonDocument &d) { CHECK(!deserializeJson(d,current(m))); }
}
TEST_CASE("fases: T y HR fuera de limites del editor se rechazan sin modificar fases") {
  struct Edge {const char *field;float value;};
  for (const Edge edge:{Edge{"temp",-0.1f},Edge{"temp",50.1f},Edge{"rh",0},Edge{"rh",100.1f}}) {
    for (const char *when:{"day","night"}) {
      Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(m,d);const auto before=current(m);
      JsonObject sp=d["phases"][0][when].as<JsonObject>();sp.remove("vpd");sp["temp"]=25;sp["rh"]=50;sp[edge.field]=edge.value;
      CHECK_EQ(save(m,d).status,400);CHECK_EQ(current(m),before);
    }
  }
}
TEST_CASE("fases: VPD imposible para temperatura se rechaza sin tocar la tabla") {
  for (const char *when:{"day","night"}) {
    Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(m,d);const auto before=current(m);
    JsonObject sp=d["phases"][0][when].as<JsonObject>();sp.remove("rh");sp["temp"]=10;sp["vpd"]=4;
    CHECK_EQ(save(m,d).status,400);CHECK_EQ(current(m),before);
    sp["vpd"]=0.5;CHECK_EQ(save(m,d).status,200);
  }
}
TEST_CASE("fases: limites T HR y saturacion validos no reciben minimos agronomicos") {
  struct Edge {float temp;float rh;};
  for (const Edge edge:{Edge{0,1},Edge{50,100},Edge{25,40}}) {
    Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(m,d);
    for (const char *when:{"day","night"}) { JsonObject sp=d["phases"][0][when].as<JsonObject>();sp.remove("vpd");sp["temp"]=edge.temp;sp["rh"]=edge.rh; }
    CHECK_EQ(save(m,d).status,200);CHECK(!deserializeJson(d,current(m)));
    CHECK_NEAR(d["phases"][0]["day"]["temp"].as<float>(),edge.temp,0.001);
    CHECK_NEAR(d["phases"][0]["day"]["rh"].as<float>(),edge.rh,0.001);
  }
  Master m(nullptr,nullptr,nullptr);m.begin();JsonDocument d;base(m,d);
  for (const char *when:{"day","night"}) {JsonObject sp=d["phases"][0][when].as<JsonObject>();sp.remove("rh");sp["temp"]=10;sp["vpd"]=saturation_vapor_pressure_kpa(10);}
  CHECK_EQ(save(m,d).status,200);
}
