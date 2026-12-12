// Actualizar el firmware de un nodo desde Equipos: el firmware de fábrica trae una entidad update «Firmware» (web_server
// de ESPHome 2026.8.2: value = versión del sitio, state, y en el volcado current_version). El master la lee, la muestra
// en /devices, manda POST /update/Firmware/install y, mientras el nodo se reinicia (hasta 5 min), calla su «sin señal» y
// el «sin lectura» de sus sensores, nada más. Si el nodo vuelve a UPDATE AVAILABLE sin reconectarse, la instalación falló.
#include <ArduinoJson.h>
#include <map>
#include <string>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "proto_esphome.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

// Volcado inicial (DETAIL_ALL) y evento de estado de la entidad, como los arma web_server.
std::string volcado(const char *state, const char *latest, const char *current) {
  return std::string(R"({"id":"update/Firmware","name":"Firmware","state":")") + state + R"(","value":")" + latest +
         R"(","current_version":")" + current + R"(","title":"Canopilot","summary":"","release_url":"","entity_category":1})";
}
std::string estado(const char *state, const char *latest) {
  return std::string(R"({"id":"update/Firmware","state":")") + state + R"(","value":")" + latest + R"("})";
}

struct Nodo {
  MemStore store;
  Master m{&store, nullptr, nullptr};
  int64_t second{10 * 3600};
  uint32_t ms{1000};

  explicit Nodo(bool cp_node = false, const std::string &links = "[]") {
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.20", "cp-potencia", cp_node, ms);
    CHECK_EQ(post("devices/confirm", R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":)" + links + "}")
                 .status,
             200);
    m.take_outbox();
  }
  WallTime wall() const { return cptest::at_second(second); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall(), ms); }
  // conexion: el stream SSE por el que llega (0 = sin contar; otro número = stream nuevo, como tras un reinicio).
  void evento(const std::string &data, uint32_t conexion = 0) {
    m.on_esphome_event("potencia1", SseEvent{"state", data, ""}, wall(), ms, conexion);
    m.tick(wall(), ms);
  }
  // Pasa el tiempo de a 10 s, sin noticias del nodo.
  void pasar(uint32_t s) {
    for (uint32_t i = 0; i < s; i += 10) {
      second += 10;
      ms += 10000U;
      m.tick(wall(), ms);
    }
  }
  JsonObject equipo(JsonDocument &doc) {
    CHECK(!deserializeJson(doc, get("devices").body));
    for (JsonObject d : doc["devices"].as<JsonArray>())
      if (d["id"] == "potencia1") return d;
    return JsonObject();
  }
  // Hay un aviso activo cuya clave empieza con prefijo.
  bool aviso(const std::string &prefijo) {
    JsonDocument d;
    const ApiResponse r = m.api("GET", "/cp/api/alerts", "history=0", "", wall(), ms);
    CHECK_EQ(r.status, 200);
    CHECK(!deserializeJson(d, r.body));
    for (JsonObject x : d["active"].as<JsonArray>())
      if (std::string(x["key"] | "").compare(0, prefijo.size(), prefijo) == 0) return true;
    return false;
  }
  bool sin_senal() { return aviso("sin-senal:potencia1"); }
  std::vector<std::string> ordenes() {
    std::vector<std::string> sent;
    for (const auto &r : m.take_outbox())
      if (r.purpose == HttpRequest::Purpose::COMMAND) sent.push_back(r.device + " " + r.method + " " + r.path);
    return sent;
  }
};
}  // namespace

TEST_CASE("firmware: la entidad update se lee (versión del sitio e instalada), sale en /devices y no entra al inventario") {
  const EsphomeState st = parse_esphome_state(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK(st.ok);
  CHECK_EQ(st.domain, std::string("update"));
  CHECK_EQ(st.name, std::string("Firmware"));
  CHECK_EQ(st.state, std::string("UPDATE AVAILABLE"));
  CHECK_EQ(st.value_text, std::string("0.11.0"));
  CHECK_EQ(st.current_version, std::string("0.10.0"));

  Nodo n;
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"].isNull());  // sin la entidad: la web sigue con su aviso de siempre
  }
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK(d["update"]["available"] == "0.11.0");
  CHECK(d["update"]["current"] == "0.10.0");
  CHECK(d["update"]["installing"].isNull());
  const Device *dev = n.m.registry().find("potencia1");
  CHECK(dev != nullptr);
  if (dev != nullptr)
    for (const auto &e : dev->seen_entities) CHECK(e != "update/Firmware");
  // Al día: no ofrece nada.
  n.evento(estado("NO UPDATE", "0.11.0"));
  JsonDocument doc2;
  CHECK(n.equipo(doc2)["update"]["available"].isNull());
}

