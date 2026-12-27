// Sin master, el respaldo del nodo nunca prende un calefactor. El nodo no sabe qué hay en cada salida: se lo dice el
// latido («calef»), y lo guarda para después de un reinicio.
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "configured_store.h"
#include "fakes.h"
#include "harness.h"
#include "hora_nodo.h"
#include "master.h"
#include "profile.h"

using namespace cp;
using cptest::at_second;

namespace {

constexpr int64_t H = 3600;
constexpr int64_t D = 86400;
constexpr size_t kBodyNodoViejo = 192;  // char body_[192] en components/cp_node/cp_node.h, también en los ya grabados

struct Disco : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool ilegible{false};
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
  StoreRead read_status(const std::string &section, std::string &out) override {
    if (this->ilegible && (section == "devices" || section == "config")) return StoreRead::READ_FAILED;
    return ConfiguredStore::read_status(section, out);
  }
};

std::string enlace(const std::string &nombre, const std::string &rol) {
  std::string key = nombre;
  for (char &c : key)
    if (c == ' ') c = '_';
  return "{\"entity\":\"switch/" + nombre + "\",\"key\":\"pot/" + key + "\",\"role\":\"" + rol + "\",\"label\":\"" + nombre +
         "\"}";
}

// El master real con una Potencia dada de alta.
struct Sala {
  Disco &disco;
  cptest::FakeLog log;
  Master m{&disco, &log, nullptr};
  uint32_t ms{1000};
  explicit Sala(Disco &d) : disco(d) { m.begin(); }

  void alta(const std::vector<std::string> &enlaces) {
    m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, ms);
    this->funciones(enlaces);
  }
  void funciones(const std::vector<std::string> &enlaces) {
    std::string links;
    for (const auto &e : enlaces) links += (links.empty() ? "" : ",") + e;
    const auto r = m.api("POST", "/cp/api/devices/confirm", "", R"({"id":"pot","kind":"potencia","links":[)" + links + "]}",
                         cptest::at(10, 0), ms);
    CHECK_EQ(r.status, 200);
  }
  // Los latidos de los próximos 40 s.
  std::vector<std::string> latidos(const WallTime &wall = cptest::at(10, 0)) {
    std::vector<std::string> out;
    for (int i = 0; i < 40; ++i) {
      m.tick(wall, ms += 1000);
      for (const auto &r : m.take_outbox())
        if (r.purpose == HttpRequest::Purpose::HEARTBEAT) out.push_back(r.body);
    }
    return out;
  }
  std::string latido() {
    const auto todos = this->latidos();
    CHECK(!todos.empty());
    return todos.empty() ? std::string() : todos.back();
  }
  int avisos(const std::string &texto) const {
    int n = 0;
    for (const auto &r : log.records)
      if (r.kind == LogKind::EVENT && r.id == "pot" && r.value.find(texto) != std::string::npos) ++n;
    return n;
  }
};

// Un nodo con tres salidas que el master tuvo prendidas todo el día. Guarda la lista como cp_node.cpp: sólo si cambió.
struct Nodo {
  std::unique_ptr<Profile> perfil;
  std::unique_ptr<NodeBackup> respaldo;
  std::vector<bool> estados{false, false, false};
  std::string flash;
  int escrituras{0};

