// Regresiones del master: cada test reproduce, con la API pública, un defecto ya corregido.
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

constexpr int64_t H = 3600;

struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end())
      return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

const char *RIEGO_LINKS = R"([{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
  {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"}])";

void confirm_riego(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  const std::string body =
      std::string(R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":)") + RIEGO_LINKS + "}";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 0).status, 200);
}

int zone1_opens(Master &m, int64_t from_s, int64_t to_s, uint32_t &ms) {
  int n = 0;
  for (int64_t s = from_s; s <= to_s; s++) {
    ms += 1000;
    m.tick(cptest::at_second(s), ms);
    for (const auto &r : m.take_outbox())
      n += r.path == "/switch/Zona%201/turn_on";
  }
  return n;
}

}  // namespace

TEST_CASE("con la contraseña activa, la API sin credencial responde 401") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"web_password_enabled":true,"web_password":"clave123"})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).status, 401);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"x/y","on":true})", at(10, 0), 0).status, 401);
  // Y sin credencial tampoco se puede apagar la contraseña ni cambiar el token.
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"web_password_enabled":false,"telegram_token":"999:X"})",
                 at(10, 0), 0)
               .status,
           401);
  CHECK(m.settings().web_password_enabled);
}

TEST_CASE("un id o clave de más de 64 no entra por la API y al reiniciar no se pierden los demás") {
  MemStore store;
  {
    Master m(&store, nullptr, nullptr);
    m.begin();
    confirm_riego(m);
    m.on_discovered(DriverKind::ESPHOME, "192.168.1.25", "cp-clima", false, 0);
    const std::string long_key = "clima1/" + std::string(58, 't');  // 65 caracteres
    const std::string body = R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":")" +
                             long_key + R"("}]})";
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 0).status, 400);
    CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"tasmota","host":"192.168.1.40","id":")" +
                                                          std::string(70, 'x') + R"("})",
                   at(10, 0), 0)
                 .status,
             200);  // el id se recorta a un largo válido
    // Cualquier guardado posterior de la sección (re-confirmar riego1).
    const std::string again_body = std::string(R"({"id":"riego1","kind":"riego","links":)") + RIEGO_LINKS + "}";
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", again_body, at(10, 0), 0).status, 200);
  }
  Master again(&store, nullptr, nullptr);
  again.begin();
  CHECK(again.registry().find("riego1") != nullptr);
  CHECK(again.registry().devices().size() >= 2U);
}

TEST_CASE("si el router le cambia la IP a un nodo confirmado, se actualiza en vez de duplicarse") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.57", "cp-riego", false, 200000);  // callado más de 180 s: no es un nombre repetido
  CHECK_EQ(m.registry().devices().size(), 1U);
  const Device *d = m.registry().find("riego1");
  CHECK(d != nullptr && d->host == "192.168.1.57" && d->status == DeviceStatus::CONFIRMED);
}

TEST_CASE("gateway: una respuesta HTTP del host anterior no observa el dispositivo reconectado") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  confirm_riego(m);
  m.take_outbox();
  m.tick(at(10, 0), 0);
  m.take_outbox();
  m.tick(at(10, 1), 60000);
  HttpRequest old_poll;
  bool have_poll = false;
  for (const auto &request : m.take_outbox()) {
    if (request.purpose == HttpRequest::Purpose::POLL && request.output == "riego1/bomba") {
      old_poll = request;
      have_poll = true;
      break;
    }
  }
  CHECK(have_poll);
  if (!have_poll) return;

  m.on_discovered(DriverKind::ESPHOME, "192.168.1.57", "cp-riego", false, 200001);  // callado más de 180 s: cambió de IP
  CHECK_EQ(m.registry().find("riego1")->host, std::string("192.168.1.57"));
  m.on_response(old_poll, 200, R"({"id":"switch/Bomba","value":true})", at(10, 1), 200002);
  bool on = false;
  CHECK(!m.room().observed("riego1/bomba", on));
}

TEST_CASE("renombrar un equipo en el alta o borrarlo no deja un 'Sin señal' fantasma") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"1:A","telegram_chat":"-1"})", at(10, 0), 0).status,
           200);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.25", "cp-clima", false, 0);
  m.take_outbox();
  SseEvent ev;
  ev.event = "state";
  ev.data = R"({"id":"sensor/Temperatura","state":"24 °C","value":24})";
  m.on_esphome_event("cp-clima", ev, at(10, 0), 1000);  // llega mientras está nuevo
  const std::string body = R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 1000).status, 200);

  int ghosts = 0;
  uint32_t ms = 1000;
  for (int64_t s = 10 * H; s < 10 * H + 8 * 60; s++) {
    ms += 1000;
    if (s % 30 == 0)
      m.on_esphome_event("clima1", ev, cptest::at_second(s), ms);  // el nodo sigue sano con su id nuevo
    m.tick(cptest::at_second(s), ms);
    for (const auto &r : m.take_outbox())
      ghosts += r.body.find("cp-clima") != std::string::npos;
  }
  CHECK_EQ(ghosts, 0);
}

