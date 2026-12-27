// Comportamientos sueltos del master que promete la documentación: presencia, orden de acciones, almacenamiento, respaldo y riego.
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <sys/stat.h>
#include "configured_store.h"
#include "harness.h"
#include "fakes.h"
#include "master.h"
#include "datalog.h"
#include "profile.h"
#include "proto_shelly_tasmota.h"

#include "../sim/master_host/history_reader.h"

namespace audit_pc {
#include "audit-filelog.inc"
}
namespace audit_sd {
// Sólo sustituye mount/GPIO y la raíz del FS; append se extrae del target sin cambiar lógica.
class SdLog : public cp::DataLog {
 public:
  std::string dir;
  bool mounted_{true};
  std::string room_{"Sala"};
  cp::CsvWriter csv_{{32 * 1024, 30000, 8}};
  void set_room(const std::string &room) { room_ = room; }
  bool ready() const override { return mounted_ && csv_.pending() == 0; }
  void append(const cp::LogRecord &) override;
};
#include "audit-sdlog.inc"
}
namespace {
using namespace cp;
using cptest::at;
struct StoreA : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key]; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
Rule rule_a(std::vector<Action> actions) {
  Rule r; r.id = "audit"; r.trigger.kind = TriggerKind::TIME_OF_DAY; r.trigger.minute_of_day = 600;
  r.actions = std::move(actions); return r;
}
Action switch_a(std::string output, bool on) {
  Action a; a.kind = ActionKind::SWITCH; a.output = std::move(output); a.on = on; return a;
}
void add_a(Master &m, const std::string &links) {
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"esphome","host":"127.0.0.1","id":"p"})", at(9,59),0).status,200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", "{\"id\":\"p\",\"links\":"+links+"}", at(9,59),0).status,200);
}
std::string contents(const std::string &path) {
  std::ifstream in(path); return std::string(std::istreambuf_iterator<char>(in), {});
}
LogRecord record_a(bool timed=true) {
  LogRecord r; r.time_valid=timed; r.day=0; r.kind=LogKind::ACTION;
  r.id="p/out"; r.value="off"; r.cause="regla:audit"; r.ms=1234; return r;
}
}

TEST_CASE("confirmado persistido ausente desde arranque avisa a 5 min") {
  StoreA store; Master original(&store,nullptr,nullptr); original.begin();
  add_a(original,R"([{"entity":"switch/Salida","key":"p/out"}])");
  Master m(&store,nullptr,nullptr); m.begin();
  m.tick(at(10,4,59),299999); CHECK(!m.room().alerts().device_silent("p",299999));
  m.tick(at(10,5),300000); CHECK(m.room().alerts().device_silent("p",300000));
  CHECK(m.room().alerts().active().count("sin-senal:p") == 1);
}

TEST_CASE("acciones switch dim IR salen en el orden del Hacer; una salida repetida queda en su ultimo estado") {
  Action dim; dim.kind=ActionKind::DIM; dim.output="d"; dim.level_pct=50;
  Action ir; ir.kind=ActionKind::IR; ir.output="ir"; ir.ir_mode="off";
  {
    cptest::FakeIo io; Room r(&io,nullptr,nullptr); RoomConfig c;
    c.rules={rule_a({switch_a("z",true),switch_a("a",true),dim,ir})};
    r.configure(c); r.tick(at(9,59),0); r.tick(at(10,0),60000);
    CHECK_EQ(io.sent.size(),4U);
    if (io.sent.size()==4) {
      CHECK_EQ(io.sent[0].output,std::string("z")); CHECK_EQ(io.sent[1].output,std::string("a"));
      CHECK_EQ(io.sent[2].output,std::string("d")); CHECK_EQ(io.sent[3].output,std::string("ir"));
    }
  }
  {
    cptest::FakeIo io; Room r(&io,nullptr,nullptr); RoomConfig c;
    c.rules={rule_a({switch_a("z",true),switch_a("a",true),dim,switch_a("z",false),ir})};
    r.configure(c); r.tick(at(9,59),0); r.tick(at(10,0),60000);
    CHECK_EQ(io.sent.size(),4U);
    if (io.sent.size()==4) {
      CHECK_EQ(io.sent[0].output,std::string("a")); CHECK_EQ(io.sent[1].output,std::string("d"));
      CHECK_EQ(io.sent[2].output,std::string("z")); CHECK(!io.sent[2].on);
      CHECK_EQ(io.sent[3].output,std::string("ir"));
    }
  }
}

