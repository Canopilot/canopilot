// Con la contraseña activa, cada POST que escribe (lista sacada del ruteo, api-writes.inc) responde 401
// sin la clave y otra cosa con ella. También: un pedido sin clave no deja escrito el registro ni el reloj,
// y el POST /cp/api/backup del host mira la clave antes de rechazar la lista de cámaras.
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;

namespace {

struct MemStore : Store {
  std::map<std::string, std::string> data;
  bool fail_save{false};
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end())
      return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    if (this->fail_save)
      return false;
    this->data[section] = value;
    return true;
  }
};

#include "api-writes.inc"

void activar(Master &m) {
  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                 R"({"web_password_enabled":true,"web_password":"clave1234"})", cptest::at(10, 0), 0)
               .status,
           200);
}

std::string fuente(const char *ruta) {
  std::ifstream in(ruta, std::ios::binary);
  std::ostringstream os;
  os << in.rdbuf();
  return os.str();
}

}  // namespace

struct FailStore : MemStore {
  StoreRead read_status(const std::string &section, std::string &out) override {
    if (section == "settings") return StoreRead::READ_FAILED;
    return Store::read_status(section, out);
  }
};

void exige_fabrica(Master &m, const std::string &auth) {
  CHECK(m.settings().web_password_enabled);
  CHECK(m.settings().web_password == "canopilot");
  CHECK(!m.authorized(""));
  CHECK(m.authorized(auth));
  const auto wall = cptest::at(10, 0);
  CHECK_EQ(m.api("GET", "/cp/api/ping", "", "", wall, 0).status, 200);
  CHECK_EQ(m.api("GET", "/cp/api/state", "", "", wall, 0).status, 401);
  CHECK_EQ(m.api("GET", "/cp/api/setup", "", "", wall, 0).status, 401);
  const auto state = m.api("GET", "/cp/api/state", "", "", wall, 0, auth);
  CHECK_EQ(state.status, 200);
  CHECK(state.body.find("\"factory_password\":true") != std::string::npos);
  CHECK(state.body.find("canopilot") == std::string::npos);
  CHECK_EQ(m.api("GET", "/cp/api/setup", "", "", wall, 0, auth).status, 404);
  CHECK_EQ(m.api("POST", "/cp/api/setup", "", R"({"password":"otra1234"})", wall, 0, auth).status, 404);
}

TEST_CASE("clave de fábrica: una instalación nueva queda con canopilot, persiste y publica el booleano") {
  MemStore store;
  store.data["views"] = R"({"views":[]})";  // Preferencias de pantalla, no configuración de la sala.
  Master m(&store, nullptr, nullptr);
  m.begin();
  const std::string auth = "Basic " + base64_encode("admin:canopilot");
  exige_fabrica(m, auth);
  // Avisos de temperatura de fábrica: prendidos y guardados.
  CHECK_EQ(m.settings().temp_high_c, 32.0f);
  CHECK_EQ(m.settings().temp_low_c, 15.0f);
  CHECK(store.data["settings"].find("\"temp_high_c\":32") != std::string::npos);
  // La entrada nombra al usuario y, mientras siga la de fábrica, la contraseña.
  CHECK(m.login_page().find("<b>admin</b>") != std::string::npos);
  CHECK(m.login_page().find("<b>canopilot</b>") != std::string::npos);
  CHECK(store.data.count("settings") == 1U);
  CHECK(store.data["settings"].find("canopilot") != std::string::npos);
  CHECK(store.data["settings"].find("\"web_password_enabled\":true") != std::string::npos);
  Master reboot(&store, nullptr, nullptr);
  reboot.begin();
  exige_fabrica(reboot, auth);
  CHECK_EQ(reboot.api("POST", "/cp/api/settings", "",
                      R"({"web_password_enabled":true,"web_password":"clave1234"})", cptest::at(10, 0), 0, auth)
               .status,
           200);
  const std::string nueva = "Basic " + base64_encode("admin:clave1234");
  const auto changed = reboot.api("GET", "/cp/api/state", "", "", cptest::at(10, 0), 0, nueva);
  CHECK_EQ(changed.status, 200);
  CHECK(changed.body.find("\"factory_password\":false") != std::string::npos);
  CHECK(changed.body.find("canopilot") == std::string::npos);
  CHECK(changed.body.find("clave1234") == std::string::npos);
  CHECK(reboot.login_page().find("canopilot") == std::string::npos);
  CHECK(reboot.login_page().find("clave1234") == std::string::npos);
  CHECK(reboot.login_page().find("<b>admin</b>") != std::string::npos);

  MemStore caido;
  caido.fail_save = true;
  Master failed(&caido, nullptr, nullptr);
  failed.begin();
  CHECK(failed.settings().web_password == "canopilot");
  CHECK(failed.settings().web_password_enabled);
  CHECK(caido.data.count("settings") == 0U);
  caido.fail_save = false;
  Master retry(&caido, nullptr, nullptr);
  retry.begin();
  exige_fabrica(retry, auth);
  CHECK(caido.data.count("settings") == 1U);
}

