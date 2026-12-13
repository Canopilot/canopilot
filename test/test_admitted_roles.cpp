// Roles que cada entidad admite, con la misma política que confirmar.
// Salvo co2 en switch/Valvula CO2: la lista no lo publica y confirmarlo sigue igual.
// El listado no se guarda: sale sólo en GET /devices.
#include "configured_store.h"
#include "harness.h"
#include "master_internal.h"
#include "fakes.h"
#include <ArduinoJson.h>
#include <map>
#include <string>

using namespace cp;
using namespace cp::detail;

namespace {
std::string join(const std::vector<std::string> &roles) {
  std::string s;
  for (size_t i = 0; i < roles.size(); ++i) {
    if (i != 0) s += ",";
    s += roles[i];
  }
  return s;
}

bool tiene_rol(const std::string &lista, const char *rol) {
  const std::string s = "," + lista + ",";
  return s.find(std::string(",") + rol + ",") != std::string::npos;
}

const char *kPotenciaSalida = "luz,deshumidificador,humidificador,calefactor,extractor,ventilador,otro";
const char *kPotenciaPulso = "luz,deshumidificador,humidificador,calefactor,extractor,ventilador,co2_valvula,otro";
const char *kRiegoSalida = "bomba,zona1,zona2,zona3,zona4,zona5,zona6,zona7,zona8,otro";

struct Banco {
  DeviceRegistry devices;
  RoomSettings room;
  std::vector<Rule> rules;
  std::vector<ControllerConfig> controllers;
  std::vector<VirtualSensor> virtuals;
  EquipmentConfigurationState state{devices, room, rules, controllers, virtuals};
  DeviceGateway gateway{&devices};
  EquipmentConfirmation next;
  int host{80};
  ConfigurationResult confirm(const char *text) {
    JsonDocument doc;
    CHECK(!deserializeJson(doc, text));
    next = {};
    const auto result = prepare_device_confirmation(doc.as<JsonObjectConst>(), state, gateway, next);
    if (result.status == 200) {
      devices = next.devices;
      room = next.room;
      rules = next.rules;
      controllers = next.controllers;
      virtuals = next.virtuals;
    }
    return result;
  }
  Device &alta(const char *id, const char *proyecto = "") {
    CHECK(devices.add_manual(DriverKind::ESPHOME, "192.0.2." + std::to_string(host++), id, 80));
    Device &d = *devices.find(id);
    if (proyecto[0] != '\0') d.fw_project = proyecto;
    return d;
  }
  std::map<std::string, std::vector<std::string>> roles(const char *id, const char *entity) {
    return admitted_roles(*devices.find(id), entity, gateway);
  }
  void pulso(const char *id, int seconds) {
    cptest::FakeIo io;
    Room room(&io, nullptr, nullptr);
    const std::string json = std::string(R"({"id":"number/Salida 1 max prendido","name":"Salida 1 max prendido","state":")") +
                             std::to_string(seconds) + R"( s","value":)" + std::to_string(seconds) +
                             R"(,"min_value":"0","max_value":"86400","step":"1","uom":"s","entity_category":1})";
    gateway.on_esphome_event(id, SseEvent{"state", json, ""}, room, WallTime{}, 0);
  }
};

struct ConfigStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  unsigned writes{0};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    ++writes;
    data[key] = value;
    return true;
  }
};

ApiResponse api(Master &m, const char *method, const char *path, const std::string &body = "") {
  return m.api(method, std::string("/cp/api/") + path, "", body, cptest::at(10, 0), 1000);
}
JsonDocument parse(const std::string &s) {
  JsonDocument d;
  CHECK(!deserializeJson(d, s));
  return d;
}
std::string roles_de(JsonVariantConst v) {
  if (!v.is<JsonArrayConst>()) return "<no>";
  std::string s;
  for (JsonVariantConst r : v.as<JsonArrayConst>()) {
    if (!s.empty()) s += ",";
    s += r.as<std::string>();
  }
  return s;
}
JsonObjectConst device_por_id(JsonDocument &doc, const char *id) {
  for (JsonObjectConst d : doc["devices"].as<JsonArrayConst>())
    if (d["id"].is<const char *>() && std::string(d["id"].as<const char *>()) == id) return d;
  CHECK(false);
  return JsonObjectConst();
}
}  // namespace