  Nodo() {
    this->arrancar({});
    for (int64_t s = 0; s < D; ++s) {
      const uint32_t t = static_cast<uint32_t>(s * 1000);
      if (s % 30 == 0) this->respaldo->heartbeat(t);
      this->respaldo->tick(at_second(s), t, {true, true, true});
    }
  }
  void arrancar(const std::vector<uint8_t> &guardado) {
    this->perfil = std::make_unique<Profile>(std::vector<std::string>{"salida1", "salida2", "salida3"});
    if (!guardado.empty()) CHECK(this->perfil->deserialize(guardado.data(), guardado.size()));
    this->respaldo = std::make_unique<NodeBackup>(this->perfil.get());
    this->respaldo->set_claves({clave_salida("Salida 1"), clave_salida("Salida 2"), clave_salida("Salida 3")});
    Calefactores lista;
    if (parse_calefactores(this->flash.data(), this->flash.size(), lista)) this->respaldo->cargar_calefactores(lista);
    this->estados = {false, false, false};
  }
  void reiniciar() { this->arrancar(this->perfil->serialize()); }
  // Devuelve si el cuerpo se leyó; sin leer, el latido igual cuenta.
  bool recibir(const std::string &cuerpo, int64_t s) {
    Latido latido;
    const bool leido = cuerpo.size() <= kBodyNodoViejo && parse_latido(cuerpo.data(), cuerpo.size(), latido);
    this->respaldo->heartbeat(static_cast<uint32_t>(s * 1000), leido ? latido : Latido{});
    if (this->respaldo->calefactores_sin_guardar()) {
      this->flash = texto_calefactores(this->respaldo->calefactores());
      ++this->escrituras;
      this->respaldo->calefactores_guardados();
    }
    return leido;
  }
  // Segundos que estuvo prendida cada salida sin master, de `desde` a `hasta`.
  std::vector<int> sin_master(int64_t desde, int64_t hasta, bool con_hora = true) {
    std::vector<int> on(3, 0);
    for (int64_t s = desde; s < hasta; ++s) {
      const auto t = con_hora ? at_second(s) : cptest::no_time();
      for (const auto &c : this->respaldo->tick(t, static_cast<uint32_t>(s * 1000), this->estados))
        this->estados[c.output] = c.on;
      for (size_t i = 0; i < 3; ++i) on[i] += this->estados[i];
    }
    return on;
  }
};

const std::vector<std::string> kConCalefactor{enlace("Salida 1", "extractor"), enlace("Salida 2", "calefactor"),
                                              enlace("Salida 3", "otro")};
const std::vector<std::string> kSinCalefactor{enlace("Salida 1", "extractor"), enlace("Salida 2", "otro"),
                                              enlace("Salida 3", "otro")};

}  // namespace

TEST_CASE("calefactor respaldo: apagado sin master, también tras reiniciar el nodo; las demás siguen") {
  Disco disco;
  Sala sala{disco};
  sala.alta(kConCalefactor);
  Nodo nodo;
  CHECK(nodo.recibir(sala.latido(), D));
  auto on = nodo.sin_master(D, D + 2 * H);
  CHECK_EQ(on[1], 0);
  CHECK(on[0] > H);
  CHECK(on[2] > H);
  // Reinicio sin master: con hora, sin hora y muchos días después.
  nodo.reiniciar();
  on = nodo.sin_master(D + 3 * H, D + 5 * H);
  CHECK_EQ(on[1], 0);
  CHECK(on[0] > H);
  nodo.reiniciar();
  on = nodo.sin_master(D + 6 * H, D + 8 * H, false);
  CHECK_EQ(on[1], 0);
  CHECK(on[0] > H);
  nodo.reiniciar();
  on = nodo.sin_master(20 * D, 20 * D + 2 * H);
  CHECK_EQ(on[1], 0);
  CHECK(on[0] > H);
}

TEST_CASE("calefactor respaldo: el calefactor prendido al irse el master se apaga al entrar en respaldo") {
  Disco disco;
  Sala sala{disco};
  sala.alta(kConCalefactor);
  Nodo nodo;
  nodo.recibir(sala.latido(), D);
  nodo.estados = {true, true, true};
  nodo.sin_master(D, D + 181);
  CHECK(nodo.estados[0]);
  CHECK(!nodo.estados[1]);
}

