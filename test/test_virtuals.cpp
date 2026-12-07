// Sensores virtuales, fuentes explícitas con varios sensores, y renombres que arrastran
// controladores, virtuales y reglas. Todo por la API del Master: es lo que ve la web.
#include <map>
#include <string>
#include <vector>

#include <ArduinoJson.h>

#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"
#include "config_json.h"
#include "renames.h"
#include "vpd.h"

using namespace cp;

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

JsonDocument parse(const std::string &body) {
  JsonDocument doc;
  deserializeJson(doc, body);
  return doc;
}

// Un texto del JSON, o "<nada>" si no está (así un campo que falta no rompe el test con un null).
template <typename V> std::string s(const V &v) {
  return v.template is<const char *>() ? std::string(v.template as<const char *>()) : std::string("<nada>");
}

struct Link {
  std::string entity;
  std::string key;
  std::string role;
};

std::string confirm_body(const std::string &id, const std::string &new_id, const std::vector<Link> &links) {
  std::string body = "{\"id\":\"" + id + "\",\"new_id\":\"" + new_id + "\",\"kind\":\"clima\",\"links\":[";
  for (size_t i = 0; i < links.size(); i++) {
    body += std::string(i ? "," : "") + "{\"entity\":\"" + links[i].entity + "\",\"key\":\"" + links[i].key +
            "\",\"role\":\"" + links[i].role + "\"}";
  }
  return body + "]}";
}

std::vector<Link> clima_links(const std::string &prefix) {
  return {{"sensor/Temperatura", prefix + "/temp", ""}, {"sensor/Humedad", prefix + "/rh", ""}};
}

std::vector<Link> riego_links(const std::string &prefix) {
  return {{"switch/Bomba", prefix + "/bomba", "bomba"},
          {"switch/Zona 1", prefix + "/zona1", "zona1"},
          {"binary_sensor/Flujo", prefix + "/flujo", "flujo"}};
}

struct Cuarto {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  uint32_t ms{1000};
  int hosts{20};

  Cuarto() { m.begin(); }
  WallTime wall() const { return cptest::at_second(10 * H + ms / 1000); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, this->wall(), this->ms);
  }
  ApiResponse get(const std::string &path) { return m.api("GET", "/cp/api/" + path, "", "", this->wall(), this->ms); }
  void step(uint32_t dt_ms = 1000) {
    this->ms += dt_ms;
    m.tick(this->wall(), this->ms);
  }
  void set(const std::string &key, float value) { m.room().on_sensor(key, value, this->ms); }
  bool sig(const std::string &key, float &value) { return m.room().signals().get(key, this->ms, value); }
  bool has(const std::string &key) {
    float v = 0.0f;
    return this->sig(key, v);
  }
  float val(const std::string &key) {
    float v = -999.0f;
    this->sig(key, v);
    return v;
  }
  // Lo descubre en la red y lo da de alta con ese id y esos links.
  void alta(const std::string &id, const std::vector<Link> &links) {
    const std::string name = "cp-" + id;
    m.on_discovered(DriverKind::ESPHOME, "192.168.1." + std::to_string(this->hosts++), name, false, this->ms);
    CHECK_EQ(this->post("devices/confirm", confirm_body(name, id, links)).status, 200);
  }
};

// Dos climas con temp y rh: la base de casi todos los tests.
void dos_climas(Cuarto &c) {
  c.alta("clima1", clima_links("clima1"));
  c.alta("clima2", clima_links("clima2"));
}

}  // namespace

TEST_CASE("split destinations and retained keys keep the original point") {
  const std::vector<EntityLink> before = {{"t", "a/temp", ""}, {"h", "a/rh", ""}};
  CHECK(plan_renames(before, {{"t", "b/temp", ""}, {"h", "c/rh", ""}}, {"b/temp", "c/rh"}).points.empty());
  CHECK(plan_renames(before, {{"t", "b/temp", ""}, {"h", "a/rh", ""}}, {"b/temp", "a/rh"}).points.empty());
  const auto swap = plan_renames({{"t", "a/temp", ""}, {"h", "b/rh", ""}},
                                 {{"t", "b/temp", ""}, {"h", "a/rh", ""}}, {"b/temp", "a/rh"});
  CHECK(swap.points.count("a") == 1 && swap.points.count("b") == 1);
}

TEST_CASE("nonexistent points are rejected without changing config") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"v","op":"max","points":["clima1"]}]})").status, 200);
  const auto saved = c.store.data;
  const auto response = c.post("virtuals", R"({"virtuals":[{"id":"v","op":"max","points":["missing"]}]})");
  CHECK_EQ(response.status, 400);
  CHECK(s(parse(response.body)["error"]).find("missing") != std::string::npos);
  CHECK(c.store.data == saved);
}

namespace {
std::string virtual_chain(int count) {
  std::string body = "{\"virtuals\":[";
  for (int i = 0; i < count; ++i) {
    if (i) body += ",";
    body += "{\"id\":\"v" + std::to_string(i) + "\",\"op\":\"max\",\"points\":[\"";
    body += i + 1 == count ? "clima1" : "v" + std::to_string(i + 1);
    body += "\"]}";
  }
  return body + "]}";
}
}

TEST_CASE("read_virtuals accepts 64 and rejects 65 without changing output") {
  std::vector<VirtualSensor> list;
  std::string error;
  CHECK(read_virtuals(parse(virtual_chain(64)).as<JsonObjectConst>(), list, error));
  CHECK_EQ(list.size(), 64U);
  CHECK(!read_virtuals(parse(virtual_chain(65)).as<JsonObjectConst>(), list, error));
  CHECK(error.find("64") != std::string::npos);
  CHECK_EQ(list.size(), 64U);
}

