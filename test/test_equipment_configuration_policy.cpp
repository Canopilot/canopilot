// Operaciones de equipos ejercidas sin Master ni Store.
#include "harness.h"
#include "master_internal.h"
#include "fakes.h"
using namespace cp;
using namespace cp::detail;
namespace {
struct Effects : EquipmentConfigurationEffects {
  std::vector<std::string> trace;
  void persist_rules() override { trace.push_back("rules"); }
  void persist_controllers() override { trace.push_back("controllers"); }
  void persist_virtuals() override { trace.push_back("virtuals"); }
  void apply() override { trace.push_back("apply"); }
  void forget_signal(const std::string &key) override { trace.push_back("forget:" + key); }
  void probe_device(const Device &d) override { trace.push_back("probe:" + d.id); }
};
JsonDocument parse(const char *text) { JsonDocument d; CHECK(!deserializeJson(d, text)); return d; }
struct Config {
  DeviceRegistry devices;
  RoomSettings room;
  std::vector<Rule> rules;
  std::vector<ControllerConfig> controllers;
  std::vector<VirtualSensor> virtuals;
  EquipmentConfigurationState state{devices, room, rules, controllers, virtuals};
  DeviceGateway gateway{&devices};
  Effects effects;
  EquipmentConfirmation next;
  ConfigurationResult prepare(const char *text) {
    next = {};
    return prepare_device_confirmation(parse(text).as<JsonObjectConst>(), state, gateway, next);
  }
  // Confirmar sólo propone: instalar la propuesta es del master, acá se copia al estado de prueba.
  ConfigurationResult confirm(const char *text) {
    const auto result = prepare(text);
    if (result.status == 200) {
      devices = next.devices; room = next.room; rules = next.rules; controllers = next.controllers; virtuals = next.virtuals;
    }
    return result;
  }
};
}
TEST_CASE("equipment config policy: alta repetida y rotulos repetidos conservan claves y protecciones") {
  Config c;
  auto add = parse(R"({"id":"a","driver":"esphome","host":"192.0.2.1"})");
  CHECK_EQ(add_device(add.as<JsonObjectConst>(), c.devices, c.effects).status, 200);
  CHECK_EQ(add_device(add.as<JsonObjectConst>(), c.devices, c.effects).status, 400);
  CHECK_EQ(c.devices.devices().size(), 1U);
  c.devices.find("a")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.effects.trace.size(), 1U); CHECK_EQ(c.effects.trace[0], "probe:a");
  CHECK_EQ(c.confirm(R"({"id":"a","label":"Clima","links":[{"entity":"sensor/T","key":"p/temp","label":"Igual"},{"entity":"switch/S","key":"p/out","role":"extractor","label":"Igual","apagar_sin_dueno":false,"dimmable":false}]})").status, 200);
  CHECK(c.effects.trace == std::vector<std::string>{"probe:a"});
  CHECK(c.next.forget_signals == std::vector<std::string>({"p/temp", "p/vpd"}));
  c.effects.trace.clear();
  CHECK_EQ(c.confirm(R"({"id":"a","label":"Igual","links":[{"entity":"sensor/T","key":"p/temp"},{"entity":"switch/S","key":"p/out","role":"extractor"}]})").status, 200);
  CHECK_EQ(c.devices.find("a")->label, "Igual");
  const auto &links = c.devices.find("a")->links;
  CHECK_EQ(links[0].key, "p/temp"); CHECK_EQ(links[0].label, "Igual");
  CHECK_EQ(links[1].label, "Igual"); CHECK(!links[1].apagar_sin_dueno); CHECK(!links[1].dimmable);
  CHECK(c.effects.trace.empty());
  CHECK(c.next.forget_signals.empty());
  c.effects.trace.clear();
  CHECK_EQ(c.confirm(R"({"id":"a","label":"Otro","links":[{"entity":"sensor/T","key":"p/temp","label":false}]})").status, 400);
  CHECK_EQ(c.devices.find("a")->label, "Igual"); CHECK(c.effects.trace.empty());
}
TEST_CASE("equipment config policy: el alta parte ip:puerto y nunca guarda un host con dos puntos") {
  Config c;
  auto con_puerto = parse(R"({"id":"a","driver":"esphome","host":"127.0.0.1:9412"})");
  CHECK_EQ(add_device(con_puerto.as<JsonObjectConst>(), c.devices, c.effects).status, 200);
  CHECK_EQ(c.devices.find("a")->host, "127.0.0.1"); CHECK_EQ(c.devices.find("a")->port, 9412U);
  // El mismo equipo por ip:puerto o por host y puerto separados es uno solo.
  auto separado = parse(R"({"id":"b","driver":"esphome","host":"127.0.0.1","port":9412})");
  const auto repetido = add_device(separado.as<JsonObjectConst>(), c.devices, c.effects);
  CHECK_EQ(repetido.status, 400); CHECK(repetido.error.find("Ya hay un equipo en 127.0.0.1:9412") != std::string::npos);
  auto igual = parse(R"({"id":"c","driver":"shelly","host":"127.0.0.2:8080","port":8080})");
  CHECK_EQ(add_device(igual.as<JsonObjectConst>(), c.devices, c.effects).status, 200);
  CHECK_EQ(c.devices.find("c")->port, 8080U);
  auto choca = parse(R"({"id":"d","driver":"shelly","host":"127.0.0.3:8080","port":81})");
  CHECK_EQ(add_device(choca.as<JsonObjectConst>(), c.devices, c.effects).status, 400);
  for (const char *malo : {R"({"driver":"shelly","host":"10.0.0.1:"})", R"({"driver":"shelly","host":"10.0.0.1:abc"})",
                           R"({"driver":"shelly","host":"10.0.0.1:0"})", R"({"driver":"shelly","host":"10.0.0.1:70000"})",
                           R"({"driver":"shelly","host":"fe80::1"})", R"({"driver":"shelly","host":":80"})"}) {
    auto req = parse(malo);
    const auto r = add_device(req.as<JsonObjectConst>(), c.devices, c.effects);
    CHECK_EQ(r.status, 400); CHECK(r.error.find("driver o host no válidos") == std::string::npos);
  }
  CHECK_EQ(c.devices.devices().size(), 2U);
  for (const auto &d : c.devices.devices()) CHECK(d.host.find(':') == std::string::npos);
  CHECK(!c.devices.add_manual(DriverKind::ESPHOME, "10.9.9.9:80", "x"));
}
TEST_CASE("equipment config policy: el alta dice cual de las causas fallo") {
  Config c;
  const auto error = [&](const char *json) { auto r = parse(json); return add_device(r.as<JsonObjectConst>(), c.devices, c.effects).error; };
  CHECK(error(R"({"driver":"esphome","host":""})").find("Falta la IP") != std::string::npos);
  CHECK(error(R"({"driver":"esphome"})").find("Falta la IP") != std::string::npos);
  CHECK(error(R"({"driver":"raro","host":"10.0.0.1"})").find("tipo de equipo") != std::string::npos);
  auto ok = parse(R"({"id":"a","driver":"tasmota","host":"10.0.0.1"})");
  CHECK_EQ(add_device(ok.as<JsonObjectConst>(), c.devices, c.effects).status, 200);
  CHECK(error(R"({"driver":"tasmota","host":"10.0.0.1"})").find("Ya hay un equipo en 10.0.0.1:80") != std::string::npos);
}
TEST_CASE("equipment config policy: migracion de identidad diferenciada conserva slots sin editar rotulos") {
  Config c; c.room.point_slots["p"] = {"a", "B"}; c.room.point_names["p"] = "Medicion";
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.1", "a", 80));
  CHECK_EQ(c.prepare(R"({"id":"a","new_id":"b","links":[]})").status, 200);
  CHECK_EQ(c.room.point_slots.at("p").device, "a");  // el estado vigente no se toca
  CHECK_EQ(c.next.room.point_slots.at("p").device, "b");
  CHECK_EQ(c.next.room.point_slots.at("p").slot, "B");
  CHECK_EQ(c.next.room.point_names.at("p"), "Medicion");
  CHECK(c.next.references_changed);
  CHECK_EQ(c.prepare(R"({"id":"a","links":[]})").status, 200);
  CHECK(!c.next.references_changed);
  CHECK(c.effects.trace.empty());
}
TEST_CASE("equipment config policy: virtuales encadenados validan antes de cambiar referencias") {
  Config c; CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.1", "a", 80));
  CHECK_EQ(c.confirm(R"({"id":"a","links":[{"entity":"sensor/T","key":"p/temp"}]})").status, 200);
  auto req = parse(R"({"virtuals":[{"id":"v1","op":"max","points":["v2"]},{"id":"v2","op":"average","points":["p"]}]})");
  c.effects.trace.clear(); CHECK_EQ(update_virtuals(req.as<JsonObjectConst>(), c.state, c.effects).status, 200);
  CHECK(c.effects.trace == std::vector<std::string>({"virtuals", "apply"}));
  c.effects.trace.clear(); req["virtuals"][1]["points"][0] = "v1";
  CHECK_EQ(update_virtuals(req.as<JsonObjectConst>(), c.state, c.effects).status, 400);
  CHECK_EQ(c.virtuals[1].source.points[0], "p"); CHECK(c.effects.trace.empty());
  req["virtuals"][1]["points"][0] = "ausente";
  CHECK_EQ(update_virtuals(req.as<JsonObjectConst>(), c.state, c.effects).status, 400);
  CHECK_EQ(c.virtuals[1].source.points[0], "p"); CHECK(c.effects.trace.empty());
}