TEST_CASE("admitted roles: un binario renombrado admite flujo y un sensor numerico con ese nombre no") {
  Banco b;
  b.alta("bin", "canopilot.potencia");
  CHECK_EQ(b.confirm(R"({"id":"bin","links":[{"entity":"binary_sensor/Contador","key":"bin/door","role":"flujo"}]})").status, 200);
  const auto bin = b.roles("bin", "binary_sensor/Contador");
  CHECK_EQ(bin.size(), 1u);
  CHECK_EQ(join(bin.at("")), "puerta,falla,flujo");

  b.alta("num", "canopilot.potencia");
  const auto rechazo = b.confirm(R"({"id":"num","links":[{"entity":"sensor/flujo de agua","key":"num/temp","role":"flujo"}]})");
  CHECK_EQ(rechazo.status, 400);
  CHECK(rechazo.error.find("no corresponde") != std::string::npos);
  const auto num = b.roles("num", "sensor/flujo de agua");
  CHECK_EQ(num.size(), 2u);
  CHECK_EQ(join(num.at("")), "");
  CHECK_EQ(join(num.at("/lux")), "luz_sensor");
  CHECK(num.count("potencia") == 0);
}

TEST_CASE("admitted roles: luz_sensor sigue la unidad observada o la clave de descubrimiento, no el nombre") {
  Banco b;
  std::string unidad = "queda";
  CHECK_EQ(climate_discovery_key("sensor/Luz clima_bh1750_23", "", &unidad), "bh1750_23/lux");
  CHECK_EQ(unidad, "lx");
  unidad = "queda";
  CHECK_EQ(climate_discovery_key("sensor/Luz clima_bh1750_23", "°C", &unidad), "");
  CHECK_EQ(unidad, "queda");
  CHECK_EQ(climate_discovery_key("sensor/Luz ambiente", "", nullptr), "");
  CHECK_EQ(climate_discovery_key("sensor/Temperatura clima_sht3x_44", "", &unidad), "sht3x_44/temp");
  CHECK_EQ(unidad, "°C");

  b.alta("lx");
  b.devices.saw_entity("lx", "sensor/Luz ambiente", "lx");
  CHECK_EQ(b.confirm(R"({"id":"lx","links":[{"entity":"sensor/Luz ambiente","key":"custom/light","role":"luz_sensor"}]})").status, 200);
  CHECK_EQ(join(b.roles("lx", "sensor/Luz ambiente").at("")), "luz_sensor");

  b.alta("c");
  b.devices.saw_entity("c", "sensor/Luz ambiente", "°C");
  CHECK_EQ(b.confirm(R"({"id":"c","links":[{"entity":"sensor/Luz ambiente","key":"bh1750_23/lux","role":"luz_sensor"}]})").status, 400);
  CHECK_EQ(join(b.roles("c", "sensor/Luz ambiente").at("")), "");

  b.alta("sin");
  b.devices.saw_entity("sin", "sensor/Luz ambiente");
  CHECK_EQ(b.confirm(R"({"id":"sin","links":[{"entity":"sensor/Luz ambiente","key":"custom/light","role":"luz_sensor"}]})").status, 400);
  CHECK_EQ(join(b.roles("sin", "sensor/Luz ambiente").at("")), "");

  b.alta("desc");
  b.devices.saw_entity("desc", "sensor/Luz clima_bh1750_23");
  CHECK_EQ(b.confirm(R"({"id":"desc","links":[{"entity":"sensor/Luz clima_bh1750_23","key":"bh1750_23/lux","role":"luz_sensor"}]})").status, 200);
  CHECK_EQ(join(b.roles("desc", "sensor/Luz clima_bh1750_23").at("")), "luz_sensor");

  b.alta("mal");
  b.devices.saw_entity("mal", "sensor/Luz clima_bh1750_23", "°C");
  CHECK_EQ(join(b.roles("mal", "sensor/Luz clima_bh1750_23").at("")), "");

  b.alta("clave");
  b.devices.saw_entity("clave", "sensor/Luz clima_bh1750_23");
  b.devices.find("clave")->links.push_back(EntityLink{"sensor/Luz clima_bh1750_23", "custom/light", ""});
  CHECK_EQ(join(b.roles("clave", "sensor/Luz clima_bh1750_23").at("")), "");

  b.alta("temp");
  b.devices.saw_entity("temp", "sensor/Temperatura clima_sht3x_44");
  CHECK_EQ(join(b.roles("temp", "sensor/Temperatura clima_sht3x_44").at("")), "");
}