TEST_CASE("API rejects the 25000 node witness and preserves config") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", virtual_chain(64)).status, 200);
  const auto saved = c.store.data;
  const auto response = c.post("virtuals", virtual_chain(25000));
  CHECK_EQ(response.status, 400);
  CHECK(s(parse(response.body)["error"]).find("64") != std::string::npos);
  CHECK(c.store.data == saved);
}

TEST_CASE("virtuales: un máximo de lux no publica una señal vpd vacía") {
  Cuarto c;
  c.alta("clima1", {{"sensor/Luz A", "clima1/bh1750_5c/lux", ""},
                    {"sensor/Temperatura", "clima1/temp", ""},
                    {"sensor/Humedad", "clima1/rh", ""}});
  c.alta("clima2", {{"sensor/Luz B", "clima2/bh1750_23/lux", ""}});
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"luz-max","op":"max","points":["clima1/bh1750_5c","clima2/bh1750_23"]}]})").status, 200);
  c.set("clima1/bh1750_5c/lux", 1000.0f);
  c.set("clima2/bh1750_23/lux", 2500.0f);
  c.set("clima1/temp", 25.0f);
  c.set("clima1/rh", 60.0f);
  c.step();
  CHECK(c.has("luz-max/lux"));
  CHECK_NEAR(c.val("luz-max/lux"), 2500.0, 1e-3);
  CHECK(c.has("clima1/vpd"));  // el punto con temperatura y humedad sigue publicando el suyo
  CHECK(!c.has("luz-max/vpd"));
  std::string claves;
  const JsonDocument state = parse(c.get("state").body);
  for (JsonObjectConst x : state["sensors"].as<JsonArrayConst>()) {
    const std::string k = s(x["key"]);
    if (k.find("luz-max") != std::string::npos || (k.size() >= 4 && k.compare(k.size() - 4, 4, "/vpd") == 0))
      claves += k + (x["value"].isNull() ? "=null;" : "=num;");
  }
  // Si falla, el mensaje es la lista de claves: luz-max/vpd no puede estar, ni vacía ni con número.
  const bool sin_vpd = claves.find("luz-max/vpd") == std::string::npos;
  if (!sin_vpd) CHECK(claves == std::string(""));
  CHECK(sin_vpd);
}

TEST_CASE("virtuales: finite lux average survives float-sum overflow") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  constexpr float high = 3.0e38f;
  c.set("clima1/lux", high);
  c.set("clima2/lux", high);
  c.step();
  CHECK(c.has("prom/lux"));
  CHECK_EQ(c.val("prom/lux"), high);
}
TEST_CASE("virtuales: promedio, mínimo, máximo y diferencia se publican como un sensor más") {
  Cuarto c;
  dos_climas(c);
  const std::string list = R"({"virtuals":[
    {"id":"prom","op":"average","points":["clima1","clima2"]},
    {"id":"piso","op":"min","points":["clima1","clima2"]},
    {"id":"techo","op":"max","points":["clima1","clima2"]},
    {"id":"grad","op":"diff","points":["clima1","clima2"]}]})";
  CHECK_EQ(c.post("virtuals", list).status, 200);
  c.set("clima1/temp", 20.0f);
  c.set("clima1/rh", 50.0f);
  c.set("clima2/temp", 24.0f);
  c.set("clima2/rh", 70.0f);
  c.set("clima1/co2", 800.0f);
  c.set("clima2/co2", 1000.0f);
  c.step();
  CHECK_NEAR(c.val("prom/co2"), 900.0, 1e-4);  // la variable que sus puntos tengan, no sólo temp y rh
  CHECK_NEAR(c.val("techo/co2"), 1000.0, 1e-4);
  CHECK_NEAR(c.val("prom/temp"), 22.0, 1e-4);
  CHECK_NEAR(c.val("prom/rh"), 60.0, 1e-4);
  CHECK_NEAR(c.val("piso/temp"), 20.0, 1e-4);
  CHECK_NEAR(c.val("piso/rh"), 50.0, 1e-4);
  CHECK_NEAR(c.val("techo/temp"), 24.0, 1e-4);
  CHECK_NEAR(c.val("techo/rh"), 70.0, 1e-4);
  CHECK_NEAR(c.val("grad/temp"), -4.0, 1e-4);  // points[0] - points[1]
  CHECK_NEAR(c.val("grad/rh"), -20.0, 1e-4);
  // Sólo las variables que tienen sus puntos: nadie mide lux.
  CHECK(!c.has("prom/lux"));
  // El VPD de un virtual sale de su temp y su rh, como el de cualquier punto.
  float vpd = 0.0f;
  CHECK(c.m.room().signals().point_value("prom", Variable::VPD, c.ms, vpd));
  CHECK_NEAR(vpd, vpd_leaf_kpa(22.0f, 60.0f, 0.0f), 1e-4);
}

