// Telegram sin el JSON: pegás el token, el master busca los chats del bot con getUpdates, elegís uno y sale
// la prueba. El token nunca vuelve por la API ni va al log; el token mal escrito, sin mensajes y el webhook se dicen.
#include <ArduinoJson.h>
#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
constexpr const char *kToken = "123456789:AAHfakeTokenParaLasPruebasDeCanopilot01";
ApiResponse post(Master &m, const char *path, const std::string &body, uint32_t now) {
  return m.api("POST", path, "", body, at(10, 0), now);
}
void telegram(Master &m, JsonDocument &doc, uint32_t now) {
  CHECK(!deserializeJson(doc, m.api("GET", "/cp/api/telegram", "", "", at(10, 0), now).body));
}
HttpRequest buscar(Master &m, uint32_t now, const std::string &token = kToken) {
  CHECK_EQ(post(m, "/cp/api/telegram/buscar", R"({"token":")" + token + R"("})", now).status, 200);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  return out.at(0);
}
constexpr const char *kDosChats = R"({"ok":true,"result":[
  {"update_id":1,"message":{"chat":{"id":111,"type":"private","first_name":"Agus","last_name":"T"},"text":"hola"}},
  {"update_id":2,"message":{"chat":{"id":-1002233,"type":"supergroup","title":"Sala 1"},"text":"/start"}},
  {"update_id":3,"edited_message":{"chat":{"id":111,"type":"private","first_name":"Agus"},"text":"hola!"}}]})";
}  // namespace

TEST_CASE("telegram buscar: getUpdates con el token pegado, y los chats sin repetir, el más nuevo primero") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const auto r = buscar(m, 1000);
  CHECK_EQ(r.method, std::string("GET"));
  CHECK_EQ(r.host, std::string("api.telegram.org"));
  CHECK(r.path.find("/getUpdates") != std::string::npos);
  CHECK(r.purpose == HttpRequest::Purpose::TELEGRAM_CHATS);
  CHECK(wants_response(r.purpose));
  // El log no lleva el token.
  CHECK_EQ(request_label(r), std::string("telegram /bot***/getUpdates"));
  JsonDocument doc;
  telegram(m, doc, 1500);
  CHECK_EQ(doc["busqueda"]["estado"].as<std::string>(), std::string("buscando"));
  m.on_response(r, 200, kDosChats, at(10, 0), 2000);
  doc.clear();
  telegram(m, doc, 2500);
  CHECK_EQ(doc["busqueda"]["estado"].as<std::string>(), std::string("listo"));
  JsonArrayConst chats = doc["busqueda"]["chats"];
  CHECK_EQ(chats.size(), size_t{2});
  CHECK_EQ(chats[0]["id"].as<std::string>(), std::string("111"));
  CHECK_EQ(chats[0]["nombre"].as<std::string>(), std::string("Agus"));
  CHECK_EQ(chats[1]["id"].as<std::string>(), std::string("-1002233"));
  CHECK_EQ(chats[1]["nombre"].as<std::string>(), std::string("Sala 1"));
  CHECK_EQ(chats[1]["tipo"].as<std::string>(), std::string("supergroup"));
  // Ni la respuesta de /telegram ni la de /settings traen el token.
  const std::string cuerpo = m.api("GET", "/cp/api/telegram", "", "", at(10, 0), 2600).body;
  CHECK(cuerpo.find("AAHfake") == std::string::npos);
}

TEST_CASE("telegram buscar: elegir guarda token y chat y manda la prueba; un chat que no salió se rechaza") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const auto r = buscar(m, 1000);
  m.on_response(r, 200, kDosChats, at(10, 0), 2000);
  const auto mal = post(m, "/cp/api/telegram/elegir", R"({"chat":"999"})", 3000);
  CHECK_EQ(mal.status, 400);
  CHECK(mal.body.find("\"campo\":\"telegram_chat\"") != std::string::npos);
  CHECK_EQ(post(m, "/cp/api/telegram/elegir", R"({"chat":"-1002233"})", 3000).status, 200);
  const auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  CHECK(out.at(0).path.find("/sendMessage") != std::string::npos);
  CHECK(out.at(0).body.find("-1002233") != std::string::npos);
  JsonDocument doc;
  telegram(m, doc, 3500);
  CHECK(doc["configured"].as<bool>());
  CHECK(doc["pending"].as<bool>());
  CHECK_EQ(doc["busqueda"]["estado"].as<std::string>(), std::string("nada"));
  JsonDocument s;
  CHECK(!deserializeJson(s, m.api("GET", "/cp/api/settings", "", "", at(10, 0), 3600).body));
  CHECK_EQ(s["telegram_chat"].as<std::string>(), std::string("-1002233"));
  CHECK(s["telegram_token"].as<std::string>().find("AAHfake") == std::string::npos);
}