TEST_CASE("calefactor respaldo: la función cambia en los dos sentidos y sólo se escribe si cambió") {
  Disco disco;
  Sala sala{disco};
  sala.alta(kSinCalefactor);
  Nodo nodo;
  nodo.recibir(sala.latido(), D);
  CHECK_EQ(nodo.escrituras, 0);
  // Otro -> Calefactor.
  sala.funciones(kConCalefactor);
  for (int i = 0; i < 5; ++i) nodo.recibir(sala.latido(), D + 30 * i);
  CHECK_EQ(nodo.escrituras, 1);
  nodo.reiniciar();
  CHECK_EQ(nodo.sin_master(D + H, D + 2 * H)[1], 0);
  // Calefactor -> Otro: vuelve a repetir su historia, también tras un reinicio.
  sala.funciones(kSinCalefactor);
  for (int i = 0; i < 5; ++i) nodo.recibir(sala.latido(), D + 3 * H + 30 * i);
  CHECK_EQ(nodo.escrituras, 2);
  CHECK(nodo.flash.empty());
  nodo.reiniciar();
  CHECK(nodo.sin_master(D + 4 * H, D + 6 * H)[1] > H);
}

TEST_CASE("calefactor respaldo: sin calefactores el latido lo dice con la lista vacía") {
  Disco disco;
  Sala sala{disco};
  sala.alta(kSinCalefactor);
  const auto sin_campo = [](std::string cuerpo, const std::string &lista) {
    const std::string campo = ",\"calef\":\"" + lista + "\"";
    const size_t donde = cuerpo.find(campo);
    CHECK(donde != std::string::npos);
    return donde == std::string::npos ? cuerpo : cuerpo.erase(donde, campo.size());
  };
  for (const auto &cuerpo : sala.latidos()) {
    sin_campo(cuerpo, "");
    Latido latido;
    CHECK(parse_latido(cuerpo.data(), cuerpo.size(), latido));
    CHECK(latido.hay_calefactores);
    CHECK_EQ(latido.calefactores.n, 0U);
  }
  const std::string sin = sin_campo(sala.latido(), "");
  sala.funciones(kConCalefactor);
  const std::string con = sin_campo(sala.latido(), texto_calefactores({{clave_salida("Salida 2")}, 1}));
  // Lo demás no cambia: salvo los segundos del horario, los mismos campos en el mismo orden.
  CHECK_EQ(con.substr(0, con.find("light_off_in_s")), sin.substr(0, sin.find("light_off_in_s")));
  CHECK_EQ(con.back(), '}');
}

TEST_CASE("calefactor respaldo: el latido de un master viejo no toca la lista guardada") {
  Nodo nodo;
  const std::string viejo = R"({"epoch":1790000000,"epoch_est":false,"light_off_in_s":600})";
  CHECK(nodo.recibir(viejo, D));
  CHECK_EQ(nodo.escrituras, 0);
  CHECK(nodo.sin_master(D, D + 2 * H)[1] > H);
  Disco disco;
  Sala sala{disco};
  sala.alta(kConCalefactor);
  nodo.recibir(sala.latido(), D + 3 * H);
  nodo.estados = {false, false, false};  // el master las deja apagadas: hasta los 180 s de silencio siguen como estaban
  CHECK_EQ(nodo.sin_master(D + 3 * H, D + 5 * H)[1], 0);
  const std::string antes = nodo.flash;
  nodo.recibir(viejo, D + 6 * H);
  CHECK_EQ(nodo.flash, antes);
  CHECK_EQ(nodo.escrituras, 1);
  CHECK_EQ(nodo.sin_master(D + 6 * H, D + 8 * H)[1], 0);
  nodo.reiniciar();
  CHECK_EQ(nodo.sin_master(D + 9 * H, D + 11 * H)[1], 0);
  // La vacía, en cambio, la borra: el master nuevo dice que ya no hay ninguno.
  sala.funciones(kSinCalefactor);
  nodo.recibir(sala.latido(), D + 12 * H);
  CHECK(nodo.flash.empty());
  CHECK(nodo.sin_master(D + 12 * H, D + 14 * H)[1] > H);
}