TEST_CASE("firmware: Actualizar manda el install al nodo una vez; sin versión nueva, sin la entidad, callado, nuevo o inexistente no") {
  Nodo n;
  n.evento(R"({"id":"sensor/Prendido","value":100,"state":"100 s"})");
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 409);  // sin la entidad
  n.evento(volcado("NO UPDATE", "0.10.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 409);  // al día
  n.evento(estado("UPDATE AVAILABLE", "0.11.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"fantasma"})").status, 404);
  CHECK(n.ordenes().empty());
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  const auto sent = n.ordenes();
  CHECK_EQ(sent.size(), 1U);
  if (sent.size() == 1) CHECK_EQ(sent[0], std::string("potencia1 POST /update/Firmware/install"));
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK(d["update"]["installing"] == "0.11.0");
  CHECK(d["update"]["available"].isNull());
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 409);  // ya se está actualizando
  CHECK(n.ordenes().empty());

  // Un nodo que no responde no recibe la orden: no se podría saber si la tomó.
  Nodo callado;
  callado.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  callado.pasar(600);
  CHECK_EQ(callado.post("devices/update", R"({"id":"potencia1"})").status, 409);
  CHECK(callado.ordenes().empty());

  // Uno sin confirmar tampoco.
  Nodo nuevo;
  nuevo.m.on_discovered(DriverKind::ESPHOME, "192.0.2.21", "cp-riego", false, nuevo.ms);
  nuevo.m.on_esphome_event("cp-riego", SseEvent{"state", volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), ""},
                           nuevo.wall(), nuevo.ms);
  CHECK_EQ(nuevo.post("devices/update", R"({"id":"cp-riego"})").status, 409);
  CHECK(nuevo.ordenes().empty());
}

TEST_CASE("firmware: mientras se actualiza, el nodo callado no avisa ni figura en pausa; vuelve con la versión nueva y los avisos vuelven") {
  Nodo n;
  CHECK_EQ(n.post("settings", R"({"device_silent_min":1})").status, 200);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), 1);
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.evento(estado("INSTALLING", "0.11.0"), 1);
  n.pasar(180);  // reiniciándose, 3 min sin señal: con device_silent_min 1 ya habría avisado
  CHECK(!n.sin_senal());
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["installing"] == "0.11.0");
    CHECK(!d["watch_paused"].as<bool>());  // no es la pausa de Equipos
  }
  // Vuelve por un stream nuevo: el volcado trae la instalada vacía hasta que consulta el sitio; después «NO UPDATE» con la
  // versión nueva. Lo que borra el stream nuevo no es la versión pedida.
  n.evento(volcado("UNKNOWN", "", ""), 2);
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["installing"] == "0.11.0");
  }
  n.evento(estado("NO UPDATE", "0.11.0"), 2);
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["installing"].isNull());
    CHECK(d["update"]["available"].isNull());
    CHECK(d["update"]["current"] == "0.11.0");
  }
  n.pasar(120);  // terminada la actualización, el silencio avisa como siempre
  CHECK(n.sin_senal());
}

TEST_CASE("firmware: si el nodo no vuelve en 5 min, avisa como siempre y vuelve a ofrecer la actualización") {
  Nodo n;
  CHECK_EQ(n.post("settings", R"({"device_silent_min":1})").status, 200);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.pasar(280);
  CHECK(!n.sin_senal());
  n.pasar(40);
  CHECK(n.sin_senal());
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK(d["update"]["installing"].isNull());
  CHECK(d["update"]["available"] == "0.11.0");
}

TEST_CASE("firmware: el latido del stream nuevo con la versión pedida también cierra la actualización; uno del viejo no") {
  Nodo n(true);
  CHECK_EQ(n.post("settings", R"({"device_silent_min":1})").status, 200);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), 1);
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  const auto latido = [&n] {
    HttpRequest hb;
    for (const auto &r : n.m.take_outbox())
      if (r.purpose == HttpRequest::Purpose::HEARTBEAT) hb = r;
    return hb;
  };
  n.pasar(20);
  const HttpRequest viejo = latido();
  CHECK_EQ(viejo.device, std::string("potencia1"));
  // Ya reiniciado, el nodo contesta un latido del stream viejo antes de que vuelva el stream: sigue la espera (si no,
  // calla 1 min y avisa sin señal aunque ya esté de vuelta).
  n.pasar(60);
  n.m.on_response(viejo, 200, R"({"ok":true,"fw":{"project":"canopilot.potencia","version":"0.11.0"}})", n.wall(), n.ms);
  n.pasar(10);
  CHECK(!n.sin_senal());
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["installing"] == "0.11.0");
  }
  n.evento(volcado("UNKNOWN", "", ""), 2);
  n.pasar(30);
  const HttpRequest nuevo = latido();
  CHECK_EQ(nuevo.device, std::string("potencia1"));
  CHECK(nuevo.tag == 2);
  n.m.on_response(nuevo, 200, R"({"ok":true,"fw":{"project":"canopilot.potencia","version":"0.10.0"}})", n.wall(), n.ms);
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["installing"] == "0.11.0");  // todavía la vieja
  }
  n.m.on_response(nuevo, 200, R"({"ok":true,"fw":{"project":"canopilot.potencia","version":"0.11.0"}})", n.wall(), n.ms);
  JsonDocument doc;
  CHECK(n.equipo(doc)["update"]["installing"].isNull());
}