TEST_CASE("clave de fábrica: ajustes guardados ilegibles no apagan la contraseña ni se pisan") {
  const std::string auth = "Basic " + base64_encode("admin:canopilot");
  const auto rige_fabrica = [&](Master &m) {
    CHECK(m.settings().web_password_enabled);
    CHECK(m.settings().web_password == "canopilot");
    CHECK(!m.authorized(""));
    CHECK(m.authorized(auth));
    CHECK(m.login_page().find("<b>canopilot</b>") != std::string::npos);
    CHECK_EQ(m.api("GET", "/cp/api/state", "", "", cptest::at(10, 0), 0).status, 401);
  };
  // Lectura fallida: no es instalación nueva y no se guarda nada.
  FailStore falla;
  Master a(&falla, nullptr, nullptr);
  a.begin();
  rige_fabrica(a);
  CHECK(falla.data.count("settings") == 0U);
  // JSON roto y contenido inválido: lo guardado queda como estaba.
  for (const char *roto : {"{no es json", R"({"web_password_enabled":true,"web_password":"ab"})"}) {
    MemStore store;
    store.data["settings"] = roto;
    Master m(&store, nullptr, nullptr);
    m.begin();
    rige_fabrica(m);
    CHECK(store.data["settings"] == roto);
  }
  // Respaldo ilegible y formato más nuevo.
  for (const char *blob : {"{roto", R"({"version":999,"config":{}})"}) {
    MemStore store;
    store.data["config"] = blob;
    Master m(&store, nullptr, nullptr);
    m.begin();
    rige_fabrica(m);
    CHECK(store.data["config"] == blob);
  }
  // Ajustes legibles con la contraseña apagada a propósito: se respeta.
  MemStore apagada;
  apagada.data["settings"] = R"({"web_password_enabled":false})";
  Master libre(&apagada, nullptr, nullptr);
  libre.begin();
  CHECK(!libre.settings().web_password_enabled);
  CHECK(libre.authorized(""));
}

// Un almacén que no puede leer una sección (el archivo tomado por otro programa) sólo mientras arranca el master.
struct TomadoStore : MemStore {
  std::string tomada;
  StoreRead read_status(const std::string &section, std::string &out) override {
    if (section == this->tomada) return StoreRead::READ_FAILED;
    return Store::read_status(section, out);
  }
};

TEST_CASE("config: lo que no se pudo leer al arrancar no se pisa") {
  const auto wall = cptest::at(10, 0);
  for (const char *tomada : {"devices", "config", "formato"}) {
    TomadoStore store;
    store.data["devices"] = R"({"devices":[]})";
    store.data["settings"] = R"({"web_password_enabled":false})";
    store.data[tomada] = R"({"version":1,"guardado":"antes"})";
    const std::string antes = store.data[tomada], equipos = store.data["devices"];
    store.tomada = tomada;
    Master m(&store, nullptr, nullptr);
    m.begin();
    store.tomada.clear();  // el archivo ya se soltó: escribir andaría
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.9", "nuevo", true, 1000);
    const auto alta = m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"nuevo","links":[]})", wall, 1000);
    CHECK_EQ(alta.status, 500);
    CHECK(alta.body.find("no se pudo leer al arrancar") != std::string::npos);
    CHECK(store.data[tomada] == antes);
    CHECK(store.data["devices"] == equipos);
    CHECK(m.api("GET", "/cp/api/state", "", "", wall, 1000).body.find("no se pudo leer del disco") != std::string::npos);
  }
}

TEST_CASE("clave inicial: la actualización conserva el acceso sin clave en formatos existentes") {
  MemStore source;
  source.data["settings"] = R"({"web_password_enabled":false})";
  Master legacy(&source, nullptr, nullptr);
  legacy.begin();
  const auto wall = cptest::at(10, 0);
  const auto backup = legacy.api("GET", "/cp/api/backup", "", "", wall, 0);
  CHECK_EQ(backup.status, 200);
  const std::map<std::string, std::string> existing[] = {
      source.data, {{"settings", "{}"}}, {{"room", "{}"}}, {{"formato", R"({"version":1})"}},
      {{"config", backup.body}}};  // ajustes ilegibles: ver «ajustes guardados ilegibles»
  for (const auto &data : existing) {
    MemStore store;
    store.data = data;
    Master m(&store, nullptr, nullptr);
    m.begin();
    CHECK(!m.settings().web_password_enabled);
    CHECK(m.authorized(""));
    CHECK_EQ(m.settings().temp_high_c, 0.0f);  // una instalación existente no recibe avisos nuevos
    CHECK(m.login_page().find("canopilot") == std::string::npos);
    const auto state = m.api("GET", "/cp/api/state", "", "", wall, 0);
    CHECK_EQ(state.status, 200);
    CHECK(state.body.find("\"factory_password\":false") != std::string::npos);
    CHECK(m.settings().web_password != "canopilot");
    CHECK_EQ(m.api("POST", "/cp/api/settings", "", "{}", wall, 0).status, 200);
    CHECK_EQ(m.api("POST", "/cp/api/setup", "", R"({"password":"clave1234"})", wall, 0).status, 404);
  }
}

