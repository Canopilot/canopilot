#include <ArduinoJson.h>
#include <map>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;
namespace {
struct SourceStore : cptest::ConfiguredStore {
  std::map<std::string,std::string> data;
  bool load(const std::string &key,std::string &out) override {
    const auto it=data.find(key); if(it==data.end())return false; out=it->second; return true;
  }
  bool save(const std::string &key,const std::string &value) override {data[key]=value;return true;}
};
std::string control(const std::string &points, bool enabled=true) {
  return std::string(R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":)")+
    points+R"(},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[],"enabled":)"+(enabled?"true":"false")+"}]}";
}
void sensors(Master &m) {
  m.on_discovered(DriverKind::ESPHOME,"192.168.1.20","clima",true,0);
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","",R"({"id":"clima","room":"cuarto","kind":"clima","links":[
    {"entity":"sensor/A Humidity","key":"sht-a/rh"},{"entity":"sensor/B Humidity","key":"sht-b/rh"}]})",at(10,0),0).status,200);
}
}
TEST_CASE("explicit-source: enabled controller rejects empty selection atomically") {
  SourceStore store; Master m(&store,nullptr,nullptr); m.begin(); sensors(m);
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[\"sht-b\"]"),at(10,0),0).status,200);
  const auto saved=store.data["controllers"];
  const auto before=m.api("GET","/cp/api/controllers","","",at(10,0),0).body;
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[]"),at(10,0),0).status,400);
  CHECK_EQ(store.data["controllers"],saved);
  CHECK_EQ(m.api("GET","/cp/api/controllers","","",at(10,0),0).body,before);
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[\"\"]"),at(10,0),0).status,400);
  m.room().on_sensor("sht-a/rh",20.0f,1000,at(10,0));
  m.room().on_sensor("sht-b/rh",65.0f,1000,at(10,0));
  float value=0;
  CHECK(source_value(m.room().signals(),m.room().config().controllers[0].source,Variable::RH,1000,value));
  CHECK_EQ(value,65.0f);
  CHECK_EQ(m.api("POST","/cp/api/virtuals","",R"({"virtuals":[{"id":"mix","op":"average","points":["sht-a","sht-b"]}]})",at(10,0),1000).status,200);
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[\"mix\"]"),at(10,0),1000).status,200);
}
TEST_CASE("explicit-source: legacy empty selection stays stored without implicit SHT mix") {
  SourceStore store; store.data["controllers"]=control("[]");
  Master m(&store,nullptr,nullptr); m.begin(); sensors(m);
  m.tick(at(10,0),1000);
  m.tick(at(10,1),1000 + kDefaultControllerNoDataGraceMs);
  CHECK(m.room().config().controllers.size()==1);
  CHECK(m.room().config().controllers[0].source.points.empty());
  CHECK_EQ(store.data["controllers"],control("[]"));
  const auto state=m.api("GET","/cp/api/state","","",at(10,1),1000 + kDefaultControllerNoDataGraceMs);
  JsonDocument doc; CHECK(!deserializeJson(doc,state.body));
  CHECK(doc["controllers"][0]["no_data"].as<bool>());
  CHECK(doc["config_errors"].size()>0);
}
TEST_CASE("explicit-source: disabled draft is preserved and activation requires selection") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[]",false),at(10,0),0).status,200);
  CHECK_EQ(m.api("POST","/cp/api/controllers","",control("[]",true),at(10,0),0).status,400);
}