TEST_CASE("virtuales: el VPD de un mínimo, máximo o diferencia sale de cada sensor, no de su T y su HR mezcladas") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[
    {"id":"piso","op":"min","points":["clima1","clima2"]},
    {"id":"techo","op":"max","points":["clima1","clima2"]},
    {"id":"grad","op":"diff","points":["clima1","clima2"]},
    {"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 30.0f);  // A: 30 °C / 50 % (2,1 kPa)
  c.set("clima1/rh", 50.0f);
  c.set("clima2/temp", 25.0f);  // B: 25 °C / 90 % (0,3 kPa)
  c.set("clima2/rh", 90.0f);
  c.step();
  const float vpd_a = vpd_leaf_kpa(30.0f, 50.0f, 0.0f);
  const float vpd_b = vpd_leaf_kpa(25.0f, 90.0f, 0.0f);
  float vpd = 0.0f;
  // El máximo es el VPD de A con su HR, no 30 °C con 90 % (0,42 kPa).
  CHECK(c.m.room().signals().point_value("techo", Variable::VPD, c.ms, vpd));
  CHECK_NEAR(vpd, vpd_a, 1e-4);
  CHECK_NEAR(c.val("techo/vpd"), vpd_a, 1e-4);  // lo que se publica como señal, igual que el cálculo
  CHECK(c.m.room().signals().point_value("piso", Variable::VPD, c.ms, vpd));
  CHECK_NEAR(vpd, vpd_b, 1e-4);
  CHECK(c.m.room().signals().point_value("grad", Variable::VPD, c.ms, vpd));
  CHECK_NEAR(vpd, vpd_a - vpd_b, 1e-4);
  // El promedio queda como estaba: VPD de su T y su HR promedio.
  CHECK(c.m.room().signals().point_value("prom", Variable::VPD, c.ms, vpd));
  CHECK_NEAR(vpd, vpd_leaf_kpa(27.5f, 70.0f, 0.0f), 1e-4);
}

TEST_CASE("virtuales: alcanza con un punto vivo para promedio, mínimo y máximo; la diferencia pide los dos") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]},
    {"id":"grad","op":"diff","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 20.0f);  // clima2 nunca informó
  c.step();
  CHECK_NEAR(c.val("prom/temp"), 20.0, 1e-4);
  CHECK(!c.has("grad/temp"));
}

TEST_CASE("virtuales: reglas, controladores, gráfico y datos los usan como a un sensor real") {
  Cuarto c;
  dos_climas(c);
  c.alta("riego1", riego_links("riego1"));
  // La acción va sobre un extractor: un switch sobre zona o bomba lo rechaza la API (riego se maneja en Riego).
  c.alta("potencia1", {{"switch/Extractor", "potencia1/extractor", ""}});
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["prom"]},
    "targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status,
           200);
  CHECK_EQ(c.post("rules", R"({"rules":[{"id":"calor","when":{"kind":"sensor","key":"prom/temp","compare":"above","value":25},
    "do":[{"kind":"switch","output":"potencia1/extractor","on":true}]}]})").status, 200);
  c.set("clima1/temp", 20.0f);
  c.set("clima2/temp", 22.0f);
  c.set("clima1/rh", 50.0f);
  c.set("clima2/rh", 70.0f);
  c.step();
  c.step();

  // Controlador: mira al virtual con source single.
  const auto &steps = c.m.room().controller_steps();
  CHECK_EQ(steps.size(), 1U);
  if (steps.size() == 1U) {
    CHECK(steps[0].active);
    CHECK_NEAR(steps[0].value, 60.0, 1e-4);
  }
  // Gráfico y datalog: el virtual se muestrea con el resto de las señales.
  CHECK(c.m.chart().series("prom/temp") != nullptr);
  bool logged = false;
  for (const auto &r : c.log.records)
    logged = logged || (r.kind == LogKind::SENSOR && r.id == "prom/temp" && r.value == "21");
  CHECK(logged);
  // Estado (dashboard).
  bool listed = false;
  const JsonDocument state = parse(c.get("state").body);
  for (JsonObjectConst x : state["sensors"].as<JsonArrayConst>())
    listed = listed || (s(x["key"]) == "prom/rh" && x["value"].is<float>());
  CHECK(listed);

  // Regla: cruza los 25 °C del virtual y prende el extractor.
  c.m.take_outbox();
  c.set("clima1/temp", 30.0f);
  c.set("clima2/temp", 30.0f);
  c.step();
  c.step();
  bool on = false;
  for (const auto &r : c.m.take_outbox())
    on = on || r.path == "/switch/Extractor/turn_on";
  CHECK(on);
}

TEST_CASE("virtuales: uno puede usar a otro sin importar el orden de la lista") {
  Cuarto c;
  dos_climas(c);
  // "techo2" se lista antes que "prom" del que depende: tiene que salir bien en el primer tick.
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"techo2","op":"max","points":["prom","clima1"]},
    {"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 20.0f);
  c.set("clima2/temp", 26.0f);
  c.step();
  CHECK_NEAR(c.val("prom/temp"), 23.0, 1e-4);
  CHECK_NEAR(c.val("techo2/temp"), 23.0, 1e-4);
}

TEST_CASE("virtuales: si sus puntos se vencen el virtual se vence en ese mismo tick, no 180 s después") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 20.0f);
  c.set("clima2/temp", 22.0f);  // llegan en ms=1000 y no vuelven a llegar
  while (c.ms < 181000)
    c.step();
  CHECK(c.has("clima1/temp"));  // 180 s justos: todavía vale
  CHECK(c.has("prom/temp"));
  c.step();
  CHECK(!c.has("clima1/temp"));  // 181 s: venció
  CHECK(!c.has("prom/temp"));    // y el virtual con él
  c.set("clima1/temp", 21.0f);
  c.step();
  CHECK_NEAR(c.val("prom/temp"), 21.0, 1e-4);  // vuelve solo cuando hay dato
}

