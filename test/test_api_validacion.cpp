// Validación de la API: un pedido inválido no puede responder 2xx y dejar un estado inválido.
// Los PROBE sólo imprimen.
#include <cstdio>
#include <map>
#include <string>

#include <ArduinoJson.h>

#include "devices.h"
#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {

struct HProbeStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = this->data.find(section);
    if (it == this->data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    this->data[section] = value;
    return true;
  }
};

struct HRig {
  HProbeStore store;
  Master m{&store, nullptr, nullptr};
  HRig() { this->m.begin(); }
};

void hprobe(const char *tag, const ApiResponse &r) {
  std::printf("PROBE %-44s -> %d %.200s\n", tag, r.status, r.body.c_str());
}

ApiResponse hcall(Master &m, const char *method, const char *path, const std::string &body, uint32_t now = 0) {
  return m.api(method, path, "", body, at(10, 0), now);
}

size_t hsize(const std::string &body, const char *key) {
  JsonDocument d;
  deserializeJson(d, body);
  return d[key].size();
}

long long hlinks(Master &m, const char *id) {
  const Device *d = m.registry().find(id);
  return d ? static_cast<long long>(d->links.size()) : -1LL;
}

void hconfirm_riego(Master &m, uint32_t now_ms) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.20", "cp-riego", true, now_ms);
  const std::string body = R"({"id":"cp-riego","new_id":"riego1","room":"cuarto","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},
    {"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},
    {"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]})";
  hprobe("confirm riego1 (base)", hcall(m, "POST", "/cp/api/devices/confirm", body, now_ms));
}

void hconfirm_aire(Master &m, uint32_t now_ms) {
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.30", "cp-pot", true, now_ms);
  hcall(m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-pot","new_id":"potencia1","room":"cuarto","kind":"potencia","links":[{"entity":"switch/Aire","key":"potencia1/aire","role":"aire","protection":false}]})", now_ms);
}

const char *kHRule = R"({"rules":[{"id":"aire","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/aire","on":true}]}]})";

}  // namespace

// Un manual con minutes como texto ("5") llega como 0 y queda ON sin plazo; con número, vence a los 5 min.
TEST_CASE("API manual: minutes como texto no debe quedar sin plazo") {
  HRig control;
  hconfirm_riego(control.m, 0);
  control.m.take_outbox();
  control.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":5})", at(10, 0), 1000);

  HRig r;
  hconfirm_riego(r.m, 0);
  r.m.take_outbox();
  const ApiResponse resp =
      r.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":"5"})", at(10, 0), 1000);
  hprobe("manual minutes \"5\" (texto)", resp);
  hprobe("manual minutes 5 (control)", control.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":5})", at(10, 0), 1000));

  const auto c = control.m.room().arbiter().resolve("riego1/zona1");
  const auto b = r.m.room().arbiter().resolve("riego1/zona1");
  std::printf("PROBE   tras la orden: control on=%d dur_ms=%lld | texto on=%d dur_ms=%lld\n", static_cast<int>(c.on),
              static_cast<long long>(c.duration_ms), static_cast<int>(b.on), static_cast<long long>(b.duration_ms));
  CHECK_EQ(static_cast<long long>(c.duration_ms), 300000LL);  // control: debe pasar
  CHECK(resp.status != 200 || static_cast<long long>(b.duration_ms) == 300000LL);

  control.m.tick(at(10, 0), 1000 + 301000);
  r.m.tick(at(10, 0), 1000 + 301000);
  const auto c2 = control.m.room().arbiter().resolve("riego1/zona1");
  const auto b2 = r.m.room().arbiter().resolve("riego1/zona1");
  std::printf("PROBE   a los 301 s: control on=%d | texto on=%d\n", static_cast<int>(c2.on), static_cast<int>(b2.on));
  CHECK(!c2.on);  // control: debe pasar
  CHECK(resp.status != 200 || !b2.on);
}

// Un "on" ausente o de texto cambia el estado de la regla: ausente la apaga; "false" la prende.
TEST_CASE("API rules/enable: sin on o con texto no debe cambiar la regla") {
  HRig r;
  hconfirm_aire(r.m, 0);
  hcall(r.m, "POST", "/cp/api/rules", kHRule);
  const ApiResponse sin_on = hcall(r.m, "POST", "/cp/api/rules/enable", R"({"id":"aire"})");
  hprobe("rules/enable sin on", sin_on);
  CHECK(sin_on.status != 200);  // defecto: 200 y la regla queda deshabilitada
  JsonDocument d;
  deserializeJson(d, hcall(r.m, "GET", "/cp/api/rules", "").body);
  CHECK(d["rules"][0]["enabled"].as<bool>());

  hcall(r.m, "POST", "/cp/api/rules/enable", R"({"id":"aire","on":true})");
  const ApiResponse falso = hcall(r.m, "POST", "/cp/api/rules/enable", R"({"id":"aire","on":"false"})");
  hprobe("rules/enable on \"false\" (texto)", falso);
  JsonDocument d2;
  deserializeJson(d2, hcall(r.m, "GET", "/cp/api/rules", "").body);
  std::printf("PROBE   enabled tras on \"false\" = %d\n", static_cast<int>(d2["rules"][0]["enabled"].as<bool>()));
  CHECK(falso.status != 200 || !d2["rules"][0]["enabled"].as<bool>());
}

