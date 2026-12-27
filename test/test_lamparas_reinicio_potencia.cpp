// La Potencia se reinicia con el master andando: Lámparas arranca OFF y el master la daba por prendida.
// Sala T81 (2026-12-06): de día, el dimmer quedó en «Preparando luces» y la sala a oscuras hasta reiniciar el master.
#include <ArduinoJson.h>
#include <map>
#include <string>
#include <vector>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {
struct Store : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

std::string dump(const JsonDocument &doc) {
  std::string s;
  serializeJson(doc, s);
  return s;
}
JsonDocument parse(const std::string &s) {
  JsonDocument d;
  CHECK(!deserializeJson(d, s));
  return d;
}

// Una sala con la Potencia (nodo Canopilot: recibe latido) y el reloj que avanza de a un segundo.
struct Sala {
  Store s;
  Master m{&s, nullptr, nullptr};
  uint32_t ms{1000};
  uint32_t conn{1};
  bool ack{true};      // contestar los latidos de la conexión actual
  int lamps_on{0};     // ON a Lámparas desde el último reset
  int lamps_off{0};    // OFF a Lámparas
  int salida_on{0};    // ON a una «Salida N»
  std::string telegram;  // lo que salió a Telegram
  int levels{0};       // ON con brillo a Luces
  std::string last_level;  // la última orden con brillo
  int levels_confirm{0};   // de esas, las que piden respuesta
  int answer{200};     // respuesta del equipo a las órdenes que la piden; 0 = no llega
  bool hold{false};    // retener las respuestas (en vuelo) hasta release()
  std::vector<HttpRequest> pending_hb;
  std::vector<HttpRequest> pending_cmd;
  std::vector<HttpRequest> held;

  ApiResponse api(const char *method, const char *path, const std::string &body = "") {
    return m.api(method, std::string("/cp/api/") + path, "", body, cptest::at(10, 0), ms);
  }
  void sse(const std::string &json, const WallTime &wall) {
    m.on_esphome_event("pot", SseEvent{"state", json, ""}, wall, ms, conn);
  }
  void lamps(bool on, const WallTime &wall, const char *name = "Lámparas") {
    sse(std::string("{\"id\":\"switch/") + name + "\",\"name\":\"" + name + "\",\"state\":\"" + (on ? "ON" : "OFF") +
            "\",\"value\":" + (on ? "true" : "false") + "}",
        wall);
  }
  void uptime(uint32_t s, const WallTime &wall) {
    sse("{\"id\":\"sensor/Prendido\",\"name\":\"Prendido\",\"state\":\"" + std::to_string(s) + " s\",\"value\":" +
            std::to_string(s) + "}",
        wall);
  }
  void escalonar(const WallTime &wall) {
    sse(R"({"id":"switch/Escalonar lámparas","name":"Escalonar lámparas","state":"ON","value":true,"entity_category":1})",
        wall);
    sse(R"({"id":"number/Espera entre lámparas","name":"Espera entre lámparas","state":"60","value":60,"entity_category":1})",
        wall);
  }
  void tick(const WallTime &wall) {
    m.tick(wall, ms += 1000);
    for (auto &r : m.take_outbox()) {
      if (r.purpose == HttpRequest::Purpose::HEARTBEAT) {
        pending_hb.push_back(r);
        continue;
      }
      if (r.purpose == HttpRequest::Purpose::TELEGRAM) {
        telegram += r.body;
        m.on_response(r, 200, R"({"ok":true})", wall, ms);
      }
      if (r.purpose != HttpRequest::Purpose::COMMAND) continue;
      if (wants_response(r)) (hold ? held : pending_cmd).push_back(r);
      if (r.path.find("mparas") != std::string::npos && r.path.find("turn_on") != std::string::npos) ++lamps_on;
      if (r.path.find("mparas") != std::string::npos && r.path.find("turn_off") != std::string::npos) ++lamps_off;
      if (r.path.find("Salida") != std::string::npos && r.path.find("turn_on") != std::string::npos) ++salida_on;
      if (r.path.find("Luces") != std::string::npos && r.path.find("brightness") != std::string::npos) {
        ++levels;
        if (r.command.confirm != 0) ++levels_confirm;
        last_level = r.path;
      }
    }
    if (answer != 0)
      for (auto &r : pending_cmd) m.on_response(r, answer, "", wall, ms);
    pending_cmd.clear();
    if (!ack) return;
    for (auto &hb : pending_hb) m.on_response(hb, 200, R"({"ok":true})", wall, ms);
    pending_hb.clear();
  }
  void release(int status, const WallTime &wall) {
    for (auto &r : held) m.on_response(r, status, "", wall, ms);
    held.clear();
  }
  void run(const WallTime &wall, int seconds) {
    for (int i = 0; i < seconds; ++i) tick(wall);
  }
};