TEST_CASE("virtuales: al sacar o renombrar uno, sus señales dejan de figurar en el cuarto") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 20.0f);
  c.step();
  CHECK(c.has("prom/temp"));
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"media","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.step();
  CHECK(c.has("media/temp"));
  bool old_listed = false;
  const JsonDocument state = parse(c.get("state").body);
  for (JsonObjectConst x : state["sensors"].as<JsonArrayConst>())
    old_listed = old_listed || s(x["key"]).compare(0, 5, "prom/") == 0;
  CHECK(!old_listed);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[]})").status, 200);
  c.step();
  CHECK(!c.has("media/temp"));
}

TEST_CASE("virtuales: la API rechaza lo que no cierra, con un mensaje, y no toca lo guardado") {
  Cuarto c;
  dos_climas(c);
  const std::string good = R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})";
  CHECK_EQ(c.post("virtuals", good).status, 200);
  const std::string saved = c.store.data["virtuals"];
  CHECK(!saved.empty());

  const std::vector<std::pair<std::string, std::string>> bad = {
      {R"({})", ""},
      {R"({"virtuals":[{"id":"a","op":"average","points":["clima1"]},{"id":"a","op":"max","points":["clima2"]}]})", "a"},
      {R"({"virtuals":[{"id":"a","op":"single","points":["clima1"]}]})", "single"},
      {R"({"virtuals":[{"id":"a","op":"diff","points":["clima1","clima2","x"]}]})", "a"},
      {R"({"virtuals":[{"id":"a","op":"diff","points":["clima1"]}]})", "a"},
      {R"({"virtuals":[{"id":"a","op":"average","points":[]}]})", "a"},
      {R"({"virtuals":[{"id":"","op":"average","points":["clima1"]}]})", ""},
      {R"({"virtuals":[{"id":"a","op":"average","points":["clima1",""]}]})", "a"},
      {R"({"virtuals":[{"id":"0123456789012345678901234567890123456789012345678901234567890","op":"max","points":["x"]}]})", ""},
      // choca con un equipo: el mismo id, o su espacio de claves
      {R"({"virtuals":[{"id":"clima1","op":"average","points":["clima2"]}]})", "clima1"},
      {R"({"virtuals":[{"id":"clima1/sobre","op":"average","points":["clima2"]}]})", "clima1"},
      // se piden entre sí, o a sí mismo
      {R"({"virtuals":[{"id":"a","op":"average","points":["b"]},{"id":"b","op":"average","points":["a"]}]})", "a"},
      {R"({"virtuals":[{"id":"a","op":"average","points":["a","clima1"]}]})", "a"},
  };
  for (size_t i = 0; i < bad.size(); i++) {
    const ApiResponse r = c.post("virtuals", bad[i].first);
    if (r.status != 400)
      cptest::report(__FILE__, __LINE__, "el caso " + std::to_string(i) + " tenía que dar 400 y dio " + std::to_string(r.status));
    const std::string message = s(parse(r.body)["error"]);
    if (message == "<nada>")
      cptest::report(__FILE__, __LINE__, "el caso " + std::to_string(i) + " no trae un mensaje de error");
    if (!bad[i].second.empty() && message.find(bad[i].second) == std::string::npos)
      cptest::report(__FILE__, __LINE__,
                     "el caso " + std::to_string(i) + ": el mensaje no nombra \"" + bad[i].second + "\": " + message);
  }
  CHECK_EQ(c.store.data["virtuals"], saved);
  const JsonDocument now = parse(c.get("virtuals").body);
  CHECK_EQ(now["virtuals"].size(), 1U);
  CHECK_EQ(s(now["virtuals"][0]["id"]), std::string("prom"));
}

TEST_CASE("virtuales: se guardan como los controladores y un master que arranca los retoma") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"max","points":["clima1","clima2"]}]})").status, 200);
  CHECK(c.store.data.count("virtuals") == 1);
  const JsonDocument got = parse(c.get("virtuals").body);
  CHECK_EQ(got["virtuals"].size(), 1U);
  CHECK_EQ(s(got["virtuals"][0]["op"]), std::string("max"));
  CHECK_EQ(got["virtuals"][0]["points"].size(), 2U);

  Master again(&c.store, nullptr, nullptr);
  again.begin();
  again.room().on_sensor("clima1/temp", 20.0f, 5000);
  again.room().on_sensor("clima2/temp", 25.0f, 5000);
  again.tick(cptest::at(10, 0, 6), 6000);
  float v = 0.0f;
  CHECK(again.room().signals().get("prom/temp", 6000, v));
  CHECK_NEAR(v, 25.0, 1e-4);
}

TEST_CASE("virtuales: un equipo no puede tomar el id de un virtual ni una clave de su espacio") {
  Cuarto c;
  dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  c.m.on_discovered(DriverKind::ESPHOME, "192.168.1.90", "cp-nuevo", false, c.ms);

  ApiResponse r = c.post("devices/confirm", confirm_body("cp-nuevo", "prom", clima_links("prom")));
  CHECK_EQ(r.status, 400);
  CHECK(s(parse(r.body)["error"]).find("prom") != std::string::npos);
  r = c.post("devices/confirm", confirm_body("cp-nuevo", "nuevo", {{"sensor/Temperatura", "prom/temp", ""}}));
  CHECK_EQ(r.status, 400);
  CHECK(s(parse(r.body)["error"]).find("prom") != std::string::npos);
  const Device *d = c.m.registry().find("cp-nuevo");
  CHECK(d != nullptr && d->status == DeviceStatus::NEW);
  CHECK_EQ(c.post("devices/confirm", confirm_body("cp-nuevo", "nuevo", clima_links("nuevo"))).status, 200);
}

