#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "profile.h"

namespace {
using namespace cp;
using cptest::at;

static void check(bool ok, const char *tag) { if (!ok) cptest::report(__FILE__, __LINE__, tag); }
static bool last_on(const cptest::FakeIo &io, const std::string &key) { auto v=io.to(key); return !v.empty() && v.back().on; }
static ControllerConfig co2_config() {
  ControllerConfig c; c.id="co2"; c.variable=Variable::CO2; c.source={SourceOp::SINGLE,{"gas"}};
  c.targets={{"vege",{1000,1000}}}; c.band=100; c.outputs={{"co2_valvula",Direction::RAISES}};
  return c;
}
static RoomConfig co2_room() {
  RoomConfig c; c.roles={{"co2_valvula",{"gas/valve"}},{"extractor",{"fan/out"}},{"luz",{"light/out"}}}; c.controllers={co2_config()}; return c;
}
struct MemStore : cptest::ConfiguredStore {
 std::map<std::string,std::string> data;
 bool load(const std::string &s,std::string &v) override { auto i=data.find(s); if(i==data.end())return false;v=i->second;return true; }
 bool save(const std::string &s,const std::string &v) override {data[s]=v;return true;}
};
static void confirm(Master &m) {
 m.on_discovered(DriverKind::ESPHOME,"127.0.0.1","cp-riego",true,0,18099);
 auto r=m.api("POST","/cp/api/devices/confirm","",R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},{"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}]})",at(10,0),0);
 if(r.status!=200) { std::printf("setup error: %s\n",r.body.c_str());std::exit(2); } m.take_outbox();
}
static SseEvent state(const char *name, bool on) { SseEvent e;e.event="state";e.data=std::string("{\"name_id\":\"switch/")+name+"\",\"state\":\""+(on?"ON":"OFF")+"\"}";return e; }

static void riego_reinicio() {
 MemStore store;Master old(&store,nullptr,nullptr);old.begin();confirm(old);old.room().irrigate_manual(1,300000);
 old.tick(at(10,0),0);old.tick(at(10,0,1),1000);old.take_outbox();
 Master restarted(&store,nullptr,nullptr);restarted.begin();
 restarted.on_esphome_event("riego1",state("Bomba",true),at(10,0,2),0);
 restarted.on_esphome_event("riego1",state("Zona 1",true),at(10,0,2),0);
 int commands=0,hb=0; for(uint32_t t=0;t<=600000;t+=1000) {restarted.tick(at(10,10),t);for(auto &q:restarted.take_outbox()){commands+=q.purpose==HttpRequest::Purpose::COMMAND;hb+=q.path=="/cp/hb";}}
 bool on=false;bool observed=restarted.room().observed("riego1/zona1",on);
 std::printf("riego: restart commands=%d heartbeats=%d observed_valve_on=%d running=%d\n",commands,hb,observed&&on,restarted.room().irrigation().running());
 check(commands>=2&&hb>0&&!restarted.room().irrigation().running(),"riego: restart abandons active irrigation");
}
static void riego_off_rechazado() {
 Master m(nullptr,nullptr,nullptr);m.begin();confirm(m);m.room().irrigate_manual(1,2000);
 int failed_off=0,retry=0;bool pump=true,valve=true;
 for(uint32_t t=0;t<=65000;t+=1000) {
   // Real actuators report ON continuously after rejected OFF.
   m.on_esphome_event("riego1",state("Bomba",pump),at(10,0),t);m.on_esphome_event("riego1",state("Zona 1",valve),at(10,0),t);
   m.tick(at(10,0),t);
   for(auto &q:m.take_outbox()) if(q.purpose==HttpRequest::Purpose::COMMAND&&q.path.find("turn_off")!=std::string::npos){if(t<=4000){++failed_off;m.on_response(q,-1,"",at(10,0),t);}else ++retry;}
 }
 std::printf("riego: rejected_OFF=%d retries_after_recovery=%d running=%d\n",failed_off,retry,m.room().irrigation().running());
 check(failed_off>0&&retry>0,"riego: failed irrigation OFF never retried even with ON observations");
}
static void manual_duracion_minima(){
 Master m(nullptr,nullptr,nullptr);m.begin();confirm(m);
 auto response=m.api("POST","/cp/api/manual","",R"({"output":"riego1/zona1","on":true,"minutes":0.000001})",at(10,0),0);
 m.tick(at(10,0),0);m.take_outbox();m.tick(at(11,0),3600000);
 auto resolution=m.room().arbiter().resolve("riego1/zona1");std::printf("manual: requested_minutes=0.000001 status=%d owner=%s on_after_1h=%d\n",response.status,to_string(resolution.owner),resolution.on);
 check(response.status==400&&resolution.owner!=Owner::MANUAL&&!resolution.on,"manual: positive manual duration rounds to unlimited latch");
 auto rule_response=m.api("POST","/cp/api/rules","",R"({"rules":[{"id":"tiny","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"riego1/zona1","on":true,"minutes":0.000001}]}]})",at(10,0),0);
 CHECK_EQ(rule_response.status,400);
}
static void respaldo_zonas() {
 Profile p({"bomba","zona1","zona2"});
 // One 15-min slot: zone 1 then zone 2, never simultaneously; pump on throughout.
 p.record(at(10,0,0,1),{true,true,false},450);p.record(at(10,7,30,1),{true,false,true},450);
 NodeBackup b(&p,1000);b.heartbeat(0);b.tick(at(10,0,0,2),0,{false,false,false});
 auto v=b.tick(at(10,0,1,2),1000,{false,false,false});bool on[3]={false,false,false};for(auto q:v)on[q.output]=q.on;
 std::printf("respaldo: backup pump=%d zone1=%d zone2=%d first_command_output=%zu\n",on[0],on[1],on[2],v.empty()?99:v[0].output);
 check(!on[0]&&on[1]&&!on[2],"respaldo: fallback overlaps zones and commands pump first");
 auto closed=b.tick(at(10,7,30,2),450000,{true,true,false});for(auto q:closed)on[q.output]=q.on;
 std::printf("respaldo: at_450s pump=%d zone1=%d zone2=%d\n",on[0],on[1],on[2]);check(!on[0]&&!on[1]&&!on[2],"respaldo: fallback leaves pump ON after both zones close");
 auto next=b.tick(at(10,7,31,2),451000,{false,false,false});
 for (auto q:next) on[q.output]=q.on;
 CHECK(!on[0] && !on[1] && on[2]);
 next=b.tick(at(10,7,32,2),452000,{false,false,true});
 for (auto q:next) on[q.output]=q.on;
 CHECK(on[0] && !on[1] && on[2]);
 CHECK(!next.empty() && next.back().output == 0 && next.back().on);
}
static void respaldo_un_segundo() {
 // Boot/sync just before the end of the slot: only the final second is observed ON.
 Profile p({"zona1"});p.record(at(10,14,59,1),{true},1);
 NodeBackup b(&p,1000);b.heartbeat(0);b.tick(at(10,0,0,2),0,{false});auto v=b.tick(at(10,0,1,2),1000,{false});
 bool on=!v.empty()&&v[0].on;auto after=b.tick(at(10,14,59,2),899000,{on});
 std::printf("respaldo: recorded_on_s=1 fraction=%.3f backup_on_at_899s=%d commands_at_899s=%zu\n",p.fraction(0,absolute_slot(at(10,0,0,2))),on,after.size());
 check(!on&&p.fraction(0,absolute_slot(at(10,0,0,2))) < 0.0f,"respaldo: one second of learning becomes full 15 minute irrigation");
}
static void reloj_salto_adelante() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);RoomConfig cfg;cfg.irrigation.pump="water/pump";
 Rule rule;rule.id="light-irrigation";rule.trigger.kind=TriggerKind::LIGHT;rule.trigger.light_on=true;Action a;a.kind=ActionKind::SWITCH;a.output="water/pump";a.on=true;a.duration_ms=300000;rule.actions={a};cfg.rules={rule};r.configure(cfg);
 r.tick(at(5,0),0);r.tick(at(8,0),1000);
 std::printf("reloj: forward_clock_jump_pump_on=%d\n",last_on(io,"water/pump"));
 check(!last_on(io,"water/pump"),"reloj: large SNTP jump fires zero-offset light rule");
 r.tick(at(5,0),2000);r.tick(at(8,0),3000);CHECK(!last_on(io,"water/pump"));
 r.tick(at(5,59,59,1),4000);r.tick(at(6,0,0,1),5000);CHECK(last_on(io,"water/pump"));
}
static void reloj_vuelta_atras() {
 RulesEngine eng;Rule rule;rule.id="daily-water";rule.trigger.kind=TriggerKind::TIME_OF_DAY;rule.trigger.minute_of_day=600;eng.set_rules({rule});RuleContext c;
 int count=0;c.wall=at(9,59,59);c.now_ms=0;count+=int(eng.evaluate(c).size());c.wall=at(10,0);c.now_ms=1000;count+=int(eng.evaluate(c).size());
 c.wall=at(9,59,59);c.now_ms=2000;count+=int(eng.evaluate(c).size());c.wall=at(10,0);c.now_ms=3000;count+=int(eng.evaluate(c).size());
 std::printf("reloj: same_day_same_time_fires=%d\n",count);check(count==1,"reloj: backwards one second and re-cross repeats daily irrigation");
 c.wall=at(9,59,59,1);c.now_ms=4000;CHECK(eng.evaluate(c).empty());
 c.wall=at(10,0,0,1);c.now_ms=5000;CHECK_EQ(eng.evaluate(c).size(),1U);
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);RoomConfig cfg;cfg.irrigation.pump="water/pump";Action a;a.kind=ActionKind::SWITCH;a.output="water/pump";a.on=true;a.duration_ms=2000;rule.actions={a};cfg.rules={rule};r.configure(cfg);auto rtick=[&](const WallTime &wall,uint32_t t){r.on_device_state("water/pump",last_on(io,"water/pump"),wall,t);r.tick(wall,t);};
 rtick(at(9,59,59),0);rtick(at(10,0),1000);rtick(at(10,0,3),4000);rtick(at(10,0,4),5000);rtick(at(9,59,59),6000);rtick(at(10,0),7000);
 int starts=0;for(auto q:io.to("water/pump"))starts+=q.on;std::printf("reloj: actual_irrigation_starts_after_5s_clock_correction=%d\n",starts);check(starts==1,"reloj: second irrigation starts after first job completed");
}
static void umbral_ruido() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);RoomConfig cfg;cfg.irrigation.pump="water/pump";Rule rule;rule.id="threshold-water";rule.trigger.kind=TriggerKind::SENSOR;rule.trigger.key="probe/moisture";rule.trigger.compare=Compare::BELOW;rule.trigger.value=50;
 Action a;a.kind=ActionKind::SWITCH;a.output="water/pump";a.on=true;a.duration_ms=1000;rule.actions={a};cfg.rules={rule};r.configure(cfg);
 for(uint32_t t=0;t<=15000;t+=1000){r.on_sensor("probe/moisture", t%4000==1000?49.99f:50.01f,t);r.on_device_state("water/pump",last_on(io,"water/pump"),at(10,0),t);r.tick(at(10,0),t);}
 int starts=0;for(auto q:io.to("water/pump"))starts+=q.on;std::printf("umbral: 0.02_span_noise_irrigation_starts=%d\n",starts);
 check(starts==1,"umbral: threshold has no rearm hysteresis causing repeated irrigation");
 r.on_sensor("probe/moisture",51.0f,16000);r.tick(at(10,0),16000);
 r.on_sensor("probe/moisture",49.99f,17000);r.tick(at(10,0),17000);
 int exact_band_starts=0;for(auto q:io.to("water/pump"))exact_band_starts+=q.on;
 CHECK_EQ(exact_band_starts,1);
 r.on_sensor("probe/moisture",51.01f,18000);r.tick(at(10,0),18000);
 r.on_sensor("probe/moisture",49.99f,19000);r.tick(at(10,0),19000);
 int rearmed_starts=0;for(auto q:io.to("water/pump"))rearmed_starts+=q.on;
 CHECK_EQ(rearmed_starts,2);
}
static void co2_lux_vencido() {
 cptest::FakeIo io; Room r(&io,nullptr,nullptr); auto cfg=co2_room(); cfg.light_mode=LightMode::SENSOR;cfg.light_sensor_key="clima/lux";r.configure(cfg);
 r.on_device_state("light/out",true,at(12,0),0);r.on_device_state("fan/out",false,at(12,0),0);r.on_sensor("clima/lux",2000,0);r.on_sensor("gas/co2",500,0);r.tick(at(12,0),0);CHECK(last_on(io,"gas/valve"));
 // Lux is now stale, lights physically off (external timer), ppm still refreshed.
 r.on_sensor("gas/co2",500,181000);r.tick(at(23,0),181000);r.tick(at(23,2,1),302000);
 std::printf("co2: stale_lux_light=%d valve_on=%d\n",int(r.light().state()),last_on(io,"gas/valve"));
 check(r.light().state()==LightState::UNKNOWN && !last_on(io,"gas/valve"),"co2: lux expired still permits CO2");
}
static void co2_enclavamientos() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);r.configure(co2_room());r.on_sensor("gas/co2",500,0);
 r.on_device_state("fan/out",true,at(2,0),0);r.manual("gas/valve",true,0,60000);r.tick(at(2,0),0);
 std::printf("co2: night_manual_on=%d controller_reason=%s\n",last_on(io,"gas/valve"),to_string(r.controller_steps()[0].why));
 check(!last_on(io,"gas/valve")&&r.controller_steps()[0].why==ControllerWhy::CO2_LIGHTS_OFF,"co2: manual overrides CO2 interlocks");
 // A timed rule similarly overrides interlocks.
 cptest::FakeIo io2;Room r2(&io2,nullptr,nullptr);auto cfg=co2_room();Rule rule;rule.id="gas-rule";rule.trigger.kind=TriggerKind::INTERVAL;rule.trigger.every_ms=1000;
 Action a;a.output="gas/valve";a.on=true;a.duration_ms=60000;rule.actions={a};cfg.rules={rule};r2.configure(cfg);r2.tick(at(2,0),0);r2.tick(at(2,0,1),1000);
 check(!last_on(io2,"gas/valve"),"co2: timed rule overrides CO2 interlocks");
 cptest::FakeIo io3;Room r3(&io3,nullptr,nullptr);auto conflict=co2_room();ControllerConfig other;other.id="thermal";other.variable=Variable::TEMP;other.source={SourceOp::SINGLE,{"thermal"}};other.band=1;other.outputs={{"co2_valvula",Direction::LOWERS}};conflict.controllers.push_back(other);
 r3.configure(conflict);r3.on_sensor("thermal/temp",35,0);r3.tick(at(2,0),0);
 check(!last_on(io3,"gas/valve")&&r3.controller_steps()[0].why==ControllerWhy::CO2_LIGHTS_OFF,"co2: unrelated controller ON defeats CO2 controller OFF at same priority");
}
static void co2_horario_luz() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);auto cfg=co2_room();r.configure(cfg);
 // User has physically switched off the light by manual override; schedule still says ON.
 cfg.roles["luz"]={"light/out"};r.configure(cfg);r.on_device_state("light/out",false,at(12,0),0);r.on_device_state("fan/out",false,at(12,0),0);r.manual("light/out",false,0);r.on_sensor("gas/co2",500,0);r.tick(at(12,0),0);
 std::printf("co2: effective_light_on=%d logical_light_on=%d valve_on=%d\n",last_on(io,"light/out"),r.light().state()==LightState::ON,last_on(io,"gas/valve"));
 check(!last_on(io,"light/out")&&r.light().state()==LightState::ON&&!last_on(io,"gas/valve"),"co2: CO2 uses schedule not resolved lights");
 cptest::FakeIo pending_io; Room pending(&pending_io,nullptr,nullptr); pending.configure(co2_room());
 pending.on_device_state("light/out",true,at(12,0),0);pending.on_device_state("fan/out",false,at(12,0),0);
 pending.on_sensor("gas/co2",500,0);pending.tick(at(12,0),0);
 pending.manual("light/out",false,1000,1000);pending.tick(at(12,0,1),1000);
 pending.on_device_state("gas/valve",false,at(12,0,2),2000);pending.tick(at(12,0,2),2000);
 CHECK(!last_on(pending_io,"light/out"));CHECK(!last_on(pending_io,"gas/valve"));
}
static void co2_extractor() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);auto cfg=co2_room();r.configure(cfg);
 r.on_device_state("light/out",true,at(12,0),0);r.on_sensor("gas/co2",500,0);r.on_device_state("fan/out",false,at(12,0),0);r.manual("fan/out",true,0);r.tick(at(12,0),0);
 r.on_device_unknown("fan/out",1000);r.tick(at(12,0,1),1000);
 std::printf("co2: fan_command_on=%d valve_command_on=%d last_controller_reason=%s\n",last_on(io,"fan/out"),last_on(io,"gas/valve"),to_string(r.controller_steps()[0].why));
 // First tick already commanded fan and gas ON together because it used previous observed OFF.
 bool firstGas=false;for(auto q:io.to("gas/valve")) if(q.on)firstGas=true;
 check(!firstGas&&last_on(io,"fan/out"),"co2: fan newly resolved ON and CO2 pulse sent in same tick");
 r.tick(at(12,0,5),5000);r.on_sensor("gas/co2",500,126000);r.tick(at(12,2,6),126000);
 bool staleOn=true;bool known=r.observed("fan/out",staleOn);
 std::printf("co2: unknown_fan_still_known=%d stale_off=%d pulse_126s=%d\n",known,!staleOn,last_on(io,"gas/valve"));
 check(!known&&!last_on(io,"gas/valve"),"co2: unknown extractor preserves obsolete OFF and keeps injection enabled");
 r.manual_release("fan/out");r.on_device_state("fan/out",false,at(12,0),0);
 r.on_device_state("light/out",true,at(12,3,1),181001);
 r.on_sensor("gas/co2",500,181001);r.tick(at(12,3,1),181001);
 CHECK(!last_on(io,"gas/valve"));
 r.on_device_state("gas/valve",false,at(12,3,2),181002);
 r.on_device_state("fan/out",false,at(12,3,2),181002);r.tick(at(12,3,2),181002);
 CHECK(last_on(io,"gas/valve"));
}
static void derivado_desborde() {
 cptest::FakeIo io;Room r(&io,nullptr,nullptr);auto cfg=co2_room();cfg.controllers[0].source={SourceOp::DIFF,{"a","b"}};r.configure(cfg);
 r.on_device_state("light/out",true,at(12,0),1000);r.on_device_state("fan/out",false,at(12,0),1000);r.on_sensor("a/co2",-3.4e38f,1000);r.on_sensor("b/co2",3.4e38f,1000);r.tick(at(12,0,1),1000);
 auto step=r.controller_steps()[0];std::printf("derivado: derived_value=%g active=%d no_data=%d valve_on=%d\n",double(step.value),step.active,step.no_data,last_on(io,"gas/valve"));
 check(!std::isfinite(step.value)&&!step.active&&step.no_data&&!last_on(io,"gas/valve"),"derivado: derived overflow accepted as live source");
}

}
TEST_CASE("control seguridad: co2 lux vencido") { co2_lux_vencido(); }
TEST_CASE("control seguridad: co2 enclavamientos") { co2_enclavamientos(); }
TEST_CASE("control seguridad: co2 horario luz") { co2_horario_luz(); }
TEST_CASE("control seguridad: co2 extractor") { co2_extractor(); }
TEST_CASE("control seguridad: derivado desborde") { derivado_desborde(); }
TEST_CASE("control seguridad: riego reinicio") { riego_reinicio(); }
TEST_CASE("control seguridad: riego off rechazado") { riego_off_rechazado(); }
TEST_CASE("control seguridad: manual duracion minima") { manual_duracion_minima(); }
TEST_CASE("control seguridad: respaldo zonas") { respaldo_zonas(); }
TEST_CASE("control seguridad: respaldo un segundo") { respaldo_un_segundo(); }
TEST_CASE("control seguridad: reloj salto adelante") { reloj_salto_adelante(); }
TEST_CASE("control seguridad: reloj vuelta atras") { reloj_vuelta_atras(); }
TEST_CASE("control seguridad: umbral ruido") { umbral_ruido(); }

