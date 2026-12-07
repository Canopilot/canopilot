#include <map>
#include <limits>
#include <ArduinoJson.h>
#include "datalog.h"
#include "harness.h"
#include "master.h"
#include "profile.h"
using namespace cp;
namespace {
constexpr int64_t offset=-3*3600;
WallTime wall(int32_t day,int32_t sec) { return {true,int64_t(day)*86400+sec-offset,sec,day}; }
WallTime wall_offset(int32_t day,int32_t sec,int32_t utc_offset) { return {true,int64_t(day)*86400+sec-utc_offset,sec,day}; }
struct Disk : DataLog {
  std::map<int32_t,std::vector<std::string>> rows;
  uint32_t reads{0};
  void append(const LogRecord &r) override { rows[r.day].push_back(csv_line(r,"cuarto")); }
  bool read_day(int32_t day,const ReadCallback &cb) override { ++reads; for(const auto &row:rows[day])cb(row);return true; }
  void sample(const WallTime &t,const char *key,const char *value,LogKind kind=LogKind::SENSOR) { LogRecord r;r.time_valid=true;r.epoch_s=t.epoch_s;r.day=t.day;r.sec_of_day=t.sec_of_day;r.id=key;r.value=value;r.kind=kind;append(r); }
  void aggregate(const WallTime &t,const char *key,const char *value,float min,float max,uint32_t n) { LogRecord r;r.time_valid=true;r.epoch_s=t.epoch_s;r.day=t.day;r.sec_of_day=t.sec_of_day;r.id=key;r.value=value;r.kind=LogKind::SENSOR;r.aggregate=true;r.min=min;r.max=max;r.n=n;append(r); }
  void context(const WallTime &t,int32_t utc_offset,const Phase &phase,uint64_t seq=1) {
    JsonDocument value;value["v"]=1;value["utc_offset_s"]=utc_offset;value["seq"]=seq;
    JsonObject saved_phase=value["phase"].to<JsonObject>();write_phase(saved_phase,phase);saved_phase.remove("started_on");
    write_controllers(value["controllers"].to<JsonObject>(),std::vector<ControllerConfig>{});
    LogRecord r;r.time_valid=true;r.epoch_s=t.epoch_s;r.day=t.day;r.sec_of_day=t.sec_of_day;r.kind=LogKind::EVENT;r.id="analysis_context";
    serializeJson(value,r.value);append(r);
  }
};
JsonDocument get(Master &m,const char *query,const WallTime &w) { auto response=m.api("GET","/cp/api/data",query,"",w,1000);CHECK_EQ(response.status,200);JsonDocument d;CHECK(!deserializeJson(d,response.body));return d; }
bool has(JsonDocument &d,const char *key) { for(JsonVariantConst k:d["keys"].as<JsonArrayConst>())if(k.as<std::string>()==key)return true;return false; }
}

TEST_CASE("historial: catalogo de sensores retirados lee CSV tras reboot y respeta rango") {
  const int32_t day=days_from_civil(2026,10,10);const auto now=wall(day,12*3600);Disk disk;
  disk.sample(wall(day-5,12*3600),"retirado/temp","24");
  disk.sample(wall(day,11*3600),"reciente/co2","900");
  disk.sample(wall(day,11*3600),"reciente/co2","901");
  disk.sample(wall(day-8,12*3600),"viejo/temp","25");
  disk.sample(wall(day,13*3600),"futuro/rh","60");
  disk.sample(wall(day,11*3600),"malo/rh","nan");
  disk.sample(wall(day,11*3600),"orden/temp","24",LogKind::ACTION);
  Master m(nullptr,&disk,nullptr);m.begin();
  auto week=get(m,"hours=168",now);CHECK(has(week,"retirado/temp"));CHECK(has(week,"reciente/co2"));CHECK_EQ(week["keys"].size(),2U);
  auto six=get(m,"hours=6",now);CHECK_EQ(six["keys"].size(),1U);CHECK(has(six,"reciente/co2"));CHECK(!has(six,"retirado/temp"));
  auto legacy=get(m,"",now);CHECK_EQ(legacy["keys"].size(),0U);
}