TEST_CASE("fuente explícita: sólo los puntos elegidos participan y una selección vacía se rechaza") {
  Cuarto c;
  c.alta("clima1", {{"sensor/T1", "clima1/clima/temp", ""},
                    {"sensor/H1", "clima1/clima/rh", ""},
                    {"sensor/T2", "clima1/bajomesa/temp", ""},
                    {"sensor/H2", "clima1/bajomesa/rh", ""}});
  c.alta("clima2", clima_links("clima2"));
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima2"]}]})").status, 200);
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":[]},
    "targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status,
           400);
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":["clima1/clima","clima1/bajomesa","clima2"]},
    "targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status,
           200);
  const auto &controllers = c.m.room().controllers();
  CHECK_EQ(controllers.size(), 1U);
  if (controllers.size() != 1U)
    return;
  const std::vector<std::string> expected = {"clima1/clima", "clima1/bajomesa", "clima2"};  // sin el virtual
  CHECK(controllers[0].config().source.points == expected);

  c.set("clima1/clima/rh", 40.0f);
  c.set("clima1/bajomesa/rh", 50.0f);
  c.set("clima2/rh", 90.0f);
  c.step();
  CHECK_NEAR(c.m.room().controller_steps()[0].value, 60.0, 1e-4);
}

TEST_CASE("equipos: dos entidades con la misma clave en un equipo dan un error claro y no cambian nada") {
  Cuarto c;
  c.m.on_discovered(DriverKind::ESPHOME, "192.168.1.50", "cp-clima", false, c.ms);
  const std::string dup = confirm_body("cp-clima", "clima1",
                                       {{"sensor/Temperatura", "clima1/clima/temp", ""},
                                        {"sensor/Humedad", "clima1/clima/rh", ""},
                                        {"sensor/Temperatura 2", "clima1/clima/temp", ""}});
  const ApiResponse r = c.post("devices/confirm", dup);
  CHECK_EQ(r.status, 400);
  const std::string message = s(parse(r.body)["error"]);
  CHECK(message.find("clima1/clima/temp") != std::string::npos);
  CHECK(message.find("repet") != std::string::npos);
  const Device *d = c.m.registry().find("cp-clima");
  CHECK(d != nullptr && d->status == DeviceStatus::NEW && c.m.registry().find("clima1") == nullptr);
  CHECK(c.store.data.count("devices") == 0);
  // Con las claves distintas, pasa.
  CHECK_EQ(c.post("devices/confirm", confirm_body("cp-clima", "clima1",
                                                    {{"sensor/Temperatura", "clima1/clima/temp", ""},
                                                     {"sensor/Temperatura 2", "clima1/bajomesa/temp", ""}}))
               .status,
           200);
}

namespace {

// Un cuarto con todo lo que apunta a claves: un controlador, un virtual y cuatro reglas.
// SWITCH/DIM comparten una light regulable; IR usa climate. El riego no se maneja desde reglas.
// El riego queda sólo como condición (Si, Cuando), que sí se permite.
void cuarto_con_referencias(Cuarto &c) {
  dos_climas(c);
  c.alta("riego1", riego_links("riego1"));
  c.alta("potencia1", {{"light/Extractor", "potencia1/extractor", ""}, {"climate/Aire", "potencia1/aire", ""}});
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"hr","variable":"rh","source":{"op":"average","points":["clima1","clima2"]},
    "targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]})").status,
           200);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"prom","op":"average","points":["clima1","clima2"]}]})").status, 200);
  CHECK_EQ(c.post("rules", R"({"rules":[
    {"id":"r1","when":{"kind":"sensor","key":"clima1/temp","compare":"above","value":30},
     "if":[{"kind":"sensor","key":"clima1/rh","compare":"above","value":80},{"kind":"device","output":"riego1/zona1","on":false}],
     "do":[{"kind":"switch","output":"potencia1/extractor","on":true,"minutes":1},{"kind":"dim","output":"potencia1/extractor","percent":50},
           {"kind":"ir","output":"potencia1/aire","mode":"cool","temp":24}]},
    {"id":"r2","when":{"kind":"device","output":"riego1/zona1","state":"on"},"do":[{"kind":"notify","text":"prendio"}]},
    {"id":"r3","when":{"kind":"sensor","key":"riego1/zona1_duty","compare":"above","value":50},"do":[{"kind":"notify","text":"mucho"}]},
    {"id":"r4","when":{"kind":"sensor","key":"clima2/temp","compare":"above","value":30},"do":[{"kind":"notify","text":"caliente"}]}]})")
               .status,
           200);
}

std::string join_points(const JsonDocument &doc, const char *list) {
  std::string out;
  const bool controller = std::string(list) == "controllers";
  const JsonArrayConst points = controller ? doc[list][0]["source"]["points"].as<JsonArrayConst>()
                                           : doc[list][0]["points"].as<JsonArrayConst>();
  for (JsonVariantConst p : points)
    out += (out.empty() ? "" : ",") + s(p);
  return out;
}

std::string ctrl_points(Cuarto &c) { return join_points(parse(c.get("controllers").body), "controllers"); }
std::string virt_points(Cuarto &c) { return join_points(parse(c.get("virtuals").body), "virtuals"); }

}  // namespace