// Clave elegida a mano, dimmer y sensor de luz (la sala de Agustín).
void equipar(Sala &x, bool dimmer = true, bool lux = true, const char *name = "Lámparas") {
  x.m.begin();
  x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
  std::string links = std::string(R"([{"entity":"switch/)") + name + R"(","key":"pot/lamparas"})";
  if (dimmer) links += R"(,{"entity":"light/Luces","key":"pot/luces","role":"luz"})";
  if (lux) links += R"(,{"entity":"sensor/Luz BH1750","key":"pot/bh1750_23/lux"})";
  links += "]";
  CHECK_EQ(x.api("POST", "devices/confirm", std::string(R"({"id":"pot","links":)") + links + "}").status, 200);
  if (dimmer) {
    auto phases = parse(x.api("GET", "phases").body);
    phases["phases"][0]["light_pct"] = 55;
    CHECK_EQ(x.api("POST", "phases", dump(phases)).status, 200);
  }
  auto room = parse(x.api("GET", "room").body);
  room["light_power_key"] = "pot/lamparas";
  CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
}

// De día con todo prendido: conexión 1, prendida hace una hora.
void dia_prendido(Sala &x, const WallTime &day) {
  x.escalonar(day);
  x.uptime(3600, day);
  x.lamps(true, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", day);
  x.run(day, 120);
  CHECK(!x.m.room().light_preparing());
  x.lamps_on = x.levels = 0;
}

// Conexión nueva: el relé y el dimmer arrancan apagados. up_s: el uptime que trae (chico = se reinició).
void reconecta(Sala &x, const WallTime &wall, uint32_t up_s, bool dimmer = true, const char *name = "Lámparas") {
  x.conn++;
  x.escalonar(wall);
  x.lamps(false, wall, name);
  if (dimmer) x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", wall);
  x.uptime(up_s, wall);
}

// Activar la regla de fábrica (viene pausada) sobre esta Potencia, como en Control → Reglas.
void activar_regla_fabrica(Sala &x, const char *salida = "pot/lamparas") {
  const auto bk = parse(x.api("GET", "backup").body);
  JsonDocument rules;
  rules.set(bk["config"]["rules"]);
  rules.remove("factory_defaults");
  bool found = false;
  for (JsonObject r : rules["rules"].as<JsonArray>()) {
    if (std::string(r["id"] | "") != "lamparas-antes-del-dia") continue;
    found = true;
    r["enabled"] = true;
    JsonArray acts = r["do"];
    for (JsonObject a : acts)
      if (!a["output"].isNull()) a["output"] = salida;
  }
  CHECK(found);
  CHECK_EQ(x.api("POST", "rules", dump(rules)).status, 200);
}

// La regla prende Lámparas antes del día y el reloj avanza de a un segundo (la regla y el horario lo miran
// correr). A las 06:10, de día y con la luz a su nivel, la Potencia se reinicia: un solo ON a Lámparas.
void regla_y_reinicio(Sala &x, const char *name, bool nivel) {
  const WallTime dawn = cptest::at(5, 50);
  x.uptime(3600, dawn);
  x.lamps(false, dawn, name);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", dawn);
  int s = 0;
  for (; s < 400; ++s) x.tick(cptest::at(5, 50, s));  // 05:50 → 05:56:40
  CHECK_EQ(x.lamps_on, 1);  // la regla, a las 05:55
  x.lamps(true, cptest::at(5, 50, s), name);
  for (; s < 900; ++s) x.tick(cptest::at(5, 50, s));  // → 06:05
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", cptest::at(5, 50, s));
  for (; s < 1200; ++s) x.tick(cptest::at(5, 50, s));  // → 06:10
  if (nivel) CHECK(x.levels >= 1);  // a las 06:00, el nivel de la fase
  x.lamps_on = x.levels = 0;
  reconecta(x, cptest::at(5, 50, s), 12, true, name);
  for (; s < 1320; ++s) x.tick(cptest::at(5, 50, s));  // → 06:12
  CHECK_EQ(x.lamps_on, 1);
}
}  // namespace

TEST_CASE("V34: la Potencia se reinicia de dia: un solo ON a Lamparas, despues del latido, y vuelve el nivel") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.ack = false;
  reconecta(x, day, 20);
  x.run(day, 20);
  // Antes del primer latido de este arranque el nodo no acepta un ON: no se gasta.
  CHECK_EQ(x.lamps_on, 0);
  CHECK(x.m.room().light_preparing());
  x.ack = true;
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
  // Escalonado (3 x 60 s): el grupo reporta OFF hasta que prende el cuarto canal. Mientras dura, no se repite.
  for (int i = 0; i < 25; ++i) {
    x.lamps(false, day);
    x.run(day, 10);
  }
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(true, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", day);
  x.run(day, 30);
  CHECK(!x.m.room().light_preparing());
  CHECK(x.levels >= 1);
  CHECK(x.last_level.find("brightness=140") != std::string::npos);  // el 55 % de la fase
  // Prendida: ya no se repite.
  x.lamps_on = 0;
  x.run(day, 600);
  CHECK_EQ(x.lamps_on, 0);
  // Otro reinicio: otro ON, uno solo.
  reconecta(x, day, 15);
  x.run(day, 120);
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(true, day);
  x.run(day, 30);
  // Un corte posterior en el equipo, sin reinicio, queda (mantenimiento); y un reinicio en mantenimiento tampoco prende.
  x.lamps_on = 0;
  x.lamps(false, day);
  x.run(day, 600);
  CHECK_EQ(x.lamps_on, 0);
  reconecta(x, day, 15);
  x.run(day, 600);
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("V34: el ON no llega: vuelve a salir hasta que el equipo contesta 200") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.answer = -1;  // la petición falla, aunque el stream siga
  reconecta(x, day, 20);
  x.run(day, 100);
  CHECK(x.lamps_on >= 2);
  CHECK(x.lamps_on <= 3);
  x.answer = 200;
  x.lamps_on = 0;
  x.run(day, 130);
  CHECK_EQ(x.lamps_on, 1);
  // Contestado: Lámparas sigue OFF (escalonado o un corte en el equipo) y no se repite.
  for (int i = 0; i < 60; ++i) {
    x.lamps(false, day);
    x.run(day, 10);
  }
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: el ON queda sin respuesta (cancelado o perdido): vuelve a salir al minuto") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.answer = 0;
  reconecta(x, day, 20);
  for (int i = 0; i < 60 && x.lamps_on == 0; ++i) x.tick(day);
  CHECK_EQ(x.lamps_on, 1);
  x.run(day, 55);
  CHECK_EQ(x.lamps_on, 1);
  x.answer = 200;
  x.run(day, 15);
  CHECK_EQ(x.lamps_on, 2);
  x.run(day, 600);
  CHECK_EQ(x.lamps_on, 2);
}

TEST_CASE("V34: el nivel tras el reinicio falla: vuelve a salir hasta que el dimmer contesta 200") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
  x.answer = -1;
  x.lamps(true, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", day);
  x.run(day, 10);
  CHECK_EQ(x.levels, 1);  // sin martillar
  x.run(day, 25);
  CHECK_EQ(x.levels, 2);
  x.answer = 200;
  x.run(day, 65);  // la espera se duplicó: 60 s
  CHECK_EQ(x.levels, 3);
  x.run(day, 300);
  CHECK_EQ(x.levels, 3);
  CHECK(x.last_level.find("brightness=140") != std::string::npos);
}

TEST_CASE("V34: el nivel tras el reinicio queda sin respuesta: vuelve a salir al minuto") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
  x.answer = 0;
  x.lamps(true, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", day);
  x.run(day, 50);
  CHECK_EQ(x.levels, 1);
  x.answer = 200;
  x.run(day, 15);
  CHECK_EQ(x.levels, 2);
  x.run(day, 300);
  CHECK_EQ(x.levels, 2);
}

TEST_CASE("V34: un corte en el equipo durante el escalonado del reinicio queda") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
  // Escalonado en curso; alguien apaga Lámparas en el equipo. El grupo sigue OFF todo el día.
  for (int i = 0; i < 120; ++i) {
    x.lamps(false, day);
    x.run(day, 10);
  }
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: sin latido no se gasta el ON; sale apenas llega, aunque tarde mas de 90 s") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.ack = false;
  reconecta(x, day, 20);
  x.run(day, 300);
  CHECK_EQ(x.lamps_on, 0);
  x.ack = true;
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("Lamparas: la Potencia se corta dos veces en menos de dos minutos y vuelven tambien tras el segundo corte") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 3);
  x.run(day, 55);
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(true, day);
  x.run(day, 5);
  x.lamps_on = 0;
  reconecta(x, day, 2);  // esperado ~63 s: dentro del margen de 120
  x.run(day, 55);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: el latido llega antes que el uptime: el ON sale con el latido siguiente") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.conn++;
  x.escalonar(day);
  x.lamps(false, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", day);
  x.run(day, 35);  // latido contestado en la conexión nueva, todavía sin «Prendido»
  x.uptime(55, day);
  x.run(day, 40);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: sin dimmer, reinicio de dia: un ON a Lamparas") {
  Sala x;
  equipar(x, false, false);
  const WallTime day = cptest::at(10, 0);
  x.escalonar(day);
  x.uptime(3600, day);
  x.lamps(true, day);
  x.run(day, 120);
  x.lamps_on = 0;
  reconecta(x, day, 20, false);
  x.run(day, 60);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: sin reinicio (WiFi caida y Lamparas apagada en el equipo) no se reenvia") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  // El uptime sigue de largo: el nodo no se reinició; el OFF es un corte local hecho mientras no se lo oía.
  reconecta(x, day, 3600 + 120 + 300);
  x.run(day, 600);
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("V34: de noche, una regla ON vieja no vuelve a energizar las lamparas tras un reinicio") {
  Sala x;
  equipar(x, false, false);  // sin dimmer: el relé es la luz
  CHECK_EQ(x.api("POST", "rules",
                 R"({"rules":[{"id":"lamparas-mediodia","when":{"kind":"time","at":"12:00"},"do":[{"kind":"switch","output":"pot/lamparas","on":true}]}]})")
               .status,
           200);
  const WallTime noon = cptest::at(11, 59);
  x.uptime(3600, noon);
  x.lamps(true, noon);
  x.run(noon, 10);
  x.run(cptest::at(12, 0, 30), 10);
  const WallTime night = cptest::at(2, 0, 0, 1);
  x.run(night, 30);
  x.lamps_on = 0;
  reconecta(x, night, 10, false);
  x.run(night, 600);
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("V34: reinicio de noche con dimmer y sensor: el anticipo vuelve a mandar Lamparas") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  // De noche la alimentación queda prendida (el dimmer baja a cero y el sensor vigila).
  const WallTime night = cptest::at(2, 0, 0, 1);
  x.run(night, 30);
  reconecta(x, night, 10);
  x.run(night, 300);
  CHECK_EQ(x.lamps_on, 0);  // de noche no se energiza
  x.run(cptest::at(5, 58, 0, 1), 30);
  CHECK_EQ(x.lamps_on, 1);  // el anticipo del escalonado (3 x 60 s)
}

TEST_CASE("V34: regla de fabrica Lamparas antes del dia con alimentacion automatica: reinicio de dia") {
  Sala x;
  x.m.begin();
  x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
  x.m.registry().find("pot")->fw_project = "canopilot.potencia";
  x.m.registry().saw_entity("pot", "switch/Lámparas");
  x.m.registry().saw_entity("pot", "light/Luces");
  CHECK_EQ(x.api("POST", "devices/confirm",
                 R"({"id":"pot","links":[{"entity":"switch/Lámparas","key":"pot/lamparas","role":""},{"entity":"light/Luces","key":"pot/luces","role":"luz"},{"entity":"sensor/Luz BH1750","key":"pot/bh1750_23/lux"}]})")
               .status,
           200);
  CHECK_EQ(x.m.room().config().light_power_key, std::string("pot/lamparas"));
  activar_regla_fabrica(x);
  CHECK(x.m.room().config().light_power_blocked);
  CHECK(x.m.room().config().light_power_key.empty());
  regla_y_reinicio(x, "Lámparas", false);
}

TEST_CASE("V34: clave elegida en una Potencia y la regla activa sobre otra: se repone la de la regla") {
  Sala x;
  equipar(x);
  x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.41", "pot2", true, 1000);
  CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot2","links":[{"entity":"switch/Lamparas","key":"pot2/lamparas"}]})")
               .status,
           200);
  activar_regla_fabrica(x, "pot2/lamparas");
  CHECK_EQ(x.m.room().config().light_power_key, std::string("pot/lamparas"));
  CHECK_EQ(x.m.room().config().light_lamps_key, std::string("pot2/lamparas"));
}

