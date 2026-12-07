#include <ArduinoJson.h>
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
void configure(Master &m) {
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "",
                R"({"telegram_token":"fake:no-network","telegram_chat":"-1"})", at(10, 0), 0).status, 200);
}
HttpRequest test_request(Master &m, uint32_t now) {
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), now).status, 200);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  return out.at(0);
}
HttpRequest alert_request(Master &m, uint32_t now) {
  CHECK(m.room().alerts().notice("fixture", "aviso simulado", now));
  m.tick(at(10, 0), now + 5000);  // el lote de avisos sale 5 s después de encolarse
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  return out.at(0);
}
void state(Master &m, JsonDocument &doc, uint32_t now) {
  CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/telegram", "", "", at(10, 0), now).body));
}
constexpr const char *ok = R"({"ok":true})";
constexpr const char *bad = R"({"ok":false,"description":"rechazo simulado"})";
}

TEST_CASE("telegram: respuesta vieja no reemplaza resultado del envio mas nuevo") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto old = test_request(m, 1000);
  const auto latest = test_request(m, 2000);
  m.on_response(latest, 401, bad, at(10, 0), 3000);
  m.on_response(old, 200, ok, at(10, 0), 5000);
  JsonDocument doc; state(m, doc, 6000);
  CHECK_EQ(doc["last"]["status"].as<int>(), 401);
  CHECK(!doc["last"]["ok"].as<bool>());
  CHECK_EQ(doc["last"]["age_s"].as<int>(), 3);
  CHECK_EQ(doc["test"]["status"].as<int>(), 401);
  CHECK(!doc["pending"].as<bool>());
}

TEST_CASE("telegram: alerta anterior no aparece como resultado de la nueva prueba") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto old = alert_request(m, 1000);
  const auto latest = test_request(m, 2000);
  m.on_response(old, 400, bad, at(10, 0), 3000);
  JsonDocument doc; state(m, doc, 3500);
  CHECK(doc["last"].isNull());
  CHECK(doc["test"].isNull());
  CHECK(doc["pending"].as<bool>());
  m.on_response(latest, 200, ok, at(10, 0), 4000);
  state(m, doc, 5000);
  CHECK(doc["last"]["ok"].as<bool>());
  CHECK(doc["test"]["ok"].as<bool>());
}

TEST_CASE("telegram: alerta nueva conserva resultado sin impedir completar prueba anterior") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto old = test_request(m, 1000);
  const auto latest = alert_request(m, 2000);
  m.on_response(old, 200, ok, at(10, 0), 3000);
  JsonDocument doc; state(m, doc, 3500);
  CHECK(doc["last"].isNull());
  CHECK(doc["test"]["ok"].as<bool>());
  CHECK(!doc["pending"].as<bool>());
  m.on_response(latest, 400, bad, at(10, 0), 4000);
  m.on_response(old, 200, ok, at(10, 0), 5000);
  state(m, doc, 6000);
  CHECK_EQ(doc["last"]["status"].as<int>(), 400);
  CHECK_EQ(doc["last"]["age_s"].as<int>(), 2);
  CHECK(doc["test"]["ok"].as<bool>());
}