TEST_CASE("calefactor respaldo: una lista dañada, un cuerpo ilegible, largo o sin hora no borran ni cambian nada") {
  Disco disco;
  Sala sala{disco};
  sala.alta(kConCalefactor);
  Nodo nodo;
  nodo.recibir(sala.latido(), D);
  const std::string antes = nodo.flash;
  CHECK_EQ(antes.size(), 6U);
  const std::string base = R"({"epoch":1790000000,"epoch_est":false,"light_off_in_s":600,"calef":)";
  for (const std::string &mala : {std::string("\"12345\""), std::string("\"12345g\""), std::string("\"ABCDEF\""),
                                  std::string("7"), std::string("null"), std::string("[\"123456\"]"),
                                  "\"" + std::string(6 * (Calefactores::kMax + 1), 'a') + "\""}) {
    Latido latido;
    const std::string cuerpo = base + mala + "}";
    CHECK(parse_latido(cuerpo.data(), cuerpo.size(), latido));
    CHECK(!latido.hay_calefactores);
    // El latido sigue valiendo: hora y plazo de luz.
    CHECK_EQ(latido.epoch_s, 1790000000);
    CHECK_EQ(latido.light_off_in_s, 600);
    nodo.recibir(cuerpo, D + 30);
  }
  CHECK(!nodo.recibir("{\"epoch\":17900", D + 60));
  CHECK(!nodo.recibir(base + "\"" + std::string(200, 'a') + "\"}", D + 90));
  CHECK(!nodo.recibir("", D + 120));
  CHECK(nodo.recibir(R"({"epoch":null,"epoch_est":false})", D + 150));
  CHECK_EQ(nodo.flash, antes);
  CHECK_EQ(nodo.escrituras, 1);
  CHECK_EQ(nodo.sin_master(D + 150, D + 2 * H)[1], 0);
  // Lo guardado, ilegible tras el reinicio: se ignora entero.
  nodo.flash = antes.substr(0, 5);
  nodo.reiniciar();
  CHECK_EQ(nodo.respaldo->calefactores().n, 0U);
}

TEST_CASE("calefactor respaldo: el master recién arrancado nombra los calefactores desde el primer latido con hora") {
  Disco disco;
  {
    Sala antes{disco};
    antes.alta(kConCalefactor);
  }
  const std::string clave = texto_calefactores({{clave_salida("Salida 2")}, 1});
  Sala sala{disco};
  const auto latidos = sala.latidos();
  CHECK(!latidos.empty());
  for (const auto &cuerpo : latidos) CHECK(cuerpo.find(clave) != std::string::npos);
  // El latido suelto al reconectar el nodo también los lleva.
  sala.m.on_esphome_event("pot", SseEvent{"state", R"({"id":"switch/Salida 1","name":"Salida 1","state":"OFF","value":false})", ""},
                          cptest::at(10, 1), sala.ms, 7);
  int sueltos = 0;
  for (const auto &r : sala.m.take_outbox()) {
    if (r.purpose != HttpRequest::Purpose::HEARTBEAT) continue;
    ++sueltos;
    CHECK(r.body.find(clave) != std::string::npos);
  }
  CHECK_EQ(sueltos, 1);
  // Con la configuración ilegible el master no conoce sus equipos: no manda ningún latido, y el nodo no borra nada.
  disco.ilegible = true;
  Sala ciega{disco};
  ciega.m.on_discovered(DriverKind::ESPHOME, "192.0.2.40", "pot", true, ciega.ms);
  CHECK(ciega.latidos().empty());
}