TEST_CASE("api clave: los POST que escriben dan 401 sin clave y no 401 con clave") {
  MemStore store;
  store.data["settings"] = "{}";
  Master m(&store, nullptr, nullptr);
  m.begin();
  activar(m);
  const std::string buena = "Basic " + base64_encode("admin:clave1234");
  bool backup = false;
  bool confirm = false;
  bool shortcut = false;
  CHECK(kEscriturasN >= 40);
  for (int i = 0; i < kEscriturasN; ++i) {
    const char *path = kEscrituras[i];
    backup = backup || std::strcmp(path, "/cp/api/backup") == 0;
    confirm = confirm || std::strcmp(path, "/cp/api/devices/confirm") == 0;
    shortcut = shortcut || std::strcmp(path, "/cp/api/shortcut") == 0;
    const auto sin = m.api("POST", path, "", "{}", cptest::at(10, 0), 1000);
    if (sin.status != 401)
      cptest::report(__FILE__, __LINE__, std::string(path) + " sin clave dio " + std::to_string(sin.status));
  }
  CHECK(backup);
  CHECK(confirm);
  CHECK(shortcut);
  // Con la clave, después: un POST autenticado (el respaldo) puede cambiar el estado, y el 401 de arriba ya quedó.
  for (int i = 0; i < kEscriturasN; ++i) {
    const char *path = kEscrituras[i];
    const auto con = m.api("POST", path, "", "{}", cptest::at(10, 0), 2000, buena);
    if (con.status == 401)
      cptest::report(__FILE__, __LINE__, std::string(path) + " con clave dio 401");
  }
}

TEST_CASE("api clave: sin clave no se escribe el registro ni el reloj") {
  MemStore store;
  store.data["settings"] = "{}";
  cptest::FakeLog log;
  Master m(&store, &log, nullptr);
  m.begin();
  activar(m);
  store.data.erase("clock");
  log.records.clear();
  // El reloj se vuelve a guardar recién a los 15 min: un pedido pegado al anterior no lo delataría.
  const uint32_t despues = 20U * 60U * 1000U;
  // Otro día: si el arranque ya anotó el contexto de hoy, un GET sin clave igual no tiene que anotarlo de nuevo.
  const auto estado = m.api("GET", "/cp/api/state", "", "", cptest::at(10, 0, 0, 3), despues);
  CHECK_EQ(estado.status, 401);
  const auto historia = m.api("POST", "/cp/api/history", "", "{}", cptest::at(11, 0), despues + 1);
  CHECK_EQ(historia.status, 401);
  CHECK(store.data.count("clock") == 0U);
  for (const auto &rec : log.records)
    CHECK(rec.id != std::string("analysis_context"));
  CHECK(m.settings().web_password_enabled);
}

TEST_CASE("api clave: el POST de respaldo del host mira la clave antes de las cámaras") {
  // El rechazo de la lista vive en el servidor HTTP, no en Master::api_. El host de Windows no entra en
  // esta suite: se afirma el orden en el fuente, y el zip lo vuelve a ver en caliente.
  const std::string src = fuente("sim/master_host/main.cpp");
  const auto post = src.find("server.Post(\"/cp/api/backup\"");
  CHECK(post != std::string::npos);
  const auto valid = src.find("valid_list", post);
  const auto auth = src.find("authorized(", post);
  CHECK(valid != std::string::npos);
  CHECK(auth != std::string::npos);
  CHECK(auth < valid);
}

TEST_CASE("login: la página de entrada dice cómo entrar y nombra la clave de fábrica solo mientras siga activa") {
  MemStore store;
  store.data["views"] = R"({"views":[]})";
  Master m(&store, nullptr, nullptr);
  m.begin();
  const std::string auth = "Basic " + base64_encode("admin:canopilot");
  exige_fabrica(m, auth);
  const std::string de_fabrica = m.login_page();
  CHECK(de_fabrica.find("El navegador te va a pedir usuario y contraseña.") != std::string::npos);
  CHECK(de_fabrica.find("La primera vez: <b>admin</b> / <b>canopilot</b>") != std::string::npos);
  CHECK(de_fabrica.find("First time: <b>admin</b> / <b>canopilot</b>") != std::string::npos);
  CHECK(de_fabrica.find("recargá") == std::string::npos);

  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"web_password_enabled":true,"web_password":"clave1234"})",
                 cptest::at(10, 0), 0, auth)
               .status,
           200);
  const std::string cambiada = m.login_page();
  CHECK(cambiada.find("El navegador te va a pedir usuario y contraseña.") != std::string::npos);
  CHECK(cambiada.find("<b>admin</b>") != std::string::npos);
  CHECK(cambiada.find("canopilot") == std::string::npos);
  CHECK(cambiada.find("La primera vez") == std::string::npos);
  CHECK(cambiada.find("First time") == std::string::npos);

  const std::string mala = m.login_page(true);
  CHECK(mala.find("Usuario o contraseña incorrectos.") != std::string::npos);
  CHECK(mala.find("Wrong user name or password.") != std::string::npos);
  CHECK(mala.find("El navegador te va a pedir") == std::string::npos);
  CHECK(mala.find("canopilot") == std::string::npos);
}
