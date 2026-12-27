// Un manual sin plazo sobrevive al reinicio del master, con las barreras de siempre; con plazo, no.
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

struct Disco : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  unsigned writes{0};
  bool falla{false}, ilegible{false};
  bool load(const std::string &key, std::string &out) override {
    const auto it = data.find(key);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  StoreRead read_status(const std::string &key, std::string &out) override {
    if (ilegible && key == "manuales") return StoreRead::READ_FAILED;
    return cptest::ConfiguredStore::read_status(key, out);
  }
  bool save(const std::string &key, const std::string &value) override {
    if (falla && key == "manuales") return false;
    ++writes;
    data[key] = value;
    return true;
  }
};

const char *const kEquipo = R"({"id":"p","links":[
  {"entity":"switch/Vent","key":"p/vent"},
  {"entity":"switch/Reserva","key":"p/reserva","no_use":true},
  {"entity":"switch/Deshu","key":"p/deshu","role":"deshumidificador"},
  {"entity":"light/Luces","key":"p/luces","role":"luz"},
  {"entity":"switch/Valvula CO2","key":"p/gas","role":"co2_valvula"},
  {"entity":"switch/Bomba","key":"p/bomba","role":"bomba"},
  {"entity":"switch/Zona","key":"p/zona","role":"zona1"},
  {"entity":"sensor/CO2","key":"gas/co2"},
  {"entity":"sensor/T","key":"p/temp"}]})";

// Una vida del master sobre el mismo disco: el uptime arranca de cero en cada una.
struct Vida {
  Disco &disco;
  cptest::FakeLog log;
  Master m{&disco, &log, nullptr};
  WallTime wall;
  uint32_t ms{1000};
  std::vector<std::string> ordenes;

  Vida(Disco &d, const WallTime &w, bool nueva = false) : disco(d), wall(w) {
    m.begin();
    if (nueva) confirmar();
  }
  void confirmar(const char *equipo = kEquipo) {
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "p", false, ms);
    m.on_esphome_event("p", SseEvent{"state", R"({"id":"number/CO2 tope por hora","name":"CO2 tope por hora","state":"300","value":300,"entity_category":1})", ""}, wall, ms, 1);
    CHECK_EQ(post("devices/confirm", equipo).body, std::string(R"({"ok":true})"));
  }
  ApiResponse post(const char *path, const std::string &body) {
    const auto r = m.api("POST", std::string("/cp/api/") + path, "", body, wall, ms);
    recoger();
    return r;
  }
  JsonDocument get(const char *path) {
    JsonDocument d;
    CHECK(!deserializeJson(d, m.api("GET", std::string("/cp/api/") + path, "", "", wall, ms).body));
    return d;
  }
  JsonDocument salida(const char *key) {
    JsonDocument out;
    const auto st = get("state");
    for (JsonObjectConst o : st["outputs"].as<JsonArrayConst>())
      if (o["key"] == key) out.set(o);
    return out;
  }
  bool manual(const char *key) { return salida(key)["manual"] | false; }
  void recoger() {
    for (const auto &r : m.take_outbox())
      if (r.purpose == HttpRequest::Purpose::COMMAND) ordenes.push_back(r.path);
  }
  unsigned mandadas(const char *parte) const {
    unsigned n = 0;
    for (const auto &o : ordenes) n += o.find(parte) != std::string::npos;
    return n;
  }
  void observar(const char *entidad, bool on) {
    const std::string nombre = std::string(entidad).substr(std::string(entidad).find('/') + 1);
    m.on_esphome_event("p", SseEvent{"state", std::string(R"({"id":")") + entidad + R"(","name":")" + nombre +
                       R"(","state":")" + (on ? "ON" : "OFF") + R"(","value":)" + (on ? "true" : "false") + "}", ""},
                       wall, ms, 1);
  }
  void pasar(uint32_t segundos) {
    for (uint32_t i = 0; i < segundos; ++i) {
      ms += 1000;
      if (wall.valid) { ++wall.epoch_s; ++wall.sec_of_day; }
      m.tick(wall, ms);
      recoger();
    }
  }
  // Texto del aviso de un manual que no volvió; vacío si no hay.
  std::string perdido(const std::string &key) {
    const auto &activos = m.room().alerts().active();
    const auto it = activos.find("manual-perdido:" + key);
    return it == activos.end() ? "" : it->second.text;
  }
  bool error_de_config(const char *seccion) {
    for (const auto &e : m.config_errors()) if (e.rfind(seccion, 0) == 0) return true;
    return false;
  }
};