TEST_CASE("admitted roles: un rol historico sigue guardado y no entra en la lista") {
  Banco b;
  b.alta("out", "canopilot.potencia");
  CHECK_EQ(b.confirm(R"({"id":"out","links":[{"entity":"switch/Salida 1","key":"out/s1","role":"legado"}]})").status, 200);
  CHECK_EQ(b.confirm(R"({"id":"out","links":[{"entity":"switch/Salida 1","key":"out/s1","role":"legado"}]})").status, 200);
  CHECK_EQ(b.devices.find("out")->links[0].role, "legado");
  CHECK_EQ(join(b.roles("out", "switch/Salida 1").at("potencia")), kPotenciaSalida);
  CHECK(join(b.roles("out", "switch/Salida 1").at("potencia")).find("legado") == std::string::npos);

  b.alta("sen");
  CHECK_EQ(b.confirm(R"({"id":"sen","links":[{"entity":"sensor/T","key":"sen/temp","role":""}]})").status, 200);
  b.devices.find("sen")->links[0].role = "legado";
  CHECK_EQ(b.devices.find("sen")->links[0].role, "legado");
  CHECK_EQ(join(b.roles("sen", "sensor/T").at("")), "");
}

TEST_CASE("admitted roles: el master publica cuando luz_sensor depende de la clave") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.45", "lux", false, 1000);
  m.registry().saw_entity("lux", "sensor/Luz lateral");
  m.registry().saw_entity("lux", "sensor/Luz clima_bh1750_23");
  m.registry().saw_entity("lux", "sensor/Luz con unidad", "lx");
  m.registry().saw_entity("lux", "sensor/Temperatura", "°C");
  m.registry().saw_entity("lux", "binary_sensor/Puerta");

  auto doc = parse(api(m, "GET", "devices").body);
  const auto roles = device_por_id(doc, "lux")["admitted_roles"];
  CHECK_EQ(roles_de(roles["sensor/Luz lateral"][""]), "");
  CHECK_EQ(roles_de(roles["sensor/Luz lateral"]["/lux"]), "luz_sensor");
  CHECK_EQ(roles_de(roles["sensor/Luz clima_bh1750_23"][""]), "luz_sensor");
  CHECK_EQ(roles_de(roles["sensor/Luz clima_bh1750_23"]["/lux"]), "luz_sensor");
  CHECK_EQ(roles_de(roles["sensor/Luz con unidad"][""]), "luz_sensor");
  CHECK(roles["sensor/Luz con unidad"]["/lux"].isNull());
  CHECK(roles["sensor/Temperatura"]["/lux"].isNull());
  CHECK(roles["binary_sensor/Puerta"]["/lux"].isNull());

  CHECK_EQ(api(m, "POST", "devices/confirm",
               R"({"id":"lux","links":[{"entity":"sensor/Luz lateral","key":"lux/entrada/temp","role":"luz_sensor"}]})").status, 400);
  CHECK_EQ(api(m, "POST", "devices/confirm",
               R"({"id":"lux","links":[{"entity":"sensor/Luz lateral","key":"lux/entrada/lux","role":"luz_sensor"}]})").status, 200);
}