TEST_CASE("telegram: el outbox tiene tope de 64 y descarta el mas viejo; las ordenes a dispositivos no se tocan") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-test", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                 R"({"id":"cp-test","new_id":"nodo","room":"cuarto","kind":"potencia","links":[{"entity":"switch/Luz","key":"nodo/luz","role":"luz"}]})",
                 at(10, 0), 0).status, 200);
  m.take_outbox();
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"nodo/luz","on":true,"minutes":5})", at(10, 0), 1000).status, 200);
  m.tick(at(10, 0), 1000);
  size_t orders = 0;
  const auto drain = [&](std::vector<uint32_t> &telegram_tags) {
    for (const auto &r : m.take_outbox()) {
      if (r.host == "api.telegram.org") telegram_tags.push_back(r.tag);
      else if (r.purpose == HttpRequest::Purpose::COMMAND && r.output == "nodo/luz") ++orders;
    }
  };
  // El tag arranca donde lo dejó configure(): se mide el primero encolado, no se asume un valor.
  std::vector<uint32_t> first;
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 2000).status, 200);
  drain(first);
  CHECK_EQ(first.size(), size_t{1});
  const uint32_t oldest = first.empty() ? 0 : first.front();
  for (uint32_t i = 1; i <= 65; ++i) CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 2000 + i).status, 200);
  std::vector<uint32_t> tags;
  drain(tags);
  CHECK_EQ(tags.size(), size_t{64});
  if (tags.size() == 64 && oldest != 0) {
    // Al encolar el 65.º se descarta el más viejo de los 65 pendientes (oldest+1): quedan oldest+2..oldest+65.
    CHECK_EQ(tags.front(), oldest + 2);
    CHECK_EQ(tags.back(), oldest + 65);
  }
  CHECK_EQ(orders, size_t{1});
}

namespace {
// Regla que avisa cada minuto: en 2 min de reloj simulado hay disparos, y el anti-repetición deja salir uno solo.
void run_aviso(Master &m) {
  Trigger t;
  t.kind = TriggerKind::INTERVAL;
  t.every_ms = 60000;
  Action a;
  a.kind = ActionKind::NOTIFY;
  a.text = "Hace calor";
  Rule r;
  r.id = "aviso";
  r.name = "aviso";
  r.trigger = t;
  r.actions = {a};
  RoomConfig c;
  c.rules = {r};
  m.room().configure(c);
  for (int64_t s = 9 * 3600; s <= 9 * 3600 + 120; s++)
    m.room().tick(cptest::at_second(s), static_cast<uint32_t>(s * 1000));
  // El reloj del lote de avisos lo fija Master::tick; el room directo no lo mueve.
  m.tick(cptest::at_second(9 * 3600 + 120), static_cast<uint32_t>((9 * 3600 + 120) * 1000));
}
}  // namespace

TEST_CASE("avisos: falta token o chat de Telegram: el registro y Estado -> Avisos dicen que no salio") {
  const char *faltan[] = {R"({"telegram_token":"fake:no-network"})", R"({"telegram_chat":"-1"})"};
  for (const char *settings : faltan) {
    cptest::FakeLog diario;
    Master m(nullptr, &diario, nullptr);
    m.begin();
    CHECK_EQ(m.api("POST", "/cp/api/settings", "", settings, at(10, 0), 0).status, 200);
    run_aviso(m);
    CHECK(m.take_outbox().empty());  // sin reintentos: no queda ninguna orden para Telegram
    const std::string avisos = m.api("GET", "/cp/api/alerts", "", "", at(10, 0), 121000).body;
    CHECK(avisos.find("Hace calor (no salió: Telegram sin configurar)") != std::string::npos);
    size_t con_marca = 0;
    size_t sin_marca = 0;
    for (const auto &rec : diario.records) {
      if (rec.id == "aviso (no salió: Telegram sin configurar)") con_marca++;
      if (rec.id == "aviso") sin_marca++;
    }
    CHECK(con_marca >= 1U);
    CHECK_EQ(sin_marca, size_t{0});
  }
}

TEST_CASE("avisos: con token y chat de Telegram el aviso sale como antes, sin marca") {
  cptest::FakeLog diario;
  Master m(nullptr, &diario, nullptr);
  configure(m);
  run_aviso(m);
  CHECK_EQ(m.take_outbox().size(), size_t{1});
  const std::string avisos = m.api("GET", "/cp/api/alerts", "", "", at(10, 0), 121000).body;
  CHECK(avisos.find("Hace calor") != std::string::npos);
  CHECK(avisos.find("no salió") == std::string::npos);
  size_t con_marca = 0;
  size_t normales = 0;
  for (const auto &rec : diario.records) {
    if (rec.id == "aviso (no salió: Telegram sin configurar)") con_marca++;
    if (rec.id == "aviso") normales++;
  }
  CHECK_EQ(con_marca, size_t{0});
  CHECK(normales >= 1U);
}

