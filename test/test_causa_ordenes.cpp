#include "configured_store.h"
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "../sim/master_host/http_operation.h"

#include <ArduinoJson.h>

#include <map>
#include <string>

using namespace cp;

namespace {

Command solo_texto(const char *cause) {
  Command command;
  command.cause = cause;
  return command;
}

struct BancoStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

struct Banco {
  BancoStore store;
  cptest::FakeLog log;
  Master master{&store, &log, nullptr};
  WallTime wall{cptest::at(10, 0)};
  uint32_t ms{1000};
  Banco() { master.begin(); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return master.api("POST", "/cp/api/" + path, "", body, wall, ms);
  }
  void ventilador_y_luz() {
    CHECK_EQ(post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
    CHECK_EQ(post("devices/confirm",
                  R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Ventilador","key":"p/fan","role":"ventilador"},{"entity":"switch/Luz","key":"p/luz","role":"luz"}]})")
                 .status,
             200);
    master.take_outbox();
  }
  void pausa_extractor() {
    CHECK_EQ(post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
    CHECK_EQ(post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Extractor","key":"p/extractor","role":"extractor","apagar_sin_dueno":false}]})").status, 200);
    master.take_outbox();
    master.room().on_device_state("p/extractor", true, wall, ms);
    CHECK_EQ(post("shortcuts", R"({"shortcuts":[{"id":"pausa","name":"Pausa","minutes":1,"actions":[{"target":"extractor","do":"off"}]}]})").status, 200);
    CHECK_EQ(post("shortcut", R"({"id":"pausa"})").status, 200);
  }
  void vencer() {
    ms += 60000;
    wall = cptest::at_second(36000 + ms / 1000);
    master.tick(wall, ms);
  }
  JsonDocument estado() {
    JsonDocument doc;
    CHECK(!deserializeJson(doc, master.api("GET", "/cp/api/state", "", "", wall, ms).body));
    return doc;
  }
};

std::string orden_de(const std::vector<HttpRequest> &outbox) {
  std::string orden;
  for (const auto &request : outbox) {
    if (request.purpose != HttpRequest::Purpose::COMMAND) continue;
    if (!orden.empty()) orden += "\n";
    orden += request.output;
    orden += request.command.kind == CommandKind::SWITCH ? (request.command.on ? " on " : " off ") : " dim ";
    orden += request.command.cause;
  }
  return orden;
}

}  // namespace

TEST_CASE("csv: el texto historico de la causa sigue legible") {
  const char *linea =
      "2026-10-06T10:00:00-03:00,cuarto,action,potencia1/deshumidificador,off,atajo:pausa";
  LogRecord leida;
  CHECK(read_csv_record(linea, 0, leida));
  CHECK(leida.kind == LogKind::ACTION);
  CHECK_EQ(leida.id, std::string("potencia1/deshumidificador"));
  CHECK_EQ(leida.value, std::string("off"));
  CHECK_EQ(leida.cause, std::string("atajo:pausa"));

  LogRecord escrita = leida;
  escrita.cause = "reafirma atajo:pausa";
  CHECK(read_csv_record(csv_line(escrita, "cuarto"), 0, leida));
  CHECK_EQ(leida.cause, std::string("reafirma atajo:pausa"));
  escrita.cause = "regla:secar";
  escrita.value = "on";
  CHECK(read_csv_record(csv_line(escrita, "cuarto"), 0, leida));
  CHECK_EQ(leida.cause, std::string("regla:secar"));
  CHECK_EQ(leida.value, std::string("on"));
}

TEST_CASE("atajo vencido: se descarta por origen e id, no por el texto") {
  const auto run = std::make_shared<ShortcutRun>("calor");
  run->deadline(0);  // Vence justo al desbordar millis.
  for (const char *texto : {"atajo:calor", "reafirma atajo:calor", "regla:secar"}) {
    Command command = solo_texto(texto);
    CHECK(command.current(0));
    command.shortcut = run;
    CHECK(command.current(UINT32_MAX));
    CHECK(!command.current(0));
  }
  Command replaced = solo_texto("atajo:calor");
  replaced.shortcut = run;
  run->cancel();
  CHECK(!replaced.current(UINT32_MAX));
}

TEST_CASE("atajo: las ordenes salen en el mismo orden y el texto historico") {
  Banco banco;
  banco.ventilador_y_luz();
  banco.master.room().on_device_state("p/fan", true, banco.wall, banco.ms);
  banco.master.room().on_device_state("p/luz", true, banco.wall, banco.ms);
  CHECK_EQ(banco.post("shortcuts",
                      R"({"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":1,"actions":[{"target":"ventilador","do":"off"},{"target":"luz","do":"off"}]}]})")
               .status,
           200);
  CHECK_EQ(banco.post("shortcut", R"({"id":"fumigar"})").status, 200);
  const auto cola = banco.master.take_outbox();
  const std::string orden = orden_de(cola);
  CHECK_EQ(orden, std::string("p/fan off atajo:fumigar\np/luz off atajo:fumigar"));
  int marcas = 0;
  for (const auto &request : cola) {
    if (request.purpose != HttpRequest::Purpose::COMMAND) continue;
    CHECK(request.command.shortcut && request.command.shortcut->id == "fumigar");
    CHECK_EQ(request.command.cause, std::string("atajo:fumigar"));
    ++marcas;
  }
  CHECK_EQ(marcas, 2);

  const auto state = banco.master.api("GET", "/cp/api/state", "", "", banco.wall, banco.ms);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, state.body));
  int publicadas = 0;
  for (JsonObjectConst output : doc["outputs"].as<JsonArrayConst>()) {
    if (output["key"] != "p/fan" && output["key"] != "p/luz") continue;
    CHECK_EQ(output["command"]["cause"].as<std::string>(), std::string("atajo:fumigar"));
    CHECK_EQ(output["command"]["origin"].as<std::string>(), std::string("shortcut"));
    CHECK_EQ(output["command"]["origin_id"].as<std::string>(), std::string("fumigar"));
    ++publicadas;
  }
  CHECK_EQ(publicadas, 2);
}