TEST_CASE("admitted roles: familia, valvula y tope de pulso filtran el mismo catalogo que confirmar") {
  Banco b;
  b.alta("pot", "canopilot.potencia");
  CHECK_EQ(join(b.roles("pot", "switch/Salida 1").at("potencia")), kPotenciaSalida);
  CHECK_EQ(b.roles("pot", "switch/Salida 1").size(), 1u);
  b.pulso("pot", 30);
  const auto con30 = join(b.roles("pot", "switch/Salida 1").at("potencia"));
  CHECK_EQ(con30, kPotenciaPulso);
  CHECK(!tiene_rol(con30, "co2"));
  CHECK(tiene_rol(con30, "co2_valvula"));
  b.pulso("pot", 0);
  CHECK_EQ(join(b.roles("pot", "switch/Salida 1").at("potencia")), kPotenciaSalida);
  b.pulso("pot", 1);
  const auto con1 = join(b.roles("pot", "switch/Salida 1").at("potencia"));
  CHECK_EQ(con1, kPotenciaPulso);
  CHECK(!tiene_rol(con1, "co2"));
  b.pulso("pot", 60);
  CHECK_EQ(join(b.roles("pot", "switch/Salida 1").at("potencia")), kPotenciaPulso);
  b.pulso("pot", 61);
  CHECK_EQ(join(b.roles("pot", "switch/Salida 1").at("potencia")), kPotenciaSalida);

  b.alta("rie", "canopilot.riego");
  CHECK_EQ(join(b.roles("rie", "switch/Salida 1").at("riego")), kRiegoSalida);

  b.alta("val", "canopilot.potencia");
  const auto sin_ajuste = b.confirm(R"({"id":"val","links":[{"entity":"switch/Valvula CO2","key":"val/v","role":"co2_valvula"}]})");
  CHECK_EQ(sin_ajuste.status, 400);
  CHECK(sin_ajuste.error.find("CO2 tope por hora") != std::string::npos);
  const auto sin_co2 = b.confirm(R"({"id":"val","links":[{"entity":"switch/Valvula CO2","key":"val/v","role":"co2"}]})");
  CHECK_EQ(sin_co2.status, 400);
  CHECK(sin_co2.error.find("CO2 tope por hora") != std::string::npos);
  const auto valvula = join(b.roles("val", "switch/Valvula CO2").at("potencia"));
  CHECK_EQ(valvula, "co2_valvula");
  CHECK(!tiene_rol(valvula, "co2"));

  b.alta("lam", "canopilot.potencia");
  const auto lamparas = b.roles("lam", "switch/Lámparas");
  CHECK_EQ(lamparas.size(), 1u);
  CHECK_EQ(join(lamparas.at("potencia")), "");
  CHECK_EQ(join(b.roles("lam", "switch/Luces").at("potencia")), "luz,otro");
  CHECK_EQ(join(b.roles("lam", "light/Dimmer").at("potencia")), "luz,otro");

  b.alta("nuevo");
  const auto ambos = b.roles("nuevo", "switch/Salida 1");
  CHECK_EQ(ambos.size(), 2u);
  CHECK_EQ(join(ambos.at("potencia")), kPotenciaSalida);
  CHECK_EQ(join(ambos.at("riego")), kRiegoSalida);

  Device &firme = b.alta("firme");
  firme.status = DeviceStatus::CONFIRMED;
  firme.kind = "Riego";
  CHECK_EQ(b.roles("firme", "switch/Salida 1").size(), 1u);
  CHECK_EQ(join(b.roles("firme", "switch/Salida 1").at("riego")), kRiegoSalida);

  Device &manda = b.alta("manda", "canopilot.potencia");
  manda.status = DeviceStatus::CONFIRMED;
  manda.kind = "riego";
  CHECK_EQ(b.roles("manda", "switch/Salida 1").size(), 1u);
  CHECK_EQ(join(b.roles("manda", "switch/Salida 1").at("potencia")), kPotenciaSalida);

  b.alta("btn", "canopilot.potencia");
  CHECK_EQ(join(b.roles("btn", "button/Calibrar").at("")), "");
  CHECK_EQ(join(b.roles("btn", "binary_sensor/Contador").at("")), "puerta,falla,flujo");

  Device &zb = b.alta("zb");
  zb.driver = DriverKind::ZIGBEE2MQTT;
  zb.zigbee_entities.push_back(ZigbeeEntity{"iluminacion", false, "lx", "", ""});
  zb.zigbee_entities.push_back(ZigbeeEntity{"contacto", false, "", "ON", "OFF"});
  CHECK_EQ(join(b.roles("zb", "iluminacion").at("")), "luz_sensor");
  CHECK_EQ(join(b.roles("zb", "contacto").at("")), "puerta,falla,flujo");
}

