// «Se cayó la sala» (T72): si callan juntos todos los equipos que hablaban (3 o más, dentro de una ventana) sale UN aviso
// con cuántos y desde qué hora, y los sueltos no van a Telegram (siguen en la lista). Al volver, UN «volvió la sala»;
// el que no vuelve en 5 min recupera su aviso. Si el que se colgó fue el master, el texto lo dice. Además: Telegram
// dice si recibió cada aviso («entregado» o «sin entregar») y la API lo publica.
#include <ArduinoJson.h>
#include <string>

#include "alerts.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "notification_delivery.h"

using namespace cp;
using cptest::at;
using cptest::at_second;

namespace {
constexpr uint32_t kMin = 60000U;
constexpr uint32_t kT0 = 1000000U;

// Alerts solo, con el reloj de la sala 10:00:00 en kT0. Cada paso es un tick de 10 s.
struct Sala {
  cptest::FakeNotifier notify;
  Alerts alerts{&notify, 0, 5 * kMin};
  uint32_t ms{kT0};
  explicit Sala(uint32_t window = 2 * kMin) { alerts.set_fall_window(window); }
  WallTime wall() const { return at_second(36000 + (ms - kT0) / 1000U); }
  void tick() {
    ms += 10000U;
    alerts.set_time(this->wall());
    alerts.check_devices(ms);
  }
  void tick_for(uint32_t seconds) { for (uint32_t s = 0; s < seconds; s += 10U) this->tick(); }
  void hear(const char *id) { alerts.device_seen(id, ms); }
};

// Habla cada uno en su momento (d1 en 0 s … d5 en 90 s) y después callan todos.
void five_talk(Sala &s) {
  const char *ids[] = {"d1", "d2", "d3", "d4", "d5"};
  const uint32_t at_s[] = {0, 20, 40, 60, 90};
  s.alerts.set_time(s.wall());
  for (uint32_t t = 0; t <= 90; t += 10) {
    for (int i = 0; i < 5; ++i)
      if (at_s[i] == t) s.hear(ids[i]);
    if (t < 90) s.tick();
  }
}

}  // namespace

TEST_CASE("sala caída: cinco equipos callan juntos y sale un solo aviso con cuántos y desde qué hora") {
  Sala s;
  five_talk(s);
  // d5 habló en el segundo 90 (10:01:30); d1 cruza los 5 min a los 300 s, 210 s después.
  s.tick_for(200);
  CHECK(s.notify.texts.empty());
  s.tick_for(20);
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.notify.texts.size() == 1U && s.notify.texts[0] == "⚠️ Se cayó la sala: 5 equipos sin señal desde las 10:01");
  // Los sueltos siguen en la lista (y se ven en la web) aunque no salgan por Telegram.
  CHECK_EQ(s.alerts.active().count("sin-senal:d1"), 1U);
  s.tick_for(600);
  CHECK_EQ(s.alerts.active().count("sin-senal:d5"), 1U);
  CHECK_EQ(s.notify.texts.size(), 1U);
}

TEST_CASE("sala caída: al volver todos sale un solo «volvió la sala» con cuánto duró") {
  Sala s;
  five_talk(s);
  s.tick_for(250);
  CHECK_EQ(s.notify.texts.size(), 1U);
  for (const char *id : {"d1", "d2", "d3", "d4", "d5"}) s.hear(id);
  s.tick();
  CHECK_EQ(s.notify.texts.size(), 2U);
  // Habló por última vez en el segundo 90 y volvió en el 340: 4 min.
  CHECK(s.notify.texts.size() == 2U && s.notify.texts[1] == "✅ Volvió la sala tras 4 min");
  CHECK(s.alerts.active().empty());
}

TEST_CASE("sala caída: el que no vuelve en 5 min recupera su aviso propio") {
  Sala s;
  five_talk(s);
  s.tick_for(250);
  const auto otros = [&] { for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id); };
  otros();
  s.tick();  // vuelve el primero (segundo 350)
  CHECK_EQ(s.notify.texts.size(), 1U);  // todavía espera a d5
  for (int i = 0; i < 29; ++i) { otros(); s.tick(); }  // hasta el segundo 640
  CHECK_EQ(s.notify.texts.size(), 1U);
  for (int i = 0; i < 2; ++i) { otros(); s.tick(); }  // pasan los 5 min de espera
  CHECK_EQ(s.notify.texts.size(), 3U);
  CHECK(s.notify.texts.size() == 3U && s.notify.texts[1] == "✅ Volvió la sala tras 4 min");
  CHECK(s.notify.texts.size() == 3U && s.notify.texts[2] == "⚠️ d5 sin señal");
}