TEST_CASE("V34: alimentacion Ninguna con la regla de fabrica activa: reinicio de dia, un ON") {
  Sala x;
  equipar(x);
  auto room = parse(x.api("GET", "room").body);
  room["light_power_key"] = nullptr;
  room["light_power_auto"] = false;
  CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
  CHECK(x.m.room().config().light_power_key.empty());
  CHECK(x.m.room().config().light_lamps_key.empty());
  activar_regla_fabrica(x);
  CHECK_EQ(x.m.room().config().light_lamps_key, std::string("pot/lamparas"));
  regla_y_reinicio(x, "Lámparas", false);
}

// La sala de Agustín: clave elegida a mano y la regla de fábrica activa a la vez (estado guardado antes de que
// elegir la clave pausara la regla).
TEST_CASE("V34: clave elegida y regla de fabrica activa (la sala): reinicio de dia, ON y vuelve el nivel") {
  Sala x;
  equipar(x);
  activar_regla_fabrica(x);
  CHECK(x.m.room().config().light_power_blocked);
  CHECK_EQ(x.m.room().config().light_power_key, std::string("pot/lamparas"));
  regla_y_reinicio(x, "Lámparas", true);
  int s = 1320;
  x.lamps(true, cptest::at(5, 50, s));
  // El dimmer prende con el brillo que recordaba (no el de la fase): el master le vuelve a mandar el nivel.
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", cptest::at(5, 50, s));
  for (; s < 1350; ++s) x.tick(cptest::at(5, 50, s));
  CHECK(!x.m.room().light_preparing());
  CHECK(x.levels >= 1);
  CHECK(x.last_level.find("brightness=140") != std::string::npos);  // el 55 % de la fase, no el 255 que recordaba
}

// Sin clave elegida no hay mantenimiento que enclave un corte: el reinicio no debe reponer lo que alguien apagó antes.
TEST_CASE("V34: alimentacion Ninguna con la regla: un corte en el equipo y despues un reinicio de dia no vuelve a prender") {
  Sala x;
  equipar(x);
  auto room = parse(x.api("GET", "room").body);
  room["light_power_key"] = nullptr;
  room["light_power_auto"] = false;
  CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
  activar_regla_fabrica(x);
  CHECK(x.m.room().config().light_power_key.empty());
  regla_y_reinicio(x, "Lámparas", false);  // el reinicio de las 06:10, con Lámparas prendida: un ON
  int s = 1320;
  x.lamps(true, cptest::at(5, 50, s));
  for (; s < 1400; ++s) x.tick(cptest::at(5, 50, s));
  // 06:13: alguien corta Lámparas en el equipo para trabajar. Sin reinicio, queda.
  x.lamps_on = 0;
  x.lamps(false, cptest::at(5, 50, s));
  for (; s < 2000; ++s) x.tick(cptest::at(5, 50, s));
  CHECK_EQ(x.lamps_on, 0);
  CHECK(!x.m.room().light_maintenance());
  // 06:23: la Potencia se reinicia (OTA, la desenchufan, un bajón). No se repone.
  reconecta(x, cptest::at(5, 50, s), 12);
  for (; s < 2600; ++s) x.tick(cptest::at(5, 50, s));
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("V34: sin clave, Lamparas prende y la cortan en el equipo antes de la respuesta: el ON no se repite") {
  Sala x;
  equipar(x);
  auto room = parse(x.api("GET", "room").body);
  room["light_power_key"] = nullptr;
  room["light_power_auto"] = false;
  CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
  activar_regla_fabrica(x);
  regla_y_reinicio(x, "Lámparas", false);
  int s = 1320;
  x.lamps(true, cptest::at(5, 50, s));
  for (; s < 1400; ++s) x.tick(cptest::at(5, 50, s));
  // Otro reinicio; al ON no le llega respuesta y los dos cambios entran en el mismo segundo.
  x.lamps_on = 0;
  x.answer = 0;
  reconecta(x, cptest::at(5, 50, s), 12);
  for (; s < 1430; ++s) x.tick(cptest::at(5, 50, s));
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(true, cptest::at(5, 50, s));
  x.lamps(false, cptest::at(5, 50, s));
  for (; s < 2000; ++s) x.tick(cptest::at(5, 50, s));
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: reinicio durante el escalonado de la manana (Lamparas todavia sin verse ON): se repone") {
  Sala x;
  equipar(x);
  activar_regla_fabrica(x);
  const WallTime dawn = cptest::at(5, 50);
  x.escalonar(dawn);
  x.uptime(3600, dawn);
  x.lamps(false, dawn);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", dawn);
  int s = 0;
  for (; s < 400; ++s) x.tick(cptest::at(5, 50, s));  // → 05:56:40
  CHECK_EQ(x.lamps_on, 1);                             // la regla, a las 05:55; el escalonado sigue
  reconecta(x, cptest::at(5, 50, s), 12);
  for (; s < 720; ++s) x.tick(cptest::at(5, 50, s));  // → 06:02
  CHECK_EQ(x.lamps_on, 2);
}

TEST_CASE("V34: el ON sale 10 s despues del latido, no antes (el watchdog del nodo es de 5 s)") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.ack = false;
  reconecta(x, day, 20);
  x.run(day, 20);
  x.ack = true;
  x.run(day, 6);
  CHECK_EQ(x.lamps_on, 0);
  x.run(day, 10);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: un latido con hora estimada no habilita el ON: espera uno con hora real") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  WallTime est = cptest::at(10, 5);
  est.est = true;
  reconecta(x, est, 20);
  x.run(est, 120);
  CHECK_EQ(x.lamps_on, 0);
  const WallTime real = cptest::at(10, 7);
  x.run(real, 3);
  CHECK_EQ(x.lamps_on, 0);  // el nodo todavía no vio la hora real: descartaría el ON
  x.run(real, 45);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("V34: con el dimmer en error sostenido, el nivel se repite cada vez mas espaciado") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 45);
  CHECK_EQ(x.lamps_on, 1);
  x.answer = 404;
  x.lamps(true, day);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", day);
  x.levels = 0;
  x.run(day, 3600);
  CHECK(x.levels >= 8);
  CHECK(x.levels <= 12);  // 30 s, 60, 120... hasta 10 min (antes: 120 por hora)
}

TEST_CASE("V34: con el ON en error sostenido, se repite cada vez mas espaciado y para con el 200") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  x.answer = 401;
  reconecta(x, day, 20);
  x.run(day, 3600);
  CHECK(x.lamps_on >= 8);
  CHECK(x.lamps_on <= 12);
  x.answer = 200;
  x.lamps_on = 0;
  x.run(day, 610);
  CHECK_EQ(x.lamps_on, 1);
  x.run(day, 1200);
  CHECK_EQ(x.lamps_on, 1);
}

namespace {
// Un LEVEL anterior quedó con un DIM sin respuesta; de madrugada, un reinicio en el anticipo con un ON en vuelo cuyo 200
// llega después de ver Lámparas prendida. Devuelve los DIM con respuesta pedida que salen tras las 06:00 (dimmer en error).
int nivel_tras_on_en_vuelo(bool level_viejo) {
  Sala x;
  equipar(x, true, false);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  if (level_viejo) {
    reconecta(x, day, 20);
    x.run(day, 45);
    CHECK_EQ(x.lamps_on, 1);
    x.hold = true;
    x.lamps(true, day);
    x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", day);
    x.run(day, 3);
    CHECK_EQ(x.levels_confirm, 1);
  }
  const WallTime night = cptest::at(2, 0, 0, 1);
  x.run(night, 300);
  x.held.clear();
  x.lamps(false, night);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", night);
  x.run(night, 30);
  x.hold = true;
  x.run(cptest::at(5, 56, 0, 1), 30);
  x.run(cptest::at(5, 57, 10, 1), 10);
  x.lamps(true, cptest::at(5, 57, 20, 1));
  x.run(cptest::at(5, 57, 20, 1), 5);
  x.held.clear();
  reconecta(x, cptest::at(5, 57, 30, 1), 10);
  x.run(cptest::at(5, 57, 30, 1), 20);
  x.lamps(true, cptest::at(5, 57, 55, 1));
  x.run(cptest::at(5, 57, 55, 1), 2);
  x.release(200, cptest::at(5, 57, 57, 1));  // el 200 del ON, ya con Lámparas prendida
  x.hold = false;
  x.answer = -1;
  x.run(cptest::at(5, 57, 58, 1), 5);
  const int antes = x.levels_confirm;
  x.run(cptest::at(6, 0, 1, 1), 3);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":255})", cptest::at(6, 0, 4, 1));
  x.run(cptest::at(6, 0, 5, 1), 120);
  return x.levels_confirm - antes;
}
}  // namespace

