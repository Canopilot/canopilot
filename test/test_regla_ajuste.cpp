// Acción "setting" de las reglas: una regla cambia un ajuste de un equipo (la velocidad del ventilador del aire).
// La lista permitida es la frontera: lo que no está en ella no se guarda ni se manda.
#include <ArduinoJson.h>
#include <string>
#include <vector>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"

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

const char *kOpciones = R"(["Auto","Baja","Media","Alta"])";

std::string regla(const std::string &id, const char *luz, const std::string &entity, const std::string &value,
                  const char *extra = "", const std::string &output = "aire1/aire") {
  return R"({"id":")" + id + R"(","when":{"kind":"light","light":")" + luz + R"("},)" + extra +
         R"("do":[{"kind":"setting","output":")" + output + R"(","entity":")" + entity + R"(","value":")" + value +
         R"("}]})";
}
std::string reglas(const std::vector<std::string> &items) {
  std::string out = R"({"rules":[)";
  for (size_t i = 0; i < items.size(); i++) out += (i ? "," : "") + items[i];
  return out + "]}";
}
const std::string kDia = regla("dia", "on", "select/Ventilador", "Media");
const std::string kNoche = regla("noche", "off", "select/Ventilador", "Baja");

// Un nodo Aire dado de alta. Luces de fábrica en vege: 06:00 a 00:00; arranca 05:50.
struct Banco {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  int64_t second{6 * 3600 - 600};
  uint32_t ms{1000};
  bool habla{true};     // el nodo manda su estado
  bool obedece{true};   // aplica y confirma el ventilador que le llega
  std::vector<std::pair<int64_t, std::string>> ventilador;  // (segundo, ruta) de cada pedido

  explicit Banco(bool publica = true) {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"aire1","driver":"esphome","host":"127.0.0.7"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"aire1","kind":"aire","links":[
      {"entity":"switch/Aire","key":"aire1/aire","role":"aire"},
      {"entity":"switch/Otro","key":"aire1/otro","role":"otro","label":"Otro"}]})").status, 200);
    evento(R"({"id":"switch/Aire","name":"Aire","state":"ON","value":true})");
    if (publica) this->publicar("Auto");
    m.take_outbox();
  }
  WallTime wall() const { return cptest::at_second(second); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  JsonDocument get(const std::string &path) {
    JsonDocument d;
    CHECK(!deserializeJson(d, m.api("GET", "/cp/api/" + path, "", "", wall(), ms).body));
    return d;
  }
  uint32_t conexion{0};  // otro número = el nodo reconectó
  void evento(const std::string &json) {
    m.on_esphome_event("aire1", SseEvent{"state", json, ""}, wall(), ms, conexion);
  }
  void publicar(const std::string &valor, const std::string &opciones = kOpciones) {
    evento(R"({"id":"select/Ventilador","name":"Ventilador","state":")" + valor + R"(","option":)" + opciones +
           R"(,"entity_category":1})");
  }
  // Corre de a 10 s. Un pedido se confirma por el stream, como el nodo real.
  void run(float minutes) {
    for (int i = 0; i < static_cast<int>(minutes * 6.0f); i++) {
      if (habla) evento(R"({"id":"switch/Aire","name":"Aire","state":"ON","value":true})");
      m.tick(wall(), ms);
      for (const auto &r : m.take_outbox()) {
        const std::string prefijo = "/select/Ventilador/set?option=";
        if (r.path.rfind("/select/", 0) != 0) continue;
        ventilador.emplace_back(second, r.path);
        if (obedece && r.path.rfind(prefijo, 0) == 0) publicar(r.path.substr(prefijo.size()));
      }
      second += 10;
      ms += 10000U;
    }
  }
  std::vector<LogRecord> registro(LogKind kind, const std::string &cause) const {
    std::vector<LogRecord> out;
    for (const auto &r : log.records)
      if (r.kind == kind && r.cause == cause) out.push_back(r);
    return out;
  }
};
const std::string kMedia = "/select/Ventilador/set?option=Media";
const std::string kBaja = "/select/Ventilador/set?option=Baja";
}  // namespace

TEST_CASE("regla ajuste: con las luces va a Media, sin luces a Baja, un pedido por disparo y queda en el historial") {
  Banco b;
  CHECK_EQ(b.post("rules", reglas({kDia, kNoche})).status, 200);
  b.run(5);
  CHECK_EQ(b.ventilador.size(), 0U);
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 1U);
  if (b.ventilador.size() == 1) CHECK_EQ(b.ventilador[0].second, kMedia);
  const auto acciones = b.registro(LogKind::ACTION, "regla:dia");
  CHECK_EQ(acciones.size(), 1U);
  if (acciones.size() == 1) {
    CHECK_EQ(acciones[0].id, std::string("aire1/aire"));
    CHECK_EQ(acciones[0].value, std::string("Ventilador Media"));
  }
  b.run(18 * 60);
  CHECK_EQ(b.ventilador.size(), 2U);
  if (b.ventilador.size() == 2) CHECK_EQ(b.ventilador[1].second, kBaja);
}

