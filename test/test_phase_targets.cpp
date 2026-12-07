#include <map>
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
using namespace cp;
using cptest::at;
namespace {
struct Memory : cptest::ConfiguredStore {
  std::map<std::string,std::string> data;
  bool load(const std::string &s,std::string &out) override { auto it=data.find(s);if(it==data.end())return false;out=it->second;return true; }
  bool save(const std::string &s,const std::string &out) override { data[s]=out;return true; }
};
JsonDocument read(Master &m,const char *path) { JsonDocument doc;CHECK(!deserializeJson(doc,m.api("GET",path,"","",at(10,0),1000).body));return doc; }
ApiResponse post(Master &m,const char *path,JsonDocument &doc) { std::string out;serializeJson(doc,out);return m.api("POST",path,"",out,at(10,0),1000); }
void setup(Master &m) {
  CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.22", "fixture"));
  CHECK(m.registry().confirm("fixture", "fixture", "cuarto", "clima",
      {{"sensor/T", "fixture/temp", ""}, {"sensor/HR", "fixture/rh", ""}}));
  const char *body=R"({"controllers":[{"id":"temp","name":"Temperatura","variable":"temp","source":{"op":"single","points":["fixture"]},"band":2,"targets":[{"phase":"vege","day":25,"night":21},{"phase":"flora","day":24,"night":20}],"outputs":[{"role":"extractor","direction":"lowers"}]},{"id":"rh","variable":"rh","source":{"op":"single","points":["fixture"]},"band":5,"targets":[{"phase":"flora","day":60,"night":55}],"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})";
  CHECK_EQ(m.api("POST","/cp/api/controllers","",body,at(10,0),1000).status,200);
}
void remove_flora(JsonDocument &doc) { JsonArray phases=doc["phases"].as<JsonArray>();for(size_t i=0;i<phases.size();++i)if(phases[i]["name"].as<std::string>()=="flora"){phases.remove(i);return;}CHECK(false); }
}

TEST_CASE("objetivos por fase: borrar fase limpia solo sus objetivos y persiste tras reboot") {
  Memory store; Master m(&store,nullptr,nullptr);m.begin();setup(m);
  auto before=read(m,"/cp/api/controllers"),phases=read(m,"/cp/api/phases");remove_flora(phases);
  CHECK_EQ(post(m,"/cp/api/phases",phases).status,200);
  auto after=read(m,"/cp/api/controllers");
  CHECK_EQ(after["controllers"].size(),2U);
  CHECK_EQ(after["controllers"][0]["targets"].size(),1U);
  CHECK_EQ(after["controllers"][0]["targets"][0]["phase"].as<std::string>(),std::string("vege"));
  CHECK_NEAR(after["controllers"][0]["targets"][0]["day"].as<float>(),25,1e-6);
  CHECK_EQ(after["controllers"][1]["targets"].size(),0U);
  for(size_t i=0;i<2;++i)for(const char *key:{"id","name","variable","source","band","outputs","enabled"}) {
    std::string a,b;serializeJson(before["controllers"][i][key],a);serializeJson(after["controllers"][i][key],b);CHECK_EQ(a,b);
  }
  Master reboot(&store,nullptr,nullptr);reboot.begin();auto saved=read(reboot,"/cp/api/controllers");
  std::string a,b;serializeJson(after,a);serializeJson(saved,b);CHECK_EQ(a,b);
}

TEST_CASE("objetivos por fase: rechazo de fases no altera objetivos ni almacenamiento") {
  Memory store;Master m(&store,nullptr,nullptr);m.begin();setup(m);
  const auto saved=store.data;auto before=read(m,"/cp/api/controllers"),phases=read(m,"/cp/api/phases");remove_flora(phases);
  // El active del cuerpo se ignora; sin la activa (vege) en la lista el master rechaza y no cambia nada.
  {JsonArray list=phases["phases"].as<JsonArray>();for(size_t i=0;i<list.size();++i)if(list[i]["name"].as<std::string>()=="vege"){list.remove(i);break;}}
  CHECK_EQ(post(m,"/cp/api/phases",phases).status,400);
  CHECK(store.data==saved);auto after=read(m,"/cp/api/controllers");std::string a,b;serializeJson(before,a);serializeJson(after,b);CHECK_EQ(a,b);
}

TEST_CASE("objetivos por fase: editar horario sin borrar fase conserva todos los objetivos") {
  Memory store;Master m(&store,nullptr,nullptr);m.begin();setup(m);
  const auto saved=store.data["controllers"];auto phases=read(m,"/cp/api/phases");phases["phases"][0]["lights_on"]="07:00";
  CHECK_EQ(post(m,"/cp/api/phases",phases).status,200);CHECK_EQ(store.data["controllers"],saved);
}