TEST_CASE("V34: la respuesta de un ON en vuelo no da por puesto el nivel") {
  CHECK(nivel_tras_on_en_vuelo(false) >= 2);
  CHECK(nivel_tras_on_en_vuelo(true) >= 2);
}

// Sala T122 (20-12, 21:02): el master quedó trabado unos minutos. La Potencia, sin latido y de noche, cortó Lámparas
// sola; el master leyó ese OFF como un corte a mano y dejó la luz en mantenimiento.
namespace {
// El reloj avanza con los ticks: n segundos desde h:m:s0.
void correr(Sala &x, int h, int m, int s0, int n, int day = 0) {
  for (int i = 0; i < n; ++i) x.tick(cptest::at(h, m, s0 + i, day));
}
// La fase de fábrica da luz de 6 a 24. Con dimmer y sensor, de noche Lámparas sigue con energía y el dimmer en cero.
void prendido_hasta(Sala &x, int h, int m, int day) {
  equipar(x);
  dia_prendido(x, cptest::at(10, 0));
  if (h < 6) x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", cptest::at(h, m, 0, day));
  correr(x, h, m, 0, 300, day);
  x.lamps_on = x.levels = 0;
  CHECK(!x.m.room().light_maintenance());
}
}  // namespace

TEST_CASE("T122: el master se traba de noche y la Potencia corta sola: no es un corte a mano y al amanecer prende") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  // Trabado desde las 2:00: los eventos llegan con su hora real y el reloj del último tick.
  x.lamps(false, cptest::at(2, 6, 26, 1));
  CHECK(!x.m.room().light_maintenance());
  correr(x, 2, 0, 0, 510, 1);  // se pone al día
  x.lamps(false, cptest::at(2, 8, 38, 1));
  correr(x, 2, 8, 38, 600, 1);
  x.lamps(false, cptest::at(2, 19, 0, 1));  // el nodo lo repite, ya con latido
  CHECK(!x.m.room().light_maintenance());
  CHECK_EQ(x.lamps_on, 0);  // de noche no se energiza
  correr(x, 5, 50, 0, 600, 1);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("T122: WiFi caida 5 min de noche, la Potencia corta sola y vuelve sin reiniciarse: al amanecer prende") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  x.ack = false;
  correr(x, 2, 0, 0, 300, 1);
  x.pending_hb.clear();
  x.ack = true;
  reconecta(x, cptest::at(2, 5, 0, 1), 3600 + x.ms / 1000);
  correr(x, 2, 5, 0, 300, 1);
  CHECK(!x.m.room().light_maintenance());
  CHECK_EQ(x.lamps_on, 0);
  correr(x, 5, 50, 0, 600, 1);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("T122: el master se traba durante el apagado de las 24: el OFF del nodo no es un corte a mano") {
  Sala x;
  prendido_hasta(x, 23, 50, 0);
  x.lamps(false, cptest::at(0, 10, 0, 1));
  CHECK(!x.m.room().light_maintenance());
}

TEST_CASE("T122: de dia la Potencia conserva las luces sin master: un OFF tras el hueco si es un corte a mano") {
  Sala x;
  prendido_hasta(x, 10, 10, 0);
  x.lamps(false, cptest::at(10, 21));
  CHECK(x.m.room().light_maintenance());
  correr(x, 10, 15, 0, 900);
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("T122: de noche y con latidos al dia, un OFF en el equipo sigue siendo un corte a mano") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  x.lamps(false, cptest::at(2, 0, 0, 1));
  CHECK(x.m.room().light_maintenance());
}

TEST_CASE("T122: un hueco viejo ya no explica un OFF: es un corte a mano") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  x.ack = false;
  correr(x, 2, 0, 0, 300, 1);
  x.pending_hb.clear();
  x.ack = true;
  correr(x, 2, 5, 0, 300, 1);
  x.lamps(false, cptest::at(2, 10, 0, 1));
  CHECK(x.m.room().light_maintenance());
}

TEST_CASE("T122: antes de los 180 s sin latido la Potencia todavia no corta sola: un OFF es un corte a mano") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  x.ack = false;
  correr(x, 2, 0, 0, 140, 1);
  x.lamps(false, cptest::at(2, 2, 20, 1));
  CHECK(x.m.room().light_maintenance());
}

TEST_CASE("T122: Lamparas vista prendida despues del hueco: el OFF que sigue es un corte a mano") {
  Sala x;
  prendido_hasta(x, 1, 55, 1);
  x.ack = false;
  correr(x, 2, 0, 0, 300, 1);  // los latidos llegaban y se perdía la respuesta: la Potencia no cortó
  x.pending_hb.clear();
  x.ack = true;
  correr(x, 2, 5, 0, 60, 1);
  x.lamps(true, cptest::at(2, 6, 0, 1));
  x.lamps(false, cptest::at(2, 6, 20, 1));
  CHECK(x.m.room().light_maintenance());
}

// La Potencia escalona sus cuatro lámparas de a 60 s: informa ON recién a los 180 s y, mientras, repite el OFF.
void escalonado(Sala &x, const WallTime &wall) {
  for (int i = 0; i < 2; ++i) {
    x.run(wall, 65);
    x.lamps(false, wall);
    CHECK(!x.m.room().light_maintenance());
  }
  x.run(wall, 50);
  x.lamps(true, wall);
  CHECK(!x.m.room().light_maintenance());
  CHECK(x.lamps_on > 0);
}

TEST_CASE("Reanudar tras un corte a mano: el OFF que la Potencia repite mientras escalona no vuelve a cortar") {
  const auto day = cptest::at(10, 0);
  Sala x;
  equipar(x);
  dia_prendido(x, day);
  x.lamps(false, day);
  CHECK(x.m.room().light_maintenance());
  CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
  escalonado(x, day);
  x.run(day, 30);
  x.lamps(false, day);
  CHECK(x.m.room().light_maintenance());  // éste sí es otro corte a mano
}

TEST_CASE("Lamparas no prende tras el 200 del reinicio: avisa a los 10 min, no reenvia, y se resuelve al verla") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 35);
  CHECK_EQ(x.lamps_on, 1);
  const auto &avisos = x.m.room().alerts().active();
  for (int i = 0; i < 54; ++i) {
    x.lamps(false, day);
    x.run(day, 10);
  }
  CHECK_EQ(avisos.count("lamparas-no-prenden"), 0U);  // 9 min: el escalonado todavía puede estar en curso
  for (int i = 0; i < 12; ++i) {
    x.lamps(false, day);
    x.run(day, 10);
  }
  CHECK_EQ(avisos.count("lamparas-no-prenden"), 1U);
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(true, day);
  x.run(day, 10);
  CHECK_EQ(avisos.count("lamparas-no-prenden"), 0U);
}

TEST_CASE("Lamparas que prende tras el reinicio no deja aviso") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  reconecta(x, day, 20);
  x.run(day, 200);
  x.lamps(true, day);
  x.run(day, 900);
  CHECK_EQ(x.m.room().alerts().active().count("lamparas-no-prenden"), 0U);
}

TEST_CASE("Un corte de Lamparas en el equipo avisa que la luz queda en mantenimiento, y se resuelve al reanudar") {
  Sala x;
  equipar(x);
  const WallTime day = cptest::at(10, 0);
  dia_prendido(x, day);
  const auto &avisos = x.m.room().alerts().active();
  CHECK_EQ(avisos.count("luz-mantenimiento"), 0U);
  x.lamps(false, day);
  CHECK(x.m.room().light_maintenance());
  CHECK_EQ(avisos.count("luz-mantenimiento"), 1U);
  x.run(day, 30);
  CHECK_EQ(avisos.count("luz-mantenimiento"), 1U);
  CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
  x.run(day, 2);
  CHECK_EQ(avisos.count("luz-mantenimiento"), 0U);
}

