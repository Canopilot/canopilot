// La válvula de CO2 sigue al rol: con el rol en switch/Salida N y el select «Puerto de la válvula CO2» del Potencia,
// el master pide el puerto CHN y, cuando el nodo lo confirma, manda y lee por switch/Valvula CO2 (sus protecciones).
#include <string>
#include <vector>

#include "config_json.h"
#include "harness.h"
#include "fakes.h"
#include "gateway.h"
#include "room.h"

using namespace cp;

namespace {

struct Potencia {
  DeviceRegistry devices;
  DeviceGateway gateway{&devices};
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};

  Potencia(bool valvula_aparte) {
    devices.add_manual(DriverKind::ESPHOME, "192.0.2.70", "pot", 80);
    devices.find("pot")->fw_project = "canopilot.potencia";
    std::vector<EntityLink> links = {EntityLink{"switch/Salida 11", "pot/salida_11", "co2_valvula"}};
    if (valvula_aparte) links.push_back(EntityLink{"switch/Valvula CO2", "pot/valvula", ""});
    devices.confirm("pot", "", "Sala", "potencia", links);
  }
  void evento(const std::string &json) { gateway.on_esphome_event("pot", SseEvent{"state", json, ""}, room, WallTime{}, 0); }
  void puerto(const char *canal, bool volcado) {
    evento(std::string(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":")") + canal +
           (volcado ? R"(","option":["CH1","CH2","CH3","CH4","CH5","CH6","CH7","CH8","CH9","CH10","CH11","CH12"],"entity_category":1})"
                    : R"("})"));
  }
  std::string ruta(const char *salida, bool on) {
    Command c;
    c.output = salida;
    c.on = on;
    HttpRequest r;
    return gateway.build_command(c, r) ? r.path : std::string("RECHAZADA");
  }
  std::vector<std::string> pedidos_puerto(uint32_t now_ms) {
    std::vector<std::string> out;
    for (const auto &r : gateway.due(now_ms))
      if (r.path.find("/select/") != std::string::npos) out.push_back(r.path);
    return out;
  }
};

bool contiene(const std::string &s, const char *parte) { return s.find(parte) != std::string::npos; }

}  // namespace

TEST_CASE("co2 sigue al rol: sin select de puerto, la Salida N como siempre y sin pedidos") {
  Potencia p(false);
  CHECK(contiene(p.ruta("pot/salida_11", true), "Salida%2011"));
  CHECK(p.pedidos_puerto(0).empty());
}

TEST_CASE("co2 sigue al rol: puerto en otro canal, pide CHN cada 60 s y mientras tanto no abre la válvula") {
  Potencia p(true);
  p.puerto("CH7", true);
  // Reasignar CH7 → CH11: hasta que el nodo confirme CH11 nada abre (ni la Salida 11 común ni el switch aparte),
  // y cerrar va por Valvula CO2, que cierra la válvula en el puerto donde todavía está.
  CHECK_EQ(p.ruta("pot/salida_11", true), std::string("RECHAZADA"));
  CHECK(contiene(p.ruta("pot/salida_11", false), "Valvula%20CO2"));
  CHECK_EQ(p.ruta("pot/valvula", true), std::string("RECHAZADA"));
  CHECK(contiene(p.ruta("pot/valvula", false), "Valvula%20CO2"));
  CHECK(p.gateway.co2_port_pending(*p.devices.find("pot"), p.devices.find("pot")->links[0]));
  const auto primero = p.pedidos_puerto(0);
  CHECK_EQ(primero.size(), 1u);
  if (!primero.empty()) CHECK(contiene(primero[0], "option=CH11"));
  CHECK(p.pedidos_puerto(30000).empty());
  CHECK_EQ(p.pedidos_puerto(61000).size(), 1u);
  // La válvula aparte sigue siendo su propio canal mientras el puerto no coincide.
  CHECK(p.gateway.link_for_wire_entity(*p.devices.find("pot"), "switch/Valvula CO2")->key == "pot/valvula");
}