TEST_CASE("atajo vencido: la cola suelta la orden y el registro conserva el texto") {
  Banco banco;
  banco.ventilador_y_luz();
  banco.master.room().on_device_state("p/fan", true, banco.wall, banco.ms);
  CHECK_EQ(banco.post("shortcuts",
                      R"({"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":1,"actions":[{"target":"ventilador","do":"off"}]}]})")
               .status,
           200);
  CHECK_EQ(banco.post("shortcut", R"({"id":"fumigar"})").status, 200);
  Command enviada;
  CHECK(banco.master.room().sent_command("p/fan", enviada));
  CHECK_EQ(enviada.cause, std::string("atajo:fumigar"));
  CHECK(enviada.shortcut && enviada.shortcut->id == "fumigar");
  bool en_registro = false;
  for (const auto &record : banco.log.records)
    if (record.kind == LogKind::ACTION && record.id == "p/fan" && record.cause == "atajo:fumigar") en_registro = true;
  CHECK(en_registro);

  banco.ms += 60000;
  banco.wall = cptest::at_second(36000 + banco.ms / 1000);
  banco.master.tick(banco.wall, banco.ms);
  for (const auto &request : banco.master.take_outbox()) {
    CHECK(!(request.command.shortcut && request.command.shortcut->id == "fumigar"));
  }
  en_registro = false;
  for (const auto &record : banco.log.records)
    if (record.kind == LogKind::ACTION && record.id == "p/fan" && record.cause == "atajo:fumigar") en_registro = true;
  CHECK(en_registro);
}

TEST_CASE("HTTP no inicia un OFF de atajo que quedo en transporte") {
  for (const char *fin : {"vencimiento sin tick", "vencimiento", "stop", "mismo id"}) {
    Banco banco;
    banco.pausa_extractor();
    pc::HttpDispatchLedger ledger;
    pc::PendingHttp pending;
    for (auto &request : banco.master.take_outbox()) {
      if (request.path == "/switch/Extractor/turn_off") pending = ledger.prepare(std::move(request));
    }
    CHECK(pending != nullptr);
    if (!pending) continue;
    if (std::string(fin) == "vencimiento sin tick") banco.ms += 60000;
    else if (std::string(fin) == "vencimiento") banco.vencer();
    else if (std::string(fin) == "stop") CHECK_EQ(banco.post("shortcut/stop", "{}").status, 200);
    else CHECK_EQ(banco.post("shortcut", R"({"id":"pausa"})").status, 200);
    ledger.invalidate_paused(banco.master.room());
    CHECK(!pending->start(banco.master.room(), banco.ms));
  }
}