TEST_CASE("control seguridad: histeresis editable y persistida") {
 MemStore store;Master m(&store,nullptr,nullptr);m.begin();
 CHECK(m.registry().add_manual(DriverKind::ESPHOME,"192.0.2.23","probe"));
 CHECK(m.registry().confirm("probe","probe","cuarto","clima",{{"sensor/Humedad","probe/moisture",""}}));
 auto response=m.api("POST","/cp/api/rules","",R"({"rules":[{"id":"threshold","when":{"kind":"sensor","key":"probe/moisture","compare":"below","value":50,"hysteresis_pct":7.5},"do":[{"kind":"notify","text":"threshold"}]}]})",at(10,0),0);
 CHECK_EQ(response.status,200);
 Master restarted(&store,nullptr,nullptr);restarted.begin();
 auto saved=restarted.api("GET","/cp/api/rules","","",at(10,0),0);
 CHECK(saved.body.find("\"hysteresis_pct\":7.5") != std::string::npos);
 response=m.api("POST","/cp/api/rules","",R"({"rules":[{"id":"threshold","when":{"kind":"sensor","key":"probe/moisture","compare":"below","value":50,"hysteresis_pct":-1},"do":[{"kind":"notify","text":"threshold"}]}]})",at(10,0),0);
 CHECK_EQ(response.status,400);
}