TEST_CASE("equipment config policy: funcion explicita antes de habilitar programa sin efectos al rechazar") {
  Config c; CHECK(c.devices.add_manual(DriverKind::TASMOTA, "192.0.2.10", "rele", 80)); c.devices.find("rele")->fw_project = "canopilot.riego";
  c.room.programs.resize(1); c.room.programs[0].enabled = true;
  const char *implicit = R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"zona1"}]})";
  const auto result = c.confirm(implicit);
  CHECK_EQ(result.status, 400);
  CHECK(result.error.find("el programa de la zona 1") != std::string::npos);
  CHECK(c.devices.find("rele")->status == DeviceStatus::NEW);
  CHECK(c.devices.find("rele")->links.empty()); CHECK(c.effects.trace.empty());
  const char *explicit_role = R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"zona1","funcion":"zona1"}]})";
  CHECK_EQ(c.confirm(explicit_role).status, 200);
  CHECK(c.effects.trace.empty());
  c.effects.trace.clear();
  CHECK_EQ(c.confirm(implicit).status, 200); // Ya era operativo: la repeticion conserva el contrato.
  c.effects.trace.clear();
  CHECK_EQ(c.confirm(R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"zona1","funcion":"zona2"}]})").status, 400);
  CHECK_EQ(c.devices.find("rele")->links[0].role, "zona1"); CHECK(c.effects.trace.empty());
}
TEST_CASE("equipment config policy: funcion explicita para ambiente sin salida y reemplazo del ultimo rol") {
  Config c; CHECK(c.devices.add_manual(DriverKind::TASMOTA, "192.0.2.10", "rele", 80)); c.devices.find("rele")->fw_project = "canopilot.potencia";
  ControllerConfig climate; climate.id = "clima"; climate.name = "Clima";
  // Aire ya no va en un relé: el segundo rol del ambiente es calefactor.
  climate.outputs = {{"extractor", Direction::LOWERS}, {"calefactor", Direction::RAISES}};
  c.controllers.push_back(climate);
  const char *implicit = R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"extractor"}]})";
  CHECK_EQ(c.confirm(implicit).status, 400); CHECK(c.effects.trace.empty());
  CHECK_EQ(c.confirm(R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"extractor","funcion":"extractor"}]})").status, 200);
  c.effects.trace.clear();
  // El payload reemplaza extractor por calefactor: el ambiente ya tenia salida y sigue teniendola.
  CHECK_EQ(c.confirm(R"({"id":"rele","links":[{"entity":"POWER","key":"rele/out","role":"calefactor"}]})").status, 200);
  CHECK(c.devices.add_manual(DriverKind::TASMOTA, "192.0.2.11", "otro", 80)); c.devices.find("otro")->fw_project = "canopilot.potencia";
  c.effects.trace.clear();
  CHECK_EQ(c.confirm(R"({"id":"otro","links":[{"entity":"POWER","key":"otro/out","role":"extractor"}]})").status, 200);
}