TEST_CASE("una puntual sobre una salida de controlador se descarta y queda registrada como ignorada") {
  cptest::FakeIo io; cptest::FakeLog lg; Room r(&io,nullptr,&lg); RoomConfig c;
  ControllerConfig ctrl; ctrl.id="hr"; ctrl.variable=Variable::RH;
  ctrl.source={SourceOp::SINGLE,{"s"}}; ctrl.targets={{"vege",{60,60}}}; ctrl.band=5;
  ctrl.outputs={{"deshumidificador",Direction::LOWERS}}; c.roles={{"deshumidificador",{"p/out"}}}; c.controllers={ctrl};
  c.rules={rule_a({switch_a("p/out",true)})}; r.configure(c);
  r.on_sensor("s/rh",58,0); r.tick(at(9,59),0);
  r.on_device_state("p/out",false,at(9,59),0); io.sent.clear();
  r.tick(at(10,0),60000); r.tick(at(10,0,1),61000);
  for (const auto &s : io.sent) CHECK(!s.on);
  CHECK(r.arbiter().resolve("p/out").owner==Owner::CONTROLLER);
  bool ignored=false;
  for (const auto &e : lg.records) if (e.value.find("orden puntual ignorada")!=std::string::npos) ignored=true;
  CHECK(ignored);
}

TEST_CASE("primera luz entre umbrales arranca apagada, sin evento") {
  Light light; light.set_mode(LightMode::SENSOR); light.set_thresholds({1000,100});
  CHECK(light.update(at(10,0),0,500)==LightEvent::NONE);
  CHECK(light.state()==LightState::OFF);
  CHECK(light.update(at(10,0,1),1000,1200)==LightEvent::TURNED_ON);
}

TEST_CASE("con filas sin guardar el almacenamiento PC y SD no figura listo") {
  const std::string dir=".build/test/audit-missing/subdir";
  CHECK(!std::filesystem::exists(dir));
  audit_pc::FileLog pc; pc.dir=dir; pc.append(record_a()); CHECK(!pc.ready());
  audit_sd::SdLog sd; sd.dir=dir; sd.append(record_a()); CHECK(!sd.ready());
  Master m(nullptr,&pc,nullptr); m.begin();
  CHECK(m.api("GET","/cp/api/state","","",at(10,0),0).body.find("\"sd\":false")!=std::string::npos);
}

TEST_CASE("historial sin guardar: la SD que vuelve a escribir recibe las filas que faltaban, en orden") {
  const std::string dir=".build/test/audit-sd-vuelve"; std::filesystem::remove_all(dir);
  audit_sd::SdLog sd; sd.dir=dir;
  auto r=record_a(); r.value="uno"; r.ms=1000; sd.append(r);
  r.value="dos"; r.ms=2000; sd.append(r); CHECK(!sd.ready());
  std::filesystem::create_directories(dir);
  r.value="tres"; r.ms=3000; sd.append(r);
  CHECK(!std::filesystem::exists(daily_file_name(r.day,dir)));  // una tarjeta que falla no se prueba en cada fila: el loop espera
  r.value="cuatro"; r.ms=62000; sd.append(r);
  const auto saved=contents(daily_file_name(r.day,dir));
  size_t last=0;
  for (const char *v:{",uno,",",dos,",",tres,",",cuatro,"}) {
    const size_t at=saved.find(v); CHECK(at!=std::string::npos); CHECK(at>last); CHECK(saved.find(v,at+1)==std::string::npos); last=at;
  }
  CHECK(sd.ready()); std::filesystem::remove_all(dir);
}

TEST_CASE("toque deshumidificador en respaldo dura hasta franja siguiente") {
  Profile p({"deshumidificador"}); p.record(at(0,0,0,1),{true},450); p.record(at(0,7,30,1),{false},450);
  p.record(at(0,15,0,1),{false},900);
  NodeBackup b(&p,1000); b.heartbeat(0); b.tick(at(0,0,0,2),0,{false});
  const auto first=b.tick(at(0,0,1,2),1000,{false}); CHECK(!first.empty() && first.back().on);
  const auto cutoff=b.tick(at(0,7,30,2),450000,{true}); CHECK(!cutoff.empty() && !cutoff.back().on);
  // Perfil dejó OFF; el usuario vuelve a ON dentro de la misma franja.
  CHECK(b.tick(at(0,7,31,2),451000,{true}).empty());
  CHECK(b.tick(at(0,7,32,2),452000,{true}).empty());
  // Otra ejecución: el usuario apaga antes del corte automático y vuelve a prender.
  NodeBackup manual(&p,1000); manual.heartbeat(0); manual.tick(at(0,0,0,2),0,{false});
  manual.tick(at(0,0,1,2),1000,{false});
  CHECK(manual.tick(at(0,0,2,2),2000,{true}).empty());  // Obedeció: recién desde acá un cambio es de una mano.
  CHECK(manual.tick(at(0,2,0,2),120000,{false}).empty());
  CHECK(manual.tick(at(0,3,0,2),180000,{true}).empty());
  CHECK(manual.tick(at(0,7,30,2),450000,{true}).empty());
  auto next=manual.tick(at(0,15,0,2),900000,{true}); CHECK(!next.empty() && !next.back().on);
}

