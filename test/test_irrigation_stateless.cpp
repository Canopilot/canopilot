#include "harness.h"
#include "fakes.h"
#include "master.h"

using namespace cp;
using cptest::at;

TEST_CASE("riego sin almacenamiento: una regla con riego se rechaza y no riega a las 10:00") {
  Master m(nullptr,nullptr,nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME,"127.0.0.1","nodo",false,100);
  const std::string device=R"({"id":"nodo","room":"cuarto","kind":"riego","links":[{"entity":"switch/Bomba","key":"nodo/bomba","role":"bomba"}]})";
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","",device,at(9,50),100).status,200);
  const std::string phase=R"({"active":"vege","phases":[{"name":"vege","lights_on":"06:00","light_minutes":720,"day":{"temp":24,"rh":60},"night":{"temp":20,"rh":60}}]})";
  CHECK_EQ(m.api("POST","/cp/api/phases","",phase,at(9,50),100).status,200);
  const std::string rule=R"({"rules":[{"id":"turno","when":{"kind":"time","at":"10:00"},"do":[{"kind":"irrigate","zone":1,"minutes":1}]}]})";
  CHECK_EQ(m.api("POST","/cp/api/rules","",rule,at(9,50),100).status,400);
  m.take_outbox();
  m.tick(at(9,59),0);m.take_outbox();
  m.tick(at(10,0),1000);
  size_t on=0;
  for(const auto &r:m.take_outbox()) if(r.path=="/switch/Bomba/turn_on") ++on;
  CHECK_EQ(on,0U);
}