TEST_CASE("después de reiniciar, el riego confirmado sigue andando") {
  MemStore store;
  uint32_t ms = 1000;
  {
    Master m(&store, nullptr, nullptr);
    m.begin();
    confirm_riego(m);
  }
  Master again(&store, nullptr, nullptr);  // corte de luz
  again.begin();
  CHECK_EQ(again.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), ms).status, 200);
  CHECK_EQ(zone1_opens(again, 10 * H, 10 * H + 5, ms), 1);
}

TEST_CASE("cambiar el nombre del cuarto no deja a los equipos sin roles") {
  MemStore store;
  {
    Master m(&store, nullptr, nullptr);
    m.begin();
    confirm_riego(m);
    CHECK_EQ(m.api("POST", "/cp/api/room", "", R"({"id":"carpa1","light_mode":"schedule","on_lux":1000,"off_lux":100})",
                   at(10, 0), 0)
                 .status,
             200);
    CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 0).status, 200);
  }
  Master again(&store, nullptr, nullptr);
  again.begin();
  CHECK_EQ(again.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 0).status, 200);
}

TEST_CASE("IR en modo auto sale como HEAT_COOL, que climate_ir acepta") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.21", "potencia1");
  reg.confirm("potencia1", "", "cuarto", "potencia", {{"climate/Aire", "potencia1/aire", ""}});
  DeviceGateway gw(&reg);
  Command ir;
  ir.output = "potencia1/aire";
  ir.kind = CommandKind::IR;
  ir.ir_mode = "auto";
  ir.ir_temp_c = 24.0f;
  HttpRequest r;
  CHECK(gw.build_command(ir, r));
  CHECK_EQ(r.path, std::string("/climate/Aire/set?mode=HEAT_COOL&target_temperature=24"));
}

TEST_CASE("dim con rampa manda transition en segundos enteros, también al bajar a 0 %") {
  DeviceRegistry reg;
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.21", "potencia1");
  reg.confirm("potencia1", "", "cuarto", "potencia", {{"light/Luces dim", "potencia1/dim", ""}});
  DeviceGateway gw(&reg);
  Command dim;
  dim.output = "potencia1/dim";
  dim.kind = CommandKind::DIM;
  dim.level_pct = 60.0f;
  dim.ramp_ms = 79800;  // ramp_min 1.33
  HttpRequest r;
  CHECK(gw.build_command(dim, r));
  CHECK_EQ(r.path, std::string("/light/Luces%20dim/turn_on?brightness=153&transition=80"));
  dim.level_pct = 0.0f;
  dim.ramp_ms = 30U * 60U * 1000U;
  CHECK(gw.build_command(dim, r));
  CHECK_EQ(r.path, std::string("/light/Luces%20dim/turn_off?transition=1800"));
}

namespace {

// Aire por IR sin nodo Aire (climate/Aire en potencia1) que maneja la página Aire, con el sensor de clima1 a temp_c.
// aire: ajustes de la página Aire; dump: volcado inicial del stream del aire, o vacío; status: lo que respondió
// guardar los ajustes. Devuelve las órdenes al aire, en orden.
// El climate/ lo maneja la página Aire, siempre en frío y sin apagarlo. Los casos de abajo cubren consigna, paso y
// límites del volcado sobre ese módulo.
std::vector<std::string> aire_climate(const std::string &aire, const std::string &dump, float temp_c,
                                      int *status = nullptr) {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  uint32_t ms = 1000;
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, ms);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.22", "cp-clima", false, ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})",
        at(10, 0), ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})",
        at(10, 0), ms);
  if (!dump.empty()) {
    SseEvent d;
    d.event = "state";
    d.data = dump;
    m.on_esphome_event("potencia1", d, at(10, 0), ms);
  }
  const int saved = m.api("POST", "/cp/api/settings", "", R"({"aire":)" + aire + "}", at(10, 0), ms).status;
  if (status != nullptr) *status = saved;
  m.take_outbox();
  std::vector<std::string> paths;
  char value[64];
  snprintf(value, sizeof(value), R"({"id":"sensor/Temperatura","state":"%g °C","value":%g})", static_cast<double>(temp_c),
           static_cast<double>(temp_c));
  for (int s = 0; s < 10; s++) {
    ms += 1000;
    SseEvent e;
    e.event = "state";
    e.data = value;
    m.on_esphome_event("clima1", e, at(10, 0, s), ms);
    m.tick(at(10, 0, s), ms);
    for (const auto &r : m.take_outbox()) {
      if (r.device == "potencia1" && r.purpose == HttpRequest::Purpose::COMMAND)
        paths.push_back(r.path);
    }
  }
  return paths;
}

bool all_cool(const std::vector<std::string> &paths) {
  for (const auto &p : paths)
    if (p.find("mode=COOL&target_temperature=") == std::string::npos) return false;
  return true;
}

}  // namespace