const WallTime kDia = cptest::at(10, 0);

}  // namespace

TEST_CASE("manual reinicio: sin plazo vuelve prendido y no se apaga por sin dueño") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
    // Guardado al contestar: un corte antes del próximo tick no lo pierde.
  }
  for (int reinicio = 0; reinicio < 2; ++reinicio) {
    Vida v(disco, kDia);
    v.observar("switch/Vent", true);
    v.pasar(5);
    CHECK(v.manual("p/vent"));
    CHECK(v.salida("p/vent")["on"] | false);
    CHECK_EQ(v.mandadas("/Vent/turn_off"), 0U);
    CHECK(v.perdido("p/vent").empty());
    const auto writes = disco.writes;
    v.pasar(5);
    CHECK_EQ(disco.writes, writes);
  }
}

TEST_CASE("manual reinicio: un apagado a mano sin plazo también vuelve; el que tiene plazo no") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":false})").status, 200);
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true,"minutes":60})").status, 200);
    v.pasar(2);
  }
  Vida v(disco, kDia);
  v.pasar(2);
  CHECK(v.manual("p/deshu"));
  CHECK(!(v.salida("p/deshu")["manual_cmd"]["on"] | true));
  CHECK(!v.manual("p/vent"));
  CHECK(v.perdido("p/vent").empty());
}

TEST_CASE("manual reinicio: soltarlo, quitar el equipo o restaurar un respaldo lo borra del disco") {
  for (const char *como : {"auto", "quitar", "respaldo"}) {
    Disco disco;
    Vida v(disco, kDia, true);
    const std::string respaldo = v.m.api("GET", "/cp/api/backup", "", "", v.wall, v.ms).body;
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
    v.pasar(1);
    CHECK(disco.data["manuales"].find("p/vent") != std::string::npos);
    if (std::string(como) == "auto") CHECK_EQ(v.post("auto", R"({"output":"p/vent"})").status, 200);
    else if (std::string(como) == "quitar") CHECK_EQ(v.post("devices/remove", R"({"id":"p"})").status, 200);
    else CHECK_EQ(v.post("backup", respaldo).status, 200);
    CHECK(disco.data["manuales"].find("p/vent") == std::string::npos);
    Vida otra(disco, kDia);
    otra.pasar(2);
    CHECK(!otra.manual("p/vent"));
    CHECK(otra.perdido("p/vent").empty());
  }
}

TEST_CASE("manual reinicio: un equipo quitado y vuelto a confirmar no trae su manual sin plazo de antes") {
  Disco disco;
  Vida v(disco, kDia, true);
  CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
  v.pasar(1);
  CHECK_EQ(v.post("devices/remove", R"({"id":"p"})").status, 200);
  v.pasar(1);
  CHECK_EQ(v.post("devices/restore", R"({"name":"p"})").status, 200);
  v.confirmar();
  v.pasar(1);
  CHECK(!v.manual("p/vent"));
  CHECK(disco.data["manuales"].find("p/vent") == std::string::npos);
}

TEST_CASE("manual reinicio: nunca vuelve un ON de CO2, bomba ni zona, ni uno sin salida; cada uno deja su aviso") {
  Disco disco;
  { Vida v(disco, kDia, true); }
  const auto item = [](const char *entidad, const char *key, bool on, const char *rol = "") {
    return std::string(R"({"device":"p","entity":")") + entidad + R"(","output":")" + key + R"(","role":")" + rol +
           R"(","on":)" + (on ? "true}" : "false}");
  };
  disco.data["manuales"] = std::string(R"({"v":1,"manuals":[)") + item("switch/Valvula CO2", "p/gas", true, "co2_valvula") + "," +
      item("switch/Bomba", "p/bomba", true, "bomba") + "," + item("switch/Zona", "p/zona", true, "zona1") + "," +
      item("switch/Reserva", "p/reserva", true) + "," + item("switch/Otra", "p/deshu", true) + "," +
      item("switch/Ida", "p/ida", true) + "," + item("switch/Vent", "p/vent", true) + "]}";
  Vida v(disco, kDia);
  v.pasar(3);
  CHECK(v.manual("p/vent"));
  CHECK(v.perdido("p/vent").empty());
  for (const char *key : {"p/gas", "p/bomba", "p/zona", "p/reserva", "p/deshu", "p/ida"}) {
    CHECK(!v.manual(key));
    CHECK(!v.perdido(key).empty());
    CHECK(disco.data["manuales"].find(key) == std::string::npos);
  }
  for (const char *orden : {"CO2/turn_on", "Bomba/turn_on", "Zona/turn_on", "Reserva/turn_on", "Deshu/turn_on"})
    CHECK_EQ(v.mandadas(orden), 0U);
  // El aviso se va al decidir sobre esa salida, y no vuelve en el arranque siguiente.
  CHECK_EQ(v.post("auto", R"({"output":"p/deshu"})").status, 200);
  CHECK(v.perdido("p/deshu").empty());
  Vida otra(disco, kDia);
  otra.pasar(2);
  CHECK(otra.perdido("p/gas").empty());
  CHECK(otra.manual("p/vent"));
}