TEST_CASE("Estado retira consigna descartada aunque el reporte siga ON") {
  Banco banco;
  banco.pausa_extractor();
  const auto antes = banco.estado();
  CHECK(antes["outputs"][0]["command"]["origin"] == "shortcut");
  banco.vencer();
  const auto despues = banco.estado();
  CHECK(despues["shortcut"]["active"] == false);
  CHECK(despues["outputs"][0]["reported"]["on"] == true);
  CHECK(despues["outputs"][0]["command"].isNull());
  CHECK(despues["outputs"][0]["effective_command"].isNull());
}

TEST_CASE("se conserva el OFF de CO2 ya entregado al transporte") {
  Banco banco;
  CHECK_EQ(banco.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  banco.master.on_esphome_event("p", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, banco.wall, banco.ms);
  CHECK_EQ(banco.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Valvula CO2","key":"p/valvula","role":"co2_valvula"},{"entity":"sensor/CO2","key":"p/co2","role":""}]})").status, 200);
  banco.master.take_outbox();
  banco.master.room().on_device_state("p/valvula", true, banco.wall, banco.ms);
  CHECK_EQ(banco.post("shortcut", R"({"id":"presencia"})").status, 200);
  pc::HttpDispatchLedger ledger;
  pc::PendingHttp pending;
  for (auto &r : banco.master.take_outbox()) {
    if (r.output == "p/valvula" && r.purpose == HttpRequest::Purpose::COMMAND && !r.energizes) {
      CHECK(r.command.shortcut && r.command.shortcut->id == "presencia");
      pending = ledger.prepare(std::move(r));
    }
  }
  CHECK(pending != nullptr);
  if (!pending) return;
  CHECK_EQ(banco.post("shortcut/stop", "{}").status, 200);
  CHECK(!pending->request().command.current(banco.ms));
  CHECK(pending->start(banco.master.room(), banco.ms));
}

