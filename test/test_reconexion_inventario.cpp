// Vigía 2026-12-11 11:30:50: dos streams SSE que se reabren casi juntos. El primero que termina su inventario aplica la
// config de la sala mientras el otro todavía junta el suyo; link_available() da false para todos los links del que junta
// (inventory_collecting && inventory_previous_known), roles() los saca y Room::configure suelta ventilación,
// controladores y horario de luz de ese equipo: «fin de ...» en todas sus salidas a la vez, y vuelven cuando su ping
// cierra el inventario.
// Lo mismo al revés: una salida que el último inventario completo dio por ausente no vuelve a roles, catálogo ni fuentes
// mientras el equipo reinventaría (o su inventario queda trunco): decide el último inventario completo.
#include <map>
#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "configuration_catalog.h"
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
      // El nodo sólo confirma lo que tiene: una salida que no informa no contesta (un OFF a la ausente no la inventa).
      const auto it = entidad.find(r.output);
      if (it != entidad.end()) salida(it->second, r.command.on, conexion_pot);
    }
    return ordenes;
  }
  bool rol(const char *role, const char *key) {
    const auto it = m.room().config().roles.find(role);
    if (it == m.room().config().roles.end()) return false;
    for (const auto &k : it->second) if (k == key) return true;
    return false;
  }
  bool en_fuentes(const char *key) { return m.room().config().output_sources.count(key) != 0; }
  bool en_catalogo(const char *key) {
    return cp::detail::configuration_catalog(m.registry(), m.gateway(), {}, m.room().config().id).outputs.count(key) != 0;
  }
  // Primer inventario de los dos: pot informa sólo la Salida 5, la 12 queda ausente. Cierra con los pings.
  void inventario_sin_ventilador() {
    humedad(1);
    salida("switch/Salida 5", false, 2);
    ms += 2500;
    ping("clima", 1);
    ping("pot", 2);
    CHECK(!rol("ventilador", "pot/s12"));
    CHECK(rol("deshumidificador", "pot/s5"));
    CHECK(en_fuentes("pot/s5"));
    CHECK(!en_fuentes("pot/s12"));
    CHECK(!en_catalogo("pot/s12"));
    // La 12 sale de la config: el árbitro la suelta con su «fin de ventilación» (apagar pasa siempre) y nada la prende.
    entidad.erase("pot/s12");
    ms += 500;
    for (const auto &o : tick(2)) CHECK(!(o.output == "pot/s12" && o.on));
  }
  // El clima reconecta primero y cierra su inventario con pot todavía juntando el suyo (conexión 4): config aplicada.
  void clima_cierra_con_pot_juntando() {
    ms += 1000; humedad(3);
    ms += 1000; salida("switch/Salida 5", true, 4);
    ms += 1500; ping("clima", 3);
  }
  void ausente_sigue_ausente(const char *cuando) {
    fprintf(stderr, "  %s\n", cuando);
    CHECK(!rol("ventilador", "pot/s12"));
    CHECK(!en_fuentes("pot/s12"));
    CHECK(!en_catalogo("pot/s12"));
    CHECK(rol("deshumidificador", "pot/s5"));
    CHECK(en_fuentes("pot/s5"));
    CHECK(en_catalogo("pot/s5"));
  }
};

}  // namespace