// Hueco todo de día, sin reinicio, y Lámparas apagada a mano mientras tanto: la conexión nueva la encuentra OFF. Es un
// corte en el equipo, como si se lo hubiera visto en la misma conexión. Ante cualquier duda, sigue como sin esto.
namespace {
uint32_t prendida_s(const Sala &x) { return 3600 + x.ms / 1000; }

// 10:15, Lámparas vista ON y el nodo recién oído.
void oida_1015(Sala &x) {
  prendido_hasta(x, 10, 10, 0);
  x.uptime(prendida_s(x), cptest::at(10, 15));
}

// Sin eventos ni respuestas durante n segundos.
void sin_wifi(Sala &x, int h, int m, int s0, int n, int day = 0) {
  x.ack = false;
  correr(x, h, m, s0, n, day);
  x.pending_hb.clear();
  x.ack = true;
}

size_t avisos_corte(Sala &x) { return x.m.room().alerts().active().count("luz-mantenimiento"); }

// De 10:15 a 10:30 sin WiFi; vuelve con Lámparas OFF y el uptime dado.
void hueco_de_dia(Sala &x, uint32_t up_s, const char *name = "Lámparas") {
  sin_wifi(x, 10, 15, 0, 900);
  reconecta(x, cptest::at(10, 30), up_s, true, name);
}
}  // namespace

TEST_CASE("Hueco de dia: Lamparas apagada a mano sin WiFi queda en mantenimiento, avisa y Reanudar la prende") {
  for (const bool uptime_antes : {false, true}) {
    Sala x;
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 900);
    const WallTime vuelve = cptest::at(10, 30);
    if (uptime_antes) {
      x.conn++;
      x.uptime(prendida_s(x) - 55, vuelve);  // el volcado trae la última lectura, de hasta 60 s antes
      CHECK(!x.m.room().light_maintenance());
      x.escalonar(vuelve);
      x.lamps(false, vuelve);
      x.sse(R"({"id":"light/Luces","name":"Luces","state":"OFF"})", vuelve);
    } else {
      reconecta(x, vuelve, prendida_s(x) - 55);
    }
    CHECK(x.m.room().light_maintenance());
    CHECK_EQ(avisos_corte(x), 1U);
    CHECK(x.s.data["room"].find("\"light_maintenance\":true") != std::string::npos);
    correr(x, 10, 30, 0, 600);
    CHECK_EQ(x.lamps_on, 0);
    CHECK(!x.m.room().light_preparing());
    correr(x, 5, 50, 0, 900, 1);  // al otro día tampoco prende sola: espera «Reanudar»
    CHECK_EQ(x.lamps_on, 0);

    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
    correr(x, 10, 0, 0, 30, 1);
    CHECK_EQ(x.lamps_on, 1);
    CHECK_EQ(avisos_corte(x), 0U);
    x.lamps(true, cptest::at(10, 3, 0, 1));
    correr(x, 10, 3, 0, 30, 1);
    CHECK(!x.m.room().light_preparing());
    CHECK(x.levels >= 1);
  }
}

TEST_CASE("Hueco de dia: tambien en un corte de WiFi de segundos, si vuelve apagada") {
  Sala x;
  oida_1015(x);
  sin_wifi(x, 10, 15, 0, 20);
  reconecta(x, cptest::at(10, 15, 20), prendida_s(x));
  CHECK(x.m.room().light_maintenance());
  correr(x, 10, 15, 20, 300);
  CHECK_EQ(x.lamps_on, 0);
}

TEST_CASE("Hueco de dia: un corte de WiFi de segundos con las lamparas prendidas no hace nada") {
  Sala x;
  oida_1015(x);
  sin_wifi(x, 10, 15, 0, 20);
  const WallTime vuelve = cptest::at(10, 15, 20);
  x.conn++;
  x.escalonar(vuelve);
  x.lamps(true, vuelve);
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", vuelve);
  x.uptime(prendida_s(x), vuelve);
  correr(x, 10, 15, 20, 300);
  CHECK(!x.m.room().light_maintenance());
  CHECK_EQ(avisos_corte(x), 0U);
  CHECK_EQ(x.lamps_on, 0);
  CHECK_EQ(x.levels, 0);
}