TEST_CASE("la página Aire prende el climate/ en frío con su consigna, nunca en calor ni con OFF") {
  int status = 0;
  auto paths = aire_climate(R"({"mode":"fixed","fixed_day_c":24,"fixed_night_c":24})", "", 30.0f, &status);
  CHECK_EQ(status, 200);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=24");
  CHECK(all_cool(paths));
  // Con el cuarto frío tampoco calienta ni lo apaga (decisión 1: un climate/ prende siempre en frío).
  paths = aire_climate(R"({"mode":"fixed","fixed_day_c":24,"fixed_night_c":24})", "", 15.0f);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=24");
  CHECK(all_cool(paths));
  // Con el paso y los límites que el aire informa en su volcado inicial.
  const std::string dump =
      R"({"id":"climate/Aire","name":"Aire","modes":["OFF","COOL","HEAT"],"max_temp":"30","min_temp":"16","step":0.5,"mode":"OFF","target_temperature":"26"})";
  paths = aire_climate(R"({"mode":"fixed","fixed_day_c":24.5,"fixed_night_c":24.5})", dump, 15.0f, &status);
  CHECK_EQ(status, 200);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=24.5");
  paths = aire_climate(R"({"mode":"fixed","fixed_day_c":16,"fixed_night_c":16})", dump, 30.0f, &status);
  CHECK_EQ(status, 200);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=16");
  // Fuera de lo que el equipo admite no se guarda (antes el termostato lo saturaba: 35 iba como 30).
  aire_climate(R"({"mode":"fixed","fixed_day_c":30.5,"fixed_night_c":30.5})", dump, 15.0f, &status);
  CHECK_EQ(status, 400);
  aire_climate(R"({"mode":"fixed","fixed_day_c":24.3,"fixed_night_c":24.3})", dump, 15.0f, &status);
  CHECK_EQ(status, 400);
}

TEST_CASE("climate: un límite que no coincide con el paso se corre hacia adentro y conserva el paso") {
  int status = 0;
  const std::string dump =
      R"({"id":"climate/Aire","name":"Aire","modes":["OFF","COOL","HEAT"],"max_temp":"29.5","min_temp":"16","step":1,"mode":"OFF"})";
  const auto paths = aire_climate(R"({"mode":"fixed","fixed_day_c":29,"fixed_night_c":29})", dump, 15.0f, &status);
  CHECK_EQ(status, 200);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=29");
  aire_climate(R"({"mode":"fixed","fixed_day_c":29.5,"fixed_night_c":29.5})", dump, 15.0f, &status);
  CHECK_EQ(status, 400);
  const std::string min_dump =
      R"({"id":"climate/Aire","name":"Aire","modes":["OFF","COOL","HEAT"],"max_temp":"29.5","min_temp":"16.5","step":1,"mode":"OFF"})";
  const auto min_paths = aire_climate(R"({"mode":"fixed","fixed_day_c":17,"fixed_night_c":17})", min_dump, 35.0f, &status);
  CHECK_EQ(status, 200);
  CHECK(!min_paths.empty() && min_paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=17");
  aire_climate(R"({"mode":"fixed","fixed_day_c":16.5,"fixed_night_c":16.5})", min_dump, 35.0f, &status);
  CHECK_EQ(status, 400);
}

TEST_CASE("una orden que no se puede mandar no queda como acción en el datalog") {
  MemStore store;
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, 1000);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})",
        at(10, 0), 1000);
  // Una regla on/off que prende un aire sin modo: no hay orden que mandar.
  CHECK_EQ(m.api("POST", "/cp/api/rules", "",
                 R"({"rules":[{"id":"aire","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/aire","on":true}]}]})",
                 at(10, 0), 1000)
               .status,
           200);
  for (int s = 1; s <= 70; s++)
    m.tick(at(10, 0, s), 1000U + static_cast<uint32_t>(s) * 1000U);
  int actions = 0, not_sent = 0;
  for (const auto &r : log.records) {
    actions += r.kind == LogKind::ACTION && r.id == "potencia1/aire";
    not_sent += r.kind == LogKind::EVENT && r.value.find("orden no enviada") != std::string::npos;
  }
  CHECK_EQ(actions, 0);
  CHECK_EQ(not_sent, 1);
}

TEST_CASE("un Tasmota desenchufado no se sondea de nuevo mientras su pedido sigue en curso") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"tasmota","host":"192.168.1.40","id":"tasmota1"})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"tasmota1","kind":"humidificador","links":[{"entity":"POWER1","key":"tasmota1/humi"}]})",
                 at(10, 0), 0)
               .status,
           200);
  // Los pedidos salen pero nunca vuelven (la red tarda 5 s en rendirse y la cola está llena).
  int polls = 0;
  uint32_t ms = 0;
  for (int s = 0; s < 60; s++) {
    ms += 1000;
    m.tick(cptest::at_second(10 * H + s), ms);
    for (const auto &r : m.take_outbox())
      polls += r.purpose == HttpRequest::Purpose::POLL;
  }
  CHECK(polls <= 2);  // un solo sondeo (Status 10 y 11) en el minuto, no 12
}