TEST_CASE("equipment config policy: familia potencia rechaza zona y riego rechaza extractor") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.20", "pot", 80)); c.devices.find("pot")->fw_project = "canopilot.potencia";
  const auto zona = c.confirm(R"({"id":"pot","links":[{"entity":"switch/Salida 6","key":"pot/out6","role":"zona1"}]})");
  CHECK_EQ(zona.status, 400);
  CHECK(zona.error.find("ese rol no corresponde a un equipo de potencia") != std::string::npos);
  CHECK_EQ(c.confirm(R"({"id":"pot","links":[{"entity":"switch/Salida 6","key":"pot/out6","role":"zona2"}]})").status, 400);
  CHECK(c.devices.find("pot")->links.empty()); CHECK(c.effects.trace.empty());
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.21", "rie", 80)); c.devices.find("rie")->fw_project = "canopilot.riego";
  const auto extractor = c.confirm(R"({"id":"rie","links":[{"entity":"switch/Salida 1","key":"rie/out1","role":"extractor"}]})");
  CHECK_EQ(extractor.status, 400);
  CHECK(extractor.error.find("ese rol no corresponde a un equipo de riego") != std::string::npos);
  CHECK(c.devices.find("rie")->links.empty()); CHECK(c.effects.trace.empty());
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.22", "rs", 80)); c.devices.find("rs")->fw_project = "canopilot.riego";
  CHECK_EQ(c.confirm(R"({"id":"rs","links":[{"entity":"sensor/T","key":"rs/temp"}]})").status, 200); // sensores no se rechazan por familia
}