TEST_CASE("manual reinicio: un archivo dañado no frena el arranque ni deja uno viejo esperando") {
  for (const char *roto : {"", "{", "[]", "null", R"({"manuals":5})", R"({"manuals":[3,{},{"output":7,"on":true}]})",
                           R"({"manuals":[{"device":"p","entity":"switch/Vent","output":"p/vent"}]})"}) {
    Disco disco;
    { Vida v(disco, kDia, true); CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200); }
    disco.data["manuales"] = roto;
    {
      Vida v(disco, kDia);
      v.pasar(2);
      CHECK(!v.manual("p/vent"));
      CHECK(v.error_de_config("manuales"));
      CHECK_EQ(v.get("devices")["devices"].size(), 1U);
    }
    Vida v(disco, kDia);  // lo que no volvió una vez no revive más tarde
    v.pasar(2);
    CHECK(!v.manual("p/vent"));
    CHECK(!v.error_de_config("manuales"));
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
    Vida otra(disco, kDia);
    otra.pasar(2);
    CHECK(otra.manual("p/vent"));
  }
}

TEST_CASE("manual reinicio: un compresor vuelve en manual pero espera su descanso de 3 min") {
  Disco disco;
  { Vida v(disco, kDia, true); CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":true})").status, 200); }
  Vida v(disco, kDia);
  v.observar("switch/Deshu", false);
  v.pasar(170);
  CHECK(v.manual("p/deshu"));
  CHECK_EQ(v.mandadas("/Deshu/turn_on"), 0U);
  v.pasar(20);
  CHECK(v.mandadas("/Deshu/turn_on") > 0U);
  // Si siguió prendido mientras el master reiniciaba, no se corta.
  Vida prendido(disco, kDia);
  prendido.observar("switch/Deshu", true);
  prendido.pasar(200);
  CHECK_EQ(prendido.mandadas("/Deshu/turn_off"), 0U);
}

TEST_CASE("manual reinicio: una luz espera la hora, con su brillo; soltarla mientras espera la olvida") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    v.pasar(1);
    CHECK_EQ(v.post("manual", R"({"output":"p/luces","on":true,"level":40})").status, 200);
  }
  const auto guardado = disco.data;
  {
    Vida v(disco, cptest::no_time());
    v.pasar(50);
    CHECK_EQ(v.mandadas("/Luces/turn_off"), 0U);
    v.pasar(40);  // pasada la gracia de arranque manda «sin hora», como con cualquier luz por horario
    CHECK(!v.manual("p/luces"));
    CHECK(v.perdido("p/luces").empty());
    CHECK(disco.data["manuales"].find("p/luces") != std::string::npos);
    v.ordenes.clear();
    v.wall = cptest::at(3, 0, 0, 1);
    v.pasar(2);
    CHECK(v.manual("p/luces"));
    CHECK_EQ(v.salida("p/luces")["manual_cmd"]["level"].as<float>(), 40.0f);
    v.observar("light/Luces", true);
    v.pasar(3);
    CHECK_EQ(v.mandadas("/Luces/turn_off"), 0U);
  }
  disco.data = guardado;
  Vida v(disco, cptest::no_time());
  v.pasar(5);
  CHECK_EQ(v.post("auto", R"({"output":"p/luces"})").status, 200);
  CHECK(disco.data["manuales"].find("p/luces") == std::string::npos);
  v.wall = kDia;
  v.pasar(2);
  CHECK(!v.manual("p/luces"));
}

