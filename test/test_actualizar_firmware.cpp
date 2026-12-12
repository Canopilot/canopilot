// Actualizar el firmware de un nodo desde Equipos: el firmware de fábrica trae una entidad update «Firmware» (web_server
// de ESPHome 2026.8.2: value = versión del sitio, state, y en el volcado current_version). El master la lee, la muestra
// en /devices, manda POST /update/Firmware/install y calla los avisos del nodo mientras se reinicia (hasta 5 min).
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

  explicit Nodo(bool cp_node = false) {
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.20", "cp-potencia", cp_node, ms);
    CHECK_EQ(post("devices/confirm", R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[]})").status,
             200);
    m.take_outbox();
  }
  WallTime wall() const { return cptest::at_second(second); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", wall(), ms); }
  void evento(const std::string &data) {
    m.on_esphome_event("potencia1", SseEvent{"state", data, ""}, wall(), ms);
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
  bool sin_senal() {
    JsonDocument d;
    const ApiResponse r = m.api("GET", "/cp/api/alerts", "history=0", "", wall(), ms);
    CHECK_EQ(r.status, 200);
    CHECK(!deserializeJson(d, r.body));
    for (JsonObject x : d["active"].as<JsonArray>())
      if (x["key"] == "sin-senal:potencia1") return true;
    return false;
  }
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
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  n.evento(estado("INSTALLING", "0.11.0"));
  n.pasar(180);  // reiniciándose, 3 min sin señal: con device_silent_min 1 ya habría avisado
  CHECK(!n.sin_senal());
  {
    JsonDocument doc;
    auto d = n.equipo(doc);
    CHECK(d["update"]["installing"] == "0.11.0");
    CHECK(!d["watch_paused"].as<bool>());  // no es la pausa de Equipos
  }
  // Vuelve: el volcado trae la instalada vacía hasta que consulta el sitio; después «NO UPDATE» con la versión nueva.
  n.evento(volcado("UNKNOWN", "", ""));
  {
    JsonDocument doc;
    CHECK(n.equipo(doc)["update"]["installing"] == "0.11.0");
  }
  n.evento(estado("NO UPDATE", "0.11.0"));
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

TEST_CASE("firmware: el latido del stream nuevo con la versión pedida también cierra la actualización") {
  Nodo n(true);
  n.evento(volcado("UPDATE AVAILABLE", "0.11.0", "0.10.0"));
  CHECK_EQ(n.post("devices/update", R"({"id":"potencia1"})").status, 200);
  HttpRequest hb;
  n.pasar(20);
  for (const auto &r : n.m.take_outbox())
    if (r.purpose == HttpRequest::Purpose::HEARTBEAT) hb = r;
  CHECK_EQ(hb.device, std::string("potencia1"));
  n.m.on_response(hb, 200, R"({"ok":true,"fw":{"project":"canopilot.potencia","version":"0.10.0"}})", n.wall(), n.ms);
  JsonDocument doc;
  CHECK(n.equipo(doc)["update"]["installing"] == "0.11.0");  // todavía la vieja
  n.m.on_response(hb, 200, R"({"ok":true,"fw":{"project":"canopilot.potencia","version":"0.11.0"}})", n.wall(), n.ms);
  JsonDocument doc2;
  CHECK(n.equipo(doc2)["update"]["installing"].isNull());
}