TEST_CASE("con tope de streams, los nodos confirmados tienen /events antes que los nuevos o ajenos") {
  DeviceRegistry reg;
  for (int i = 0; i < 13; i++)
    reg.discovered(DriverKind::ESPHOME, "192.168.1." + std::to_string(100 + i), "ajeno" + std::to_string(i), false,
                   static_cast<uint32_t>(i) * 60000U);
  reg.discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 20U * 60000U);
  CHECK(reg.confirm("cp-riego", "riego1", "cuarto", "riego", {}));
  DeviceGateway gw(&reg);
  const auto streams = gw.esphome_streams();
  bool riego_in_first_12 = false;
  for (size_t i = 0; i < streams.size() && i < 12; i++)
    riego_in_first_12 = riego_in_first_12 || streams[i]->id == "riego1";
  CHECK(riego_in_first_12);
}

// ---- Tests que miraban de menos: cada uno falla con la rotura que el anterior dejaba pasar.

namespace {

JsonDocument parse(const std::string &body) {
  JsonDocument d;
  deserializeJson(d, body);
  return d;
}

void confirm_riego_with_flow(Master &m) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, 0);
  const std::string body = R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
    {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
    {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})";
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", body, at(10, 0), 0).status, 200);
  m.take_outbox();
}

}  // namespace

TEST_CASE("tras reiniciar, un nodo confirmado sigue con latido y en su cuarto") {
  MemStore store;
  {
    Master m(&store, nullptr, nullptr);
    m.begin();
    confirm_riego_with_flow(m);
  }
  Master again(&store, nullptr, nullptr);
  again.begin();
  again.tick(at(10, 0), 1000);
  int hb = 0;
  for (const auto &r : again.take_outbox())
    hb += r.path == "/cp/hb";
  CHECK_EQ(hb, 1);
  CHECK_EQ(again.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":60})", at(10, 0), 1000).status, 200);
}

TEST_CASE("un equipo callado sale como aviso de Telegram por el outbox del master") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"1:A","telegram_chat":"-1"})", at(10, 0), 0);
  confirm_riego_with_flow(m);
  SseEvent ping;
  ping.event = "ping";
  m.on_esphome_event("riego1", ping, at(10, 0), 1000);
  int telegram = 0;
  for (uint32_t s = 2; s <= 20 * 60; s += 5) {
    m.tick(at(10, 0), s * 1000U);
    for (const auto &r : m.take_outbox())
      telegram += r.purpose == HttpRequest::Purpose::TELEGRAM && r.body.find("Riego 1") != std::string::npos;
  }
  CHECK(telegram >= 1);
}

TEST_CASE("reglas y controladores guardados vuelven tras reiniciar, con sus condiciones") {
  MemStore store;
  {
    Master m(&store, nullptr, nullptr);
    m.begin();
    const std::string rules = R"({"rules":[{"id":"pre-luz","when":{"kind":"light","light":"on","offset_min":-60},
      "if":[{"kind":"phase","phase":"flora"}],"do":[{"kind":"switch","output":"potencia1/extractor","minutes":5,"on":true}]}]})";
    m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, 0);
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"cp-potencia","new_id":"potencia1","room":"cuarto","kind":"potencia","links":[{"entity":"switch/Extractor","key":"potencia1/extractor","role":"extractor"}]})", at(4, 0), 0).status, 200);
    CHECK_EQ(m.api("POST", "/cp/api/rules", "", rules, at(4, 0), 0).status, 200);
    const std::string controllers = R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":["clima1"]},
      "targets":[{"phase":"vege","day":60,"night":65}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})";
    CHECK(m.registry().add_manual(DriverKind::ESPHOME, "192.0.2.24", "clima1"));
    CHECK(m.registry().confirm("clima1", "clima1", "cuarto", "clima", {{"sensor/HR", "clima1/rh", ""}}));
    CHECK_EQ(m.api("POST", "/cp/api/controllers", "", controllers, at(4, 0), 0).status, 200);
  }
  Master again(&store, nullptr, nullptr);
  again.begin();
  JsonDocument rules = parse(again.api("GET", "/cp/api/rules", "", "", at(4, 0), 0).body);
  CHECK_EQ(rules["rules"].size(), 1U);
  CHECK_EQ(rules["rules"][0]["if"].size(), 1U);
  JsonDocument controllers = parse(again.api("GET", "/cp/api/controllers", "", "", at(4, 0), 0).body);
  CHECK_EQ(controllers["controllers"].size(), 1U);
  CHECK_EQ(std::string(controllers["controllers"][0]["outputs"][0]["role"] | ""), std::string("deshumidificador"));
}