TEST_CASE("equipment config policy: familia viene del proyecto del firmware y kind contradictorio se rechaza") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.30", "dh", 80)); c.devices.find("dh")->fw_project = "canopilot.potencia";
  // Sin kind en el request, el proyecto decide: potencia no rechaza deshumidificador.
  CHECK_EQ(c.confirm(R"({"id":"dh","links":[{"entity":"switch/Deshumidificador","key":"dh/out","role":"deshumidificador"}]})").status, 200);
  CHECK_EQ(c.confirm(R"({"id":"dh","kind":"riego","links":[{"entity":"switch/Deshumidificador","key":"dh/out","role":"deshumidificador"}]})").status, 400);
  CHECK_EQ(c.devices.find("dh")->links.size(), 1U);
}

TEST_CASE("equipment config policy: sin proyecto la familia sale del kind en minuscula y sin familia no se valida por familia") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.40", "kp", 80));
  CHECK_EQ(c.confirm(R"({"id":"kp","kind":"Potencia","links":[{"entity":"switch/S","key":"kp/out","role":"extractor"}]})").status, 200);
  CHECK(c.devices.find("kp")->kind == "potencia");
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.41", "sf", 80));
  CHECK_EQ(c.confirm(R"({"id":"sf","links":[{"entity":"switch/S","key":"sf/out","role":"extractor"}]})").status, 200); // sin familia conocida: se acepta
  CHECK_EQ(c.devices.find("sf")->links.size(), 1U);
  CHECK_EQ(c.confirm(R"({"id":"sf","links":[{"entity":"sensor/T","key":"sf/temp"}]})").status, 200); // sólo sensores: no se exige familia
}