TEST_CASE("co2 sigue al rol: no le pide al nodo un borne en NC; en NA, sí") {
  Potencia p(true);
  p.puerto("CH7", true);
  p.evento(R"({"id":"switch/Salida 11 NC","name":"Salida 11 NC","state":"ON","value":true,"entity_category":1})");
  CHECK(p.pedidos_puerto(0).empty());
  CHECK_EQ(p.ruta("pot/salida_11", true), std::string("RECHAZADA"));
  // Lo publica y todavía no dijo cómo está: tampoco. Sin dato no es NA.
  Potencia q(true);
  q.puerto("CH7", true);
  q.evento(R"({"id":"switch/Salida 11 NC","name":"Salida 11 NC","entity_category":1})");
  CHECK(!q.gateway.contact_nc("pot", "CH11").has_value());
  CHECK(q.pedidos_puerto(0).empty());
  p.evento(R"({"id":"switch/Salida 11 NC","name":"Salida 11 NC","state":"OFF","value":false,"entity_category":1})");
  CHECK_EQ(p.pedidos_puerto(1000).size(), 1u);
}

TEST_CASE("co2 sigue al rol: al reconectar, el puerto llega antes que el contacto y no se mueve hasta saberlo") {
  Potencia p(true);
  p.gateway.begin_inventory("pot", 7, 0);
  p.puerto("CH7", true);
  CHECK(p.pedidos_puerto(0).empty());
  p.evento(R"({"id":"switch/Salida 11 NC","name":"Salida 11 NC","state":"ON","value":true,"entity_category":1})");
  p.devices.find("pot")->inventory_collecting = false;
  CHECK(p.pedidos_puerto(3000).empty());
  // Un nodo que no publica contactos sigue como siempre cuando termina el volcado.
  Potencia q(true);
  q.gateway.begin_inventory("pot", 7, 0);
  q.puerto("CH7", true);
  CHECK(q.pedidos_puerto(0).empty());
  q.devices.find("pot")->inventory_collecting = false;
  CHECK_EQ(q.pedidos_puerto(3000).size(), 1u);
}

TEST_CASE("co2 sigue al rol: con el puerto en CHN manda y lee por Valvula CO2") {
  Potencia p(true);
  p.puerto("CH7", true);
  p.puerto("CH11", false);  // estado posterior: conserva las opciones del volcado
  CHECK(contiene(p.ruta("pot/salida_11", true), "Valvula%20CO2"));
  CHECK(contiene(p.ruta("pot/salida_11", false), "Valvula%20CO2"));
  CHECK(p.pedidos_puerto(0).empty());
  const Device &d = *p.devices.find("pot");
  CHECK(p.gateway.link_for_wire_entity(d, "switch/Valvula CO2")->key == "pot/salida_11");
  CHECK(p.gateway.link_for_wire_entity(d, "switch/Salida 11") == nullptr);  // reservada: informa OFF
  // El link aparte de la misma válvula no se manda ni se sondea.
  CHECK_EQ(p.ruta("pot/valvula", false), std::string("RECHAZADA"));
  int sondeos_valvula = 0, sondeos_salida = 0;
  for (const auto &r : p.gateway.due(kEsphomeOutputPollEveryMs + 1000)) {  // el primer due() sólo arma el reloj
    if (r.purpose != HttpRequest::Purpose::POLL) continue;
    sondeos_valvula += contiene(r.path, "Valvula%20CO2") && r.output == "pot/salida_11";
    sondeos_salida += contiene(r.path, "Salida%2011") || r.output == "pot/valvula";
  }
  CHECK_EQ(sondeos_valvula, 1);
  CHECK_EQ(sondeos_salida, 0);
}