TEST_CASE("telegram: un 503 se reintenta a los 30 s con el mismo aviso") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const HttpRequest first = alert_request(m, 1000);
  m.on_response(first, 503, "", at(10, 0), 1000);
  m.tick(at(10, 0), 29999);
  CHECK(m.take_outbox().empty());
  m.tick(at(10, 0), 31000);
  const auto again = m.take_outbox();
  CHECK_EQ(again.size(), size_t{1});
  if (again.size() == 1) CHECK_EQ(again[0].body, first.body);
}

TEST_CASE("telegram: 4 reintentos con espera 30, 60, 120 y 300 s; el quinto fallo se descarta y se cuenta") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  HttpRequest r = alert_request(m, 1000);
  uint32_t now = 1000;
  const uint32_t esperas[] = {30000, 60000, 120000, 300000};
  for (uint32_t espera : esperas) {
    m.on_response(r, 503, "", at(10, 0), now);
    now += espera - 1;
    m.tick(at(10, 0), now);
    CHECK(m.take_outbox().empty());
    now += 1;
    m.tick(at(10, 0), now);
    const auto out = m.take_outbox();
    CHECK_EQ(out.size(), size_t{1});
    if (out.empty()) break;
    r = out[0];
  }
  m.on_response(r, 503, "", at(10, 0), now);
  JsonDocument doc;
  state(m, doc, now);
  CHECK_EQ(doc["sin_enviar"].as<int>(), 1);
  m.tick(at(10, 0), now + 600000);
  CHECK(m.take_outbox().empty());
}

TEST_CASE("telegram: un 429 espera el retry_after que dice Telegram") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const HttpRequest r = alert_request(m, 1000);
  m.on_response(r, 429,
                R"({"ok":false,"error_code":429,"description":"Too Many Requests: retry after 7","parameters":{"retry_after":7}})",
                at(10, 0), 1000);
  m.tick(at(10, 0), 7999);
  CHECK(m.take_outbox().empty());
  m.tick(at(10, 0), 8000);
  CHECK_EQ(m.take_outbox().size(), size_t{1});
}

TEST_CASE("telegram: un 400 de Telegram (chat mal) no se reintenta y cuenta como sin enviar") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const HttpRequest r = alert_request(m, 1000);
  m.on_response(r, 400, R"({"ok":false,"error_code":400,"description":"Bad Request: chat not found"})", at(10, 0), 1000);
  m.tick(at(10, 0), 601000);
  CHECK(m.take_outbox().empty());
  JsonDocument doc;
  state(m, doc, 601000);
  CHECK_EQ(doc["sin_enviar"].as<int>(), 1);
}

TEST_CASE("telegram: un aviso nuevo espera detras del que reintenta: el orden se mantiene") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const HttpRequest first = alert_request(m, 1000);
  m.on_response(first, 503, "", at(10, 0), 1000);
  CHECK(m.room().alerts().raise("fixture2", "aviso nuevo", 2000));
  m.tick(at(10, 0), 2000);
  CHECK(m.take_outbox().empty());
  m.tick(at(10, 0), 31000);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  if (out.size() != 1) return;
  CHECK_EQ(out[0].body, first.body);
  m.on_response(out[0], 200, ok, at(10, 0), 31500);
  m.tick(at(10, 0), 31500);
  const auto next = m.take_outbox();
  CHECK_EQ(next.size(), size_t{1});
  if (next.size() == 1) CHECK(next[0].body != first.body);
}