TEST_CASE("regla ajuste: si el equipo ya está en ese valor no manda nada") {
  Banco b;
  b.publicar("Media");
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 0U);
  CHECK_EQ(b.registro(LogKind::ACTION, "regla:dia").size(), 0U);
}

TEST_CASE("regla ajuste: lo que no está en la lista permitida se rechaza al guardar, también con la regla apagada") {
  Banco b;
  b.evento(R"({"id":"select/Modo","name":"Modo","state":"Frío","option":["Frío","Seco","Ventilar","Calor"],"entity_category":1})");
  b.evento(R"({"id":"number/Consigna","name":"Consigna","state":"25","value":25,"min_value":"17","max_value":"30","step":"1"})");
  for (const char *entity : {"select/Modo", "select/Tipo", "select/Protocolo", "number/Consigna", "switch/Aire",
                             "button/Buscar", "number/Bomba max", "select/ventilador", "select/Ventilador ", ""}) {
    for (const char *extra : {"", R"("enabled":false,)"}) {
      const auto r = b.post("rules", reglas({regla("x", "on", entity, "Frío", extra)}));
      CHECK_EQ(r.status, 400);
      CHECK(r.body.find("no puede cambiar") != std::string::npos);
    }
  }
  // El ajuste es del aire: por otra salida, aunque sea del mismo equipo, tampoco.
  CHECK_EQ(b.post("rules", reglas({regla("x", "on", "select/Ventilador", "Media", "", "aire1/otro")})).status, 400);
  CHECK_EQ(b.post("rules", reglas({regla("x", "on", "select/Ventilador", "Media", "", "nadie/aire")})).status, 400);
  CHECK_EQ(b.post("rules", reglas({regla("x", "on", "select/Ventilador", "")})).status, 400);
}

TEST_CASE("regla ajuste: al ejecutar vuelve a mirar la lista permitida") {
  Banco b;
  b.evento(R"({"id":"select/Modo","name":"Modo","state":"Frío","option":["Frío","Seco","Ventilar","Calor"],"entity_category":1})");
  // Una regla que llegó al motor sin pasar por el guardado.
  Rule r;
  r.id = "colada";
  r.trigger.kind = TriggerKind::LIGHT;
  Action a;
  a.kind = ActionKind::SET_SETTING;
  a.output = "aire1/aire";
  a.entity = "select/Modo";
  a.value = "Ventilar";
  r.actions = {a};
  b.m.room().rules().set_rules({r});
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 0U);
  const auto eventos = b.registro(LogKind::EVENT, "regla:colada");
  CHECK_EQ(eventos.size(), 1U);
  if (!eventos.empty()) CHECK(eventos[0].value.find("no puede cambiar select/Modo") != std::string::npos);
}

TEST_CASE("regla ajuste: valida contra las opciones publicadas; sin publicar, lo guardado sigue y lo nuevo no entra") {
  Banco b;
  CHECK_EQ(b.post("rules", reglas({regla("x", "on", "select/Ventilador", "Turbo")})).status, 400);
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  Banco callado(false);
  CHECK_EQ(callado.post("rules", reglas({kDia})).status, 400);
  // Reinicio: la regla guardada vuelve entera y no estorba para guardar otra mientras el nodo no publicó.
  Master m(&b.store, nullptr, nullptr);
  m.begin();
  const auto pedir = [&](const std::string &body) { return m.api("POST", "/cp/api/rules", "", body, b.wall(), 1000); };
  JsonDocument d;
  CHECK(!deserializeJson(d, m.api("GET", "/cp/api/rules", "", "", b.wall(), 1000).body));
  CHECK_EQ(d["rules"].size(), 1U);
  CHECK(d["rules"][0]["enabled"] == true);
  CHECK(d["rules"][0]["do"][0]["kind"] == "setting");
  CHECK(d["rules"][0]["do"][0]["output"] == "aire1/aire");
  CHECK(d["rules"][0]["do"][0]["entity"] == "select/Ventilador");
  CHECK(d["rules"][0]["do"][0]["value"] == "Media");
  const std::string aviso = R"({"id":"otra","when":{"kind":"light","light":"on"},"do":[{"kind":"notify","text":"hola"}]})";
  CHECK_EQ(pedir(reglas({kDia, aviso})).status, 200);
  CHECK_EQ(pedir(reglas({kDia, aviso, kNoche})).status, 400);
}