TEST_CASE("admitted roles: la valvula no publica co2 y confirmarlo por API sigue igual") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "val", false, 1000);
  m.registry().find("val")->fw_project = "canopilot.potencia";
  m.registry().saw_entity("val", "switch/Valvula CO2");
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.41", "sen", false, 1000);

  const auto sin = api(m, "POST", "devices/confirm",
                       R"({"id":"val","links":[{"entity":"switch/Valvula CO2","key":"val/v","role":"co2"}]})");
  CHECK_EQ(sin.status, 400);
  CHECK(sin.body.find("CO2 tope por hora") != std::string::npos);
  auto antes = parse(api(m, "GET", "devices").body);
  const auto lista_sin = roles_de(device_por_id(antes, "val")["admitted_roles"]["switch/Valvula CO2"]["potencia"]);
  CHECK_EQ(lista_sin, "co2_valvula");
  CHECK(!tiene_rol(lista_sin, "co2"));

  CHECK_EQ(api(m, "POST", "devices/confirm",
               R"({"id":"sen","links":[{"entity":"sensor/CO2","key":"sen/co2","role":""}]})").status, 200);
  m.on_esphome_event("val", SseEvent{"state",
      R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"500 ppm","value":500,"min_value":"0","max_value":"5000","step":"1","uom":"ppm","entity_category":1})",
      ""}, cptest::at(10, 0), 1000);
  const auto con = api(m, "POST", "devices/confirm",
                      R"({"id":"val","links":[{"entity":"switch/Valvula CO2","key":"val/v","role":"co2"}]})");
  CHECK_EQ(con.status, 200);
  auto despues = parse(api(m, "GET", "devices").body);
  const auto val = device_por_id(despues, "val");
  const auto lista = roles_de(val["admitted_roles"]["switch/Valvula CO2"]["potencia"]);
  CHECK_EQ(lista, "co2_valvula");
  CHECK(!tiene_rol(lista, "co2"));
  bool guardado = false;
  for (JsonObjectConst link : val["links"].as<JsonArrayConst>())
    if (link["entity"].is<const char *>() && std::string(link["entity"].as<const char *>()) == "switch/Valvula CO2")
      guardado = link["role"].is<const char *>() && std::string(link["role"].as<const char *>()) == "co2";
  CHECK(guardado);
}

TEST_CASE("admitted roles: GET /devices los publica y el guardado y el respaldo no") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.10", "otro", false, 1000);
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.11", "pot", false, 1000);
  m.registry().find("pot")->fw_project = "canopilot.potencia";
  m.registry().saw_entity("pot", "binary_sensor/Contador");
  m.registry().saw_entity("pot", "sensor/Luz clima_bh1750_23");
  m.registry().saw_entity("pot", "sensor/flujo de agua");
  m.registry().saw_entity("pot", "switch/Salida 1");
  m.registry().saw_entity("pot", "switch/Lámparas");
  m.registry().saw_entity("pot", "switch/Valvula CO2");
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"pot","links":[
    {"entity":"switch/Salida 1","key":"pot/s1","role":"legado"},
    {"entity":"switch/Extra","key":"pot/extra","role":"extractor"}]})").status, 200);

  auto body = parse(api(m, "GET", "devices").body);
  const auto pot = device_por_id(body, "pot");
  CHECK(pot["admitted_roles"].is<JsonObjectConst>());
  const auto tabla = pot["admitted_roles"].as<JsonObjectConst>();
  CHECK_EQ(roles_de(tabla["binary_sensor/Contador"][""]), "puerta,falla,flujo");
  CHECK_EQ(roles_de(tabla["sensor/Luz clima_bh1750_23"][""]), "luz_sensor");
  CHECK_EQ(roles_de(tabla["sensor/flujo de agua"][""]), "");
  CHECK_EQ(roles_de(tabla["switch/Salida 1"]["potencia"]), kPotenciaSalida);
  CHECK_EQ(roles_de(tabla["switch/Lámparas"]["potencia"]), "");
  CHECK_EQ(roles_de(tabla["switch/Valvula CO2"]["potencia"]), "co2_valvula");
  CHECK(!tiene_rol(roles_de(tabla["switch/Valvula CO2"]["potencia"]), "co2"));
  CHECK_EQ(roles_de(tabla["switch/Extra"]["potencia"]), kPotenciaSalida);
  bool legado = false;
  for (JsonObjectConst link : pot["links"].as<JsonArrayConst>())
    if (link["entity"].is<const char *>() && std::string(link["entity"].as<const char *>()) == "switch/Salida 1")
      legado = link["role"].is<const char *>() && std::string(link["role"].as<const char *>()) == "legado";
  CHECK(legado);

  CHECK(s.writes > 0);
  CHECK(s.data.count("devices") == 1);
  CHECK(s.data["devices"].find("legado") != std::string::npos);
  CHECK(s.data["devices"].find("admitted_roles") == std::string::npos);
  const auto backup = api(m, "GET", "backup").body;
  CHECK(backup.find("legado") != std::string::npos);
  CHECK(backup.find("admitted_roles") == std::string::npos);
}