TEST_CASE("Hueco con horas de noche: no es un corte a mano y prende") {
  {
    Sala x;  // toda la noche, de 23:50 a 6:10
    prendido_hasta(x, 23, 45, 0);
    x.uptime(prendida_s(x), cptest::at(23, 50));
    sin_wifi(x, 23, 50, 0, 600);
    sin_wifi(x, 0, 0, 0, 22200, 1);
    x.lamps_on = 0;
    reconecta(x, cptest::at(6, 10, 0, 1), prendida_s(x));
    correr(x, 6, 10, 0, 300, 1);
    CHECK(!x.m.room().light_maintenance());
    CHECK_EQ(x.lamps_on, 1);
  }
  {
    Sala x;  // sólo los últimos minutos, de 5:55 a 6:10
    prendido_hasta(x, 5, 50, 1);
    x.uptime(prendida_s(x), cptest::at(5, 55, 0, 1));
    sin_wifi(x, 5, 55, 0, 900, 1);
    x.lamps_on = 0;
    reconecta(x, cptest::at(6, 10, 0, 1), prendida_s(x));
    correr(x, 6, 10, 0, 300, 1);
    CHECK(!x.m.room().light_maintenance());
    CHECK_EQ(x.lamps_on, 1);
  }
  {
    Sala x;  // menos de 3 min sobre el amanecer: la Potencia no llega a cortar sola, pero tampoco es todo de día
    prendido_hasta(x, 5, 50, 1);
    correr(x, 5, 55, 0, 240, 1);
    x.uptime(prendida_s(x), cptest::at(5, 59, 0, 1));
    sin_wifi(x, 5, 59, 0, 100, 1);
    reconecta(x, cptest::at(6, 0, 40, 1), prendida_s(x));
    correr(x, 6, 0, 40, 60, 1);
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia con la Potencia reiniciada adentro: prende, y una segunda caida a medio escalonar no corta") {
  Sala x;
  oida_1015(x);
  hueco_de_dia(x, 300);
  CHECK(!x.m.room().light_maintenance());
  correr(x, 10, 30, 0, 60);
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(false, cptest::at(10, 31));  // escalona: todavía informa OFF
  x.uptime(360, cptest::at(10, 31));
  sin_wifi(x, 10, 31, 0, 40);
  reconecta(x, cptest::at(10, 31, 40), 400);
  CHECK(!x.m.room().light_maintenance());
  correr(x, 10, 31, 40, 100);
  x.lamps(true, cptest::at(10, 33, 20));
  correr(x, 10, 33, 20, 90);
  CHECK(!x.m.room().light_maintenance());
  CHECK(!x.m.room().light_preparing());
  CHECK(x.levels >= 1);
}

TEST_CASE("Hueco de dia: con el uptime en el margen no se sabe si reinicio y no es un corte a mano") {
  // Arrancó 30 s antes del hueco (130) o adentro (90, que el gateway todavía no distingue de una lectura vieja).
  for (const uint32_t up_s : {130U, 90U}) {
    Sala x;
    prendido_hasta(x, 10, 10, 0);
    reconecta(x, cptest::at(10, 15), 20);
    x.lamps(true, cptest::at(10, 15));
    x.uptime(30, cptest::at(10, 15, 10));
    sin_wifi(x, 10, 15, 10, 100);
    reconecta(x, cptest::at(10, 16, 50), up_s);
    correr(x, 10, 16, 50, 60);
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia: si el gateway vio el reinicio manda eso, aunque los ultimos eventos se leyeran tarde") {
  Sala x;
  oida_1015(x);
  correr(x, 10, 15, 0, 600);
  x.escalonar(cptest::at(10, 25));  // salieron antes del reinicio y recién ahora se leen
  sin_wifi(x, 10, 25, 0, 10);
  reconecta(x, cptest::at(10, 25, 10), 500);
  CHECK(!x.m.room().light_maintenance());
  correr(x, 10, 25, 10, 60);
  CHECK_EQ(x.lamps_on, 1);
}

TEST_CASE("Hueco de dia: una escalera a medio prender al cortarse la WiFi no es un corte a mano") {
  Sala x;
  oida_1015(x);
  x.lamps(false, cptest::at(10, 15));
  CHECK(x.m.room().light_maintenance());
  correr(x, 10, 15, 0, 10);
  CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
  correr(x, 10, 15, 10, 65);
  CHECK_EQ(x.lamps_on, 1);
  x.lamps(false, cptest::at(10, 16, 15));  // van dos de cuatro
  x.uptime(prendida_s(x), cptest::at(10, 16, 15));
  sin_wifi(x, 10, 16, 15, 20);
  reconecta(x, cptest::at(10, 16, 35), prendida_s(x));
  CHECK(!x.m.room().light_maintenance());
  correr(x, 10, 16, 35, 100);
  x.lamps(true, cptest::at(10, 18, 15));
  correr(x, 10, 18, 15, 30);
  CHECK(!x.m.room().light_maintenance());
  CHECK(!x.m.room().light_preparing());
}

TEST_CASE("Hueco de dia: un OFF que el master ya habia encolado no es un corte a mano") {
  {
    // Mantenimiento y «Reanudar» seguidos, y la WiFi se cae sin el eco del OFF.
    Sala x;
    oida_1015(x);
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":true})").status, 200);
    correr(x, 10, 15, 0, 2);
    CHECK_EQ(x.lamps_off, 1);
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
    correr(x, 10, 15, 2, 2);
    x.uptime(prendida_s(x), cptest::at(10, 15, 4));
    sin_wifi(x, 10, 15, 4, 60);
    reconecta(x, cptest::at(10, 16, 4), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
  {
    // Una regla la apaga a las 10:16 y la WiFi se cae antes del eco.
    Sala x;
    oida_1015(x);
    CHECK_EQ(x.api("POST", "rules",
                   R"({"rules":[{"id":"corte","when":{"kind":"time","at":"10:16"},"do":[{"kind":"switch","output":"pot/lamparas","on":false}]}]})")
                 .status, 200);
    correr(x, 10, 15, 0, 62);
    CHECK_EQ(x.lamps_off, 1);
    x.uptime(prendida_s(x), cptest::at(10, 16, 2));
    sin_wifi(x, 10, 16, 2, 60);
    reconecta(x, cptest::at(10, 17, 2), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia: un OFF perdido deja de contar cuando el nodo informa ON despues de Reanudar") {
  Sala x;
  oida_1015(x);
  CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":true})").status, 200);
  correr(x, 10, 15, 0, 2);
  CHECK_EQ(x.lamps_off, 1);  // no llega
  CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
  correr(x, 10, 15, 2, 60);
  x.lamps(true, cptest::at(10, 16, 2));
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", cptest::at(10, 16, 2));
  correr(x, 10, 16, 2, 58);
  x.uptime(prendida_s(x), cptest::at(10, 17));
  x.lamps_on = 0;
  sin_wifi(x, 10, 17, 0, 780);
  reconecta(x, cptest::at(10, 30), prendida_s(x));
  CHECK(x.m.room().light_maintenance());
  correr(x, 10, 30, 0, 300);
  CHECK_EQ(x.lamps_on, 0);
}

// Una «Salida N» común también la apaga el respaldo del nodo, por su perfil: el OFF no dice quién fue.
TEST_CASE("Hueco de dia: con una salida comun como alimentacion no es un corte a mano, y avisa si sigue apagada") {
  Sala x;
  equipar(x, true, true, "Salida 3");
  const WallTime day = cptest::at(10, 0);
  x.uptime(3600, day);
  x.lamps(true, day, "Salida 3");
  x.sse(R"({"id":"light/Luces","name":"Luces","state":"ON","brightness":140})", day);
  correr(x, 10, 0, 0, 900);
  CHECK(!x.m.room().light_preparing());
  x.lamps(true, cptest::at(10, 15), "Salida 3");
  x.uptime(prendida_s(x), cptest::at(10, 15));
  x.salida_on = 0;
  hueco_de_dia(x, prendida_s(x) + 900, "Salida 3");
  CHECK(!x.m.room().light_maintenance());
  for (int i = 0; i < 62; ++i) {
    x.lamps(false, cptest::at(10, 30, i * 10), "Salida 3");
    correr(x, 10, 30, i * 10, 10);
  }
  CHECK(!x.m.room().light_maintenance());
  CHECK_EQ(avisos_corte(x), 0U);
  CHECK_EQ(x.salida_on, 0);  // no sabe quién la apagó: no la prende sola
  CHECK_EQ(x.m.room().alerts().active().count("luz-apagada"), 1U);
  // En la misma conexión sigue siendo un corte.
  x.lamps(true, cptest::at(10, 41), "Salida 3");
  correr(x, 10, 41, 0, 30);
  x.lamps(false, cptest::at(10, 41, 30), "Salida 3");
  CHECK(x.m.room().light_maintenance());
}

TEST_CASE("Hueco de dia: se decide una vez por conexion y un ON en el medio lo descarta") {
  const auto off = [](Sala &x, const WallTime &wall) {
    x.conn++;
    x.escalonar(wall);
    x.lamps(false, wall);
  };
  {
    Sala x;  // prendida en el equipo antes de que llegue Prendido
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 900);
    off(x, cptest::at(10, 30));
    correr(x, 10, 30, 0, 10);
    x.lamps(true, cptest::at(10, 30, 10));
    x.uptime(prendida_s(x), cptest::at(10, 30, 10));
    correr(x, 10, 30, 10, 30);
    CHECK(!x.m.room().light_maintenance());
  }
  {
    // Arrancó 150 s antes del hueco. La primera lectura es de hace 60 s y cae en el margen; la siguiente ya no, pero
    // no reabre el caso.
    Sala x;
    prendido_hasta(x, 10, 10, 0);
    reconecta(x, cptest::at(10, 15), 20);
    x.lamps(true, cptest::at(10, 15));
    correr(x, 10, 15, 0, 130);
    x.uptime(150, cptest::at(10, 17, 10));
    sin_wifi(x, 10, 17, 10, 100);
    reconecta(x, cptest::at(10, 18, 50), 190);
    correr(x, 10, 18, 50, 20);
    x.uptime(270, cptest::at(10, 19, 10));
    CHECK(!x.m.room().light_maintenance());
  }
}

// La WiFi vuelve, se cae otra vez antes de decidir y vuelve: el hueco es el mismo, desde lo último que se oyó antes.
TEST_CASE("Hueco de dia: otra caida antes de decidir sigue el mismo hueco") {
  const auto vuelve_y_cae = [](Sala &x, bool off, bool prendido) {
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 900);
    const WallTime wall = cptest::at(10, 30);
    x.conn++;
    x.escalonar(wall);
    if (off) x.lamps(false, wall);
    if (prendido) x.uptime(prendida_s(x), wall);
    CHECK(!x.m.room().light_maintenance());
    sin_wifi(x, 10, 30, 0, 20);
  };
  const WallTime otra = cptest::at(10, 30, 20);
  for (const bool off : {false, true}) {
    for (const bool prendido : {false, true}) {
      if (off && prendido) continue;  // ése ya se decidió
      Sala x;
      vuelve_y_cae(x, off, prendido);
      x.conn++;
      x.escalonar(otra);
      CHECK(!x.m.room().light_maintenance());
      x.lamps(false, otra);
      CHECK(!x.m.room().light_maintenance());  // con lo de la conexión anterior no alcanza
      x.uptime(prendida_s(x), otra);
      CHECK(x.m.room().light_maintenance());
      CHECK_EQ(avisos_corte(x), 1U);
      correr(x, 10, 30, 20, 300);
      CHECK_EQ(x.lamps_on, 0);
    }
  }
  {
    Sala x;  // arrancó 10:20: adentro del hueco, aunque antes de la primera vuelta
    vuelve_y_cae(x, true, false);
    x.conn++;
    x.lamps(false, otra);
    x.uptime(620, otra);
    correr(x, 10, 30, 20, 60);
    CHECK(!x.m.room().light_maintenance());
  }
  {
    Sala x;  // la primera vuelta la vio prendida: el hueco es el segundo
    vuelve_y_cae(x, false, false);
    x.conn++;
    x.lamps(true, otra);
    x.uptime(prendida_s(x), otra);
    correr(x, 10, 30, 20, 40);
    sin_wifi(x, 10, 31, 0, 60);
    reconecta(x, cptest::at(10, 32), prendida_s(x));
    CHECK(x.m.room().light_maintenance());
  }
  {
    Sala x;  // vuelve pasado el tope de la primera conexión: ya no se sabe
    vuelve_y_cae(x, true, false);
    sin_wifi(x, 10, 30, 20, 100);
    reconecta(x, cptest::at(10, 32), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia: sin Prendido o con uno sin numero no se decide, y pasado el tope ya no cuenta") {
  for (const bool sin_numero : {false, true}) {
    Sala x;
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 900);
    const WallTime vuelve = cptest::at(10, 30);
    x.conn++;
    x.lamps(false, vuelve);
    if (sin_numero) x.sse(R"({"id":"sensor/Prendido","name":"Prendido","state":"NA","value":null})", vuelve);
    correr(x, 10, 30, 0, 120);
    CHECK(!x.m.room().light_maintenance());
    x.uptime(prendida_s(x), cptest::at(10, 32));
    correr(x, 10, 32, 0, 10);
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia: con un salto del reloj, hora estimada o sin hora en el medio no es un corte a mano") {
  {
    Sala x;  // el reloj saltó 5 min
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 900);
    reconecta(x, cptest::at(10, 35), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
  {
    Sala x;  // saltó y volvió
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 300);
    sin_wifi(x, 12, 0, 0, 1);
    sin_wifi(x, 10, 20, 1, 599);
    reconecta(x, cptest::at(10, 30), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
  for (const bool estimada : {false, true}) {
    Sala x;
    oida_1015(x);
    sin_wifi(x, 10, 15, 0, 300);
    x.ack = false;
    for (int i = 0; i < 60; ++i) {
      WallTime w = estimada ? cptest::at(10, 20, i) : cptest::no_time();
      w.est = estimada;
      x.tick(w);
    }
    sin_wifi(x, 10, 21, 0, 540);
    reconecta(x, cptest::at(10, 30), prendida_s(x));
    CHECK(!x.m.room().light_maintenance());
  }
}

TEST_CASE("Hueco de dia: con el horario cambiado en el medio la Potencia seguia el viejo y no es un corte a mano") {
  Sala x;
  oida_1015(x);
  sin_wifi(x, 10, 15, 0, 300);
  auto phases = parse(x.api("GET", "phases").body);
  phases["phases"][0]["light_minutes"] = 17 * 60;
  CHECK_EQ(x.api("POST", "phases", dump(phases)).status, 200);
  sin_wifi(x, 10, 20, 0, 600);
  reconecta(x, cptest::at(10, 30), prendida_s(x));
  CHECK(!x.m.room().light_maintenance());
}

TEST_CASE("Hueco de dia con el master reiniciado: no sabe como estaba y prende") {
  Sala x;
  oida_1015(x);
  Sala y;
  y.s.data = x.s.data;
  y.m.begin();
  reconecta(y, cptest::at(10, 30), 90000);
  correr(y, 10, 30, 0, 300);
  CHECK(!y.m.room().light_maintenance());
  CHECK_EQ(y.lamps_on, 1);
}

// En horario de luz y sin que nadie lo haya pedido, la alimentación apagada avisa a los 10 min. Sólo avisa.
namespace {
size_t avisos_luz(Sala &x) { return x.m.room().alerts().active().count("luz-apagada"); }

// n segundos con el nodo informando Lámparas OFF cada 10 s.
void apagada(Sala &x, int h, int m, int s0, int n, int day = 0) {
  for (int i = 0; i < n; i += 10) {
    x.lamps(false, cptest::at(h, m, s0 + i, day));
    correr(x, h, m, s0 + i, std::min(10, n - i), day);
  }
}
// Sala sin nada que explique el OFF: el nodo lo informa desde la primera conexión.
void apagada_desde_1000(Sala &x, bool dimmer) {
  equipar(x, dimmer, dimmer);
  x.escalonar(cptest::at(10, 0));
  x.uptime(3600, cptest::at(10, 0));
  apagada(x, 10, 0, 0, 590);
  CHECK_EQ(avisos_luz(x), 0U);
}
}  // namespace

TEST_CASE("Luz apagada: en Preparando luces o sin dimmer avisa a los 10 min, una vez, y se resuelve al prender") {
  for (const bool dimmer : {true, false}) {
    Sala x;
    apagada_desde_1000(x, dimmer);
    CHECK_EQ(x.m.room().light_preparing(), dimmer);
    const int pedidos = x.lamps_on;
    apagada(x, 10, 9, 50, 30);
    CHECK_EQ(avisos_luz(x), 1U);
    if (avisos_luz(x) == 0U) continue;
    CHECK_EQ(x.m.room().alerts().active().at("luz-apagada").text,
             std::string("Lámparas lleva más de 10 min sin prender en horario de luz"));
    apagada(x, 10, 10, 20, 600);
    CHECK_EQ(avisos_luz(x), 1U);
    CHECK_EQ(x.lamps_on, pedidos);  // no reenvía nada
    CHECK(!x.m.room().light_maintenance());
    x.lamps(true, cptest::at(10, 20, 20));
    correr(x, 10, 20, 20, 5);
    CHECK_EQ(avisos_luz(x), 0U);
  }
}

TEST_CASE("Luz apagada: tras un hueco que no se pudo decidir, avisa") {
  Sala x;
  oida_1015(x);
  sin_wifi(x, 10, 15, 0, 900);
  x.conn++;
  apagada(x, 10, 30, 0, 590);
  CHECK_EQ(avisos_luz(x), 0U);
  CHECK(!x.m.room().light_maintenance());
  apagada(x, 10, 39, 50, 30);
  CHECK_EQ(avisos_luz(x), 1U);
}

TEST_CASE("Luz apagada: el anticipo no cuenta, los 10 min van desde el amanecer y de noche no hay aviso") {
  Sala x;
  equipar(x);
  x.escalonar(cptest::at(5, 40));
  x.uptime(3600, cptest::at(5, 40));
  apagada(x, 5, 40, 0, 1200 + 590);
  CHECK(x.m.room().light_preparing());
  CHECK_EQ(avisos_luz(x), 0U);
  apagada(x, 6, 9, 50, 30);
  CHECK_EQ(avisos_luz(x), 1U);
  apagada(x, 0, 0, 0, 5, 1);
  CHECK_EQ(avisos_luz(x), 0U);
  apagada(x, 0, 0, 5, 900, 1);
  CHECK_EQ(avisos_luz(x), 0U);
}

TEST_CASE("Luz apagada: despues de un reinicio avisa sólo lamparas-no-prenden") {
  Sala x;
  equipar(x);
  dia_prendido(x, cptest::at(10, 0));
  reconecta(x, cptest::at(10, 2), 20);
  for (int m = 2; m < 40; ++m) {
    apagada(x, 10, m, 0, 60);
    CHECK_EQ(avisos_luz(x), 0U);
  }
  CHECK_EQ(x.m.room().alerts().active().count("lamparas-no-prenden"), 1U);
}

TEST_CASE("Luz apagada: si el nodo reiniciado no contesta la orden, lamparas-no-prenden no sale y avisa ésta") {
  Sala x;
  equipar(x);
  dia_prendido(x, cptest::at(10, 0));
  x.answer = 500;
  reconecta(x, cptest::at(10, 2), 20);
  apagada(x, 10, 2, 0, 620);
  CHECK_EQ(x.m.room().alerts().active().count("lamparas-no-prenden"), 0U);
  CHECK_EQ(avisos_luz(x), 1U);
}

TEST_CASE("Luz apagada: en mantenimiento, por una regla o a mano no avisa; los 10 min cuentan desde que la sueltan") {
  {
    Sala x;
    equipar(x);
    dia_prendido(x, cptest::at(10, 0));
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":true})").status, 200);
    apagada(x, 10, 2, 0, 1500);
    CHECK_EQ(avisos_luz(x), 0U);
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
    apagada(x, 10, 27, 0, 590);
    CHECK_EQ(avisos_luz(x), 0U);
    apagada(x, 10, 36, 50, 30);
    CHECK_EQ(avisos_luz(x), 1U);
  }
  {
    Sala x;
    equipar(x);
    dia_prendido(x, cptest::at(10, 0));
    CHECK_EQ(x.api("POST", "rules",
                   R"({"rules":[{"id":"corte","when":{"kind":"time","at":"10:16"},"do":[{"kind":"switch","output":"pot/lamparas","on":false}]}]})")
                 .status, 200);
    correr(x, 10, 15, 0, 62);
    CHECK_EQ(x.lamps_off, 1);
    apagada(x, 10, 16, 2, 1500);
    CHECK(!x.m.room().light_maintenance());
    CHECK_EQ(avisos_luz(x), 0U);
  }
  {
    Sala x;
    equipar(x);
    dia_prendido(x, cptest::at(10, 0));
    x.m.room().manual("pot/lamparas", false, x.ms);
    apagada(x, 10, 2, 0, 1500);
    CHECK_EQ(avisos_luz(x), 0U);
  }
  {
    Sala x;  // 8 min apagada, mantenimiento y «Reanudar»: los 10 min empiezan de nuevo
    equipar(x);
    x.escalonar(cptest::at(10, 0));
    apagada(x, 10, 0, 0, 480);
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":true})").status, 200);
    apagada(x, 10, 8, 0, 60);
    CHECK_EQ(x.api("POST", "light/maintenance", R"({"on":false})").status, 200);
    apagada(x, 10, 9, 0, 580);
    CHECK_EQ(avisos_luz(x), 0U);
    apagada(x, 10, 18, 40, 40);
    CHECK_EQ(avisos_luz(x), 1U);
  }
}