TEST_CASE("avisos: si vuelve a pasar dentro de los 10 min y sigue, sale al cumplirlos y una sola vez") {
  cptest::FakeNotifier notify;
  Alerts alerts(&notify, 0, 5 * kMin);
  uint32_t ms = kT0;
  alerts.raise("x", "algo", ms);
  alerts.clear("x", ms += kMin);
  for (int i = 0; i < 8; ++i) alerts.raise("x", "algo", ms += kMin);
  CHECK_EQ(notify.texts.size(), 1U);
  for (int i = 0; i < 30; ++i) alerts.raise("x", "algo", ms += kMin);
  CHECK_EQ(notify.texts.size(), 2U);
}

TEST_CASE("sala caída: el que no vuelve avisa aunque haya avisado poco antes de la caída") {
  Sala s;
  five_talk(s);
  const auto otros = [&] { for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id); };
  while (s.notify.texts.empty() && s.ms < kT0 + 60 * kMin) { otros(); s.tick(); }
  CHECK(s.notify.texts.size() == 1U && s.notify.texts[0] == "⚠️ d5 sin señal");
  s.hear("d5");
  s.tick();
  const size_t antes = s.notify.texts.size();
  s.tick_for(330);  // callan los cinco
  CHECK(s.notify.texts.size() == antes + 1 && s.notify.texts.back().find("Se cayó la sala") != std::string::npos);
  for (int i = 0; i < 90; ++i) { otros(); s.tick(); }
  size_t sueltos = 0;
  for (const auto &t : s.notify.texts) sueltos += t == "⚠️ d5 sin señal";
  CHECK_EQ(sueltos, 2U);
}

TEST_CASE("sala caída: un equipo solo que calla avisa solo, como siempre") {
  Sala s;
  five_talk(s);
  // Los otros cuatro siguen hablando; d5 no.
  for (int i = 0; i < 40; ++i) {
    for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id);
    s.tick();
  }
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.notify.texts.size() == 1U && s.notify.texts[0] == "⚠️ d5 sin señal");
}

TEST_CASE("sala caída: callan tres de cinco y los otros dos hablan: nadie sale junto, cada uno avisa") {
  Sala s;
  five_talk(s);
  for (int i = 0; i < 40; ++i) {
    for (const char *id : {"d4", "d5"}) s.hear(id);
    s.tick();
  }
  CHECK_EQ(s.notify.texts.size(), 3U);
  for (const auto &text : s.notify.texts) CHECK(text.find("Se cayó la sala") == std::string::npos);
}

TEST_CASE("sala caída: con menos de tres equipos no hay caída de la sala") {
  Sala s;
  s.alerts.set_time(s.wall());
  s.hear("d1");
  s.hear("d2");
  s.tick_for(330);
  CHECK_EQ(s.notify.texts.size(), 2U);
  for (const auto &text : s.notify.texts) CHECK(text.find("Se cayó la sala") == std::string::npos);
}

TEST_CASE("sala caída: con la ventana en 0 cada equipo avisa solo, como antes") {
  Sala s(0);
  five_talk(s);
  s.tick_for(400);
  CHECK_EQ(s.notify.texts.size(), 5U);
  for (const auto &text : s.notify.texts) CHECK(text.find("Se cayó la sala") == std::string::npos);
}

TEST_CASE("sala caída: un equipo que nunca se oyó no cuenta para la caída") {
  Sala s;
  for (const char *id : {"d1", "d2", "d3"}) s.alerts.watch_device(id, s.ms);
  s.tick_for(330);
  CHECK_EQ(s.notify.texts.size(), 3U);
  for (const auto &text : s.notify.texts) CHECK(text.find("Se cayó la sala") == std::string::npos);
}

TEST_CASE("sala caída: si el master estuvo parado, el aviso lo dice y no habla de la sala") {
  Sala s;
  five_talk(s);
  s.tick();  // último tick antes de colgarse (segundo 100)
  s.ms += 10U * kMin;
  s.alerts.set_time(s.wall());
  s.alerts.check_devices(s.ms);
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.notify.texts.size() == 1U && s.notify.texts[0] == "⚠️ El master estuvo sin atender 10 min");
  s.tick();
  // Al volver los equipos no hace falta otro mensaje: el aviso ya estaba en pasado.
  for (const char *id : {"d1", "d2", "d3", "d4", "d5"}) s.hear(id);
  s.tick();
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.alerts.active().empty());
}

// El master de PC repone de a uno los segundos que estuvo parado (sim/master_host/main.cpp), con las respuestas de los
// equipos entrando en el medio.
namespace {
struct Repuesta : Sala {
  using Sala::Sala;
  void parado(uint32_t seconds) { this->alerts.note_stall(this->ms, this->ms + seconds * 1000U); }
  void segundos(uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
      this->ms += 1000U;
      this->alerts.set_time(this->wall());
      this->alerts.check_devices(this->ms);
    }
  }
};
}  // namespace