TEST_CASE("historial: catalogo historico rechaza rango invalido y no inventa hora") {
  Disk disk;Master m(nullptr,&disk,nullptr);m.begin();const auto now=wall(days_from_civil(2026,10,10),12*3600);
  for(const char *q:{"hours=", "hours=7", "hours=-1", "hours=foo"})CHECK_EQ(m.api("GET","/cp/api/data",q,"",now,0).status,400);
  CHECK_EQ(m.api("GET","/cp/api/data","hours=168","",WallTime{},0).status,409);
  CHECK_EQ(m.api("GET","/cp/api/data","","",WallTime{},0).status,200);
}

TEST_CASE("historial: serie retirada ya disponible por clave mantiene lectura historica") {
  Disk disk;const auto now=wall(days_from_civil(2026,10,10),12*3600);disk.sample(wall(now.day-2,12*3600),"retirado/temp","24");
  Master m(nullptr,&disk,nullptr);m.begin();auto response=m.api("GET","/cp/api/history","hours=168&keys=retirado/temp","",now,0);CHECK_EQ(response.status,200);
  JsonDocument d;CHECK(!deserializeJson(d,response.body));CHECK_EQ(d["series"]["retirado/temp"].size(),1U);CHECK_NEAR(d["series"]["retirado/temp"][0][1].as<float>(),24,1e-6);
}

TEST_CASE("catalogo fijo descubre clave solo en archivo antiguo con bounds y lectura acotada") {
  const int32_t day=days_from_civil(2026,10,10);const auto now=wall(day,12*3600);Disk disk;
  disk.sample(wall(day-30,12*3600),"old-only/temp","24");
  Master m(nullptr,&disk,nullptr);m.begin();
  const int64_t from=wall(day-30,11*3600).epoch_s,to=wall(day-30,13*3600).epoch_s;
  const std::string old_query="from="+std::to_string(from)+"&to="+std::to_string(to);
  CHECK_EQ(m.api("GET","/cp/api/state","","",now,0).status,200);  // calienta la captura de contexto compartida
  disk.reads=0;
  auto old=get(m,old_query.c_str(),now);
  CHECK_EQ(old["range_mode"].as<std::string>(),std::string("explicit-v1"));
  CHECK_EQ(old["from"].as<int64_t>(),from);CHECK_EQ(old["to"].as<int64_t>(),to);
  CHECK(has(old,"old-only/temp"));const uint32_t old_reads=disk.reads;CHECK_EQ(old_reads,5U);
  const auto history=m.api("GET","/cp/api/history",("keys=old-only/temp&"+old_query).c_str(),"",now,0);
  CHECK_EQ(history.status,200);JsonDocument data;CHECK(!deserializeJson(data,history.body));
  CHECK_EQ(data["range_mode"].as<std::string>(),std::string("explicit-v1"));
  CHECK_EQ(data["from"].as<int64_t>(),from);CHECK_EQ(data["to"].as<int64_t>(),to);
  CHECK_EQ(data["series"]["old-only/temp"].size(),1U);
  CHECK(disk.reads-old_reads<=27U);

  disk.reads=0;
  const int64_t recent_from=wall(day,10*3600).epoch_s,recent_to=wall(day,12*3600).epoch_s;
  const std::string recent_query="from="+std::to_string(recent_from)+"&to="+std::to_string(recent_to);
  const auto recent=get(m,recent_query.c_str(),now);
  CHECK_EQ(recent["range_mode"].as<std::string>(),std::string("explicit-v1"));
  CHECK_EQ(disk.reads,old_reads);
  auto week=get(m,"hours=168",now);
  CHECK(week["range_mode"].isNull());CHECK(!has(week,"old-only/temp"));
}

