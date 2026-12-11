#include <ArduinoJson.h>
#include <algorithm>
#include <map>
#include "configured_store.h"
#include "fakes.h"
#include "gateway.h"
#include "harness.h"
#include "master.h"
using namespace cp;
using cptest::at;
namespace {
struct ClimaStore : Store {
  std::map<std::string,std::string> data;
  bool load(const std::string &k,std::string &v) override {
    const auto it=data.find(k); if(it==data.end()) return false; v=it->second; return true;
  }
  bool save(const std::string &k,const std::string &v) override { data[k]=v; return true; }
};
void discover(Master &m, const std::string &name="cp-clima-a1b2c3") {
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.10",name,true,0);
}
void adopt(Master &m, const std::string &name="cp-clima-a1b2c3") {
  CHECK(m.registry().confirm(name,"clima1","Sala","clima",{}));
}
void event(Master &m,const char *body,uint32_t now=1000,const std::string &id="clima1") {
  m.on_esphome_event(id,SseEvent{"state",body,""},at(12,0),now);
}
}
TEST_CASE("adaptive clima: two temperature sensors and optional light publish independently") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m); adopt(m);
  event(m,R"({"id":"sensor/Temperatura clima_sht3x_44","value":24.5})");
  event(m,R"({"id":"sensor/Temperatura clima_dht_1","value":25.1})");
  event(m,R"({"id":"sensor/Humedad clima_dht_1","value":61})");
  event(m,R"({"id":"sensor/Luz clima_bh1750_23","value":0})");
  const auto *d=m.registry().find("clima1");
  CHECK_EQ(d->links.size(),4U);
  float value=0;
  CHECK(m.room().signals().get("clima1/sht3x_44/temp",1000,value)); CHECK_EQ(value,24.5f);
  CHECK(m.room().signals().get("clima1/dht_1/temp",1000,value)); CHECK_EQ(value,25.1f);
  CHECK(m.room().signals().get("clima1/bh1750_23/lux",1000,value)); CHECK_EQ(value,0.0f);
  const auto unit=d->entity_units.find("sensor/Temperatura clima_sht3x_44");
  CHECK(unit!=d->entity_units.end());
  if(unit!=d->entity_units.end()) CHECK_EQ(unit->second,std::string("°C"));
  CHECK(m.room().controllers().empty());
  CHECK(m.registry().roles("Sala").empty());
}
TEST_CASE("adaptive clima: adoption is once per board; later sensors need no mapping") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m);
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24})",1000,"cp-clima-a1b2c3");
  CHECK(m.registry().find("cp-clima-a1b2c3")->links.empty());
  adopt(m);
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24})",2000);
  event(m,R"({"id":"sensor/Presion clima_bme280_77","value":1013.2})",3000);
  event(m,R"({"id":"sensor/Presion clima_bme280_77","value":1013.3})",4000);
  CHECK_EQ(m.registry().find("clima1")->links.size(),2U);
}
TEST_CASE("adaptive clima: failure stays unknown and recovery keeps the same signal") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m); adopt(m);
  event(m,R"({"id":"sensor/Temperatura clima_dht_2","value":null})");
  CHECK(m.registry().find("clima1")->links.empty());
  event(m,R"({"id":"sensor/Temperatura clima_dht_2","value":23})",2000);
  event(m,R"({"id":"sensor/Temperatura clima_dht_2","value":null,"state":"NA"})",3000);
  float value=0;
  CHECK(!m.room().signals().get("clima1/dht_2/temp",3000,value));
  CHECK_EQ(m.registry().find("clima1")->links.size(),1U);
  event(m,R"({"id":"sensor/Temperatura clima_dht_2","value":22})",4000);
  CHECK(m.room().signals().get("clima1/dht_2/temp",4000,value)); CHECK_EQ(value,22.0f);
}
TEST_CASE("adaptive clima: catalog is narrow and ordinary nodes keep manual mapping") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m); adopt(m);
  const char *bad[]={R"({"id":"sensor/Temperatura clima_fake_44","value":20})",
    R"({"id":"switch/Temperatura clima_dht_1","value":1})",
    R"({"id":"sensor/Humedad clima_bh1750_23","value":50})",
    R"({"id":"sensor/Presion clima_dht_1","value":1000})",
    R"({"id":"sensor/Temperatura clima_sht3x_44/extra","value":20})",
    R"({"id":"sensor/Temperatura clima_sht3x_44","value":20,"uom":"ppm"})"};
  for (auto body:bad) event(m,body);
  CHECK(m.registry().find("clima1")->links.empty());
  Master other(nullptr,nullptr,nullptr); other.begin(); discover(other,"cp-riego"); adopt(other,"cp-riego");
  event(other,R"({"id":"sensor/Temperatura clima_dht_1","value":24})");
  CHECK(other.registry().find("clima1")->links.empty());
}
TEST_CASE("adaptive clima: existing manual links and key collisions are preserved") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m); adopt(m);
  auto *d=m.registry().find("clima1");
  d->links.push_back({"sensor/Temperatura clima_dht_1","clima1/mi-temp",""});
  d->links.push_back({"sensor/Otro","clima1/dht_2/temp",""});
  event(m,R"({"id":"sensor/Temperatura clima_dht_1","value":24})");
  event(m,R"({"id":"sensor/Temperatura clima_dht_2","value":23})");
  CHECK_EQ(d->links.size(),2U);
  float value=0; CHECK(m.room().signals().get("clima1/mi-temp",1000,value));
  CHECK(!m.room().signals().get("clima1/dht_2/temp",1000,value));
}
TEST_CASE("adaptive clima: CO2 slots and bmp280 map by signal; humidity stays off bmp280") {
  Master m(nullptr,nullptr,nullptr); m.begin(); discover(m); adopt(m);
  event(m,R"({"id":"sensor/CO2 clima_scd4x_62","value":612})");
  event(m,R"({"id":"sensor/CO2 clima_mhz19_uart","value":700})");
  event(m,R"({"id":"sensor/Temperatura clima_bmp280_76","value":21.5})");
  event(m,R"({"id":"sensor/Presion clima_bmp280_77","value":1012.4})");
  event(m,R"({"id":"sensor/Humedad clima_bmp280_76","value":50})");
  event(m,R"({"id":"sensor/CO2 clima_sht3x_44","value":500})");
  event(m,R"({"id":"sensor/Presion clima_sht3x_44","value":1000})");
  const auto *d=m.registry().find("clima1");
  CHECK_EQ(d->links.size(),4U);
  float value=0;
  CHECK(m.room().signals().get("clima1/scd4x_62/co2",1000,value)); CHECK_EQ(value,612.0f);
  CHECK(m.room().signals().get("clima1/mhz19_uart/co2",1000,value)); CHECK_EQ(value,700.0f);
  CHECK(m.room().signals().get("clima1/bmp280_76/temp",1000,value)); CHECK_EQ(value,21.5f);
  CHECK(m.room().signals().get("clima1/bmp280_77/pressure",1000,value)); CHECK_EQ(value,1012.4f);
  CHECK(!m.room().signals().get("clima1/bmp280_76/rh",1000,value));
}
TEST_CASE("adaptive clima: auto links survive master restart") {
  ClimaStore store;
  {
    Master m(&store,nullptr,nullptr); m.begin(); discover(m); adopt(m);
    event(m,R"({"id":"sensor/Humedad clima_sht3x_45","value":65})");
    CHECK(store.data.count("devices")==1U);
  }
  Master again(&store,nullptr,nullptr); again.begin();
  const auto *d=again.registry().find("clima1"); CHECK(d!=nullptr);
  if(d) { CHECK_EQ(d->links.size(),1U); if(!d->links.empty()) CHECK_EQ(d->links[0].key,std::string("clima1/sht3x_45/rh")); }
  event(again,R"({"id":"sensor/Humedad clima_sht3x_45","value":64})");
  float value=0; CHECK(again.room().signals().get("clima1/sht3x_45/rh",1000,value));
}
void alta_ip(Master &m, const std::string &id, const std::string &host) {
  const std::string body = std::string("{\"driver\":\"esphome\",\"host\":\"") + host + "\",\"id\":\"" + id + "\"}";
  CHECK_EQ(m.api("POST","/cp/api/devices/add","",body,at(12,0),1000).status,200);
  for (const auto &q : m.take_outbox())
    if (q.purpose == HttpRequest::Purpose::PROBE)
      m.on_response(q,200,R"({"mode":"normal"})",at(12,0),1000);
}
TEST_CASE("adaptive clima: an IP-added cp_node with clima_ entities links like a discovered cp-clima") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  alta_ip(m,"clima-ip","192.0.2.40");
  const Device *added = m.registry().find("clima-ip");
  CHECK(added != nullptr && added->name.empty() && added->cp_node && added->kind.empty());
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","","{\"id\":\"clima-ip\",\"kind\":\"\",\"links\":[]}",at(12,0),2000).status,200);
  m.take_outbox();
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24.2,"uom":"°C"})",3000,"clima-ip");
  event(m,R"({"id":"sensor/Humedad clima_sht4x_44","value":55,"uom":"%"})",3000,"clima-ip");
  event(m,R"({"id":"sensor/Luz clima_bh1750_23","value":30000,"uom":"lx"})",3000,"clima-ip");
  event(m,R"({"id":"sensor/CO2 clima_scd4x_62","value":900,"uom":"ppm"})",3000,"clima-ip");
  const auto *d = m.registry().find("clima-ip");
  CHECK(d != nullptr);
  if (d) {
    CHECK_EQ(d->kind,std::string("clima"));
    CHECK_EQ(d->links.size(),4U);
    if (d->links.size() == 4U) {
      CHECK_EQ(d->links[0].key,std::string("clima-ip/sht4x_44/temp")); CHECK(d->links[0].role.empty());
      CHECK_EQ(d->links[1].key,std::string("clima-ip/sht4x_44/rh"));
      CHECK_EQ(d->links[2].key,std::string("clima-ip/bh1750_23/lux"));
      CHECK_EQ(d->links[3].key,std::string("clima-ip/scd4x_62/co2"));
    }
  }
  float value = 0;
  CHECK(m.room().signals().get("clima-ip/sht4x_44/temp",3000,value)); CHECK_EQ(value,24.2f);
  CHECK(m.room().signals().get("clima-ip/sht4x_44/rh",3000,value)); CHECK_EQ(value,55.0f);
  CHECK(m.room().signals().get("clima-ip/bh1750_23/lux",3000,value)); CHECK_EQ(value,30000.0f);
  CHECK(m.room().signals().get("clima-ip/scd4x_62/co2",3000,value)); CHECK_EQ(value,900.0f);
}
TEST_CASE("adaptive clima: a catalog entity before confirm sets the family and confirm keeps it") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  alta_ip(m,"clima-ip","192.0.2.40");
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24.2,"uom":"°C"})",1500,"clima-ip");
  const Device *nuevo = m.registry().find("clima-ip");
  CHECK(nuevo != nullptr && nuevo->status == DeviceStatus::NEW && nuevo->links.empty());
  if (nuevo) CHECK_EQ(nuevo->kind,std::string("clima"));
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","","{\"id\":\"clima-ip\",\"kind\":\"\",\"links\":[]}",at(12,0),2000).status,200);
  const Device *confirmado = m.registry().find("clima-ip");
  CHECK(confirmado != nullptr && confirmado->kind == "clima" && confirmado->links.empty());
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24.4,"uom":"°C"})",3000,"clima-ip");
  float value = 0;
  CHECK(m.room().signals().get("clima-ip/sht4x_44/temp",3000,value)); CHECK_EQ(value,24.4f);
}
TEST_CASE("adaptive clima: an IP-added node without clima_ entities is not a Clima") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  alta_ip(m,"potencia-ip","192.0.2.41");
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","","{\"id\":\"potencia-ip\",\"kind\":\"potencia\",\"links\":[]}",at(12,0),2000).status,200);
  m.take_outbox();
  event(m,R"({"id":"sensor/Temperatura","value":24,"uom":"°C"})",3000,"potencia-ip");
  event(m,R"({"id":"sensor/Humedad","value":55,"uom":"%"})",3000,"potencia-ip");
  event(m,R"({"id":"switch/Salida 1","state":"OFF"})",3000,"potencia-ip");
  const auto *d = m.registry().find("potencia-ip");
  CHECK(d != nullptr);
  if (d) { CHECK_EQ(d->kind,std::string("potencia")); CHECK(d->links.empty()); }
  float value = 0;
  CHECK(!m.room().signals().get("potencia-ip/temp",3000,value));
  CHECK(!m.room().signals().get("potencia-ip/sht4x_44/temp",3000,value));
}
// Con la marca de formato: un store sin ella pide contraseña a la API.
struct ClimaConfiguredStore : cptest::ConfiguredStore {
  std::map<std::string,std::string> data;
  bool load(const std::string &k,std::string &v) override {
    const auto it=data.find(k); if(it==data.end()) return false; v=it->second; return true;
  }
  bool save(const std::string &k,const std::string &v) override { data[k]=v; return true; }
};
TEST_CASE("adaptive clima: «No usar» del alta no se enlaza solo, ni después de reiniciar") {
  ClimaConfiguredStore store;
  {
    Master m(&store,nullptr,nullptr); m.begin();
    alta_ip(m,"clima-ip","192.0.2.42");
    const char *confirm = R"({"id":"clima-ip","kind":"","links":[{"entity":"sensor/Temperatura clima_sht4x_44","key":"clima-ip/sht4x_44/temp"}],"unused":["sensor/Luz clima_bh1750_23","sensor/Humedad clima_sht4x_44"]})";
    CHECK_EQ(m.api("POST","/cp/api/devices/confirm","",confirm,at(12,0),2000).status,200);
    m.take_outbox();
    event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24.2,"uom":"°C"})",3000,"clima-ip");
    event(m,R"({"id":"sensor/Humedad clima_sht4x_44","value":55,"uom":"%"})",3000,"clima-ip");
    event(m,R"({"id":"sensor/Luz clima_bh1750_23","value":30000,"uom":"lx"})",3000,"clima-ip");
    event(m,R"({"id":"sensor/CO2 clima_scd4x_62","value":900,"uom":"ppm"})",3000,"clima-ip");
    const auto *d = m.registry().find("clima-ip");
    CHECK(d != nullptr);
    if (d) {
      CHECK_EQ(d->links.size(),2U);  // la temperatura elegida y el CO2 que llegó después
      for (const auto &l : d->links) CHECK(l.entity != "sensor/Luz clima_bh1750_23" && l.entity != "sensor/Humedad clima_sht4x_44");
    }
  }
  Master again(&store,nullptr,nullptr); again.begin();
  event(again,R"({"id":"sensor/Luz clima_bh1750_23","value":30000,"uom":"lx"})",1000,"clima-ip");
  const auto *d = again.registry().find("clima-ip");
  CHECK(d != nullptr);
  if (d) CHECK_EQ(d->links.size(),2U);
  // Volver a enlazarla a mano la saca de «No usar».
  const char *reconfirm = R"({"id":"clima-ip","kind":"","links":[{"entity":"sensor/Luz clima_bh1750_23","key":"clima-ip/bh1750_23/lux"}]})";
  CHECK_EQ(again.api("POST","/cp/api/devices/confirm","",reconfirm,at(12,0),2000).status,200);
  d = again.registry().find("clima-ip");
  if (d) CHECK(std::find(d->unused_entities.begin(),d->unused_entities.end(),"sensor/Luz clima_bh1750_23") == d->unused_entities.end());
}
TEST_CASE("adaptive clima: un equipo nuevo muestra la última lectura de cada señal y al confirmarlo la olvida") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  alta_ip(m,"clima-ip","192.0.2.43");
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24.2,"uom":"°C"})",1500,"clima-ip");
  const auto get = m.api("GET","/cp/api/devices","","",at(12,0),2000);
  JsonDocument doc; deserializeJson(doc,get.body);
  JsonObjectConst d = doc["devices"][0];
  CHECK_EQ(d["values"]["sensor/Temperatura clima_sht4x_44"].as<float>(),24.2f);
  CHECK_EQ(m.api("POST","/cp/api/devices/confirm","","{\"id\":\"clima-ip\",\"kind\":\"\",\"links\":[]}",at(12,0),2500).status,200);
  CHECK(m.registry().find("clima-ip")->entity_values.empty());
}
TEST_CASE("adaptive clima: un Clima descubierto toma el nombre de su tipo; confirmado o Potencia, conserva el suyo") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  discover(m);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.11","cp-clima-d4e5f6",true,0);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.12","cp-potencia",true,0);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.13","cp-clima-0a0b0c",true,0);
  CHECK(m.registry().confirm("cp-clima-0a0b0c","","Sala","clima",{}));
  m.tick(at(12,0),500);
  CHECK(m.registry().find("cp-clima-a1b2c3")!=nullptr);  // sin una señal todavía no se sabe que es un Clima
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":24})",1000,"cp-clima-a1b2c3");
  event(m,R"({"id":"sensor/Temperatura clima_sht4x_44","value":23})",1000,"cp-clima-0a0b0c");
  m.tick(at(12,0),1500);
  const Device *uno=m.registry().find("clima1");
  CHECK(uno!=nullptr);
  if(uno!=nullptr){ CHECK_EQ(uno->label,std::string("Clima 1")); CHECK_EQ(uno->name,std::string("cp-clima-a1b2c3")); }
  CHECK(m.registry().find("cp-clima-a1b2c3")==nullptr);
  event(m,R"({"id":"sensor/Humedad clima_sht4x_44","value":60})",2000,"cp-clima-d4e5f6");
  m.tick(at(12,0),2500);
  const Device *dos=m.registry().find("clima2");
  CHECK(dos!=nullptr);
  if(dos!=nullptr) CHECK_EQ(dos->label,std::string("Clima 2"));
  CHECK(m.registry().find("cp-clima-0a0b0c")!=nullptr);  // confirmado: su id ya está en claves e historial
  CHECK(m.registry().find("cp-potencia")!=nullptr);      // las reglas de fábrica la nombran así
  const size_t antes=m.registry().devices().size();
  discover(m);  // vuelve a anunciarse: es el mismo equipo, con su nombre nuevo
  m.tick(at(12,0),3000);
  CHECK_EQ(m.registry().devices().size(),antes);
  CHECK(m.registry().find("clima1")!=nullptr);
  CHECK(m.registry().find("clima3")==nullptr);
}
TEST_CASE("adaptive riego: un Riego descubierto toma el nombre de su tipo; con nombre fijo o confirmado, conserva el suyo") {
  Master m(nullptr,nullptr,nullptr); m.begin();
  discover(m);  // un Clima: su número es aparte del de los Riegos
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.20","cp-riego-a1b2c3",true,0);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.21","cp-riego-d4e5f6",true,0);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.22","cp-riego-0a0b0c",true,0);
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.23","cp-riego",true,0);  // la receta propia, con el nombre fijo
  CHECK(m.registry().confirm("cp-riego-0a0b0c","","Sala","riego",{}));
  m.tick(at(12,0),500);
  const Device *uno=m.registry().find("riego1");
  CHECK(uno!=nullptr);
  if(uno!=nullptr){ CHECK_EQ(uno->label,std::string("Riego 1")); CHECK_EQ(uno->name,std::string("cp-riego-a1b2c3")); }
  CHECK(m.registry().find("cp-riego-a1b2c3")==nullptr);
  const Device *dos=m.registry().find("riego2");
  CHECK(dos!=nullptr);
  if(dos!=nullptr){ CHECK_EQ(dos->label,std::string("Riego 2")); CHECK_EQ(dos->name,std::string("cp-riego-d4e5f6")); }
  CHECK(m.registry().find("cp-riego-0a0b0c")!=nullptr);  // confirmado: su id ya está en claves e historial
  CHECK(m.registry().find("cp-riego")!=nullptr);        // nombre fijo: no se renombra
  CHECK(m.registry().find("cp-clima-a1b2c3")!=nullptr);  // sin una señal todavía no se sabe que es un Clima
  const size_t antes=m.registry().devices().size();
  m.on_discovered(DriverKind::ESPHOME,"192.0.2.20","cp-riego-a1b2c3",true,0);  // vuelve a anunciarse: es el mismo equipo
  m.tick(at(12,0),1000);
  CHECK_EQ(m.registry().devices().size(),antes);
  CHECK(m.registry().find("riego3")==nullptr);
}