TEST_CASE("telegram: Probar Telegram no reintenta y no espera detras de un aviso que reintenta") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const HttpRequest first = alert_request(m, 1000);
  m.on_response(first, 503, "", at(10, 0), 1000);
  const HttpRequest prueba = test_request(m, 2000);
  m.on_response(prueba, 503, "", at(10, 0), 2000);
  m.tick(at(10, 0), 602000);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  for (const auto &r : out) CHECK(r.body != prueba.body);
  JsonDocument doc;
  state(m, doc, 602000);
  CHECK_EQ(doc["sin_enviar"].as<int>(), 0);
}

namespace {
// Textos de los mensajes de Telegram que hay en el outbox (campo "text" del cuerpo).
std::vector<std::string> telegram_texts(Master &m) {
  std::vector<std::string> texts;
  for (const auto &r : m.take_outbox()) {
    if (r.host != "api.telegram.org") continue;
    JsonDocument doc;
    CHECK(!deserializeJson(doc, r.body));
    texts.push_back(doc["text"].as<std::string>());
  }
  return texts;
}
}  // namespace

TEST_CASE("avisos agrupados: cinco avisos del mismo segundo salen en un solo mensaje, una linea por aviso") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  for (int i = 1; i <= 5; ++i)
    CHECK(m.room().alerts().raise("sin-senal:n" + std::to_string(i), "Sin senal de n" + std::to_string(i), 1000));
  m.tick(at(10, 0), 6000);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{1});
  if (textos.size() == 1)
    CHECK(textos[0] == "⚠️ Sin senal de n1\n⚠️ Sin senal de n2\n⚠️ Sin senal de n3\n⚠️ Sin senal de n4\n⚠️ Sin senal de n5");
  // Panel e historial: un registro por aviso, aunque Telegram los junte.
  CHECK_EQ(m.room().alerts().active().size(), size_t{5});
  CHECK_EQ(m.room().alerts().history().size(), size_t{5});
}

TEST_CASE("avisos agrupados: un aviso solo sale con su mismo texto") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  CHECK(m.room().alerts().notice("fixture", "aviso simulado", 1000));
  m.tick(at(10, 0), 6000);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{1});
  if (textos.size() == 1) CHECK(textos[0] == "aviso simulado");
}

TEST_CASE("avisos agrupados: el mensaje agrupado se parte al pasar 4096 caracteres y ningun aviso se pierde") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const std::string largo(2000, 'a');
  for (int i = 1; i <= 3; ++i)
    CHECK(m.room().alerts().notice("k" + std::to_string(i), largo + std::to_string(i), 1000));
  m.tick(at(10, 0), 6000);
  // 2001 + 1 + 2001 = 4003 entran en el primer mensaje; el tercero va solo.
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{2});
  if (textos.size() == 2) {
    CHECK(textos[0] == largo + "1\n" + largo + "2");
    CHECK(textos[1] == largo + "3");
  }
}

TEST_CASE("avisos agrupados: un solo aviso mas largo que 4096 se corta en trozos de 4096") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const std::string enorme(5000, 'b');
  CHECK(m.room().alerts().notice("fixture", enorme, 1000));
  m.tick(at(10, 0), 6000);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{2});
  if (textos.size() == 2) {
    CHECK_EQ(textos[0].size(), size_t{4096});
    CHECK(textos[0] + textos[1] == enorme);
  }
}

TEST_CASE("avisos agrupados: Probar Telegram sale solo y no se suma al aviso que se junta") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  CHECK(m.room().alerts().notice("fixture", "aviso simulado", 1000));
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 1500).status, 200);
  const auto prueba = telegram_texts(m);
  CHECK_EQ(prueba.size(), size_t{1});
  if (prueba.size() == 1) CHECK(prueba[0].find("aviso de prueba") != std::string::npos);
  m.tick(at(10, 0), 6000);
  const auto avisos = telegram_texts(m);
  CHECK_EQ(avisos.size(), size_t{1});
  if (avisos.size() == 1) CHECK(avisos[0] == "aviso simulado");
}