TEST_CASE("catalogo fijo exige ambos bounds, acuse explicito y rango valido") {
  Disk disk;Master m(nullptr,&disk,nullptr);m.begin();const auto now=wall(days_from_civil(2026,10,10),12*3600);
  const int64_t from=now.epoch_s-3600,to=now.epoch_s;
  for(const std::string &q:{"from="+std::to_string(from),"to="+std::to_string(to),
      "from="+std::to_string(from)+"&to="+std::to_string(from),
      "from=9223372036854775808&to="+std::to_string(to),
      "from="+std::to_string(from)+"&to="+std::to_string(to)+"&hours=168"})
    CHECK_EQ(m.api("GET","/cp/api/data",q,"",now,0).status,400);
  CHECK_EQ(m.api("GET","/cp/api/data","from=1&to=2","",WallTime{},0).status,409);
}

TEST_CASE("catalogo fijo protege margenes del calendario al expandir dias") {
  Disk disk;Master m(nullptr,&disk,nullptr);m.begin();
  const int32_t low=std::numeric_limits<int32_t>::min()+146098;
  const int32_t high=std::numeric_limits<int32_t>::max()-719469;
  for(const int32_t day:{low,high}) {
    const auto now=wall(day,12*3600);
    const int64_t from=now.epoch_s-3600,to=now.epoch_s;
    const std::string q="from="+std::to_string(from)+"&to="+std::to_string(to);
    CHECK_EQ(m.api("GET","/cp/api/data",q.c_str(),"",now,0).status,400);
  }
}

TEST_CASE("historia fija encuentra CSV ISO al cambiar offset entre Master y muestra") {
  Disk disk;
  const int32_t utc_day=days_from_civil(2026,10,12);
  const auto source=wall_offset(utc_day-1,23*3600+30*60,-12*3600);
  const int64_t epoch=static_cast<int64_t>(utc_day)*86400+41400;
  CHECK_EQ(source.epoch_s,epoch);
  disk.sample(source,"offset-change/temp","20");
  const int64_t from=static_cast<int64_t>(utc_day)*86400+40800,to=epoch+60;
  const auto predecessor_local=from-2*86400-12*3600;
  const auto predecessor=wall_offset(static_cast<int32_t>(predecessor_local/86400),static_cast<int32_t>(predecessor_local%86400),-12*3600);
  Phase before=default_phases().front();
  before.lights_on_minute=0;
  disk.context(predecessor,-12*3600,before);
  const auto crossing=wall_offset(utc_day-1,23*3600+30*60+40,-12*3600);
  const int64_t after_local=to+10+86340;
  const auto after_to=wall_offset(static_cast<int32_t>(after_local/86400),static_cast<int32_t>(after_local%86400),86340);
  CHECK_EQ(crossing.epoch_s,epoch+40);CHECK_EQ(after_to.epoch_s,to+10);
  disk.aggregate(crossing,"offset-change/temp","22",21,23,3);
  Phase changed=before;changed.light_minutes=12*60;
  disk.context(after_to,86340,changed,2);
  Master m(nullptr,&disk,nullptr);m.begin();
  const auto now=wall_offset(utc_day+1,6000,14*3600);
  const std::string query="keys=offset-change/temp&from="+std::to_string(from)+"&to="+std::to_string(to)+"&stats=1";
  const auto response=m.api("GET","/cp/api/history",query,"",now,0);
  CHECK_EQ(response.status,200);
  JsonDocument doc;CHECK(!deserializeJson(doc,response.body));
  CHECK_EQ(doc["range_mode"].as<std::string>(),std::string("explicit-v1"));
  CHECK_EQ(doc["series"]["offset-change/temp"].size(),1U);
  CHECK_EQ(doc["series"]["offset-change/temp"][0][0].as<int64_t>(),epoch);
  CHECK_EQ(doc["contexts"].size(),1U);CHECK_EQ(doc["contexts"][0]["at"].as<int64_t>(),predecessor.epoch_s);
  CHECK_EQ(doc["cycle_stats"]["offset-change/temp"]["night"]["samples"].as<uint32_t>(),1U);
  CHECK_EQ(doc["cycle_stats"]["offset-change/temp"]["unknown"]["samples"].as<uint32_t>(),1U);
  CHECK_EQ(doc["selection_stats"]["offset-change/temp"]["n"].as<uint32_t>(),4U);
  CHECK_EQ(doc["selection_stats"]["offset-change/temp"]["coverage_s"].as<uint32_t>(),60U);
}
