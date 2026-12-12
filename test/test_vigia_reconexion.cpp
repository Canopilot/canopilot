// Vigía 2026-12-11 11:30:50: dos streams SSE que se reabren casi juntos. El primero que termina su inventario aplica la
// config de la sala mientras el otro todavía junta el suyo; link_available() da false para todos los links del que junta
// (inventory_collecting && inventory_previous_known), roles() los saca y Room::configure suelta ventilación,
// controladores y horario de luz de ese equipo: «fin de ...» en todas sus salidas a la vez, y vuelven cuando su ping
// cierra el inventario.
#include <map>
#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct Orden { std::string output; bool on; std::string cause; };

struct Sala {
  Master m{nullptr, nullptr, nullptr};
  uint32_t ms = 1000;
  std::map<std::string, std::string> entidad{{"pot/s5", "switch/Salida 5"}, {"pot/s12", "switch/Salida 12"}};

  Sala() {
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "clima", true, 0);
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"clima","kind":"clima","links":[
      {"entity":"sensor/A Humidity","key":"sht-a/rh"}]})", at(12, 0), 0).status, 200);
    m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "pot", true, 0);
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"pot","kind":"potencia","links":[
      {"entity":"switch/Salida 5","key":"pot/s5","role":"deshumidificador","protection":false},
      {"entity":"switch/Salida 12","key":"pot/s12","role":"ventilador"}]})", at(12, 0), 0).status, 200);
    CHECK_EQ(m.api("POST", "/cp/api/controllers", "",
                   R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["sht-a"]},)"
                   R"("targets":[{"phase":"vege","day":60,"night":60}],"band":5,)"
                   R"("outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})",
                   at(12, 0), 0).status, 200);
  }
  void estado(const char *device, const std::string &json, uint32_t conexion) {
    m.on_esphome_event(device, SseEvent{"state", json, ""}, at(12, 0), ms, conexion);
  }
  void humedad(uint32_t conexion) { estado("clima", R"({"id":"sensor/A Humidity","state":"80 %","value":80})", conexion); }
  void salida(const std::string &entity, bool on, uint32_t conexion) {
    estado("pot", "{\"id\":\"" + entity + "\",\"state\":\"" + (on ? "ON" : "OFF") + "\",\"value\":" + (on ? "true" : "false") + "}",
           conexion);
  }
  void ping(const char *device, uint32_t conexion) { m.on_esphome_event(device, SseEvent{"ping", "{}", ""}, at(12, 0), ms, conexion); }
  // Un tick; el nodo confirma lo que se le mandó por la conexión dada. Devuelve las órdenes a pot.
  std::vector<Orden> tick(uint32_t conexion_pot) {
    m.tick(at(12, 0), ms);
    std::vector<Orden> ordenes;
    for (const auto &r : m.take_outbox()) {
      if (r.device != "pot" || r.purpose != HttpRequest::Purpose::COMMAND) continue;
      ordenes.push_back({r.output, r.command.on, r.command.cause});
      salida(entidad[r.output], r.command.on, conexion_pot);
    }
    return ordenes;
  }
  bool rol(const char *role, const char *key) {
    const auto it = m.room().config().roles.find(role);
    if (it == m.room().config().roles.end()) return false;
    for (const auto &k : it->second) if (k == key) return true;
    return false;
  }
};

}  // namespace

TEST_CASE("vigia: otro equipo que termina su inventario no suelta las salidas del que todavía junta el suyo") {
  Sala s;
  // Primer inventario de los dos (conexiones 1 y 2): volcado y ping 2,5 s después.
  s.humedad(1);
  s.salida("switch/Salida 5", false, 2);
  s.salida("switch/Salida 12", false, 2);
  s.ms += 2500;
  s.ping("clima", 1);
  s.ping("pot", 2);
  // Marcha normal: HR 80 contra 60 prende el deshumidificador; la ventilación queda prendida de base.
  for (int i = 0; i < 6; i++) { s.ms += 1000; s.humedad(1); s.tick(2); }
  CHECK(s.rol("ventilador", "pot/s12"));
  CHECK(s.rol("deshumidificador", "pot/s5"));
  CHECK_EQ(s.m.room().arbiter().resolve("pot/s12").cause, std::string("ventilación"));
  CHECK(s.m.room().arbiter().resolve("pot/s5").on);
  // 11:30:4x: se reabren los dos streams. El clima vuelve primero (conexión 3), pot un poco después (conexión 4).
  s.ms += 1000; s.humedad(3); s.tick(2);
  s.ms += 1000; s.salida("switch/Salida 5", true, 4); s.salida("switch/Salida 12", true, 4);
  // 11:30:50: el ping del clima cierra SU inventario (≥2 s) mientras pot todavía junta el suyo.
  s.ms += 1500; s.ping("clima", 3);
  const bool fan_role = s.rol("ventilador", "pot/s12");
  const bool dh_role = s.rol("deshumidificador", "pot/s5");
  CHECK(fan_role);
  CHECK(dh_role);
  s.ms += 500;
  const auto durante = s.tick(4);
  for (const auto &o : durante) {
    fprintf(stderr, "  durante: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
    CHECK(o.on);  // ninguna orden de apagar: nadie pidió soltar nada
  }
  // 11:30:53: el ping de pot cierra su inventario; todo vuelve con sus dueños.
  s.ms += 1000; s.ping("pot", 4);
  s.ms += 500;
  for (const auto &o : s.tick(4))
    fprintf(stderr, "  después: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
  CHECK(s.rol("ventilador", "pot/s12"));
  CHECK_EQ(s.m.room().arbiter().resolve("pot/s12").cause, std::string("ventilación"));
}