TEST_CASE("el estado de las salidas de ESPHome, Shelly y Tasmota entra al cuarto") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  DeviceRegistry reg;
  reg.add_manual(DriverKind::ESPHOME, "192.168.1.21", "potencia1");
  reg.add_manual(DriverKind::SHELLY, "192.168.1.30", "enchufe1");
  reg.add_manual(DriverKind::TASMOTA, "192.168.1.40", "tasmota1");
  reg.confirm("potencia1", "", "cuarto", "p", {{"switch/Salida 1", "potencia1/deshumidificador", ""}});
  reg.confirm("enchufe1", "", "cuarto", "e", {{"switch:0", "enchufe1/extractor", ""}});
  reg.confirm("tasmota1", "", "cuarto", "t", {{"POWER1", "tasmota1/r1", ""}});
  DeviceGateway gw(&reg);
  room.manual("potencia1/deshumidificador", false, 0, 0);
  room.manual("enchufe1/extractor", false, 0, 0);
  room.manual("tasmota1/r1", false, 0, 0);
  room.tick(at(12, 0), 0);
  SseEvent e;
  e.event = "state";
  e.data = R"({"id":"switch/Salida 1","state":"ON","value":true})";
  gw.on_esphome_event("potencia1", e, room, at(12, 0), 1000);
  gw.on_shelly_status("enchufe1", R"({"id":0,"output":true,"apower":30.5,"aenergy":{"total":1.0}})", room, at(12, 0),
                      1000);
  gw.on_tasmota_status("tasmota1", R"({"StatusSTS":{"POWER1":"ON"}})", room, at(12, 0), 1000);
  std::map<std::string, int> observed;
  for (const auto &v : room.output_views(1000))
    observed[v.key] = v.observed_known ? (v.observed_on ? 1 : 0) : -1;
  CHECK_EQ(observed["potencia1/deshumidificador"], 1);
  CHECK_EQ(observed["enchufe1/extractor"], 1);
  CHECK_EQ(observed["tasmota1/r1"], 1);
}

TEST_CASE("la orden manual queda en el datalog con su causa y los sensores se muestrean") {
  cptest::FakeLog log;
  Master m(nullptr, &log, nullptr);
  m.begin();
  confirm_riego_with_flow(m);
  SseEvent e;
  e.event = "state";
  e.data = R"({"id":"binary_sensor/Flujo","state":"OFF","value":false})";
  m.on_esphome_event("riego1", e, at(10, 0), 500);
  m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":1})", at(10, 0), 1000);
  m.tick(at(10, 0, 1), 1000);
  m.tick(at(10, 1), 60500);  // la fila de recepciones se cierra al terminar el minuto
  int action = 0, sensor = 0;
  for (const auto &r : log.records) {
    action += r.kind == LogKind::ACTION && r.id == "riego1/zona1" && r.cause == "manual";
    sensor += r.kind == LogKind::SENSOR;
  }
  CHECK_EQ(action, 1);
  CHECK(sensor >= 1);
}

// El climate/ no es salida de un ambiente; la consigna que cambia es la fija de la página Aire.
TEST_CASE("si la consigna cambia con el aire prendido, la nueva le llega") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  uint32_t ms = 1000;
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, ms);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.22", "cp-clima", false, ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})",
        at(10, 0), ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})",
        at(10, 0), ms);
  const auto aire = [](int setpoint) {
    return R"({"aire":{"mode":"fixed","fixed_day_c":)" + std::to_string(setpoint) + R"(,"fixed_night_c":)" + std::to_string(setpoint) + "}}";
  };
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", aire(24), at(10, 0), ms).status, 200);
  std::vector<std::string> paths;
  const auto run = [&](int seconds) {
    for (int s = 0; s < seconds; s++) {
      ms += 1000;
      SseEvent e;
      e.event = "state";
      e.data = R"({"id":"sensor/Temperatura","state":"30 °C","value":30})";
      m.on_esphome_event("clima1", e, at(10, 1, s), ms);
      m.tick(at(10, 1, s), ms);
      for (const auto &r : m.take_outbox()) {
        if (r.device == "potencia1" && r.purpose == HttpRequest::Purpose::COMMAND) {
          paths.push_back(r.path);
          // El climate/ informa lo que recibió, como el de ESPHome: con eso la página Aire conoce la consigna.
          const auto eq = r.path.find("target_temperature=");
          SseEvent a;
          a.event = "state";
          a.data = R"({"id":"climate/Aire","mode":"COOL","target_temperature":")" +
                   (eq == std::string::npos ? std::string("24") : r.path.substr(eq + 19)) + "\"}";
          m.on_esphome_event("potencia1", a, at(10, 1, s), ms);
        }
      }
    }
  };
  // La consigna del climate/ la pone la página Aire, que sólo mueve una consigna que el equipo informó.
  run(5);
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", aire(22), at(10, 1), ms).status, 200);
  run(5);
  CHECK(!paths.empty() && paths.front() == "/climate/Aire/set?mode=COOL&target_temperature=24");
  CHECK(!paths.empty() && paths.back() == "/climate/Aire/set?mode=COOL&target_temperature=22");
}