TEST_CASE("reconexión: otro equipo que termina su inventario no suelta las salidas del que todavía junta el suyo") {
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
  CHECK(s.rol("ventilador", "pot/s12"));  // y los roles siguen tras el tick
  CHECK(s.rol("deshumidificador", "pot/s5"));
  // 11:30:53: el ping de pot cierra su inventario; todo vuelve con sus dueños.
  s.ms += 1000; s.ping("pot", 4);
  s.ms += 500;
  for (const auto &o : s.tick(4)) {
    fprintf(stderr, "  después: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
    CHECK(o.on);
  }
  CHECK(s.rol("ventilador", "pot/s12"));
  CHECK(s.rol("deshumidificador", "pot/s5"));
  CHECK_EQ(s.m.room().arbiter().resolve("pot/s12").cause, std::string("ventilación"));
  CHECK(s.m.room().arbiter().resolve("pot/s12").on);
  CHECK(s.m.room().arbiter().resolve("pot/s5").on);
}

TEST_CASE("reconexión: una salida ausente en el último inventario completo no vuelve durante el reinventario") {
  Sala s;
  s.inventario_sin_ventilador();
  s.clima_cierra_con_pot_juntando();
  s.ausente_sigue_ausente("durante (la config se aplicó con pot juntando)");
  s.ms += 500;
  for (const auto &o : s.tick(4)) CHECK(!(o.output == "pot/s12" && o.on));
  s.ausente_sigue_ausente("durante (tick)");
  // El inventario nuevo cierra y la 12 sigue ausente: nada cambia.
  s.ms += 1000; s.ping("pot", 4);
  s.ausente_sigue_ausente("después (sigue ausente)");
}

TEST_CASE("reconexión: una salida ausente que el equipo vuelve a informar vuelve al cerrar su inventario, no antes") {
  Sala s;
  s.inventario_sin_ventilador();
  s.clima_cierra_con_pot_juntando();
  // Durante la recolección ya informó la 12, pero el inventario no cerró: todavía no.
  s.salida("switch/Salida 12", true, 4);
  s.ms += 500; s.ping("clima", 3);
  s.ausente_sigue_ausente("durante (la 12 ya informada, inventario abierto)");
  s.ms += 1000; s.ping("pot", 4);
  CHECK(s.rol("ventilador", "pot/s12"));
  CHECK(s.en_fuentes("pot/s12"));
  CHECK(s.en_catalogo("pot/s12"));
}

TEST_CASE("reconexión: inventario trunco con inventario previo completo decide el último completo") {
  Sala s;
  s.inventario_sin_ventilador();
  // pot reconecta y su volcado desborda las 64 entidades que guarda: queda trunco, sin cerrar como conocido.
  s.ms += 1000; s.salida("switch/Salida 5", true, 4);
  for (int i = 0; i < 70; i++)
    s.estado("pot", "{\"id\":\"sensor/S" + std::to_string(i) + "\",\"state\":\"1\",\"value\":1}", 4);
  s.ms += 2500; s.ping("pot", 4);
  const Device *pot = s.m.registry().find("pot");
  CHECK(pot->inventory_truncated);
  CHECK(!pot->inventory_known);
  CHECK(pot->inventory_previous_known);
  s.ausente_sigue_ausente("trunco");
  s.ms += 500;
  for (const auto &o : s.tick(4)) CHECK(!(o.output == "pot/s12" && o.on));
  s.ausente_sigue_ausente("trunco (tick)");
}

// El aire del módulo con «Apagar si queda prendida sin dueño». La sala despachaba antes de que step_aire_ fijara
// aire_modulo_, y step_aire_ lo vaciaba mientras el nodo Aire no tenía number/Consigna (begin_inventory borra sus
// ajustes al reconectar; el volcado de ESPHome trae el switch antes que el number). Resultado: OFF «sin dueño» y ON
// «consigna del aire» en el mismo tick, en el primer tick del master y en el primero tras cada reconexión del nodo.
namespace {

struct SalaAire {
  Master m{nullptr, nullptr, nullptr};
  uint32_t ms = 1000;
  explicit SalaAire(bool apagar_sin_dueno) {
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "192.168.1.40", "aire", true, 0);
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                   std::string(R"({"id":"aire","kind":"aire","links":[)"
                               R"({"entity":"switch/Aire","key":"aire/aire","role":"aire","apagar_sin_dueno":)") +
                       (apagar_sin_dueno ? "true" : "false") + "}]}",
                   at(12, 0), 0).status, 200);
  }
  void estado(const std::string &json, uint32_t conexion) {
    m.on_esphome_event("aire", SseEvent{"state", json, ""}, at(12, 0), ms, conexion);
  }
  void aire_on(uint32_t conexion) { estado(R"({"id":"switch/Aire","name":"Aire","state":"ON","value":true})", conexion); }
  void consigna(uint32_t conexion) {
    estado(R"({"id":"number/Consigna","name":"Consigna","state":"25 °C","value":25,"min_value":"17","max_value":"30",)"
           R"("step":"1","mode":1,"uom":"°C"})", conexion);
  }
  void ping(uint32_t conexion) { m.on_esphome_event("aire", SseEvent{"ping", "{}", ""}, at(12, 0), ms, conexion); }
  std::vector<Orden> tick() {
    m.tick(at(12, 0), ms);
    std::vector<Orden> ordenes;
    for (const auto &r : m.take_outbox())
      if (r.device == "aire" && r.purpose == HttpRequest::Purpose::COMMAND)
        ordenes.push_back({r.output, r.command.on, r.command.cause});
    return ordenes;
  }
};

}  // namespace