TEST_CASE("manual reinicio: no reanuda la luz en mantenimiento, ni revive un apagado que el mantenimiento ya soltó") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    v.pasar(1);
    CHECK_EQ(v.post("manual", R"({"output":"p/luces","on":true})").status, 200);
    CHECK_EQ(v.post("light/maintenance", R"({"on":true})").status, 200);
    v.pasar(1);
  }
  Vida v(disco, kDia);
  v.pasar(5);
  CHECK(v.m.room().light_maintenance());
  CHECK_EQ(v.mandadas("/Luces/turn_on"), 0U);
  CHECK_EQ(v.post("light/maintenance", R"({"on":false})").status, 200);
  v.pasar(1);
  disco.data["manuales"] = R"({"v":1,"manuals":[{"device":"p","entity":"light/Luces","output":"p/luces","on":false}]})";
  Vida otra(disco, kDia);
  otra.pasar(2);
  CHECK(!otra.manual("p/luces"));
  CHECK(!otra.m.room().light_maintenance());
}

TEST_CASE("manual reinicio: con un atajo en curso vuelve el apagado aceptado durante la pausa") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":true})").status, 200);
    CHECK_EQ(v.post("shortcuts", R"({"shortcuts":[{"id":"pausa","name":"Pausa","minutes":60,"actions":[{"target":"deshumidificador","do":"off"}]}]})").status, 200);
    CHECK_EQ(v.post("shortcut", R"({"id":"pausa"})").status, 200);
    CHECK(disco.data["manuales"].find("p/deshu") == std::string::npos);  // el atajo soltó el ON
    CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":false})").status, 200);
    v.pasar(1);
  }
  Vida v(disco, cptest::at(10, 5));
  v.pasar(2);
  CHECK(v.manual("p/deshu"));
  CHECK(!(v.salida("p/deshu")["manual_cmd"]["on"] | true));
}

TEST_CASE("manual reinicio: si el disco falla al soltarlo, avisa, reintenta y no lo deja para revivir") {
  Disco disco;
  Vida v(disco, kDia, true);
  CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
  disco.falla = true;
  CHECK_EQ(v.post("auto", R"({"output":"p/vent"})").status, 200);
  v.pasar(3);
  CHECK_EQ(v.m.room().alerts().active().count("manual-sin-guardar"), 1U);
  disco.falla = false;
  v.pasar(61);
  CHECK_EQ(v.m.room().alerts().active().count("manual-sin-guardar"), 0U);
  Vida otra(disco, kDia);
  otra.pasar(2);
  CHECK(!otra.manual("p/vent"));
}

TEST_CASE("manual reinicio: el apagado forzado del aire sigue en los ajustes, no en los manuales") {
  Disco disco;
  const char *const aire = R"({"id":"aire","links":[{"entity":"climate/Aire","key":"aire/ac","role":"aire"},{"entity":"sensor/T","key":"aire/temp"}]})";
  {
    Vida v(disco, kDia);
    v.m.on_discovered(DriverKind::ESPHOME, "192.0.2.41", "aire", false, v.ms);
    CHECK_EQ(v.post("devices/confirm", aire).body, std::string(R"({"ok":true})"));
    CHECK_EQ(v.post("manual", R"({"output":"aire/ac","on":true,"mode":"cool","temp":24})").status, 200);
    CHECK(disco.data["manuales"].find("aire/ac") != std::string::npos);
  }
  {
    Vida v(disco, kDia);
    v.pasar(2);
    CHECK(v.manual("aire/ac"));
    CHECK_EQ(v.salida("aire/ac")["manual_cmd"]["mode"].as<std::string>(), "cool");
    CHECK_EQ(v.salida("aire/ac")["manual_cmd"]["temp"].as<float>(), 24.0f);
    CHECK_EQ(v.post("manual", R"({"output":"aire/ac","on":false})").status, 200);
    v.pasar(1);
    CHECK(disco.data["settings"].find(R"("forced_off":true)") != std::string::npos);
    CHECK(disco.data["manuales"].find("aire/ac") == std::string::npos);
  }
  Vida v(disco, kDia);
  v.pasar(2);
  CHECK(v.manual("aire/ac"));
  CHECK(v.perdido("aire/ac").empty());
  CHECK_EQ(v.post("auto", R"({"output":"aire/ac"})").status, 200);
  v.pasar(1);
  CHECK(!v.manual("aire/ac"));
}