TEST_CASE("la humedad del SHT4x por encima de 100 se recorta a 100 en el master; 0 o menos es sin dato (G3.27)") {
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.on_sensor("clima1/rh", 101.3f, 1000);
  float v = 0.0f;
  CHECK(room.signals().get("clima1/rh", 1000, v));
  CHECK_NEAR(v, 100.0, 1e-4);
  // -0.4 no se recorta: no es HR plausible (signal_table.h), así que queda sin dato.
  room.on_sensor("clima1/rh", -0.4f, 2000);
  CHECK(!room.signals().get("clima1/rh", 2000, v));
  // La temperatura no pasa por el recorte de HR; 101.3 °C está fuera de su rango plausible: sin dato.
  room.on_sensor("clima1/temp", 101.3f, 2000);
  CHECK(!room.signals().get("clima1/temp", 2000, v));
}

TEST_CASE("si el nodo del aire reinicia, al reconectar el master le vuelve a mandar modo y temperatura") {
  MemStore store;
  Master m(&store, nullptr, nullptr);
  m.begin();
  uint32_t ms = 1000;
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, ms);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.22", "cp-clima", false, ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})",
        at(10, 0), ms);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})",
        at(10, 0), ms);
  // La consigna del climate/ la pone la página Aire.
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"aire":{"mode":"fixed","fixed_day_c":24,"fixed_night_c":24}})", at(10, 0), ms).status,
           200);
  const auto run = [&](int seconds, const std::string &aire_event) {
    std::vector<std::string> paths;
    for (int s = 0; s < seconds; s++) {
      ms += 1000;
      SseEvent t;
      t.event = "state";
      t.data = R"({"id":"sensor/Temperatura","state":"30 °C","value":30})";
      m.on_esphome_event("clima1", t, at(10, 1, s), ms);
      if (s == 0 && !aire_event.empty()) {
        SseEvent a;
        a.event = "state";
        a.data = aire_event;
        m.on_esphome_event("potencia1", a, at(10, 1, s), ms);
      }
      m.tick(at(10, 1, s), ms);
      for (const auto &r : m.take_outbox()) {
        if (r.device == "potencia1" && r.purpose == HttpRequest::Purpose::COMMAND)
          paths.push_back(r.path);
      }
    }
    return paths;
  };
  auto paths = run(5, "");
  CHECK(paths.size() == 1U && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=24");
  // Un estado común del aire (sin volcado) no reenvía nada.
  paths = run(5, R"({"id":"climate/Aire","mode":"COOL","target_temperature":"24","state":"24"})");
  CHECK(paths.empty());
  // El nodo reinició: climate_ir restauró COOL sin transmitir y el stream nuevo trae el volcado.
  paths = run(5, R"({"id":"climate/Aire","name":"Aire","modes":["OFF","COOL","HEAT"],"max_temp":"30","min_temp":"16","step":1,"mode":"COOL","target_temperature":"24","state":"24"})");
  CHECK_EQ(paths.size(), 1U);
  CHECK(!paths.empty() && paths[0] == "/climate/Aire/set?mode=COOL&target_temperature=24");
}

namespace {

JsonDocument state_of(Master &m) {
  JsonDocument doc;
  deserializeJson(doc, m.api("GET", "/cp/api/state", "", "", at(10, 0), 0).body);
  return doc;
}

JsonObjectConst output_in(const JsonDocument &state, const std::string &key) {
  for (JsonObjectConst o : state["outputs"].as<JsonArrayConst>()) {
    if (o["key"].as<std::string>() == key)
      return o;
  }
  return JsonObjectConst();
}

}  // namespace

TEST_CASE("editar un equipo con clave sin tocar las credenciales conserva el usuario") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"tasmota","host":"192.168.1.40","id":"tasmota1"})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"tasmota1","kind":"humidificador","user":"admin","password":"clave","links":[{"entity":"POWER1","key":"tasmota1/humi","role":"humidificador"}]})",
                 at(10, 0), 0)
               .status,
           200);
  // Lo que manda la web al editar sin escribir usuario ni clave.
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"tasmota1","kind":"humidificador","user":"","password":"***","links":[{"entity":"POWER1","key":"tasmota1/humi","role":"deshumidificador"}]})",
                 at(10, 0), 0)
               .status,
           200);
  const Device *d = m.registry().find("tasmota1");
  CHECK(d != nullptr && d->user == "admin" && d->password == "clave");
  JsonDocument devices;
  deserializeJson(devices, m.api("GET", "/cp/api/devices", "", "", at(10, 0), 0).body);
  CHECK_EQ(std::string(devices["devices"][0]["user"] | ""), std::string("admin"));  // la web lo precarga
  CHECK(devices["devices"][0]["password"].isNull());                                // la clave no sale
}

TEST_CASE("un ESPHome agregado por IP y confirmado como lo hace la web recibe latido si lleva cp_node") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"esphome","host":"192.168.1.20","id":"riego1"})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"riego1","new_id":"riego1","kind":"riego","user":"","password":"","links":[{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"}]})",
                 at(10, 0), 0)
               .status,
           200);
  int probes = 0;
  for (const auto &r : m.take_outbox()) {
    if (r.purpose == HttpRequest::Purpose::PROBE) {
      probes++;
      m.on_response(r, 200, R"({"mode":"normal","outputs":1})", at(10, 0), 500);
    }
  }
  CHECK(probes >= 1);
  m.tick(at(10, 0, 1), 1000);
  int heartbeats = 0;
  for (const auto &r : m.take_outbox())
    heartbeats += r.path == "/cp/hb";
  CHECK_EQ(heartbeats, 1);
}