TEST_CASE("Luz apagada: por un atajo, sin hora o con la luz por sensor no avisa") {
  {
    Sala x;  // una salida con Función Luz alimenta las lámparas, y un atajo la apaga 30 min
    x.m.begin();
    x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
    CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"switch/Salida 3","key":"pot/s3","role":"luz"}]})").status, 200);
    auto room = parse(x.api("GET", "room").body);
    room["light_power_key"] = "pot/s3";
    CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
    CHECK_EQ(x.api("POST", "shortcuts", R"({"shortcuts":[{"id":"a","name":"A","minutes":30,"actions":[{"target":"luz","do":"off"}]}]})").status, 200);
    CHECK_EQ(x.api("POST", "shortcut", R"({"id":"a"})").status, 200);
    for (int i = 0; i < 150; ++i) {
      x.lamps(false, cptest::at(10, 0, i * 10), "Salida 3");
      correr(x, 10, 0, i * 10, 10);
    }
    CHECK(x.m.room().output_paused("pot/s3"));
    CHECK_EQ(avisos_luz(x), 0U);
  }
  {
    Sala x;  // sin hora termina la franja, pero no prende nada
    equipar(x);
    dia_prendido(x, cptest::at(10, 0));
    correr(x, 10, 2, 0, 5);
    for (int i = 0; i < 150; ++i) {
      x.lamps(false, cptest::no_time());
      x.run(cptest::no_time(), 10);
    }
    CHECK(x.m.room().light().state() == LightState::ON);
    CHECK_EQ(avisos_luz(x), 0U);
  }
  {
    Sala x;
    x.m.begin();
    x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
    CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"switch/Lámparas","key":"pot/lamparas"},{"entity":"sensor/Luz BH1750","key":"pot/bh1750_23/lux","role":"luz_sensor"}]})").status, 200);
    auto room = parse(x.api("GET", "room").body);
    room["light_mode"] = "sensor";
    room["light_power_key"] = "pot/lamparas";
    CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
    for (int i = 0; i < 150; ++i) {
      const WallTime wall = cptest::at(10, 0, i * 10);
      x.sse(R"({"id":"sensor/Luz BH1750","name":"Luz BH1750","state":"30000 lx","value":30000})", wall);
      x.lamps(false, wall);
      correr(x, 10, 0, i * 10, 10);
    }
    CHECK(x.m.room().light().state() == LightState::ON);
    CHECK_EQ(avisos_luz(x), 0U);
  }
}