TEST_CASE("equipment config policy: entidades reservadas de potencia: valvula CO2, lamparas y luces") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.50", "sen", 80));
  CHECK_EQ(c.confirm(R"({"id":"sen","links":[{"entity":"sensor/CO2","key":"sen/co2"}]})").status, 200);
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.51", "v1", 80)); c.devices.find("v1")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.confirm(R"({"id":"v1","links":[{"entity":"switch/Valvula CO2","key":"v1/valvula","role":"","apagar_sin_dueno":false}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"v1","links":[{"entity":"switch/Valvula CO2","key":"v1/valvula","role":"","apagar_sin_dueno":true}]})").status, 200);
  // co2_valvula exige que el equipo publique el ajuste; sin el ajuste se rechaza aunque el sensor de CO2 exista.
  CHECK_EQ(c.confirm(R"({"id":"v1","links":[{"entity":"switch/Valvula CO2","key":"v1/valvula","role":"co2_valvula"}]})").status, 400);
  cptest::FakeIo io; Room room(&io, nullptr, nullptr);
  c.gateway.on_esphome_event("v1", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, room, WallTime{}, 0);
  CHECK_EQ(c.confirm(R"({"id":"v1","links":[{"entity":"switch/Valvula CO2","key":"v1/valvula","role":"co2_valvula"}]})").status, 200);
  // Salida común como válvula: sólo con «Salida N max prendido» entre 1 y 60 s y apagado sin dueño.
  {
    CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.60", "v3", 80)); c.devices.find("v3")->fw_project = "canopilot.potencia";
    const char *sal = R"({"id":"v3","links":[{"entity":"switch/Salida 10","key":"v3/s10","role":"co2_valvula","apagar_sin_dueno":true}]})";
    CHECK_EQ(c.confirm(sal).status, 400);  // sin tope por pulso publicado
    auto tope = [&](int s) {
      c.gateway.on_esphome_event("v3", SseEvent{"state", std::string(R"({"id":"number/Salida 10 max prendido","name":"Salida 10 max prendido","state":")") +
          std::to_string(s) + R"( s","value":)" + std::to_string(s) + R"(,"min_value":"0","max_value":"86400","step":"1","uom":"s","entity_category":1})", ""}, room, WallTime{}, 0);
    };
    tope(0);
    CHECK_EQ(c.confirm(sal).status, 400);  // 0 = sin tope
    tope(120);
    CHECK_EQ(c.confirm(sal).status, 400);  // tope demasiado largo
    tope(30);
    CHECK_EQ(c.confirm(R"({"id":"v3","links":[{"entity":"switch/Salida 10","key":"v3/s10","role":"co2_valvula","apagar_sin_dueno":false}]})").status, 400);
    CHECK_EQ(c.confirm(R"({"id":"v3","links":[{"entity":"switch/Salida 10","key":"v3/s10","role":"co2","apagar_sin_dueno":true}]})").status, 400);
    CHECK_EQ(c.confirm(sal).status, 200);
    // Con el select de puerto, el switch/Valvula CO2 sin rol es la misma válvula: no se guarda aparte.
    const char *con_valvula = R"({"id":"v3","links":[{"entity":"switch/Salida 10","key":"v3/s10","role":"co2_valvula","apagar_sin_dueno":true},{"entity":"switch/Valvula CO2","key":"v3/valv","apagar_sin_dueno":true}]})";
    CHECK_EQ(c.confirm(con_valvula).status, 200);
    CHECK_EQ(c.devices.find("v3")->links.size(), 2u);  // sin el select, se guardan los dos
    c.gateway.on_esphome_event("v3", SseEvent{"state", R"({"id":"select/Puerto de la válvula CO2","name":"Puerto de la válvula CO2","state":"CH7","option":["CH7","CH10"],"entity_category":1})", ""}, room, WallTime{}, 0);
    CHECK_EQ(c.confirm(con_valvula).status, 200);
    CHECK_EQ(c.devices.find("v3")->links.size(), 1u);
    CHECK(c.devices.find("v3")->links[0].entity == "switch/Salida 10");
  }
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.52", "v2", 80)); c.devices.find("v2")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.confirm(R"({"id":"v2","links":[{"entity":"switch/Salida 6","key":"v2/out6","role":"co2"}]})").status, 400);
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.53", "lam", 80)); c.devices.find("lam")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.confirm(R"({"id":"lam","links":[{"entity":"switch/Lámparas","key":"lam/out","role":"luz"}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"lam","links":[{"entity":"switch/Lámparas","key":"lam/out","role":""}]})").status, 200);
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.54", "luc", 80)); c.devices.find("luc")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.confirm(R"({"id":"luc","links":[{"entity":"switch/Luces","key":"luc/out","role":"calefactor"}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"luc","links":[{"entity":"switch/Luces","key":"luc/out","role":"luz"}]})").status, 200);
  CHECK_EQ(c.confirm(R"({"id":"luc","links":[{"entity":"light/Dimmer","key":"luc/dim","role":"calefactor"}]})").status, 400);
  // La válvula de gas se valida aunque el equipo no tenga familia conocida (sin proyecto ni kind).
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.55", "vsf", 80));
  CHECK_EQ(c.confirm(R"({"id":"vsf","links":[{"entity":"switch/Valvula CO2","key":"vsf/valvula","role":"ventilador"}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"vsf","links":[{"entity":"switch/Valvula CO2","key":"vsf/valvula","role":"co2_valvula"}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"vsf","links":[{"entity":"switch/Valvula CO2","key":"vsf/valvula","role":"","apagar_sin_dueno":false}]})").status, 400);
  CHECK_EQ(c.confirm(R"({"id":"vsf","links":[{"entity":"switch/Valvula CO2","key":"vsf/valvula","role":"","apagar_sin_dueno":true}]})").status, 200);
}

TEST_CASE("equipment config policy: dimmable y rotulo de light se conservan al reconfirmar sin el campo") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.60", "dim", 80)); c.devices.find("dim")->fw_project = "canopilot.potencia";
  CHECK_EQ(c.confirm(R"({"id":"dim","links":[{"entity":"light/Luz","key":"dim/luz","role":"luz","dimmable":true,"label":"Techo"}]})").status, 200);
  CHECK_EQ(c.confirm(R"({"id":"dim","links":[{"entity":"light/Luz","key":"dim/luz","role":"luz"}]})").status, 200);
  const auto &link = c.devices.find("dim")->links[0];
  CHECK(link.dimmable); CHECK_EQ(link.label, "Techo");
}

TEST_CASE("valvula CO2: co2 y co2_valvula piden el tope por hora y se guardan tal cual") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.80", "sen", 80));
  CHECK_EQ(c.confirm(R"({"id":"sen","links":[{"entity":"sensor/CO2","key":"sen/co2"}]})").status, 200);
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.81", "v", 80));
  c.devices.find("v")->fw_project = "canopilot.potencia";
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  const char *como_co2 = R"({"id":"v","links":[{"entity":"switch/Valvula CO2","key":"v/valvula","role":"co2"}]})";
  const char *como_valvula = R"({"id":"v","links":[{"entity":"switch/Valvula CO2","key":"v/valvula","role":"co2_valvula"}]})";
  for (const char *pedido : {como_co2, como_valvula}) {
    const auto resultado = c.confirm(pedido);
    CHECK_EQ(resultado.status, 400);
    CHECK(resultado.error.find("CO2 tope por hora") != std::string::npos);
  }
  c.gateway.on_esphome_event("v", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})", ""}, room, WallTime{}, 0);
  CHECK_EQ(c.confirm(como_co2).status, 200);
  CHECK_EQ(c.devices.find("v")->links.at(0).role, std::string("co2"));
  CHECK_EQ(c.confirm(como_valvula).status, 200);
  CHECK_EQ(c.devices.find("v")->links.at(0).role, std::string("co2_valvula"));
}