TEST_CASE("manual reinicio: no vuelve si la salida cambió de función, esperando la hora o con el master apagado") {
  const std::string lampara = R"({"id":"p","links":[{"entity":"switch/Lampara","key":"p/lampara","role":"luz"},{"entity":"sensor/T","key":"p/temp"}]})";
  const auto como_deshu = [](std::string texto) {
    const auto donde = texto.find(R"("role":"luz")");
    CHECK(donde != std::string::npos);
    return donde == std::string::npos ? texto : texto.replace(donde, 12, R"("role":"deshumidificador")");
  };
  for (const bool apagado : {false, true}) {
    Disco disco;
    {
      Vida v(disco, kDia);
      v.confirmar(lampara.c_str());
      CHECK_EQ(v.post("manual", R"({"output":"p/lampara","on":true})").status, 200);
    }
    if (apagado) disco.data["devices"] = como_deshu(disco.data["devices"]);
    Vida v(disco, cptest::no_time());
    v.pasar(2);
    if (!apagado) {
      CHECK(v.perdido("p/lampara").empty());  // sigue siendo la luz: espera la hora
      CHECK_EQ(v.post("devices/confirm", como_deshu(lampara)).status, 200);
      v.pasar(2);
    }
    CHECK(!v.manual("p/lampara"));
    CHECK(v.perdido("p/lampara").find("función") != std::string::npos);
    CHECK(disco.data["manuales"].find("p/lampara") == std::string::npos);
    v.wall = kDia;
    v.pasar(200);
    CHECK_EQ(v.mandadas("/Lampara/turn_on"), 0U);
  }
}

TEST_CASE("manual reinicio: un archivo que no se deja leer no se pisa, y sus manuales vuelven cuando se lee") {
  Disco disco;
  {
    Vida v(disco, kDia, true);
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
    CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":false})").status, 200);
  }
  const std::string antes = disco.data["manuales"];
  disco.ilegible = true;
  Vida v(disco, kDia);
  v.pasar(70);
  CHECK(!v.manual("p/vent"));
  CHECK(v.error_de_config("manuales"));
  CHECK_EQ(disco.data["manuales"], antes);
  disco.ilegible = false;
  {
    Vida otra(disco, kDia);
    otra.pasar(2);
    CHECK(otra.manual("p/vent"));
  }
  v.pasar(61);
  CHECK(v.manual("p/vent"));
  CHECK(v.manual("p/deshu"));
  CHECK(!v.error_de_config("manuales"));
}

TEST_CASE("manual reinicio: restaurar un respaldo mientras el archivo no se lee tampoco lo deja para revivir") {
  Disco disco;
  std::string respaldo;
  {
    Vida v(disco, kDia, true);
    respaldo = v.m.api("GET", "/cp/api/backup", "", "", v.wall, v.ms).body;
    CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
  }
  disco.ilegible = true;
  {
    Vida v(disco, kDia);
    v.pasar(2);
    CHECK_EQ(v.post("backup", respaldo).status, 200);
  }
  disco.ilegible = false;
  Vida otra(disco, kDia);
  otra.pasar(2);
  CHECK(!otra.manual("p/vent"));
}

TEST_CASE("manual reinicio: soltar uno mientras el archivo no se lee no lo deja para revivir") {
  for (const bool se_lee : {true, false}) {
    Disco disco;
    {
      Vida v(disco, kDia, true);
      CHECK_EQ(v.post("manual", R"({"output":"p/vent","on":true})").status, 200);
      CHECK_EQ(v.post("manual", R"({"output":"p/deshu","on":false})").status, 200);
    }
    disco.ilegible = true;
    {
      Vida v(disco, kDia);
      v.pasar(2);
      disco.ilegible = !se_lee;
      CHECK_EQ(v.post("auto", R"({"output":"p/vent"})").status, 200);
      v.pasar(2);
      CHECK(!v.manual("p/vent"));
      CHECK_EQ(v.manual("p/deshu"), se_lee);  // si se pudo leer, el otro vuelve
    }
    disco.ilegible = false;
    Vida otra(disco, kDia);
    otra.pasar(2);
    CHECK(!otra.manual("p/vent"));
    CHECK_EQ(otra.manual("p/deshu"), se_lee);
  }
}