TEST_CASE("valvula sensor rechazada no permite ON bomba ni por observacion vencida") {
  // Configuración heredada: el alta por API ahora rechaza este rol de salida sobre un sensor.
  StoreA store;
  store.data["devices"] = R"({"devices":[{"id":"p","driver":"esphome","host":"127.0.0.1",
    "room":"Sala","status":"confirmed","links":[{"entity":"switch/Bomba","key":"p/pump","role":"bomba"},
    {"entity":"sensor/Zona","key":"p/valve","role":"zona1"}]}]})";
  Master m(&store,nullptr,nullptr); m.begin();
  m.room().irrigate_manual(1,60000);
  bool rejected=false; int pump_on=0;
  for (uint32_t t=0;t<40000;t+=1000) {
    m.tick(at(10,0),t);
    for (const auto &q:m.take_outbox()) pump_on+=q.purpose==HttpRequest::Purpose::COMMAND && q.output=="p/pump" && q.energizes;
    for (const auto &a:m.room().alerts().active()) rejected=rejected || a.first=="no-enviada:p/valve";
  }
  CHECK(rejected); CHECK_EQ(pump_on,0);
}

TEST_CASE("Tasmota UNKNOWN y Shelly canal parcial invalidan duty solo ilegible") {
  for (const auto driver:{DriverKind::TASMOTA,DriverKind::SHELLY}) {
    DeviceRegistry reg; reg.add_manual(driver,"127.0.0.1","p");
    const std::string e1=driver==DriverKind::TASMOTA?"POWER1":"switch:0";
    const std::string e2=driver==DriverKind::TASMOTA?"POWER2":"switch:1";
    CHECK(reg.confirm("p","","Sala","",{{e1,"p/a",""},{e2,"p/b",""}}));
    DeviceGateway gw(&reg); Room room(nullptr,nullptr,nullptr); RoomConfig cfg;
    cfg.output_sources={{"p/a",{"p",e1}},{"p/b",{"p",e2}}}; room.configure(cfg);
    for (uint32_t t=0;t<=kDutyWindowMs;t+=60000) {
      room.on_device_state("p/a",true,at(10,0),t); room.on_device_state("p/b",true,at(10,0),t);
    }
    float value=NAN; CHECK(room.signals().get("p/a_duty",kDutyWindowMs,value)); CHECK_NEAR(value,100,0.01);
    if(driver==DriverKind::TASMOTA) gw.on_tasmota_status("p",R"({"StatusSTS":{"POWER1":"UNKNOWN","POWER2":"ON"}})",room,at(10,0),kDutyWindowMs+1);
    else gw.on_shelly_status("p",R"({"switch:0":{"id":0,"output":"UNKNOWN"},"switch:1":{"id":1,"output":true}})",room,at(10,0),kDutyWindowMs+1);
    CHECK(!room.signals().get("p/a_duty",kDutyWindowMs+1,value));
    CHECK(room.signals().get("p/b_duty",kDutyWindowMs+1,value));
    bool on=false; CHECK(!room.observed("p/a",on)); CHECK(room.observed("p/b",on) && on);
  }
}

TEST_CASE("sin hora acciones y sensores se conservan en CSV PC y SD") {
  const std::string dir=".build/test/audit-undated"; std::filesystem::create_directories(dir);
  std::filesystem::remove(dir+"/sin-hora.csv");
  audit_pc::FileLog pc; pc.dir=dir;
  auto action=record_a(false); pc.append(action);
  auto sensor=action; sensor.kind=LogKind::SENSOR; sensor.id="s/rh"; sensor.value="58";
  pc.append(sensor);
  auto saved=contents(dir+"/sin-hora.csv"); CHECK(saved.find(",action,p/out,off,regla:audit")!=std::string::npos);
  CHECK(saved.find(",sensor,s/rh,58,")!=std::string::npos);
  std::filesystem::remove(dir+"/sin-hora.csv");
  audit_sd::SdLog sd; sd.dir=dir; sd.append(action); sd.append(sensor);
  saved=contents(dir+"/sin-hora.csv"); CHECK(saved.find(",action,p/out,off,regla:audit")!=std::string::npos);
  CHECK(saved.find(",sensor,s/rh,58,")!=std::string::npos);
}

TEST_CASE("nombre nuevo llega al sink SD antes del siguiente registro") {
  const std::string dir=".build/test/audit-room"; std::filesystem::create_directories(dir);
  const std::string path=daily_file_name(0,dir); std::filesystem::remove(path);
  audit_sd::SdLog sd; sd.dir=dir;
  Master m(nullptr,&sd,nullptr); m.begin();
  CHECK_EQ(m.api("POST","/cp/api/room","",R"({"id":"nuevo","light_mode":"schedule","on_lux":1000,"off_lux":100})",at(10,0),0).status,200);
  sd.append(record_a()); CHECK(contents(path).find(",nuevo,action,")!=std::string::npos);
}