TEST_CASE("regla ajuste: sin confirmación repite cada 60 s, hasta 6 en la hora, y lo deja en el historial") {
  Banco b;
  b.obedece = false;
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  b.run(10 + 59);
  CHECK_EQ(b.ventilador.size(), 6U);
  for (size_t i = 1; i < b.ventilador.size(); i++)
    CHECK_EQ(b.ventilador[i].first - b.ventilador[i - 1].first, 60);
  CHECK_EQ(b.registro(LogKind::ACTION, "regla:dia").size(), 1U);
  b.run(120);
  CHECK_EQ(b.ventilador.size(), 6U);
  const auto eventos = b.registro(LogKind::EVENT, "regla:dia");
  CHECK_EQ(eventos.size(), 1U);
  if (!eventos.empty()) CHECK(eventos[0].value.find("no lo confirmó") != std::string::npos);
}

TEST_CASE("regla ajuste: el tope de 6 por hora cuenta todas las reglas del mismo ajuste") {
  Banco b;
  const auto cada = [](const char *id, const char *value, int minutos) {
    return std::string(R"({"id":")") + id + R"(","when":{"kind":"every","minutes":)" + std::to_string(minutos) +
           R"(},"do":[{"kind":"setting","output":"aire1/aire","entity":"select/Ventilador","value":")" + value + R"("}]})";
  };
  CHECK_EQ(b.post("rules", reglas({cada("a", "Media", 2), cada("b", "Alta", 3)})).status, 200);
  b.run(58);
  CHECK_EQ(b.ventilador.size(), 6U);
  b.run(60);
  CHECK_EQ(b.ventilador.size(), 12U);
}

TEST_CASE("regla ajuste: con el nodo callado o recién reconectado espera, y manda cuando vuelve a publicar") {
  Banco b;
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  b.habla = false;
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 0U);
  b.habla = true;
  b.run(1);
  CHECK_EQ(b.ventilador.size(), 1U);
  // Reconectó: habla, pero todavía no volvió a publicar el ajuste.
  Banco c;
  CHECK_EQ(c.post("rules", reglas({kDia})).status, 200);
  c.conexion = 2;
  c.run(20);
  CHECK_EQ(c.ventilador.size(), 0U);
  CHECK(c.get("rules")["rules"][0]["review"].isNull());
  c.publicar("Auto");
  c.run(1);
  CHECK_EQ(c.ventilador.size(), 1U);
}

TEST_CASE("regla ajuste: apagar o cambiar la regla retira el pedido que quedó en espera") {
  for (const std::string &despues : {regla("dia", "on", "select/Ventilador", "Media", R"("enabled":false,)"),
                                     regla("dia", "on", "select/Ventilador", "Alta")}) {
    Banco b;
    b.obedece = false;
    CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
    b.run(10.5f);
    CHECK_EQ(b.ventilador.size(), 1U);
    CHECK_EQ(b.post("rules", reglas({despues})).status, 200);
    b.run(20);
    CHECK_EQ(b.ventilador.size(), 1U);
  }
}

TEST_CASE("regla ajuste: la que otra regla desactiva no sigue mandando lo que tenía en espera") {
  Banco b;
  b.obedece = false;
  const std::string corta = R"({"id":"corta","when":{"kind":"time","at":"06:03"},"do":[{"kind":"rule","rule":"dia","on":false}]})";
  CHECK_EQ(b.post("rules", reglas({kDia, corta})).status, 200);
  b.run(10.5f);
  CHECK_EQ(b.ventilador.size(), 1U);
  b.run(20);
  CHECK(b.ventilador.size() < 6U);  // reintenta por minuto: sin el corte llega al tope de 6
  for (const auto &pedido : b.ventilador) CHECK(pedido.first < 6 * 3600 + 200);
}

TEST_CASE("regla ajuste: mientras el asistente busca el protocolo no escribe") {
  Banco b;
  b.evento(R"({"id":"number/Consigna","name":"Consigna","state":"24 °C","value":24,"min_value":"17","max_value":"30","step":"1","mode":1,"uom":"°C"})");
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  b.evento(R"({"id":"text_sensor/Candidatos","name":"Candidatos","entity_category":2,"state":"{\"estado\":\"running\"}"})");
  b.run(20);
  CHECK_EQ(b.ventilador.size(), 0U);
  // Terminó de buscar pero el equipo no se confirmó: sigue siendo del asistente.
  b.evento(R"({"id":"select/Tipo","name":"Tipo","state":"Frío","option":["Frío","Frío y calor"]})");
  b.evento(R"({"id":"select/Protocolo","name":"Protocolo","state":"Midea IR","option":["Sin elegir","Midea IR"]})");
  b.evento(R"({"id":"text_sensor/Candidatos","name":"Candidatos","entity_category":2,"state":"{\"estado\":\"idle\"}"})");
  b.run(5);
  CHECK_EQ(b.ventilador.size(), 0U);
  CHECK_EQ(b.post("aire/equipment", R"({"device":"aire1","protocol":"Midea IR","type":"Frío","tested":true})").status, 200);
  b.run(1);
  CHECK_EQ(b.ventilador.size(), 1U);
}