// n segundos con Lámparas y Salida 3 apagadas.
namespace {
void apagadas(Sala &x, int m, int s0, int n) {
  for (int i = 0; i < n; i += 10) {
    x.lamps(false, cptest::at(10, m, s0 + i));
    x.lamps(false, cptest::at(10, m, s0 + i), "Salida 3");
    correr(x, 10, m, s0 + i, std::min(10, n - i));
  }
}
std::string texto_luz(Sala &x) {
  const auto it = x.m.room().alerts().active().find("luz-apagada");
  return it == x.m.room().alerts().active().end() ? "" : it->second.text;
}
}  // namespace

TEST_CASE("Luz apagada: al cambiar la salida de alimentación los 10 min empiezan de nuevo") {
  for (const bool misma_clave : {false, true}) {
    for (const int antes_s : {480, 720}) {  // sin aviso todavía, y con el de Lámparas activo
      Sala x;
      x.m.begin();
      x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
      CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"switch/Lámparas","key":"pot/lamparas"},{"entity":"switch/Salida 3","key":"pot/s3"}]})").status, 200);
      auto room = parse(x.api("GET", "room").body);
      room["light_power_key"] = "pot/lamparas";
      CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
      x.escalonar(cptest::at(10, 0));
      apagadas(x, 0, 0, antes_s);
      CHECK_EQ(avisos_luz(x), antes_s > 600 ? 1U : 0U);
      if (misma_clave) {  // la misma clave, ahora en otra salida del equipo
        CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"switch/Salida 3","key":"pot/lamparas"}]})").status, 200);
      } else {
        room = parse(x.api("GET", "room").body);
        room["light_power_key"] = "pot/s3";
        CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
      }
      apagadas(x, 0, antes_s, 590);
      CHECK_EQ(avisos_luz(x), 0U);
      apagadas(x, 0, antes_s + 590, 40);
      CHECK_EQ(avisos_luz(x), 1U);
      CHECK(texto_luz(x).find("Salida 3") != std::string::npos);
    }
  }
}

TEST_CASE("Luz apagada: cambiar a una salida ya prendida cierra el aviso sin decir que la otra prendió") {
  for (const bool cambia : {false, true}) {
    Sala x;
    x.m.begin();
    x.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, 1000);
    CHECK_EQ(x.api("POST", "settings", R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})").status, 200);
    CHECK_EQ(x.api("POST", "devices/confirm", R"({"id":"pot","links":[{"entity":"switch/Lámparas","key":"pot/lamparas"},{"entity":"switch/Salida 3","key":"pot/s3"}]})").status, 200);
    auto room = parse(x.api("GET", "room").body);
    room["light_power_key"] = "pot/lamparas";
    CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
    x.escalonar(cptest::at(10, 0));
    for (int i = 0; i < 720; i += 10) {
      x.lamps(false, cptest::at(10, 0, i));
      x.lamps(true, cptest::at(10, 0, i), "Salida 3");
      correr(x, 10, 0, i, 10);
    }
    CHECK_EQ(avisos_luz(x), 1U);
    CHECK(x.telegram.find("Lámparas lleva más de 10 min sin prender") != std::string::npos);
    if (cambia) {
      room = parse(x.api("GET", "room").body);
      room["light_power_key"] = "pot/s3";
      CHECK_EQ(x.api("POST", "room", dump(room)).status, 200);
    } else {
      x.lamps(true, cptest::at(10, 12));
    }
    correr(x, 10, 12, 0, 30);
    CHECK_EQ(avisos_luz(x), 0U);
    CHECK_EQ(x.telegram.find("Lámparas prendió") == std::string::npos, cambia);
  }
}

// Apagada a mano en un corte de día. La WiFi vuelve con el OFF y sin «Prendido», se cae más de 90 s y vuelve con los dos:
// ya no se sabe quién la apagó.
TEST_CASE("Luz apagada: a mano en un corte de dia, con otra caida larga antes de decidir, no sale un ON y avisa") {
  for (const int primera_s : {20, 80, 120}) {
    for (const int caida_s : {100, 400}) {
      Sala x;
      oida_1015(x);
      x.lamps_on = 0;
      sin_wifi(x, 10, 15, 0, 900);
      x.conn++;
      x.escalonar(cptest::at(10, 30));
      apagada(x, 10, 30, 0, primera_s);
      sin_wifi(x, 10, 30, primera_s, caida_s);
      const int vuelve_s = primera_s + caida_s;
      reconecta(x, cptest::at(10, 30, vuelve_s), prendida_s(x));
      apagada(x, 10, 30, vuelve_s, 580);
      CHECK_EQ(x.lamps_on, 0);
      apagada(x, 10, 30, vuelve_s + 580, 40);
      CHECK_EQ(avisos_luz(x), 1U);
      apagada(x, 10, 30, vuelve_s + 620, 1800);
      CHECK_EQ(x.lamps_on, 0);
      CHECK_EQ(avisos_luz(x), 1U);
      CHECK_EQ(avisos_corte(x), 0U);
      CHECK(!x.m.room().light_maintenance());
    }
  }
}

TEST_CASE("Luz apagada: con el nodo sin señal no avisa, tampoco con el plazo de sin señal en una hora") {
  for (const uint32_t plazo_min : {1U, 5U, 60U}) {
    Sala x;
    equipar(x);
    x.m.room().set_alert_timing(3600000U, plazo_min * 60000U, 600000U, 180000U);
    x.escalonar(cptest::at(10, 0));
    apagada(x, 10, 0, 0, 300);
    for (int m = 5; m < 50; ++m) {
      sin_wifi(x, 10, m, 0, 60);
      CHECK_EQ(avisos_luz(x), 0U);
    }
    CHECK_EQ(x.m.room().alerts().active().count("sin-senal:pot"), plazo_min == 60U ? 0U : 1U);
  }
  Sala x;  // se calla a los 8 min 40 s, con «sin señal» en 1 min: al cumplirse los 10 ya no se sabe
  equipar(x);
  x.m.room().set_alert_timing(3600000U, 60000U, 600000U, 180000U);
  x.escalonar(cptest::at(10, 0));
  apagada(x, 10, 0, 0, 520);
  for (int s = 520; s < 900; s += 20) {
    sin_wifi(x, 10, 0, s, 20);
    CHECK_EQ(avisos_luz(x), 0U);
  }
}