TEST_CASE("sala caída: el master de PC trabado 4 min 25 s que repone los segundos avisa él, y ningún equipo") {
  Repuesta s;
  five_talk(s);
  s.segundos(40);  // d1 cruza los 5 min de silencio a mitad de la reposición
  s.parado(265);
  s.segundos(100);
  s.hear("d3");  // una respuesta que entra con la hora atrasada
  s.segundos(164);
  CHECK(s.notify.texts.empty());
  s.segundos(1);
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.notify.texts.size() == 1U && s.notify.texts[0] == "⚠️ El master estuvo sin atender 5 min");
  s.segundos(60);
  for (const char *id : {"d1", "d2", "d3", "d4", "d5"}) s.hear(id);
  s.segundos(200);
  CHECK_EQ(s.notify.texts.size(), 1U);
  CHECK(s.alerts.active().empty());
}

TEST_CASE("sala caída: después de un master parado, el que no vuelve en 5 min recupera su aviso") {
  Repuesta s;
  five_talk(s);
  s.parado(265);
  s.segundos(265);
  for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id);
  s.segundos(290);
  for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id);
  CHECK_EQ(s.notify.texts.size(), 1U);
  s.segundos(20);
  CHECK_EQ(s.notify.texts.size(), 2U);
  CHECK(s.notify.texts.size() == 2U && s.notify.texts[1] == "⚠️ d5 sin señal");
}

TEST_CASE("sala caída: si después de un master parado no vuelve nadie, a los 5 min la caída es de la sala") {
  Repuesta s;
  five_talk(s);
  s.parado(265);
  s.segundos(265 + 310);
  CHECK_EQ(s.notify.texts.size(), 2U);
  CHECK(s.notify.texts.size() == 2U && s.notify.texts[1] == "⚠️ Se cayó la sala: 5 equipos sin señal desde las 10:01");
}

TEST_CASE("sala caída: si el master se traba con la sala ya caída avisa igual, y sigue la misma caída hasta que vuelven") {
  Repuesta s;
  five_talk(s);
  s.segundos(250);
  CHECK_EQ(s.notify.texts.size(), 1U);
  s.parado(265);
  s.segundos(265);
  CHECK_EQ(s.notify.texts.size(), 2U);
  CHECK(s.notify.texts.back() == "⚠️ El master estuvo sin atender 5 min");
  s.segundos(700);  // no vuelve nadie: ni «volvió la sala», ni otra caída, ni los sueltos
  CHECK_EQ(s.notify.texts.size(), 2U);
  CHECK_EQ(s.alerts.active().count("master-parado"), 0U);
  CHECK_EQ(s.alerts.active().count("sala-caida"), 1U);
  for (const char *id : {"d1", "d2", "d3", "d4", "d5"}) s.hear(id);
  s.segundos(1);
  CHECK_EQ(s.notify.texts.size(), 3U);
  CHECK(s.notify.texts.back().find("Volvió la sala tras 20 min") != std::string::npos);
  CHECK(s.alerts.active().empty());
}

TEST_CASE("sala caída: si el master se traba mientras la sala vuelve, los que ya habían vuelto no quedan sin señal") {
  Repuesta s;
  five_talk(s);
  s.segundos(250);
  for (const char *id : {"d1", "d2"}) s.hear(id);
  s.segundos(100);
  s.parado(265);
  s.segundos(265 + 200);  // d1 y d2 llevan más de 5 min callados, por el master
  CHECK_EQ(s.notify.texts.size(), 2U);
  CHECK(s.notify.texts.back() == "⚠️ El master estuvo sin atender 5 min");
  for (const char *id : {"d1", "d2", "d3", "d4"}) s.hear(id);
  s.segundos(110);
  size_t sueltos = 0, vueltas = 0;
  for (const auto &t : s.notify.texts) {
    sueltos += t.find(" sin señal") != std::string::npos && t.find("equipos") == std::string::npos;
    vueltas += t.find("Volvió la sala") != std::string::npos;
    if (t.find("⚠️ d") != std::string::npos) CHECK(t == "⚠️ d5 sin señal");
  }
  CHECK_EQ(sueltos, 1U);
  CHECK_EQ(vueltas, 1U);
}

TEST_CASE("sala caída: un master parado menos que la ventana no avisa, y con la ventana en 0 tampoco") {
  Repuesta corto;
  five_talk(corto);
  corto.parado(100);
  corto.segundos(100);
  CHECK(corto.notify.texts.empty());
  Repuesta apagado(0);
  five_talk(apagado);
  apagado.parado(265);
  apagado.segundos(265);
  for (const auto &text : apagado.notify.texts) CHECK(text.find("El master") == std::string::npos);
}