// Re-confirmar un equipo sin "links" (o con links de otro tipo) borra su cableado en silencio.
TEST_CASE("API devices/confirm: links ausente o roto no debe borrar el cableado") {
  HRig r;
  hconfirm_riego(r.m, 0);
  CHECK_EQ(hlinks(r.m, "riego1"), 3LL);

  const ApiResponse roto = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"riego1","kind":"riego","links":"x"})");
  hprobe("reconfirm links=\"x\"", roto);
  std::printf("PROBE   links de riego1 = %lld\n", hlinks(r.m, "riego1"));
  CHECK(roto.status != 200 || hlinks(r.m, "riego1") == 3LL);

  hconfirm_riego(r.m, 0);
  const ApiResponse sin = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"riego1","kind":"riego"})");
  hprobe("reconfirm sin links", sin);
  std::printf("PROBE   links de riego1 = %lld\n", hlinks(r.m, "riego1"));
  CHECK(sin.status != 200 || hlinks(r.m, "riego1") == 3LL);
}

// Dos órdenes de la misma zona: la segunda responde 200 y no se encola (se descarta en silencio).
TEST_CASE("API irrigate: segunda orden de la misma zona no debe responder ok sin efecto") {
  HRig r;
  hconfirm_riego(r.m, 0);
  r.m.take_outbox();
  hprobe("irrigate zona 1 por 1 min", hcall(r.m, "POST", "/cp/api/irrigate", R"({"zone":1,"seconds":60})", 1000));
  const ApiResponse resp = hcall(r.m, "POST", "/cp/api/irrigate", R"({"zone":1,"seconds":1800})", 2000);
  hprobe("irrigate zona 1 por 30 min (en curso)", resp);
  const long long restante = static_cast<long long>(r.m.room().irrigation().total_remaining_ms(2000));
  std::printf("PROBE   total_remaining_ms tras la 2a orden = %lld\n", restante);
  CHECK(resp.status != 200 || restante >= 1800000LL);
}

// Una salida que no existe responde 200 y deja un manual registrado.
TEST_CASE("API manual: salida inexistente no debe responder ok") {
  HRig r;
  const ApiResponse resp = hcall(r.m, "POST", "/cp/api/manual", R"({"output":"nope/x","on":true,"minutes":5})", 1000);
  hprobe("manual salida inexistente", resp);
  const auto res = r.m.room().arbiter().resolve("nope/x");
  std::printf("PROBE   resolve(nope/x): known=%d on=%d\n", static_cast<int>(res.known), static_cast<int>(res.on));
  CHECK(resp.status != 200);
}

// Un room con id vacío se acepta y queda como nombre del cuarto.
TEST_CASE("API room: id vacio no debe aceptarse") {
  HRig r;
  const ApiResponse vacio = hcall(r.m, "POST", "/cp/api/room", R"({"id":"","light_mode":"schedule","on_lux":1000,"off_lux":100})");
  hprobe("room id vacio (cuerpo completo)", vacio);
  CHECK(vacio.status != 200);
  const ApiResponse largo = hcall(r.m, "POST", "/cp/api/room", R"({"id":")" + std::string(300, 'a') + R"(","light_mode":"schedule","on_lux":1000,"off_lux":100})");
  hprobe("room id 300 chars (cuerpo completo)", largo);
  CHECK(largo.status != 200);
}

// Fuera de la secuencia, la bomba y las válvulas aceptaban ON sin plazo y quedaban prendidas.
TEST_CASE("API manual: riego sin plazo no queda prendido") {
  HRig r;
  hconfirm_riego(r.m, 0);
  hconfirm_aire(r.m, 0);
  r.m.take_outbox();
  const ApiResponse sin = r.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true})", at(10, 0), 1000);
  CHECK_EQ(sin.status, 400);
  CHECK(sin.body.find("plazo") != std::string::npos);
  CHECK(!r.m.room().arbiter().resolve("riego1/zona1").on);

  const ApiResponse bomba = r.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/bomba","on":true,"minutes":0})", at(10, 0), 1000);
  CHECK_EQ(bomba.status, 400);
  CHECK(!r.m.room().arbiter().resolve("riego1/bomba").on);

  const ApiResponse con = r.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/zona1","on":true,"minutes":1})", at(10, 0), 1000);
  CHECK_EQ(con.status, 200);
  const auto prendida = r.m.room().arbiter().resolve("riego1/zona1");
  CHECK(prendida.on);
  CHECK_EQ(static_cast<long long>(prendida.duration_ms), 60000LL);

  const ApiResponse off = r.m.api("POST", "/cp/api/manual", "", R"({"output":"riego1/bomba","on":false})", at(10, 0), 1000);
  CHECK_EQ(off.status, 200);

  const ApiResponse otra = r.m.api("POST", "/cp/api/manual", "", R"({"output":"potencia1/aire","on":true})", at(10, 0), 1000);
  CHECK_EQ(otra.status, 200);
  CHECK(r.m.room().arbiter().resolve("potencia1/aire").on);
}