TEST_CASE("DIM se publica con sello y el texto puede cambiar") {
  Banco banco;
  CHECK_EQ(banco.post("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
  CHECK_EQ(banco.post("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"light/Dim","key":"p/dim","role":"luz"}]})").status, 200);
  banco.master.take_outbox();
  OutputReport report;
  report.has_on = report.on = report.has_level = true;
  report.level = 60;
  banco.master.room().on_device_report("p/dim", report, banco.wall, banco.ms);
  CHECK_EQ(banco.post("shortcuts", R"({"shortcuts":[{"id":"tenue","name":"Tenue","minutes":1,"actions":[{"target":"luz","do":"level","percent":30}]}]})").status, 200);
  CHECK_EQ(banco.post("shortcut", R"({"id":"tenue"})").status, 200);
  Command dim;
  CHECK(banco.master.room().sent_command("p/dim", dim));
  CHECK(dim.kind == CommandKind::DIM);
  const auto state = banco.estado();
  CHECK(state["outputs"][0]["command"]["origin"] == "shortcut");
  CHECK(state["outputs"][0]["command"]["origin_id"] == "tenue");
  dim.cause = "brillo reducido";
  CHECK(banco.master.room().command_allowed(dim));
  CHECK_EQ(banco.master.room().normal_levels().at("p/dim"), 60.0f);
}

// ---- Causa de las órdenes: casos borde ------------------------------------------------------

namespace {

// Luces con dimmer y alimentación, como en test_light.cpp: el mantenimiento corta las dos salidas.
struct LucesConMantenimiento {
  cptest::FakeIo io;
  Room room{&io, nullptr, nullptr};
  RoomConfig config;
  const std::string dim = "cp-potencia/luces_dim";
  const std::string power = "cp-potencia/lamparas";
  LucesConMantenimiento() {
    config.light_power_key = power;
    config.output_sources[power] = {"cp-potencia", "switch/Lamparas"};
    config.output_sources[dim] = {"cp-potencia", "light/Luces"};
    config.roles["luz"] = {dim};
    config.dimmable_outputs.insert(dim);
    room.configure(config);
  }
};

}  // namespace

TEST_CASE("el corte de mantenimiento de luz y alimentacion sale como del mantenimiento, no del atajo") {
  LucesConMantenimiento b;
  b.room.set_light_maintenance(true);
  b.room.tick(cptest::at(10, 0), 1000);  // primer corte: el mantenimiento ya manda
  b.io.sent.clear();
  // Fumigar trae «luz: off»: activarlo suelta lo enviado a la luz y el tick siguiente la vuelve a decidir.
  b.room.set_shortcut("fumigar", "Fumigar", {ShortcutAction{"luz", "off", 0}}, 2000, 62000U);
  b.room.tick(cptest::at(10, 0, 1), 2000);
  int cortes = 0;
  for (const auto &command : b.io.sent) {
    CHECK(command.kind == CommandKind::SWITCH);
    CHECK(!command.on);
    CHECK(command.cause.find("mantenimiento") != std::string::npos);
    CHECK(command.shortcut == nullptr);
    ++cortes;
  }
  CHECK(cortes > 0);
  // Stop no puede tirar ese corte: sigue vigente sin el atajo.
  b.room.set_shortcut("", "", {}, 3000);
  for (const auto &output : {b.dim, b.power}) {
    Command enviada;
    if (b.room.sent_command(output, enviada)) CHECK(enviada.current(3000));
  }
  Command del_dimmer;
  CHECK(b.room.sent_command(b.dim, del_dimmer));
  CHECK(del_dimmer.current(3000));
}

TEST_CASE("Stop no tira el corte de mantenimiento en el transporte ni lo publica como del atajo") {
  Banco banco;
  banco.ventilador_y_luz();
  banco.master.room().on_device_state("p/luz", true, banco.wall, banco.ms);
  CHECK_EQ(banco.post("light/maintenance", R"({"on":true})").status, 200);
  banco.ms += 1000;
  banco.master.tick(banco.wall, banco.ms);
  banco.master.take_outbox();
  CHECK_EQ(banco.post("shortcuts",
                      R"({"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":1,"actions":[{"target":"luz","do":"off"}]}]})")
               .status,
           200);
  CHECK_EQ(banco.post("shortcut", R"({"id":"fumigar"})").status, 200);
  pc::HttpDispatchLedger ledger;
  pc::PendingHttp pending;
  for (auto &request : banco.master.take_outbox()) {
    if (request.purpose != HttpRequest::Purpose::COMMAND || request.output != "p/luz") continue;
    CHECK(request.command.cause.find("mantenimiento") != std::string::npos);
    CHECK(request.command.shortcut == nullptr);
    pending = ledger.prepare(std::move(request));
  }
  CHECK(pending != nullptr);
  if (!pending) return;
  // La orden de mantenimiento no lleva origen de atajo en Estado.
  const auto durante = banco.estado();
  for (JsonObjectConst output : durante["outputs"].as<JsonArrayConst>()) {
    if (output["key"] != "p/luz") continue;
    CHECK(output["command"]["cause"].as<std::string>().find("mantenimiento") != std::string::npos);
    CHECK(output["command"]["origin"].isNull());
    CHECK(output["command"]["origin_id"].isNull());
  }
  CHECK_EQ(banco.post("shortcut/stop", "{}").status, 200);
  ledger.invalidate_paused(banco.master.room());
  CHECK(pending->start(banco.master.room(), banco.ms));
}

// El corte de mantenimiento le gana siempre a un atajo que prende la luz (se corta para meter mano).
TEST_CASE("mantenimiento: le gana a un atajo con luz on, se active antes o despues") {
  for (const bool atajo_primero : {true, false}) {
    LucesConMantenimiento b;
    b.room.tick(cptest::at(10, 0), 1000);
    if (atajo_primero) {
      b.room.set_shortcut("revisar", "Revisar", {ShortcutAction{"luz", "on", 0}}, 1500, 600000U);
      b.room.tick(cptest::at(10, 0, 1), 2000);
      b.room.set_light_maintenance(true);
    } else {
      b.room.set_light_maintenance(true);
      b.room.tick(cptest::at(10, 0, 1), 2000);
      b.room.set_shortcut("revisar", "Revisar", {ShortcutAction{"luz", "on", 0}}, 2500, 600000U);
    }
    b.io.sent.clear();
    for (uint32_t t = 3000; t <= 10000; t += 1000) b.room.tick(cptest::at(10, 0, t / 1000), t);
    bool dim_off = false, prende = false;
    for (const auto &command : b.io.sent) {
      if (command.output == b.dim && command.kind == CommandKind::SWITCH && !command.on) dim_off = true;
      if ((command.output == b.dim || command.output == b.power) && command.on) prende = true;
    }
    Command del_dimmer;
    const bool cortado = dim_off || (b.room.sent_command(b.dim, del_dimmer) && !del_dimmer.on);
    CHECK(cortado);   // el atajo con luz on no frena el corte de mantenimiento
    CHECK(!prende);   // con el mantenimiento puesto no sale ningún ON
  }
}