TEST_CASE("renombrar un equipo: controladores, virtuales y reglas siguen a sus claves nuevas") {
  Cuarto c;
  cuarto_con_referencias(c);
  // La web arma las claves con el nombre nuevo del equipo: clima1 pasa a clima.
  CHECK_EQ(c.post("devices/confirm", confirm_body("clima1", "clima", clima_links("clima"))).status, 200);

  JsonDocument ctrl = parse(c.get("controllers").body);
  CHECK_EQ(ctrl_points(c), std::string("clima,clima2"));
  JsonDocument virt = parse(c.get("virtuals").body);
  CHECK_EQ(virt_points(c), std::string("clima,clima2"));
  JsonDocument rules = parse(c.get("rules").body);
  CHECK_EQ(s(rules["rules"][0]["when"]["key"]), std::string("clima/temp"));
  CHECK_EQ(s(rules["rules"][0]["if"][0]["key"]), std::string("clima/rh"));
  CHECK_EQ(s(rules["rules"][3]["when"]["key"]), std::string("clima2/temp"));  // otro equipo: no se toca
  // Y lo guardado en la config es lo nuevo, no sólo lo que está en memoria. Renombrar guarda todo junto, en "config".
  const JsonDocument saved = parse(c.store.data["config"]);
  const auto saved_section = [&](const char *name) {
    std::string out;
    serializeJson(saved["config"][name], out);
    return out;
  };
  CHECK(saved_section("controllers").find("clima") != std::string::npos);
  CHECK(saved_section("virtuals").find("clima") != std::string::npos);
  CHECK(saved_section("rules").find("clima/temp") != std::string::npos);
  // Las plantillas de fábrica ocultas siguen guardadas con su clave de fábrica (clima1/bh1750_23/lux, una
  // entidad que este equipo no tiene): lo que no puede quedar es una clave vieja de las entidades renombradas.
  CHECK(saved_section("rules").find("clima1/temp") == std::string::npos);
  CHECK(saved_section("rules").find("clima1/rh") == std::string::npos);

  // El cuarto en marcha usa lo nuevo: el promedio del virtual sale de clima.
  c.set("clima/temp", 20.0f);
  c.set("clima2/temp", 24.0f);
  c.step();
  CHECK_NEAR(c.val("prom/temp"), 22.0, 1e-4);
}

TEST_CASE("renombrar un equipo: las salidas de reglas (Cuando, Si) siguen al nombre nuevo") {
  Cuarto c;
  cuarto_con_referencias(c);
  CHECK_EQ(c.post("devices/confirm", confirm_body("riego1", "regador", riego_links("regador"))).status, 200);
  JsonDocument rules = parse(c.get("rules").body);
  CHECK_EQ(s(rules["rules"][0]["if"][1]["output"]), std::string("regador/zona1"));
  CHECK_EQ(s(rules["rules"][0]["do"][0]["output"]), std::string("potencia1/extractor"));  // no es de riego: no se toca
  CHECK_EQ(s(rules["rules"][0]["do"][1]["output"]), std::string("potencia1/extractor"));
  CHECK_EQ(s(rules["rules"][0]["do"][2]["output"]), std::string("potencia1/aire"));
  CHECK_EQ(s(rules["rules"][1]["when"]["output"]), std::string("regador/zona1"));
  CHECK_EQ(s(rules["rules"][2]["when"]["key"]), std::string("regador/zona1_duty"));
  const JsonDocument saved = parse(c.store.data["config"]);
  CHECK_EQ(s(saved["config"]["rules"]["rules"][1]["when"]["output"]), "regador/zona1");
  // Los roles viajan con el link: el riego sigue armado.
  const auto roles = c.m.room().config().roles;
  CHECK(roles.count("bomba") == 1 && roles.at("bomba").front() == "regador/bomba");
}

TEST_CASE("renombrar un equipo: las acciones switch y dim (Hacer) siguen a la salida nueva") {
  Cuarto c;
  cuarto_con_referencias(c);
  CHECK_EQ(c.post("devices/confirm", confirm_body("potencia1", "ventilacion", {{"light/Extractor", "ventilacion/extractor", ""}, {"climate/Aire", "ventilacion/aire", ""}})).status, 200);
  JsonDocument rules = parse(c.get("rules").body);
  CHECK_EQ(s(rules["rules"][0]["do"][0]["output"]), std::string("ventilacion/extractor"));
  CHECK_EQ(s(rules["rules"][0]["do"][1]["output"]), std::string("ventilacion/extractor"));
  const JsonDocument saved = parse(c.store.data["config"]);
  CHECK_EQ(s(saved["config"]["rules"]["rules"][0]["do"][0]["output"]), "ventilacion/extractor");
  CHECK_EQ(s(saved["config"]["rules"]["rules"][0]["do"][1]["output"]), "ventilacion/extractor");
}

TEST_CASE("renombrar la clave de un sensor: el punto entero se mueve; una parte sola, no") {
  Cuarto c;
  cuarto_con_referencias(c);
  // temp y rh pasan juntas de "clima1" a "clima1/sobre": el punto se renombra.
  CHECK_EQ(c.post("devices/confirm", confirm_body("clima1", "clima1", {{"sensor/Temperatura", "clima1/sobre/temp", ""},
                                                                          {"sensor/Humedad", "clima1/sobre/rh", ""}}))
               .status,
           200);
  CHECK_EQ(ctrl_points(c), std::string("clima1/sobre,clima2"));
  CHECK_EQ(virt_points(c), std::string("clima1/sobre,clima2"));
  CHECK_EQ(s(parse(c.get("rules").body)["rules"][0]["when"]["key"]), std::string("clima1/sobre/temp"));

  // Sólo la temp de clima2 cambia de clave: la clave exacta de la regla la sigue, pero el punto
  // "clima2" todavía existe (por su rh) y los controladores no lo pierden.
  CHECK_EQ(c.post("devices/confirm", confirm_body("clima2", "clima2", {{"sensor/Temperatura", "bajomesa/temp", ""},
                                                                          {"sensor/Humedad", "clima2/rh", ""}}))
               .status,
           200);
  CHECK_EQ(s(parse(c.get("rules").body)["rules"][3]["when"]["key"]), std::string("bajomesa/temp"));
  CHECK_EQ(ctrl_points(c), std::string("clima1/sobre,clima2"));
}