// Dispositivo confirmado sin room válido: se acepta y su clave no entra al cuarto (probe).
TEST_CASE("API probe: devices room vacio vs cuarto") {
  HRig r;
  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.50", "cp-sr", true, 0);
  hprobe("confirm room vacio", hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sr","new_id":"sr1","room":"","kind":"riego","links":[{"entity":"switch/S","key":"sr1/s","role":"bomba"}]})"));
  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.51", "cp-sc", true, 0);
  hprobe("confirm room cuarto", hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sc","new_id":"sc1","room":"cuarto","kind":"riego","links":[{"entity":"switch/S","key":"sc1/s","role":"bomba"}]})"));
  std::printf("PROBE   resolve(sr1/s).known=%d  resolve(sc1/s).known=%d\n",
              static_cast<int>(r.m.room().arbiter().resolve("sr1/s").known),
              static_cast<int>(r.m.room().arbiter().resolve("sc1/s").known));
}

// Backup: POST con cuerpo parcial. Un 200 que deja sin reglas es un defecto.
TEST_CASE("API backup: POST parcial no debe borrar reglas ni equipos") {
  HRig r;
  hconfirm_riego(r.m, 0);
  hcall(r.m, "POST", "/cp/api/rules", kHRule);
  const std::string respaldo = hcall(r.m, "GET", "/cp/api/backup", "").body;
  std::printf("PROBE   backup GET (inicio) = %.300s\n", respaldo.c_str());
  const ApiResponse vacio = hcall(r.m, "POST", "/cp/api/backup", "{}");
  hprobe("backup POST {}", vacio);
  std::printf("PROBE   tras {}: reglas=%zu equipos=%zu\n", hsize(hcall(r.m, "GET", "/cp/api/rules", "").body, "rules"),
              hsize(hcall(r.m, "GET", "/cp/api/devices", "").body, "devices"));
  CHECK(vacio.status != 200 || hsize(hcall(r.m, "GET", "/cp/api/rules", "").body, "rules") == 1);
}

// Room vacío deja el equipo fuera del cuarto. kind vacío se acepta: no es obligatorio.
// Un equipo con cuarto válido sí se confirma (control).
TEST_CASE("API devices/confirm: room vacio no debe aceptarse, kind vacio si") {
  HRig r;
  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.50", "cp-sr", true, 0);
  const ApiResponse room_vacio = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sr","new_id":"sr1","room":"","kind":"riego","links":[{"entity":"switch/S","key":"sr1/s","role":"bomba"}]})");
  hprobe("confirm room vacio", room_vacio);
  CHECK_EQ(room_vacio.status, 400);

  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.51", "cp-sk", true, 0);
  const ApiResponse kind_vacio = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sk","new_id":"sk1","room":"cuarto","kind":"","links":[{"entity":"switch/S","key":"sk1/s","role":"bomba"}]})");
  hprobe("confirm kind vacio", kind_vacio);
  CHECK_EQ(kind_vacio.status, 200);

  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.52", "cp-sc", true, 0);
  const ApiResponse bien = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sc","new_id":"sc1","room":"cuarto","kind":"riego","links":[{"entity":"switch/S","key":"sc1/s","role":"bomba"}]})");
  hprobe("confirm room cuarto kind riego (control)", bien);
  CHECK_EQ(bien.status, 200);
}

// Un cuarto que no es el del master no existe: el alta da 404 (como "no existe ese dispositivo") y no confirma nada.
TEST_CASE("API devices/confirm: room inexistente da 4xx") {
  HRig r;
  r.m.on_discovered(DriverKind::ESPHOME, "192.168.1.53", "cp-sx", true, 0);
  const ApiResponse otro = hcall(r.m, "POST", "/cp/api/devices/confirm", R"({"id":"cp-sx","new_id":"sx1","room":"otro","kind":"riego","links":[{"entity":"switch/S","key":"sx1/s","role":"bomba"}]})");
  hprobe("confirm room otro (inexistente)", otro);
  CHECK_EQ(otro.status, 404);
  CHECK(r.m.registry().find("sx1") == nullptr);
}
