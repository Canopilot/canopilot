#include <ArduinoJson.h>
#include "harness.h"
#include "notification_delivery.h"
#include "master.h"
#include "fakes.h"
using namespace cp;
namespace {
struct FakeClock { uint32_t ms{1000}; };
struct DeliveryFixture {
  FakeClock clock;
  MasterSettings settings;
  NotificationDelivery delivery;
  // Transporte falso: captura pedidos; nunca abre conexiones.
  std::vector<HttpRequest> sent;
  DeliveryFixture() { settings.telegram_token = "fake:no-network"; settings.telegram_chat = "-1"; }
  void drain() { delivery.tick(settings, clock.ms); sent = delivery.take_outbox(clock.ms); }
  void reply(const HttpRequest &r, int status, const std::string &body = "") {
    delivery.complete(r, status, body, settings, clock.ms);
  }
  HttpRequest alert(const std::string &text = "aviso") {
    delivery.notify(settings, text, clock.ms); clock.ms += 5000; drain();
    CHECK_EQ(sent.size(), size_t{1}); return sent.at(0);
  }
};
constexpr const char *ok = R"({"ok":true})";
std::string text(const HttpRequest &r) {
  JsonDocument doc; CHECK(!deserializeJson(doc, r.body)); return doc["text"].as<std::string>();
}
}
TEST_CASE("delivery: tiempos explicitos agrupan en orden al cumplir 5 segundos") {
  DeliveryFixture f;
  f.delivery.notify(f.settings, "uno", f.clock.ms); f.clock.ms += 4999;
  f.delivery.notify(f.settings, "dos", f.clock.ms); f.drain(); CHECK(f.sent.empty());
  ++f.clock.ms; f.drain(); CHECK_EQ(f.sent.size(), size_t{1});
  CHECK_EQ(text(f.sent.at(0)), "uno\ndos");
}
TEST_CASE("delivery: UTF16 parte emoji sin perder bytes ni destinatario") {
  DeliveryFixture f; std::string s;
  for (int i=0;i<2050;++i) s += "🌱";
  f.delivery.notify(f.settings, s, f.clock.ms); f.clock.ms+=5000; f.drain();
  CHECK_EQ(f.sent.size(), size_t{2});
  CHECK_EQ(text(f.sent.at(0)).size(), size_t{8192});
  CHECK_EQ(text(f.sent.at(0))+text(f.sent.at(1)), s);
  CHECK_EQ(f.sent.at(0).path, "/botfake:no-network/sendMessage");
  JsonDocument doc; deserializeJson(doc, f.sent.at(0).body); CHECK_EQ(doc["chat_id"].as<std::string>(), "-1");
}
TEST_CASE("delivery: reintentos FIFO dejan pasar pruebas") {
  DeliveryFixture f; const auto first=f.alert(); f.reply(first,503);
  f.delivery.notify(f.settings,"segundo", f.clock.ms); f.clock.ms+=5000;
  CHECK(f.delivery.test(f.settings,"prueba", f.clock.ms));
  f.drain(); CHECK_EQ(f.sent.size(),size_t{1}); CHECK_EQ(text(f.sent.at(0)),"prueba");
  f.reply(f.sent.at(0),503); // las pruebas no reintentan
  f.clock.ms=35999; f.drain(); CHECK(f.sent.empty());
  ++f.clock.ms; f.drain(); CHECK_EQ(f.sent.size(),size_t{1}); CHECK_EQ(f.sent.at(0).tag,first.tag);
  f.reply(f.sent.at(0),200,ok); f.drain(); CHECK_EQ(text(f.sent.at(0)),"segundo");
  CHECK_EQ(f.delivery.dropped(),uint32_t{0});
}
TEST_CASE("delivery: saturacion descarta el mas viejo y conserva orden de pruebas") {
  DeliveryFixture f;
  for(int i=0;i<65;++i) CHECK(f.delivery.test(f.settings,std::to_string(i), f.clock.ms));
  f.drain(); CHECK_EQ(f.sent.size(),size_t{64});
  CHECK_EQ(text(f.sent.at(0)),"1"); CHECK_EQ(text(f.sent.back()),"64");
  CHECK_EQ(f.delivery.dropped(),uint32_t{1});
}
TEST_CASE("delivery: saturacion prioriza outbox sobre retry esperando") {
  DeliveryFixture f; const auto first=f.alert(); f.reply(first,503);
  for(int i=0;i<64;++i) CHECK(f.delivery.test(f.settings,std::to_string(i), f.clock.ms));
  CHECK_EQ(f.delivery.dropped(),uint32_t{1}); f.drain(); CHECK_EQ(f.sent.size(),size_t{63});
  CHECK_EQ(text(f.sent.front()),"1");
}
TEST_CASE("delivery: timeout visual a 20 segundos acepta resultado tardio") {
  DeliveryFixture f; CHECK(f.delivery.test(f.settings,"prueba", f.clock.ms)); f.drain(); auto request=f.sent.at(0);
  f.clock.ms+=19999; CHECK(f.delivery.pending(f.clock.ms)); ++f.clock.ms; CHECK(!f.delivery.pending(f.clock.ms));
  CHECK(!f.delivery.last()); CHECK(!f.delivery.test_result());
  f.reply(request,200,ok); CHECK(f.delivery.last()->ok); CHECK(f.delivery.test_result()->ok);
  f.drain(); CHECK(f.sent.empty());
}
TEST_CASE("delivery: resultado viejo no pisa etiquetas nuevas y prueba previa completa") {
  DeliveryFixture f; CHECK(f.delivery.test(f.settings,"vieja", f.clock.ms)); f.drain(); auto old=f.sent.at(0);
  auto latest=f.alert("nueva"); f.reply(old,200,ok);
  CHECK(!f.delivery.last()); CHECK(f.delivery.test_result()->ok);
  f.reply(latest,400); f.reply(old,200,ok);
  CHECK_EQ(f.delivery.last()->status,400); CHECK_EQ(f.delivery.dropped(),uint32_t{1});
}
TEST_CASE("delivery: cuatro esperas originales y descarte al agotarlas") {
  DeliveryFixture f; auto r=f.alert();
  for(uint32_t delay : {30000U,60000U,120000U,300000U}) {
    f.reply(r,503); f.clock.ms+=delay-1; f.drain(); CHECK(f.sent.empty());
    ++f.clock.ms; f.drain(); CHECK_EQ(f.sent.size(),size_t{1}); CHECK_EQ(f.sent.at(0).body,r.body); r=f.sent.at(0);
  }
  f.reply(r,503); CHECK_EQ(f.delivery.dropped(),uint32_t{1}); f.clock.ms+=600000; f.drain(); CHECK(f.sent.empty());
}
TEST_CASE("delivery: retry_after acotado y reloj con rollover") {
  DeliveryFixture f; f.clock.ms=UINT32_MAX-6000; auto r=f.alert();
  f.reply(r,429,R"({"parameters":{"retry_after":999999}})");
  f.clock.ms+=3599999; f.drain(); CHECK(f.sent.empty()); ++f.clock.ms; f.drain();
  CHECK_EQ(f.sent.size(),size_t{1}); CHECK_EQ(f.sent.at(0).tag,r.tag);
}
TEST_CASE("delivery: 200 sin ok es rechazo y errores redactan ambos tokens") {
  DeliveryFixture f; auto r=f.alert(); f.settings.telegram_token="nuevo-falso";
  f.reply(r,200,R"({"description":"fake:no-network nuevo-falso"})");
  CHECK(!f.delivery.last()->ok); CHECK_EQ(f.delivery.last()->detail,"*** ***");
  CHECK_EQ(f.delivery.dropped(),uint32_t{1}); f.drain(); CHECK(f.sent.empty());
}