TEST_CASE("avisos agrupados: dos reglas que avisan en el mismo segundo salen en un solo mensaje") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  Trigger t;
  t.kind = TriggerKind::INTERVAL;
  t.every_ms = 60000;
  RoomConfig c;
  for (const char *texto : {"Hace calor", "Hay humedad"}) {
    Action a;
    a.kind = ActionKind::NOTIFY;
    a.text = texto;
    Rule r;
    r.id = texto;
    r.name = texto;
    r.trigger = t;
    r.actions = {a};
    c.rules.push_back(r);
  }
  m.room().configure(c);
  for (int64_t s = 9 * 3600; s <= 9 * 3600 + 120; s++)
    m.room().tick(cptest::at_second(s), static_cast<uint32_t>(s * 1000));
  m.tick(cptest::at_second(9 * 3600 + 120), (9 * 3600 + 120) * 1000U);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{1});
  if (textos.size() == 1)
    CHECK(textos[0].find("Hace calor") != std::string::npos && textos[0].find("Hay humedad") != std::string::npos);
}

TEST_CASE("avisos vuelta: un sin señal que salio por Telegram vuelve con «✅ <equipo> volvió» cuando el equipo se oye otra vez") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  CHECK(m.room().alerts().raise("sin-senal:n1", "Sin señal de n1", 1000));
  m.tick(at(10, 0), 6000);
  const auto antes = telegram_texts(m);
  CHECK_EQ(antes.size(), size_t{1});
  if (antes.size() == 1) CHECK(antes[0] == "⚠️ Sin señal de n1");
  m.room().on_device_seen("n1", 7000);
  m.tick(at(10, 0), 12000);
  const auto despues = telegram_texts(m);
  CHECK_EQ(despues.size(), size_t{1});
  if (despues.size() == 1) CHECK(despues[0] == "✅ n1 volvió");
  CHECK_EQ(m.room().alerts().active().size(), size_t{0});
}

TEST_CASE("avisos vuelta: la vuelta entra en el mismo lote que los avisos de esa ventana") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  CHECK(m.room().alerts().raise("sin-senal:n1", "Sin señal de n1", 1000));
  CHECK(m.room().alerts().raise("sin-senal:n2", "Sin señal de n2", 1000));
  m.tick(at(10, 0), 6000);
  CHECK_EQ(telegram_texts(m).size(), size_t{1});
  m.room().on_device_seen("n1", 7000);
  CHECK(m.room().alerts().raise("sin-senal:n3", "Sin señal de n3", 7000));
  m.tick(at(10, 0), 12000);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{1});
  if (textos.size() == 1) CHECK(textos[0] == "✅ n1 volvió\n⚠️ Sin señal de n3");
}

TEST_CASE("avisos vuelta: un sin señal que nunca salio (Telegram sin configurar) no manda Volvió") {
  Master m(nullptr, nullptr, nullptr); m.begin();
  CHECK(m.room().alerts().raise("sin-senal:n1", "Sin señal de n1", 1000));
  m.room().on_device_seen("n1", 7000);
  m.tick(at(10, 0), 12000);
  CHECK_EQ(telegram_texts(m).size(), size_t{0});
}

TEST_CASE("avisos vuelta: un equipo borrado con su sin señal activo no manda Volvió") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  CHECK(m.room().alerts().raise("sin-senal:n1", "Sin señal de n1", 1000));
  m.tick(at(10, 0), 6000);
  CHECK_EQ(telegram_texts(m).size(), size_t{1});
  m.room().alerts().forget_device("n1");
  m.tick(at(10, 0), 12000);
  CHECK_EQ(telegram_texts(m).size(), size_t{0});
}

TEST_CASE("avisos vuelta: una regla que avisa no tiene vuelta: sale su texto y nada mas") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  run_aviso(m);
  const auto textos = telegram_texts(m);
  CHECK_EQ(textos.size(), size_t{1});
  if (textos.size() == 1) CHECK(textos[0] == "Hace calor");
}