TEST_CASE("renombrar: dos claves que se intercambian no se pisan, y volver a confirmar igual no cambia nada") {
  Cuarto c;
  cuarto_con_referencias(c);
  const std::string before = c.store.data["rules"];
  CHECK_EQ(c.post("devices/confirm", confirm_body("clima1", "clima1", clima_links("clima1"))).status, 200);
  CHECK_EQ(c.store.data["rules"], before);
  // temp y rh se intercambian las claves (un error de carga que se corrige): r1 mira temp y rh.
  CHECK_EQ(c.post("devices/confirm", confirm_body("clima1", "clima1", {{"sensor/Temperatura", "clima1/rh", ""},
                                                                          {"sensor/Humedad", "clima1/temp", ""}}))
               .status,
           200);
  const JsonDocument rules = parse(c.get("rules").body);
  CHECK_EQ(s(rules["rules"][0]["when"]["key"]), std::string("clima1/rh"));
  CHECK_EQ(s(rules["rules"][0]["if"][0]["key"]), std::string("clima1/temp"));
}

TEST_CASE("crossed points follow their original sensors") {
  Cuarto c;
  c.alta("node", {{"sensor/T1", "a/temp", ""}, {"sensor/T2", "b/temp", ""}});
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"t","variable":"temp","source":{"op":"single","points":["a"]},"band":1,"outputs":[]}]})").status, 200);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"v","op":"average","points":["a"]}]})").status, 200);
  CHECK_EQ(c.post("rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"a/temp","compare":"above","value":30},"do":[{"kind":"notify","text":"hot"}]}]})").status, 200);
  CHECK_EQ(c.post("devices/confirm", confirm_body("node", "node", {{"sensor/T1", "b/temp", ""}, {"sensor/T2", "a/temp", ""}})).status, 200);
  CHECK_EQ(ctrl_points(c), std::string("b"));
  CHECK_EQ(virt_points(c), std::string("b"));
  CHECK_EQ(s(parse(c.get("rules").body)["rules"][0]["when"]["key"]), std::string("b/temp"));
  c.set("b/temp", 40); c.set("a/temp", 10); c.step();
  CHECK_NEAR(c.val("v/temp"), 40, 0.001);
}

TEST_CASE("keys belonging to another device are rejected") {
  Cuarto c; cuarto_con_referencias(c);
  const auto saved = c.store.data;
  const auto response = c.post("devices/confirm", confirm_body("clima1", "clima1", clima_links("clima2")));
  CHECK_EQ(response.status, 400);
  CHECK(s(parse(response.body)["error"]).find("clima2") != std::string::npos);
  CHECK_EQ(c.m.registry().find("clima1")->links[0].key, std::string("clima1/temp"));
  CHECK_EQ(c.m.registry().find("clima2")->links[0].key, std::string("clima2/temp"));
  CHECK_EQ(ctrl_points(c), std::string("clima1,clima2"));
  CHECK(c.store.data == saved);
}

TEST_CASE("removed real source invalidates its virtual on the next tick") {
  Cuarto c; dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"v","op":"max","points":["clima1"]}]})").status, 200);
  c.set("clima1/temp", 40); c.step(); CHECK(c.has("v/temp"));
  CHECK_EQ(c.post("devices/remove", R"({"id":"clima1"})").status, 200);
  CHECK(!c.has("clima1/temp"));
  c.step(10000);
  CHECK(c.m.registry().find("clima1") == nullptr);
  CHECK(!c.has("v/temp"));
}

TEST_CASE("virtual renames update and persist all consumers") {
  Cuarto c; dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"a","op":"max","points":["clima1"]},{"id":"b","op":"max","points":["a"]}]})").status, 200);
  CHECK_EQ(c.post("controllers", R"({"controllers":[{"id":"t","variable":"temp","source":{"op":"single","points":["a"]},"band":1,"outputs":[]}]})").status, 200);
  CHECK_EQ(c.post("rules", R"({"rules":[{"id":"r","when":{"kind":"sensor","key":"a/temp","compare":"above","value":30},"if":[{"kind":"sensor","key":"a/rh","compare":"above","value":50}],"do":[{"kind":"notify","text":"hot"}]}]})").status, 200);
  c.set("clima1/temp", 40); c.step(); CHECK(c.has("b/temp"));
  CHECK_EQ(c.post("virtuals", R"({"renames":{"a":"new-a"},"virtuals":[{"id":"new-a","op":"max","points":["clima1"]},{"id":"b","op":"max","points":["a"]}]})").status, 200);
  c.step(); CHECK(c.has("new-a/temp")); CHECK(c.has("b/temp"));
  CHECK_NEAR(c.val("b/temp"), 40, 0.001);
  CHECK_EQ(ctrl_points(c), std::string("new-a"));
  CHECK(c.store.data["virtuals"].find("\"a\"") == std::string::npos);
  CHECK_EQ(s(parse(c.store.data["rules"])["rules"][0]["when"]["key"]), std::string("new-a/temp"));
  CHECK_EQ(s(parse(c.store.data["rules"])["rules"][0]["if"][0]["key"]), std::string("new-a/rh"));
  Master restarted(&c.store, nullptr, nullptr); restarted.begin();
  CHECK_EQ(s(parse(restarted.api("GET", "/cp/api/controllers", "", "", c.wall(), c.ms).body)["controllers"][0]["source"]["points"][0]), std::string("new-a"));
}