// ---- Entrega: Telegram dice si recibió cada aviso ----

namespace {
struct Entrega {
  MasterSettings settings;
  NotificationDelivery delivery;
  uint32_t ms{1000};
  Entrega() { settings.telegram_token = "fake:no-network"; settings.telegram_chat = "-1"; }
  std::vector<HttpRequest> salir() {
    ms += 5000;
    delivery.tick(settings, ms);
    return delivery.take_outbox(ms);
  }
};
constexpr const char *kOk = R"({"ok":true})";
}  // namespace

TEST_CASE("entrega: un aviso que Telegram recibió queda como entregado con su hora") {
  Entrega e;
  e.delivery.notify(e.settings, "⚠️ aviso", e.ms, "sin-senal:d1", 1000);
  CHECK(e.delivery.delivered("sin-senal:d1", 1000) != nullptr);
  const auto sent = e.salir();
  CHECK_EQ(sent.size(), 1U);
  const auto *antes = e.delivery.delivered("sin-senal:d1", 1000);
  CHECK(antes != nullptr && !antes->ok && !antes->failed);  // en vuelo: todavía no se dice nada
  e.ms += 700;
  e.delivery.complete(sent.at(0), 200, kOk, e.settings, e.ms);
  const auto *ahora = e.delivery.delivered("sin-senal:d1", 1000);
  CHECK(ahora != nullptr && ahora->ok && !ahora->failed && ahora->ok_ms == e.ms);
  // Otra vez del mismo aviso: no es el de ahora.
  CHECK(e.delivery.delivered("sin-senal:d1", 2000) == nullptr);
}

TEST_CASE("entrega: sin respuesta de Telegram sale como sin entregar y el reintento que llega lo corrige") {
  Entrega e;
  e.delivery.notify(e.settings, "⚠️ aviso", e.ms, "k", 7);
  const auto sent = e.salir();
  CHECK_EQ(sent.size(), 1U);
  e.delivery.complete(sent.at(0), 0, "", e.settings, e.ms);
  const auto *caido = e.delivery.delivered("k", 7);
  CHECK(caido != nullptr && caido->failed && !caido->ok);
  e.ms += 30000;  // la primera espera de reintento
  const auto otra = e.delivery.take_outbox(e.ms);
  CHECK_EQ(otra.size(), 1U);
  e.delivery.complete(otra.at(0), 200, kOk, e.settings, e.ms);
  const auto *llego = e.delivery.delivered("k", 7);
  CHECK(llego != nullptr && llego->ok && !llego->failed);
}

TEST_CASE("entrega: un aviso sin clave o sin Telegram configurado no deja anotación") {
  Entrega e;
  e.delivery.notify(e.settings, "suelto", e.ms);
  CHECK(e.delivery.delivered("", 0) == nullptr);
  MasterSettings sin;
  e.delivery.notify(sin, "x", e.ms, "k", 1);
  CHECK(e.delivery.delivered("k", 1) == nullptr);
}

TEST_CASE("entrega: la API de avisos dice entregado con la hora, o sin entregar") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})", at(10, 0), 0).status, 200);
  CHECK(m.room().alerts().raise("k1", "uno", 1000));
  m.tick(at(10, 0, 6), 6000);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), 1U);
  // Lo que dice la API de la entrega del aviso `key`: el objeto serializado, o "null" si no dice nada.
  const auto delivery = [&](const char *key, uint32_t now) {
    JsonDocument doc;
    CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/alerts", "history=0", "", at(10, 0, 10), now).body));
    for (JsonObject a : doc["active"].as<JsonArray>())
      if (std::string(a["key"] | "") == key) {
        std::string out;
        serializeJson(a["delivery"], out);
        return out;
      }
    return std::string("sin aviso");
  };
  CHECK_EQ(delivery("k1", 7000), "null");  // todavía en vuelo: no se dice nada
  m.on_response(out.at(0), 200, kOk, at(10, 0, 8), 8000);
  CHECK_EQ(delivery("k1", 9000), R"({"ok":true,"epoch":)" + std::to_string(at(10, 0, 10).epoch_s - 1) + "}");
  // Un aviso cuyo envío falló: sin entregar.
  CHECK(m.room().alerts().raise("k2", "dos", 20000));
  m.tick(at(10, 0, 26), 26000);
  const auto out2 = m.take_outbox();
  CHECK_EQ(out2.size(), 1U);
  m.on_response(out2.at(0), 500, "", at(10, 0, 27), 27000);
  CHECK_EQ(delivery("k2", 28000), R"({"ok":false})");
}