TEST_CASE("con el aire en manual, una regla IR no lo pisa y queda el evento") {
  cptest::FakeLog log;
  Master m(nullptr, &log, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})",
        at(10, 0), 0);
  CHECK_EQ(m.api("POST", "/cp/api/rules", "",
                 R"({"rules":[{"id":"frio","when":{"kind":"every","minutes":1},"do":[{"kind":"ir","output":"potencia1/aire","mode":"cool","temp":20}]}]})",
                 at(10, 0), 0)
               .status,
           200);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true,"mode":"heat","temp":26})",
                 at(10, 0), 0)
               .status,
           200);
  m.take_outbox();
  int cool = 0, heat = 0;
  for (int s = 1; s <= 200; s++) {
    m.tick(at(10, 0, 0), static_cast<uint32_t>(s) * 1000U);
    for (const auto &r : m.take_outbox()) {
      cool += r.path.find("mode=COOL") != std::string::npos;
      heat += r.path.find("mode=HEAT") != std::string::npos;
    }
  }
  CHECK_EQ(cool, 0);
  CHECK_EQ(heat, 1);
  int skipped = 0;
  for (const auto &r : log.records)
    skipped += r.kind == LogKind::EVENT && r.value.find("no aplicó") != std::string::npos;
  CHECK(skipped >= 1);
}

TEST_CASE("la secuencia de riego rechaza órdenes manuales directas a válvula y bomba") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", false, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-riego","new_id":"riego1","kind":"riego","links":[{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},{"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},{"entity":"switch/Zona 2","key":"riego1/zona2","role":"zona2"}]})",
        at(10, 0), 0);
  CHECK_EQ(m.api("POST", "/cp/api/irrigate", "", R"({"zone":1,"seconds":1800})", at(10, 0), 0).status, 200);
  for (int s = 1; s <= 5; s++)
    m.tick(at(10, 0, s), static_cast<uint32_t>(s) * 1000U);
  const JsonDocument state = state_of(m);
  JsonObjectConst zona = output_in(state, "riego1/zona1");
  CHECK(!zona.isNull() && zona["on"].as<bool>());
  CHECK(!zona.isNull() && !zona["manual"].as<bool>());
  // El manual de la web sí lo ofrece.
  const ApiResponse direct = m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/bomba","on":false})", at(10, 0), 6000);
  CHECK_EQ(direct.status, 409);
  CHECK(direct.body.find("Parar riego") != std::string::npos);
  const ApiResponse other_zone = m.api("POST", "/cp/api/manual", "",
      R"({"output":"riego1/zona2","on":true})", at(10, 0), 6000);
  CHECK_EQ(other_zone.status, 409);
  CHECK(other_zone.body.find("Parar riego") != std::string::npos);
  CHECK_EQ(m.api("POST", "/cp/api/manual/extend", "",
      R"({"key":"riego1/zona2","minutes":5})", at(10, 0), 6000).status, 409);
  m.tick(at(10, 0, 6), 6000);
  const JsonDocument after = state_of(m);
  JsonObjectConst bomba = output_in(after, "riego1/bomba");
  CHECK(!bomba.isNull() && !bomba["manual"].as<bool>());
}

TEST_CASE("una salida sin órdenes muestra lo que informó el equipo") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, 0);
  m.api("POST", "/cp/api/devices/confirm", "",
        R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/extractor","role":"extractor"}]})",
        at(10, 0), 0);
  SseEvent e;
  e.event = "state";
  e.data = R"({"id":"switch/Salida 1","state":"ON","value":true})";
  m.on_esphome_event("potencia1", e, at(10, 0), 500);
  const JsonDocument state = state_of(m);
  JsonObjectConst o = output_in(state, "potencia1/extractor");
  CHECK(!o.isNull() && o["observed"].is<bool>() && o["observed"].as<bool>());
}