TEST_CASE("failed equipment or virtual persistence returns 500 and preserves the stored version") {
  struct FailStore : MemStore {
    std::string fail;
    bool save(const std::string &section, const std::string &value) override {
      return section == fail ? false : MemStore::save(section, value);
    }
  } store;
  Cuarto c; cuarto_con_referencias(c); store.data = c.store.data;
  {
    Master m(&store, nullptr, nullptr); m.begin(); store.fail = "config";
    CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "", confirm_body("clima1", "clima", clima_links("clima")), c.wall(), c.ms).status, 500);
    CHECK(m.registry().find("clima1") != nullptr && m.registry().find("clima") == nullptr);
    CHECK(store.data == c.store.data);
  }
  store.data = c.store.data; store.fail = "virtuals";
  Master m(&store, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/virtuals", "", R"({"virtuals":[{"id":"new","op":"max","points":["clima2"]}]})", c.wall(), c.ms).status, 500);
  Master again(&store, nullptr, nullptr); again.begin();
  CHECK_EQ(s(parse(again.api("GET", "/cp/api/virtuals", "", "", c.wall(), c.ms).body)["virtuals"][0]["id"]), std::string("prom"));
}

TEST_CASE("validation: invalid JSON types and HTTP methods preserve virtual list") {
  Cuarto c; dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"v","op":"max","points":["clima1"]}]})").status, 200);
  const auto saved = c.store.data["virtuals"];
  const std::vector<std::string> bad = {"", "{", "[]", R"({"virtuals":null})", R"({"virtuals":{}})", R"({"virtuals":[null]})", R"({"virtuals":[42]})", R"({"virtuals":[{"id":false,"op":"max","points":["a"]}]})", R"({"virtuals":[{"id":"x","op":3,"points":["a"]}]})", R"({"virtuals":[{"id":"x","op":"max","points":"a"}]})", R"({"virtuals":[{"id":"x","op":"max","points":[3]}]})", R"({"virtuals":[{"id":"x","op":"max","points":["a"]},{"id":"bad"}]})"};
  for (const auto &body : bad) {
    CHECK_EQ(c.post("virtuals", body).status, 400);
    CHECK_EQ(c.store.data["virtuals"], saved);
  }
  for (const auto method : {"PUT", "DELETE", "PATCH"}) {
    CHECK_EQ(c.m.api(method, "/cp/api/virtuals", "", R"({"virtuals":[]})", c.wall(), c.ms).status, 404);
    CHECK_EQ(c.store.data["virtuals"], saved);
  }
}

TEST_CASE("virtuales: nombre separado, fallback legacy, duplicados y referencias estables") {
  auto legacy = parse(R"({"virtuals":[{"id":"clima1-aire","op":"average","points":["clima1"]}]})");
  std::vector<VirtualSensor> list;
  std::string error;
  CHECK(read_virtuals(legacy.as<JsonObjectConst>(), list, error));
  CHECK_EQ(list.size(), 1U);
  if (list.size() != 1) return;
  CHECK_EQ(list[0].id, "clima1-aire");
  CHECK_EQ(list[0].name, "clima1-aire");

  Cuarto c; dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[
    {"id":"clima1-aire","name":"Clima 1","op":"average","points":["clima1"]},
    {"id":"clima2-aire","name":"Clima 1","op":"average","points":["clima2"]}]})").status, 200);
  auto saved = parse(c.get("virtuals").body);
  CHECK_EQ(s(saved["virtuals"][0]["id"]), "clima1-aire");
  CHECK_EQ(s(saved["virtuals"][0]["name"]), "Clima 1");
  CHECK_EQ(s(saved["virtuals"][1]["name"]), "Clima 1");
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[
    {"id":"clima1-aire","name":"Clima uno","op":"average","points":["clima1"]},
    {"id":"clima2-aire","name":"Clima 1","op":"average","points":["clima2"]}]})").status, 200);
  saved = parse(c.get("virtuals").body);
  CHECK_EQ(s(saved["virtuals"][0]["id"]), "clima1-aire");
  CHECK_EQ(s(saved["virtuals"][0]["name"]), "Clima uno");
}

TEST_CASE("virtuales: FIRST elige fuente por magnitud y rechaza A o B inválidos") {
  Cuarto c; dos_climas(c);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[
    {"id":"principal","name":"Clima elegido","op":"first","points":["clima1","clima2"]}]})").status, 200);
  c.set("clima1/temp", 21.0f);  // A aporta temperatura.
  c.set("clima2/rh", 63.0f);   // B aporta humedad: se resuelve por magnitud.
  c.step();
  CHECK_NEAR(c.val("principal/temp"), 21.0, 1e-4);
  CHECK_NEAR(c.val("principal/rh"), 63.0, 1e-4);
  CHECK(!c.has("principal/co2"));  // El clima no inventa magnitudes ni un virtual automático.
  c.set("clima1/temp", 22.0f);  // Un mismo canal aporta magnitudes distintas.
  c.set("clima1/rh", 54.0f);
  c.step();
  CHECK_NEAR(c.val("principal/temp"), 22.0, 1e-4);
  CHECK_NEAR(c.val("principal/rh"), 54.0, 1e-4);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"principal","op":"first","points":["ausente","clima2"]}]})").status, 400);
  CHECK_EQ(c.post("virtuals", R"({"virtuals":[{"id":"principal","op":"first","points":["clima1","ausente"]}]})").status, 400);
  CHECK(c.has("principal/temp"));
  CHECK(c.has("principal/rh"));
}