// La función Aire maneja el aire por IR (modo y consigna). Va en la salida del nodo Aire (switch/Aire)
// o en un climate/ de cualquier ESPHome; nunca en un relé, un enchufe ni un switch genérico. El nodo de la sala real no
// tiene kind: se reconoce por su salida.
TEST_CASE("admitted roles: aire va solo en un equipo Aire por IR") {
  Banco b;
  b.alta("pot", "canopilot.potencia");
  CHECK(!tiene_rol(join(b.roles("pot", "switch/Salida 1").at("potencia")), "aire"));
  const auto rele = b.confirm(R"({"id":"pot","links":[{"entity":"switch/Salida 1","key":"pot/s1","role":"aire"}]})");
  CHECK_EQ(rele.status, 400);
  CHECK(rele.error.find("equipo Aire") != std::string::npos);

  b.alta("gen");
  for (const auto &familia : b.roles("gen", "switch/Relay")) CHECK(!tiene_rol(join(familia.second), "aire"));
  CHECK_EQ(b.confirm(R"({"id":"gen","links":[{"entity":"switch/Relay","key":"gen/r","role":"aire"}]})").status, 400);

  CHECK(b.devices.add_manual(DriverKind::SHELLY, "192.0.2.200", "enchufe", 80));
  for (const auto &familia : b.roles("enchufe", "switch:0")) CHECK(!tiene_rol(join(familia.second), "aire"));
  CHECK_EQ(b.confirm(R"({"id":"enchufe","links":[{"entity":"switch:0","key":"enchufe/s","role":"aire"}]})").status, 400);

  b.alta("cp-aire");
  CHECK(tiene_rol(join(b.roles("cp-aire", "switch/Aire").at("potencia")), "aire"));
  CHECK_EQ(b.confirm(R"({"id":"cp-aire","links":[{"entity":"switch/Aire","key":"cp-aire/aire","role":"aire"}]})").status, 200);

  // Un emisor IR genérico con climate_ir: el climate admite Aire, su switch común no.
  b.alta("emisor");
  bool climate_admite = false;
  for (const auto &familia : b.roles("emisor", "climate/Split")) climate_admite = climate_admite || tiene_rol(join(familia.second), "aire");
  CHECK(climate_admite);
  for (const auto &familia : b.roles("emisor", "switch/Relay")) CHECK(!tiene_rol(join(familia.second), "aire"));
  CHECK_EQ(b.confirm(R"({"id":"emisor","links":[{"entity":"climate/Split","key":"emisor/split","role":"aire"}]})").status, 200);
}