// Con el inventario abierto el gateway no deja salir un ON: el del aire se daba por enviado y no volvía en 30 min.
TEST_CASE("vigia V56: el ON del aire frenado por el inventario abierto sale apenas cierra, una sola vez") {
  for (const bool con_uptime : {true, false}) {
    SalaAire s(false);
    const auto prendido = [&](int segundos, uint32_t conexion) {
      if (con_uptime)
        s.estado(R"({"id":"sensor/Prendido","name":"Prendido","state":")" + std::to_string(segundos) + R"( s","value":)" +
                 std::to_string(segundos) + "}", conexion);
    };
    prendido(9000, 1);
    s.aire_on(1);
    s.consigna(1);
    s.ms += 2500;
    s.ping(1);
    for (int i = 0; i < 60; i++) {
      s.ms += 1000;
      s.tick();
    }
    // El nodo se reinicia: la conexión nueva cae con un tick en el medio.
    s.aire_on(2);
    s.tick();
    prendido(30, 2);
    s.consigna(2);
    int ons = 0;
    for (int i = 0; i < 5; i++) {
      s.ms += 1000;
      ons += static_cast<int>(s.tick().size());
    }
    CHECK_EQ(ons, 0);  // inventario abierto: no puede salir
    s.ping(2);
    for (int i = 0; i < 120; i++) {
      s.ms += 1000;
      for (const auto &o : s.tick()) {
        CHECK(o.on);
        ons++;
      }
    }
    CHECK_EQ(ons, 1);
  }
}

// El nodo vuelve mostrándose apagado: el master retiene el ON los 3 min del compresor y sale al vencer, no a los 30 min.
TEST_CASE("vigia V56: el ON del aire retenido por la protección del compresor sale cuando vence") {
  SalaAire s(false);
  s.aire_on(1);
  s.consigna(1);
  s.ms += 2500;
  s.ping(1);
  for (int i = 0; i < 300; i++) {
    s.ms += 1000;
    s.tick();
  }
  s.estado(R"({"id":"switch/Aire","name":"Aire","state":"OFF","value":false})", 2);
  s.tick();
  s.consigna(2);
  s.ms += 2500;
  s.ping(2);
  int primero = 0, ons = 0;
  for (int i = 1; i <= 400; i++) {
    s.ms += 1000;
    for (const auto &o : s.tick()) {
      CHECK(o.on);
      ons++;
      if (primero == 0) primero = i;
    }
  }
  fprintf(stderr, "  primer ON a los %d s, %d en total\n", primero, ons);
  CHECK(primero >= 170);
  CHECK(primero <= 185);
  CHECK_EQ(ons, 1);
}

TEST_CASE("reconexión: el aire del módulo no recibe un OFF «sin dueño» al arrancar el master ni al reconectar su nodo") {
  for (const bool apagar_sin_dueno : {true, false}) {
    fprintf(stderr, "  apagar_sin_dueno=%s\n", apagar_sin_dueno ? "true" : "false");
    SalaAire s(apagar_sin_dueno);
    s.aire_on(1);
    s.consigna(1);
    s.ms += 2500;
    s.ping(1);
    for (int i = 0; i < 5; i++) {
      s.ms += 1000;
      s.aire_on(1);
      for (const auto &o : s.tick()) {
        fprintf(stderr, "  arranque: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
        CHECK(o.on);
      }
    }
    CHECK_EQ(s.m.room().aire_modulo(), std::string("aire/aire"));
    // Se reabre el stream (conexión 2): llega el switch, todavía no el number.
    s.ms += 1000;
    s.aire_on(2);
    s.ms += 500;
    for (const auto &o : s.tick()) {
      fprintf(stderr, "  durante: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
      CHECK(o.on);
    }
    CHECK_EQ(s.m.room().aire_modulo(), std::string("aire/aire"));
    // Vuelve la consigna y el ping cierra el inventario: todo sigue.
    s.ms += 500;
    s.consigna(2);
    s.ms += 1500;
    s.ping(2);
    s.ms += 500;
    for (const auto &o : s.tick()) {
      fprintf(stderr, "  después: %s %s «%s»\n", o.output.c_str(), o.on ? "on" : "off", o.cause.c_str());
      CHECK(o.on);
    }
    CHECK_EQ(s.m.room().aire_modulo(), std::string("aire/aire"));
  }
}