TEST_CASE("co2 sigue al rol: equipo ya confirmado con co2 usa la valvula si el canal coincide y la salida mientras difiere") {
  Potencia p(true);
  JsonDocument guardado;
  CHECK(!deserializeJson(guardado, R"({"devices":[{"id":"pot","driver":"esphome","host":"192.0.2.70",
    "status":"confirmed","room":"Sala","kind":"potencia","links":[
      {"entity":"switch/Salida 11","key":"pot/salida_11","role":"co2"},
      {"entity":"switch/Valvula CO2","key":"pot/valvula","role":""}]}]})"));
  std::vector<Device> restaurados;
  std::string error;
  CHECK(read_devices(guardado.as<JsonObjectConst>(), restaurados, error));
  CHECK(error.empty());
  p.devices.replace_all(std::move(restaurados));
  p.puerto("CH7", true);
  CHECK_EQ(p.ruta("pot/salida_11", true), std::string("RECHAZADA"));
  CHECK(contiene(p.ruta("pot/salida_11", false), "Valvula%20CO2"));
  p.puerto("CH11", false);
  CHECK(!p.gateway.co2_port_pending(*p.devices.find("pot"), p.devices.find("pot")->links[0]));
  CHECK(contiene(p.ruta("pot/salida_11", true), "Valvula%20CO2"));
  CHECK(contiene(p.ruta("pot/salida_11", false), "Valvula%20CO2"));
  JsonDocument respaldo;
  write_devices(respaldo.to<JsonObject>(), p.devices.devices(), true);
  CHECK(respaldo["devices"][0]["links"][0]["role"] == "co2");
}

// El valve_port de /state sale de co2_port_channel. El rol viejo «co2», restaurado,
// publica el mismo borne que «co2_valvula». Cobertura: pasa también contra la base.
TEST_CASE("co2 sigue al rol: el rol viejo co2 publica el borne pedido y si el nodo lo confirmó") {
  Potencia p(false);
  JsonDocument guardado;
  CHECK(!deserializeJson(guardado, R"({"devices":[{"id":"pot","driver":"esphome","host":"192.0.2.70",
    "status":"confirmed","room":"Sala","kind":"potencia","links":[
      {"entity":"switch/Salida 11","key":"pot/salida_11","role":"co2"}]}]})"));
  std::vector<Device> restaurados;
  std::string error;
  CHECK(read_devices(guardado.as<JsonObjectConst>(), restaurados, error));
  p.devices.replace_all(std::move(restaurados));
  const auto borne = [&]() {
    bool confirmado = true;
    const std::string canal = p.gateway.co2_port_channel(*p.devices.find("pot"), p.devices.find("pot")->links[0], confirmado);
    return canal.empty() ? std::string("sin campo") : canal + (confirmado ? " confirmado" : " pendiente");
  };
  CHECK_EQ(borne(), std::string("sin campo"));  // todavía sin el select
  p.puerto("CH7", true);
  CHECK_EQ(borne(), std::string("CH11 pendiente"));
  p.puerto("CH11", false);
  CHECK_EQ(borne(), std::string("CH11 confirmado"));
}

TEST_CASE("co2 sigue al rol: el select sin el canal de la salida no rutea ni pide") {
  Potencia p(false);
  p.evento(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":"CH7","option":["CH7","CH8"],"entity_category":1})");
  CHECK(contiene(p.ruta("pot/salida_11", true), "Salida%2011"));
  CHECK(p.pedidos_puerto(0).empty());
}

TEST_CASE("co2 sigue al rol: sin el dato del puerto todavía, no abre; con el puerto confirmado abre por Valvula CO2") {
  Potencia p(false);
  p.evento(R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":"","option":["CH7","CH11"],"entity_category":1})");
  CHECK_EQ(p.ruta("pot/salida_11", true), std::string("RECHAZADA"));
  CHECK(p.pedidos_puerto(0).empty());  // sin dato no se pide nada: se espera el volcado
  p.puerto("CH11", false);
  CHECK(contiene(p.ruta("pot/salida_11", true), "Valvula%20CO2"));
}