TEST_CASE("admitted roles: un aire guardado en un rele carga y no controla") {
  ConfigStore s;
  {
    Master m(&s, nullptr, nullptr);
    m.begin();
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.11", "pot", false, 1000);
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.12", "cp-aire", false, 1000);
    CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"pot","links":[
      {"entity":"switch/Salida 1","key":"pot/s1","role":"deshumidificador"}]})").status, 200);
    CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"cp-aire","links":[
      {"entity":"switch/Aire","key":"cp-aire/aire","role":"aire"}]})").status, 200);
  }
  // Una configuración de antes de la regla: el relé quedó con la función Aire.
  std::string &guardado = s.data["devices"];
  const auto pos = guardado.find("\"deshumidificador\"");
  CHECK(pos != std::string::npos);
  if (pos == std::string::npos) return;
  guardado.replace(pos, 18, "\"aire\"");

  Master m(&s, nullptr, nullptr);
  m.begin();
  auto body = parse(api(m, "GET", "devices").body);
  const auto pot = device_por_id(body, "pot");
  std::string rol, impedimento;
  for (JsonObjectConst link : pot["links"].as<JsonArrayConst>())
    if (std::string(link["entity"] | "") == "switch/Salida 1") { rol = link["role"] | ""; impedimento = link["impediment"] | ""; }
  CHECK_EQ(rol, "aire");  // carga y se publica tal cual, para que la web avise
  // Integración C + Aire: el progreso del equipo no lo da por listo ni le pide la protección del compresor a un Aire que
  // el control no usa. El motivo es el lugar.
  CHECK_EQ(impedimento, "aire_place");
  for (JsonObjectConst link : device_por_id(body, "cp-aire")["links"].as<JsonArrayConst>())
    CHECK(std::string(link["impediment"] | "") != "aire_place");
  CHECK(!tiene_rol(roles_de(pot["admitted_roles"]["switch/Salida 1"]["potencia"]), "aire"));
  CHECK(!tiene_rol(roles_de(pot["admitted_roles"]["switch/Salida 1"]["riego"]), "aire"));
  const auto &roles = m.room().config().roles;
  const auto aire = roles.find("aire");
  CHECK(aire != roles.end());
  if (aire != roles.end()) CHECK_EQ(join(aire->second), "cp-aire/aire");
  // El master no arma el bloqueo de compresor para ese enlace (no es un aire que el control use). El aire
  // del nodo Aire sí lo lleva, y sin nada publicado por el nodo lo retiene el master mismo.
  CHECK(!m.room().output_waiting_protection("pot/s1"));
  CHECK(m.room().output_waiting_protection("cp-aire/aire"));
}

// La válvula de CO2 sin sensor de CO2 la traba el master, con un motivo por rol junto a admitted_roles. La
// Alimentación no lleva motivo: sin sensor de luz en la sala se arma igual y de noche se corta (Lighting::plan_power).
namespace {
std::string dump_json(const JsonDocument &doc) {
  std::string out;
  serializeJson(doc, out);
  return out;
}
void alta_lamparas(Master &m, const char *id, const char *ip) {
  m.on_discovered(DriverKind::ESPHOME, ip, id, false, 1000);
  m.registry().find(id)->fw_project = "canopilot.potencia";
  m.registry().saw_entity(id, "switch/Lámparas");
}
std::string confirmar_lamparas(const char *id) {
  return std::string(R"({"id":")") + id + R"(","links":[{"entity":"switch/Lámparas","key":")" + id +
         R"(/lamparas","role":""}]})";
}
}  // namespace