TEST_CASE("salida N de potencia: con tope de pulso y apagado sin dueno admite co2_valvula y rechaza co2") {
  Config c;
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.82", "sen", 80));
  CHECK_EQ(c.confirm(R"({"id":"sen","links":[{"entity":"sensor/CO2","key":"sen/co2"}]})").status, 200);
  CHECK(c.devices.add_manual(DriverKind::ESPHOME, "192.0.2.83", "p", 80));
  c.devices.find("p")->fw_project = "canopilot.potencia";
  cptest::FakeIo io;
  Room room(&io, nullptr, nullptr);
  c.gateway.on_esphome_event("p", SseEvent{"state", R"({"id":"number/Salida 7 max prendido","name":"Salida 7 max prendido","state":"30 s","value":30,"min_value":"0","max_value":"86400","step":"1","uom":"s","entity_category":1})", ""}, room, WallTime{}, 0);
  const char *como_co2 = R"({"id":"p","links":[{"entity":"switch/Salida 7","key":"p/s7","role":"co2","apagar_sin_dueno":true}]})";
  const char *como_valvula = R"({"id":"p","links":[{"entity":"switch/Salida 7","key":"p/s7","role":"co2_valvula","apagar_sin_dueno":true}]})";
  const auto rechazado = c.confirm(como_co2);
  CHECK_EQ(rechazado.status, 400);
  CHECK(rechazado.error.find("el rol co2 va en switch/Valvula CO2") != std::string::npos);
  CHECK(c.devices.find("p")->links.empty());
  CHECK_EQ(c.confirm(como_valvula).status, 200);
  CHECK_EQ(c.devices.find("p")->links.at(0).role, std::string("co2_valvula"));
  CHECK(c.devices.find("p")->links.at(0).apagar_sin_dueno);
}