TEST_CASE("un Shelly o Tasmota nuevo se lee en sólo lectura y muestra todos sus canales para el alta") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::SHELLY, "192.168.1.30", "shellyplus2pm-abc", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/add", "", R"({"driver":"tasmota","host":"192.168.1.40","id":"tasmota1"})",
                 at(10, 0), 0)
               .status,
           200);
  m.take_outbox();
  const auto answer = [&](uint32_t ms) {
    int polls = 0, others = 0;
    m.tick(at(10, 0), ms);
    for (const auto &r : m.take_outbox()) {
      // El Status 2 que pregunta el firmware es una lectura aparte del sondeo (PROBE); no es orden ni
      // latido, así que no cuenta como «otro». Cualquier otra cosa sí.
      if (r.purpose == HttpRequest::Purpose::PROBE && r.method == "GET" && r.path.find("Status%202") != std::string::npos)
        continue;
      if (r.purpose != HttpRequest::Purpose::POLL || r.method != "GET") {
        others++;
        continue;
      }
      polls++;
      if (r.host == "192.168.1.30") {
        m.on_response(r, 200,
                      R"({"sys":{"uptime":10},"switch:0":{"id":0,"output":false,"apower":0,"aenergy":{"total":1}},"switch:1":{"id":1,"output":true,"apower":20,"aenergy":{"total":2}}})",
                      at(10, 0), ms);
      } else if (r.path.find("Status%2010") != std::string::npos) {
        m.on_response(r, 200, R"({"StatusSNS":{"SHT3X":{"Temperature":24.0,"Humidity":60.0},"TempUnit":"C"}})", at(10, 0),
                      ms);
      } else {
        m.on_response(r, 200, R"({"StatusSTS":{"POWER1":"ON","POWER2":"OFF"}})", at(10, 0), ms);
      }
    }
    CHECK_EQ(others, 0);  // a un equipo nuevo nunca una orden ni un latido
    return polls;
  };
  CHECK(answer(1000) >= 3);  // Shelly.GetStatus + Status 10 y 11
  JsonDocument devices;
  deserializeJson(devices, m.api("GET", "/cp/api/devices", "", "", at(10, 0), 1000).body);
  std::set<std::string> seen;
  for (JsonObjectConst d : devices["devices"].as<JsonArrayConst>()) {
    for (JsonVariantConst e : d["seen"].as<JsonArrayConst>())
      seen.insert(d["id"].as<std::string>() + "|" + e.as<std::string>());
  }
  CHECK(seen.count("shellyplus2pm-abc|switch:1") == 1);  // el segundo canal se puede atar
  CHECK(seen.count("tasmota1|SHT3X.Temperature") == 1);
  CHECK_EQ(answer(30000), 0);  // un nuevo, como mucho cada 60 s
  CHECK(answer(61000) >= 1);
}

TEST_CASE("un ESPHome con api: se registra en el puerto de su web_server, no en el 6053 de la API") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const auto port_of = [&](const std::string &host) {
    for (const auto &d : m.registry().devices()) {
      if (d.host == host)
        return static_cast<int>(d.port);
    }
    return -1;
  };
  using S = Master::MdnsService;
  // Sin _http conocido: 80.
  m.on_mdns(S::ESPHOMELIB, "192.168.1.20", "cp-riego", 6053, false, 0);
  CHECK_EQ(port_of("192.168.1.20"), 80);
  // _http antes que _esphomelib: su puerto.
  m.on_mdns(S::HTTP, "192.168.1.21", "cp-clima", 8080, false, 0);
  CHECK_EQ(port_of("192.168.1.21"), -1);  // un _http sin TXT solo no da de alta nada
  m.on_mdns(S::ESPHOMELIB, "192.168.1.21", "cp-clima", 6053, false, 0);
  CHECK_EQ(port_of("192.168.1.21"), 8080);
  // _http después: corrige el puerto y vuelve a preguntar por cp_node ahí.
  m.on_mdns(S::ESPHOMELIB, "192.168.1.22", "cp-co2", 6053, false, 0);
  m.take_outbox();
  m.on_mdns(S::HTTP, "192.168.1.22", "cp-co2", 8080, false, 1000);
  CHECK_EQ(port_of("192.168.1.22"), 8080);
  int probes_8080 = 0;
  for (const auto &r : m.take_outbox())
    probes_8080 += r.purpose == HttpRequest::Purpose::PROBE && r.host == "192.168.1.22" && r.port == 8080;
  CHECK_EQ(probes_8080, 1);
  // ESPHome sin api: el _http con su TXT lo da de alta. Otro equipo cualquiera con _http, no.
  m.on_mdns(S::HTTP, "192.168.1.23", "cp-min", 80, true, 0);
  CHECK_EQ(port_of("192.168.1.23"), 80);
  m.on_mdns(S::HTTP, "192.168.1.30", "impresora", 631, false, 0);
  CHECK_EQ(port_of("192.168.1.30"), -1);
  CHECK_EQ(m.registry().devices().size(), 4U);
}

namespace {
struct CountingWifi : WifiSaver {
  int calls{0};
  void save_wifi(const std::string &, const std::string &) override { this->calls++; }
};
}  // namespace

TEST_CASE("guardar la red WiFi avisa que el master se reinicia en la red nueva") {
  Master m(nullptr, nullptr, nullptr);
  CountingWifi wifi;
  m.set_wifi_saver(&wifi);
  const ApiResponse r = m.api("POST", "/cp/api/wifi", "", R"({"ssid":"casa","password":"clave123"})", at(10, 0), 0);
  CHECK_EQ(r.status, 200);
  CHECK_EQ(wifi.calls, 1);
  CHECK(r.body.find("se reinicia en la red nueva") != std::string::npos);
}