TEST_CASE("alimentacion automatica: el grupo Lámparas alimenta sin elegirlo, salvo Ninguna o dos grupos") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  alta_lamparas(m, "pot", "192.0.2.60");
  CHECK(m.room().config().light_power_key.empty());  // sin confirmar no alimenta
  CHECK_EQ(api(m, "POST", "devices/confirm", confirmar_lamparas("pot")).status, 200);
  CHECK_EQ(m.room().config().light_power_key, std::string("pot/lamparas"));
  auto st = parse(api(m, "GET", "state").body);
  CHECK_EQ(std::string(st["light"]["power"]["key"] | ""), "pot/lamparas");
  CHECK_EQ(std::string(st["light"]["power"]["auto_key"] | ""), "pot/lamparas");
  auto room = parse(api(m, "GET", "room").body);
  CHECK(room["light_power_key"].isNull());
  CHECK(room["light_power_auto"] == true);

  // «Ninguna»: el master no la maneja; la web sigue sabiendo cuál usaría.
  room["light_power_auto"] = false;
  CHECK_EQ(api(m, "POST", "room", dump_json(room)).status, 200);
  CHECK(m.room().config().light_power_key.empty());
  st = parse(api(m, "GET", "state").body);
  CHECK(st["light"]["power"]["key"].isNull());
  CHECK_EQ(std::string(st["light"]["power"]["auto_key"] | ""), "pot/lamparas");
  CHECK(parse(api(m, "GET", "room").body)["light_power_auto"] == false);
  room["light_power_auto"] = "si";
  CHECK_EQ(api(m, "POST", "room", dump_json(room)).status, 400);
  room["light_power_auto"] = true;
  CHECK_EQ(api(m, "POST", "room", dump_json(room)).status, 200);
  CHECK_EQ(m.room().config().light_power_key, std::string("pot/lamparas"));

  // Dos grupos: no adivina, elige el usuario (sin sensor de luz en la sala).
  alta_lamparas(m, "pot2", "192.0.2.61");
  CHECK_EQ(api(m, "POST", "devices/confirm", confirmar_lamparas("pot2")).status, 200);
  CHECK(m.room().config().light_power_key.empty());
  room = parse(api(m, "GET", "room").body);
  room["light_power_key"] = "pot2/lamparas";
  CHECK_EQ(api(m, "POST", "room", dump_json(room)).status, 200);
  CHECK_EQ(m.room().config().light_power_key, std::string("pot2/lamparas"));
}

TEST_CASE("alimentacion automatica: con la regla Lámparas antes del día activa manda la regla") {
  ConfigStore s;
  {
    Master first(&s, nullptr, nullptr);
    first.begin();
    alta_lamparas(first, "pot", "192.0.2.60");
    CHECK_EQ(api(first, "POST", "devices/confirm", confirmar_lamparas("pot")).status, 200);
    CHECK_EQ(first.room().config().light_power_key, std::string("pot/lamparas"));
    const auto bk = parse(api(first, "GET", "backup").body);
    JsonDocument rules;
    rules.set(bk["config"]["rules"]);
    rules.remove("factory_defaults");
    bool found = false;
    for (JsonObject r : rules["rules"].as<JsonArray>())
      if (std::string(r["id"] | "") == "lamparas-antes-del-dia") {
        r["enabled"] = true;
        found = true;
      }
    CHECK(found);
    s.data["rules"] = dump_json(rules);
  }
  Master m(&s, nullptr, nullptr);
  m.begin();
  CHECK(m.room().config().light_power_blocked);
  CHECK(m.room().config().light_power_key.empty());
  CHECK(parse(api(m, "GET", "state").body)["light"]["power"]["auto_key"].isNull());
}

TEST_CASE("admitted roles: el master publica el motivo de la valvula; la alimentacion no exige sensor de luz") {
  ConfigStore s;
  Master m(&s, nullptr, nullptr);
  m.begin();
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.50", "pot", false, 1000);
  m.registry().find("pot")->fw_project = "canopilot.potencia";
  m.registry().saw_entity("pot", "switch/Valvula CO2");
  m.registry().saw_entity("pot", "switch/Lámparas");
  m.on_discovered(DriverKind::ESPHOME, "192.0.2.51", "sen", false, 1000);
  const auto motivo = [&](const char *entity, const char *role) {
    auto doc = parse(api(m, "GET", "devices").body);
    return std::string(device_por_id(doc, "pot")["role_reasons"][entity][role] | "");
  };
  CHECK_EQ(motivo("switch/Valvula CO2", "co2_valvula"), "co2_sensor");
  CHECK_EQ(motivo("switch/Lámparas", ""), "");
  CHECK(!m.room().config().light_power_watched);

  // Con un sensor de CO2 y uno de luz confirmados en la sala, no hay motivo.
  CHECK_EQ(api(m, "POST", "devices/confirm", R"({"id":"sen","links":[
    {"entity":"sensor/CO2","key":"sen/co2","role":""},{"entity":"sensor/Luz","key":"sen/bh1750_23/lux","role":""}]})").status, 200);
  CHECK_EQ(motivo("switch/Valvula CO2", "co2_valvula"), "");
  auto doc = parse(api(m, "GET", "devices").body);
  CHECK(device_por_id(doc, "pot")["role_reasons"].isNull());
  CHECK(m.room().config().light_power_watched);
}