TEST_CASE("calefactor respaldo: 12 calefactores con el latido más largo entran en el búfer del nodo viejo") {
  Disco disco;
  Sala sala{disco};
  std::vector<std::string> doce;
  for (int i = 1; i <= 12; ++i) doce.push_back(enlace("Salida " + std::to_string(i), "calefactor"));
  sala.alta(doce);
  // Hora de 10 cifras y luz de 23:59: fin y horario con 5 cifras.
  PhaseTable phases = sala.m.room().phases();
  Phase phase = phases.active();
  phase.lights_on_minute = 6 * 60;
  phase.light_minutes = 1439;
  CHECK(phases.upsert(phase));
  sala.m.room().set_phases(phases);
  WallTime wall = cptest::at(6, 1);
  wall.epoch_s = 4294967295LL;
  std::string largo;
  for (const auto &cuerpo : sala.latidos(wall))
    if (cuerpo.size() > largo.size()) largo = cuerpo;
  std::fprintf(stderr, "  latido de %zu B: %s\n", largo.size(), largo.c_str());
  CHECK(largo.size() <= kBodyNodoViejo);
  Latido latido;
  CHECK(parse_latido(largo.data(), largo.size(), latido));
  CHECK_EQ(latido.epoch_s, 4294967295LL);
  CHECK(latido.light_off_in_s > 10000);
  CHECK(latido.light_on_in_s > 10000);
  CHECK(latido.light_on_s > 10000);
  int nombrados = 0;
  for (int i = 1; i <= 12; ++i) nombrados += latido.calefactores.tiene(clave_salida("Salida " + std::to_string(i)));
  CHECK_EQ(nombrados, 12);
  CHECK_EQ(sala.avisos("calefactor"), 0);
}

TEST_CASE("calefactor respaldo: los que no entran quedan en el log, y la hora y el horario salen igual") {
  Disco disco;
  Sala sala{disco};
  std::vector<std::string> quince;
  for (int i = 1; i <= 15; ++i) quince.push_back(enlace("Salida " + std::to_string(i), "calefactor"));
  sala.alta(quince);
  const std::string cuerpo = sala.latido();
  CHECK(cuerpo.size() <= kBodyNodoViejo);
  Latido latido;
  CHECK(parse_latido(cuerpo.data(), cuerpo.size(), latido));
  CHECK(latido.hay_epoch);
  CHECK(latido.light_on_s > 0);
  CHECK_EQ(latido.calefactores.n, Calefactores::kMax);
  CHECK_EQ(sala.avisos("Salida 14, Salida 15"), 1);
  // Una vez por cambio, no por latido ni por cada guardado de otra cosa.
  sala.latidos();
  sala.funciones(quince);
  CHECK_EQ(sala.avisos("Salida 14, Salida 15"), 1);
}

TEST_CASE("calefactor respaldo: dos salidas con la misma clave quedan en el log") {
  CHECK_EQ(clave_salida("Salida 1896"), clave_salida("Salida 7312"));
  Disco disco;
  Sala sala{disco};
  sala.alta({enlace("Salida 1896", "calefactor"), enlace("Salida 7312", "extractor")});
  CHECK_EQ(sala.avisos("Salida 7312"), 1);
  // Entre dos calefactores no importa: se apagan los dos. Y sin calefactor no se nombra a nadie.
  sala.log.records.clear();
  sala.funciones({enlace("Salida 1896", "calefactor"), enlace("Salida 7312", "calefactor")});
  sala.funciones({enlace("Salida 1896", "otro"), enlace("Salida 7312", "extractor")});
  CHECK_EQ(sala.avisos("Salida 7312"), 0);
  // Los nombres de las recetas del repo no chocan entre sí.
  std::vector<std::string> nombres{"Bomba", "Lámparas", "Valvula CO2"};
  for (int i = 1; i <= 16; ++i) nombres.push_back("Salida " + std::to_string(i));
  for (int i = 1; i <= 8; ++i) nombres.push_back("Zona " + std::to_string(i));
  std::map<uint32_t, std::string> vistos;
  for (const auto &nombre : nombres) CHECK(vistos.emplace(clave_salida(nombre), nombre).second);
}