TEST_CASE("firmware: si el nodo vuelve a UPDATE AVAILABLE sin reconectarse, la instalación falló: termina ya, lo dice y se puede reintentar") {
  Nodo n;
  CHECK_EQ(n.post("settings", R"({"device_silent_min":1})").status, 200);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), 1);
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  CHECK_EQ(n.ordenes().size(), 1U);
  n.evento(estado("INSTALLING", "0.11.0"), 1);
  n.evento(estado("UPDATE AVAILABLE", "0.11.0"), 1);  // md5 viejo, por ejemplo: sigue con la 0.10.0
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["installing"].isNull());
    CHECK(d["update"]["available"] == "0.11.0");
    CHECK(d["update"]["failed"].as<bool>());
  }
  n.pasar(120);  // ya no hay espera: el silencio avisa como siempre
  CHECK(n.sin_senal());
  n.evento(estado("UPDATE AVAILABLE", "0.11.0"), 1);
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);  // reintento
  CHECK_EQ(n.ordenes().size(), 1U);
  JsonDocument doc;
  auto d = n.equipo(doc);
  CHECK(d["update"]["installing"] == "0.11.0");
  CHECK(!d["update"]["failed"].as<bool>());
}

TEST_CASE("firmware: «Actualizando…» dura lo que la espera: un nodo que queda en INSTALLING y no vuelve avisa a los 5 min") {
  Nodo n;
  CHECK_EQ(n.post("settings", R"({"device_silent_min":1})").status, 200);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.evento(estado("INSTALLING", "0.11.0"));
  n.pasar(280);
  CHECK(!n.sin_senal());
  n.pasar(40);
  CHECK(n.sin_senal());
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["installing"].isNull());  // la tarjeta vuelve a decir que no responde
    CHECK(d["silent"].as<bool>());
  }
  // Sin pedido desde Equipos, un INSTALLING del nodo tampoco es «Actualizando…».
  Nodo otro;
  otro.evento(volcado("INSTALLING", "0.11.0", "0.10.0"));
  JsonDocument doc;
  CHECK(otro.equipo(doc)["update"]["installing"].isNull());
}

TEST_CASE("firmware: vencida la espera se olvida la versión pedida, y la vuelta de millis (49,7 días) no la revive") {
  Nodo n;
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.pasar(320);
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["installing"].isNull());
  }
  n.ms += static_cast<uint32_t>(4294967296ULL - 260000U);  // 2^32 ms + 60 s después del pedido: millis dio la vuelta
  JsonDocument doc;
  CHECK(n.equipo(doc)["update"]["installing"].isNull());
}

TEST_CASE("firmware: con cada stream nuevo se borra lo que dijo la entidad: el volcado la repone o, regrabado sin ella, no hay botón") {
  Nodo n;
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), 1);
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.evento(estado("INSTALLING", "0.11.0"), 1);
  n.evento(estado("UPDATE AVAILABLE", "0.11.0"), 1);
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["failed"].as<bool>());
  }
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"), 2);
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["available"] == "0.11.0");
    CHECK(!d["update"]["failed"].as<bool>());
  }
  // Regrabado con una receta propia: el volcado del stream nuevo no trae la entidad.
  n.evento(R"({"id":"sensor/Prendido","value":100,"state":"100 s"})", 3);
  JsonDocument doc;
  CHECK(n.equipo(doc)["update"].isNull());
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 409);
}

TEST_CASE("firmware: la espera calla sólo el «sin señal» y el «sin lectura» del nodo: su puerta abierta avisa igual") {
  Nodo n(false, R"([{"entity":"binary_sensor/Puerta","key":"potencia1/puerta","role":"puerta"},)"
                R"({"entity":"sensor/Temperatura","key":"potencia1/temp","role":""}])");
  CHECK_EQ(n.post("settings", R"({"device_silent_min":10,"sensor_no_reading_min":1,"door_open_min":1})").status, 200);
  n.evento(R"({"id":"sensor/Temperatura","value":25,"state":"25 °C"})");
  n.evento(R"({"id":"binary_sensor/Puerta","value":true,"state":"ON"})");
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.pasar(90);
  CHECK(n.aviso("puerta:potencia1/puerta"));
  CHECK(!n.aviso("sin-lectura:potencia1/temp"));
  CHECK(!n.sin_senal());
  n.pasar(240);  // vencida la espera, el sensor sin lectura avisa (el nodo todavía no cuenta como callado)
  CHECK(n.aviso("sin-lectura:potencia1/temp"));
}