TEST_CASE("telegram: respuesta repetida de prueba no se convierte en aviso con reintento") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto old = test_request(m, 1000);
  const auto latest = test_request(m, 2000);
  m.on_response(old, 503, "", at(10, 0), 3000);
  m.on_response(latest, 200, ok, at(10, 0), 4000);
  m.on_response(old, 503, "", at(10, 0), 5000);
  m.tick(at(10, 0), 35000);
  CHECK(m.take_outbox().empty());
  JsonDocument doc; state(m, doc, 35000);
  CHECK(doc["last"]["ok"].as<bool>());
  CHECK(doc["test"]["ok"].as<bool>());
  CHECK_EQ(doc["sin_enviar"].as<int>(), 0);
}

TEST_CASE("telegram: buscar chat y ordenes a dispositivos no esperan detras de un aviso que reintenta") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto first = alert_request(m, 1000);
  m.on_response(first, 503, "", at(10, 0), 6000);
  m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-test", false, 0);
  CHECK_EQ(m.api("POST", "/cp/api/devices/confirm", "",
                R"({"id":"cp-test","new_id":"nodo","room":"cuarto","kind":"potencia","links":[{"entity":"switch/Luz","key":"nodo/luz","role":"luz"}]})",
                at(10, 0), 7000).status, 200);
  m.take_outbox();
  CHECK_EQ(m.api("POST", "/cp/api/telegram/buscar", "",
                R"({"token":"123456:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"})", at(10, 0), 7000).status, 200);
  CHECK_EQ(m.api("POST", "/cp/api/manual", "", R"({"output":"nodo/luz","on":true,"minutes":5})",
                at(10, 0), 7000).status, 200);
  m.tick(at(10, 0), 7000);
  const auto out = m.take_outbox();
  size_t searches = 0, commands = 0;
  for (const auto &r : out) {
    CHECK(r.purpose != HttpRequest::Purpose::TELEGRAM);
    if (r.purpose == HttpRequest::Purpose::TELEGRAM_CHATS) ++searches;
    if (r.purpose == HttpRequest::Purpose::COMMAND && r.output == "nodo/luz" && r.command.on) ++commands;
  }
  CHECK_EQ(searches, size_t{1}); CHECK_EQ(commands, size_t{1});
}

TEST_CASE("telegram: cambio de configuracion usa destino nuevo en lote y prueba y conserva retry en vuelo") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto first=alert_request(m,1000);
  m.on_response(first,503,"",at(10,0),6000);
  m.tick(at(10,0),7000);
  CHECK(m.room().alerts().raise("nuevo","aviso con destino nuevo",7000));
  CHECK_EQ(m.api("POST","/cp/api/settings","",
                R"({"telegram_token":"fake:nuevo","telegram_chat":"-2"})",at(10,0),8000).status,200);
  const auto probe=test_request(m,9000);
  CHECK_EQ(probe.path,"/botfake:nuevo/sendMessage");
  JsonDocument body; deserializeJson(body,probe.body);
  CHECK_EQ(body["chat_id"].as<std::string>(),"-2");
  m.on_response(probe,200,ok,at(10,0),10000);
  m.tick(at(10,0),12000); CHECK(m.take_outbox().empty());
  m.tick(at(10,0),36000); auto out=m.take_outbox();
  CHECK_EQ(out.size(),size_t{1});
  if (!out.empty()) { CHECK_EQ(out.front().path,first.path); CHECK_EQ(out.front().body,first.body); }
  m.on_response(first,200,ok,at(10,0),36000);
  out=m.take_outbox(); CHECK_EQ(out.size(),size_t{1});
  if (!out.empty()) {
    CHECK_EQ(out.front().path,"/botfake:nuevo/sendMessage");
    deserializeJson(body,out.front().body);
    CHECK_EQ(body["chat_id"].as<std::string>(),"-2");
    CHECK_EQ(body["text"].as<std::string>(),"⚠️ aviso con destino nuevo");
  }
}