TEST_CASE("delivery: saturacion sin outbox descarta el primer retry esperando") {
  DeliveryFixture f;
  for(int i=0;i<64;++i) f.delivery.notify(f.settings,std::string(4096,'a'), f.clock.ms);
  f.clock.ms+=5000; f.drain(); CHECK_EQ(f.sent.size(),size_t{64});
  auto requests=f.sent;
  for(const auto &r: requests) f.reply(r,503);
  CHECK(f.delivery.test(f.settings,"prueba", f.clock.ms));
  CHECK_EQ(f.delivery.dropped(),uint32_t{1});
  f.clock.ms+=30000; f.drain(); CHECK_EQ(f.sent.size(),size_t{2});
  CHECK_EQ(f.sent.at(0).tag,requests.at(1).tag); CHECK_EQ(text(f.sent.at(1)),"prueba");
}
TEST_CASE("delivery: saturacion protege retry en vuelo") {
  DeliveryFixture f;
  for(int i=0;i<64;++i) f.delivery.notify(f.settings,std::string(4096,'a'), f.clock.ms);
  f.clock.ms+=5000; f.drain(); auto requests=f.sent;
  for(const auto &r: requests) f.reply(r,503);
  f.clock.ms+=30000; f.drain(); CHECK_EQ(f.sent.size(),size_t{1});
  CHECK_EQ(f.sent.at(0).tag,requests.at(0).tag);
  CHECK(f.delivery.test(f.settings,"prueba", f.clock.ms)); // descarta requests[1], no el head en vuelo
  CHECK_EQ(f.delivery.dropped(),uint32_t{1});
  f.reply(requests.at(0),200,ok); f.drain(); CHECK_EQ(f.sent.size(),size_t{2});
  CHECK_EQ(f.sent.at(0).tag,requests.at(2).tag);
}
// La búsqueda es integración de Master: no ocupa capacidad ni espera reintentos de avisos.
TEST_CASE("telegram delivery: busqueda independiente del FIFO y del tope de avisos") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})", cptest::at(10,0), 1000).status,200);
  CHECK(m.room().alerts().raise("fixture", "aviso", 1000));
  m.tick(cptest::at(10,0),6000); auto first=m.take_outbox().at(0);
  m.on_response(first,503,"",cptest::at(10,0),6000);
  const auto search=[&](uint32_t now) {
    CHECK_EQ(m.api("POST", "/cp/api/telegram/buscar", "",
                  R"({"token":"123456:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"})", cptest::at(10,0),now).status,200);
  };
  search(7000); auto out=m.take_outbox(); CHECK_EQ(out.size(),size_t{1});
  if (!out.empty()) CHECK(out.at(0).purpose==HttpRequest::Purpose::TELEGRAM_CHATS);
  m.tick(cptest::at(10,0),36000); out=m.take_outbox(); CHECK_EQ(out.size(),size_t{1});
  m.on_response(first,200,ok,cptest::at(10,0),36000);
  search(37000);
  for(int i=0;i<64;++i)
    CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", cptest::at(10,0),37000).status,200);
  out=m.take_outbox(); CHECK_EQ(out.size(),size_t{65});
  CHECK(out.at(0).purpose==HttpRequest::Purpose::TELEGRAM_CHATS);
  JsonDocument doc; deserializeJson(doc,m.api("GET","/cp/api/telegram","","",cptest::at(10,0),37000).body);
  CHECK_EQ(doc["sin_enviar"].as<int>(),0);
}

TEST_CASE("delivery: descartar cola al restaurar conserva lote y retry") {
  DeliveryFixture f;
  const auto first=f.alert(); f.reply(first,503);
  CHECK(f.delivery.test(f.settings,"prueba descartada",f.clock.ms));
  f.delivery.notify(f.settings,"lote abierto",f.clock.ms);
  f.delivery.discard_queued();
  f.drain(); CHECK(f.sent.empty());
  f.clock.ms+=30000; f.drain(); CHECK_EQ(f.sent.size(),size_t{1});
  CHECK_EQ(f.sent.front().tag,first.tag);
  f.reply(first,200,ok); f.drain(); CHECK_EQ(f.sent.size(),size_t{1});
  CHECK_EQ(text(f.sent.front()),"lote abierto");
}