TEST_CASE("telegram buscar: token mal escrito, sin mensajes, webhook y sin conexión se dicen") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  // Con otra forma ni sale el pedido: el error dice qué es un token y marca el campo.
  const auto forma = post(m, "/cp/api/telegram/buscar", R"({"token":"123456 AAH"})", 500);
  CHECK_EQ(forma.status, 400);
  CHECK(forma.body.find("\"campo\":\"telegram_token\"") != std::string::npos);
  CHECK(m.take_outbox().empty());
  CHECK_EQ(post(m, "/cp/api/telegram/buscar", "{}", 600).status, 400);  // sin token guardado ni pegado
  JsonDocument doc;
  const auto rechazo = buscar(m, 1000);
  m.on_response(rechazo, 401, R"({"ok":false,"error_code":401,"description":"Unauthorized"})", at(10, 0), 1100);
  telegram(m, doc, 1200);
  CHECK_EQ(doc["busqueda"]["error"].as<std::string>(), std::string("token"));
  const auto vacio = buscar(m, 2000);
  m.on_response(vacio, 200, R"({"ok":true,"result":[]})", at(10, 0), 2100);
  doc.clear();
  telegram(m, doc, 2200);
  CHECK_EQ(doc["busqueda"]["error"].as<std::string>(), std::string("sin_mensajes"));
  const auto hook = buscar(m, 3000);
  m.on_response(hook, 409, R"({"ok":false,"error_code":409,"description":"Conflict: can't use getUpdates method while webhook is active"})", at(10, 0), 3100);
  doc.clear();
  telegram(m, doc, 3200);
  CHECK_EQ(doc["busqueda"]["error"].as<std::string>(), std::string("webhook"));
  // Quitar el webhook, a pedido: deleteWebhook y, si sale bien, getUpdates de nuevo.
  CHECK_EQ(post(m, "/cp/api/telegram/webhook", "{}", 3300).status, 200);
  auto out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  CHECK(out.at(0).path.find("/deleteWebhook") != std::string::npos);
  CHECK_EQ(request_label(out.at(0)), std::string("telegram /bot***/deleteWebhook"));
  m.on_response(out.at(0), 200, R"({"ok":true,"result":true})", at(10, 0), 3400);
  out = m.take_outbox();
  CHECK_EQ(out.size(), size_t{1});
  CHECK(out.at(0).path.find("/getUpdates") != std::string::npos);
  m.on_response(out.at(0), 200, kDosChats, at(10, 0), 3500);
  doc.clear();
  telegram(m, doc, 3600);
  CHECK_EQ(doc["busqueda"]["estado"].as<std::string>(), std::string("listo"));
  // Sin respuesta: a los 20 s dice sin conexión. Una respuesta vieja no pisa una búsqueda nueva.
  const auto vieja = buscar(m, 4000);
  const auto nueva = buscar(m, 4100);
  m.on_response(vieja, 200, kDosChats, at(10, 0), 4200);
  doc.clear();
  telegram(m, doc, 4300);
  CHECK_EQ(doc["busqueda"]["estado"].as<std::string>(), std::string("buscando"));
  doc.clear();
  telegram(m, doc, 4100 + 20000);
  CHECK_EQ(doc["busqueda"]["error"].as<std::string>(), std::string("sin_conexion"));
  (void)nueva;
}

TEST_CASE("telegram buscar: un detalle de Telegram que repite el token sale tapado") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  const auto r = buscar(m, 1000);
  m.on_response(r, 400, std::string(R"({"ok":false,"description":"Bad Request: bot )") + kToken + R"( no"})", at(10, 0), 1100);
  const std::string cuerpo = m.api("GET", "/cp/api/telegram", "", "", at(10, 0), 1200).body;
  CHECK(cuerpo.find("AAHfake") == std::string::npos);
  CHECK(cuerpo.find("***") != std::string::npos);
}