TEST_CASE("telegram: respuesta tras cambio de token redacta token original y actual") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto request=test_request(m,1000);
  CHECK_EQ(m.api("POST","/cp/api/settings","",R"({"telegram_token":"fake:nuevo"})",at(10,0),2000).status,200);
  m.on_response(request,401,R"({"description":"fake:no-network fake:nuevo"})",at(10,0),3000);
  JsonDocument doc; state(m,doc,5000);
  CHECK_EQ(doc["test"]["detail"].as<std::string>(),"*** ***");
  CHECK_EQ(doc["test"]["age_s"].as<int>(),2);
  CHECK_EQ(doc["last"]["status"].as<int>(),401);
}

TEST_CASE("telegram: reinicio conserva ajustes pero no lote retry resultados ni respuestas anteriores") {
  struct MemoryStore : cptest::ConfiguredStore {
    std::map<std::string,std::string> data;
    bool load(const std::string &section,std::string &out) override {
      auto it=data.find(section); if(it==data.end()) return false; out=it->second; return true;
    }
    bool save(const std::string &section,const std::string &value) override { data[section]=value; return true; }
  } store;
  HttpRequest old;
  {
    Master m(&store,nullptr,nullptr); configure(m);
    const auto alert=alert_request(m,1000); m.on_response(alert,400,bad,at(10,0),6000);
    m.tick(at(10,0),7000);
    CHECK(m.room().alerts().raise("retry","aviso que espera reintento",7000));
    m.tick(at(10,0),12000); const auto retry=m.take_outbox().at(0);
    m.on_response(retry,503,"",at(10,0),12000);
    old=test_request(m,13000);
    CHECK(m.room().alerts().raise("pendiente","lote sin enviar",14000));
    JsonDocument doc; state(m,doc,14000);
    CHECK(doc["pending"].as<bool>()); CHECK_EQ(doc["sin_enviar"].as<int>(),1);
  }
  Master restarted(&store,nullptr,nullptr); restarted.begin();
  restarted.on_response(old,503,"",at(10,0),1000);
  restarted.tick(at(10,0),600000);
  CHECK(restarted.take_outbox().empty());
  JsonDocument doc; state(restarted,doc,600000);
  CHECK(doc["configured"].as<bool>()); CHECK(!doc["pending"].as<bool>());
  CHECK(doc["last"].isNull()); CHECK(doc["test"].isNull()); CHECK_EQ(doc["sin_enviar"].as<int>(),0);
  const auto probe=test_request(restarted,601000);
  CHECK_EQ(probe.path,"/botfake:no-network/sendMessage");
}

TEST_CASE("telegram: Probar entre ticks entrega tambien el lote que ya vencio") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  m.tick(at(10, 0), 1000);
  CHECK(m.room().alerts().notice("fixture", "aviso en lote", 1000));
  CHECK(m.take_outbox().empty());
  // La API puede avanzar el tiempo entre ticks del runtime. Drenar conserva el vencimiento de 5 s.
  CHECK_EQ(m.api("POST", "/cp/api/telegram/test", "", "{}", at(10, 0), 6000).status, 200);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{2});
  HttpRequest prueba;
  HttpRequest aviso;
  for (const auto &r : out) {
    JsonDocument body; CHECK(!deserializeJson(body, r.body));
    if (body["text"].as<std::string>() == "aviso en lote") aviso = r;
    else prueba = r;
  }
  CHECK(aviso.tag != 0); CHECK(prueba.tag != 0); CHECK(aviso.tag != prueba.tag);
  if (aviso.tag != 0) m.on_response(aviso, 503, "", at(10, 0), 6100);
  if (prueba.tag != 0) m.on_response(prueba, 200, ok, at(10, 0), 6200);
  JsonDocument doc; state(m, doc, 6300);
  CHECK(doc["test"]["ok"].as<bool>());
  CHECK_EQ(doc["last"]["status"].as<int>(), 503);
  m.tick(at(10, 0), 7000);
  CHECK(m.take_outbox().empty());  // el tick no vuelve a cerrar el mismo lote
}