TEST_CASE("regla ajuste: con el aire en manual no escribe, ni al disparar ni con el pedido en espera") {
  Banco b;
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  CHECK_EQ(b.post("manual", R"({"output":"aire1/aire","on":true})").status, 200);
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 0U);
  // Lo dice igual que las demás órdenes directas de una regla.
  const auto eventos = b.registro(LogKind::EVENT, "regla:dia");
  CHECK_EQ(eventos.size(), 1U);
  if (!eventos.empty()) CHECK_EQ(eventos[0].value, std::string("regla dia no aplicó: aire1/aire en manual"));
  Banco c;
  c.obedece = false;
  CHECK_EQ(c.post("rules", reglas({kDia})).status, 200);
  c.run(10.5f);
  CHECK_EQ(c.ventilador.size(), 1U);
  CHECK_EQ(c.post("manual", R"({"output":"aire1/aire","on":true})").status, 200);
  c.run(20);
  CHECK_EQ(c.ventilador.size(), 1U);
}

TEST_CASE("regla ajuste: lo que se elige en la web gana sobre lo que quedó pendiente") {
  Banco b;
  b.obedece = false;
  CHECK_EQ(b.post("rules", reglas({kDia})).status, 200);
  b.run(10.5f);
  CHECK_EQ(b.ventilador.size(), 1U);
  CHECK_EQ(b.post("devices/setting", R"({"device":"aire1","entity":"select/Ventilador","value":"Alta"})").status, 200);
  b.m.take_outbox();
  b.publicar("Alta");
  b.run(20);
  CHECK_EQ(b.ventilador.size(), 1U);
}

TEST_CASE("regla ajuste: una opción que el nodo ya no tiene deja la regla en revisión, avisa y no manda nada") {
  Banco b;
  CHECK_EQ(b.post("rules", reglas({kDia, kNoche})).status, 200);
  b.publicar("Auto", R"(["Auto","Baja","Alta"])");
  b.run(30);
  CHECK_EQ(b.ventilador.size(), 0U);
  auto d = b.get("rules");
  CHECK(d["rules"][0]["review"] == true);
  CHECK(d["rules"][0]["enabled"] == false);
  CHECK(d["rules"][1]["review"].isNull());
  CHECK(d["rules"][1]["enabled"] == true);
  CHECK(b.store.data["rules"].find("\"review\":true") != std::string::npos);
  int avisos = 0;
  JsonDocument alertas = b.get("alerts");
  for (JsonObject x : alertas["history"].as<JsonArray>())
    if (x["active"] == true && std::string(x["text"] | "").find("ya no tiene la opción «Media»") != std::string::npos) avisos++;
  CHECK_EQ(avisos, 1);
  // Se arregla eligiendo otra opción y confirmando la revisión.
  CHECK_EQ(b.post("rules", reglas({regla("dia", "on", "select/Ventilador", "Media", R"("review":false,)"), kNoche})).status, 400);
  CHECK_EQ(b.post("rules", reglas({regla("dia", "on", "select/Ventilador", "Alta", R"("review":false,)"), kNoche})).status, 200);
  d = b.get("rules");
  CHECK(d["rules"][0]["enabled"] == true);
}

TEST_CASE("regla ajuste: /devices marca sólo el ajuste permitido, con la salida que lleva la regla") {
  Banco b;
  b.evento(R"({"id":"select/Modo","name":"Modo","state":"Frío","option":["Frío","Seco"],"entity_category":1})");
  b.evento(R"({"id":"number/Consigna","name":"Consigna","state":"25","value":25,"min_value":"17","max_value":"30","step":"1"})");
  auto d = b.get("devices");
  int marcados = 0, vistos = 0;
  for (JsonObject x : d["devices"].as<JsonArray>()) {
    const JsonArray settings = x["settings"].as<JsonArray>();
    for (JsonObject s : settings) {
      vistos++;
      if (s["rule_output"].isUnbound()) continue;
      marcados++;
      CHECK(s["entity"] == "select/Ventilador");
      CHECK(s["rule_output"] == "aire1/aire");
    }
  }
  CHECK_EQ(vistos, 3);
  CHECK_EQ(marcados, 1);
}
