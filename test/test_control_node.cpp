#include <cstdint>
#include "room.h"
#include "fakes.h"
#include "harness.h"
namespace {
static uint32_t now_ms=0;
uint32_t millis(){return now_ms;}
#define id(x) (x)
#define ESP_LOGW(...) ((void)0)
struct Out{bool on=false;void turn_on(){on=true;}void turn_off(){on=false;}};
Out bomba_rele,zona1_rele,zona2_rele;
bool bomba_prendida=false,bomba_en_tope=false,zona1_abierta=true,zona1_pedida=true,zona2_abierta=false,zona2_pedida=false;
uint32_t bomba_desde_ms=0,bomba_tope_ms=0,zona1_desde_ms=0,zona2_desde_ms=0;
static void riego_tick(){
#include "fixtures/riego.inc"
}
static void pump_on(){
#include "fixtures/pump-on.inc"
}
static void z1_on(){
#include "fixtures/z1-on.inc"
}
static void z2_on(){
#include "fixtures/z2-on.inc"
}
struct NodeIo:cp::DeviceIo{
 bool send(const cp::Command &c,std::string &) override {
   if(c.output=="bomba"){if(c.on)pump_on();else{bomba_rele.turn_off();bomba_prendida=false;}}
   if(c.output=="zona1"){if(c.on)z1_on();else zona1_pedida=false;}
   if(c.output=="zona2"){if(c.on)z2_on();else zona2_pedida=false;}
   return true;
 }
};

#undef id
#undef ESP_LOGW
}
TEST_CASE("control seguridad: espera OFF de valvula demorada") {
 // Real cp_core coordinator + the owner's exact local relay lambdas.
 bomba_rele.on=false;bomba_prendida=false;bomba_en_tope=false;zona1_rele.on=false;zona2_rele.on=false;
 zona1_abierta=zona2_abierta=zona1_pedida=zona2_pedida=false;
 NodeIo nio;cp::Room room(&nio,nullptr,nullptr);cp::RoomConfig cfg;cfg.irrigation.pump="bomba";cfg.irrigation.zone_valves={"zona1","zona2"};room.configure(cfg);
 room.irrigate_manual(1,10000);room.irrigate_manual(2,10000);
 int first_overlap=-1,last_overlap=-1;
 for(now_ms=0;now_ms<=80000;now_ms+=1000){room.on_device_state("bomba",bomba_rele.on,cptest::at(10,0),now_ms);room.on_device_state("zona1",zona1_rele.on,cptest::at(10,0),now_ms);room.on_device_state("zona2",zona2_rele.on,cptest::at(10,0),now_ms);room.tick(cptest::at(10,0),now_ms);riego_tick();if(zona1_rele.on&&zona2_rele.on){if(first_overlap<0)first_overlap=int(now_ms/1000);last_overlap=int(now_ms/1000);}}
 std::printf("riego: simultaneous_zones_seconds=%d..%d\n",first_overlap,last_overlap);
 CHECK(first_overlap == -1);CHECK(last_overlap == -1);CHECK(!room.irrigation().running());
}
