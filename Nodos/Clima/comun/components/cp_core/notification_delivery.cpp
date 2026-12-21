#include "notification_delivery.h"
#include <algorithm>
#include <utility>
namespace cp {
namespace {
constexpr uint8_t kTelegramReintentos = 4;                     // tras el primer envío: 30, 60, 120 y 300 s
constexpr uint32_t kTelegramEsperaReintentoMs[kTelegramReintentos] = {30000, 60000, 120000, 300000};
constexpr uint32_t kTelegramEsperaMaxRetryAfterS = 3600;       // tope del parameters.retry_after de un 429
constexpr uint32_t kTelegramLoteMs = 5000;                     // avisos que se encolan dentro de 5 s salen en un mensaje
constexpr size_t kTelegramMaxChars = 4096;                     // tope de Telegram por mensaje, en unidades UTF-16
}
bool telegram_configured(const MasterSettings &settings) {
  return !settings.telegram_token.empty() && !settings.telegram_chat.empty();
}

namespace {

// Telegram cuenta el tope en unidades UTF-16: un carácter fuera del BMP (emoji) vale 2.
size_t telegram_units(const std::string &text) {
  size_t units = 0;
  for (const unsigned char byte : text) {
    if ((byte & 0xC0) != 0x80) ++units;  // cada byte que no es continuación abre un carácter
    if ((byte & 0xF8) == 0xF0) ++units;  // y los de 4 bytes ocupan dos unidades
  }
  return units;
}

// Mensajes de un lote: cada aviso entero en un mensaje si cabe, una línea por aviso. Un aviso más largo que
// el tope se corta en trozos por carácter UTF-8 completo.
std::vector<std::string> telegram_messages(const std::vector<std::string> &avisos) {
  std::vector<std::string> messages;
  std::string current;
  size_t current_units = 0;
  const auto cerrar = [&] {
    if (!current.empty()) messages.push_back(current);
    current.clear();
    current_units = 0;
  };
  for (const auto &aviso : avisos) {
    const size_t units = telegram_units(aviso);
    if (!current.empty() && current_units + 1 + units <= kTelegramMaxChars) {
      current += '\n';
      current_units += 1;
    } else {
      cerrar();
    }
    if (units <= kTelegramMaxChars) {
      current += aviso;
      current_units += units;
      continue;
    }
    std::string trozo;
    size_t trozo_units = 0;
    for (size_t i = 0; i < aviso.size();) {
      const auto lead = static_cast<unsigned char>(aviso[i]);
      const size_t bytes = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
      const size_t char_units = bytes == 4 ? 2 : 1;
      if (trozo_units + char_units > kTelegramMaxChars) {
        messages.push_back(trozo);
        trozo.clear();
        trozo_units = 0;
      }
      trozo += aviso.substr(i, bytes);
      trozo_units += char_units;
      i += bytes;
    }
    current = trozo;  // el último trozo queda abierto por si el siguiente aviso entra en él
    current_units = trozo_units;
  }
  cerrar();
  return messages;
}

}  // namespace

bool telegram_request(const MasterSettings &settings, const std::string &text, HttpRequest &out) {
  if (!telegram_configured(settings))
    return false;
  out = HttpRequest{};
  out.device = "telegram";
  out.method = "POST";
  out.https = true;
  out.host = "api.telegram.org";
  out.port = 443;
  out.path = "/bot" + settings.telegram_token + "/sendMessage";
  JsonDocument doc;
  doc["chat_id"] = settings.telegram_chat;
  doc["text"] = text;
  serializeJson(doc, out.body);
  out.purpose = HttpRequest::Purpose::TELEGRAM;
  return true;
}

void NotificationDelivery::queue_telegram_(HttpRequest &request) {
  if (++this->telegram_last_tag_ == 0) this->telegram_last_tag_ = 1;
  request.tag = this->telegram_last_tag_;
  this->telegram_has_last_ = false;
  // Sólo entregas de avisos/pruebas; dispositivos y búsqueda de chat tienen otra cola.
  constexpr size_t kTelegramOutboxMax = 64;
  const size_t pendientes = this->outbox_.size() + this->telegram_retry_.size();
  if (pendientes >= kTelegramOutboxMax) {
    bool dropped = false;
    const auto it = this->outbox_.begin();
    if (it != this->outbox_.end()) {
      this->telegram_test_tags_.erase(it->tag);
      this->outbox_.erase(it);
      dropped = true;
    } else {
      const auto waiting = std::find_if(this->telegram_retry_.begin(), this->telegram_retry_.end(),
                                        [](const TelegramRetry &r) { return !r.sent; });
      if (waiting != this->telegram_retry_.end()) {
        this->telegram_retry_.erase(waiting);
        dropped = true;
      }
    }
    if (dropped) this->telegram_dropped_++;
  }
  this->outbox_.push_back(request);
}

void NotificationDelivery::tick(const MasterSettings &settings, uint32_t now_ms) {
  if (this->telegram_lote_.empty() || ms_since(this->telegram_lote_desde_ms_, now_ms) < kTelegramLoteMs) return;
  std::vector<std::string> avisos;
  avisos.swap(this->telegram_lote_);
  std::vector<uint32_t> ids;
  ids.swap(this->telegram_lote_ids_);
  ids.erase(std::remove(ids.begin(), ids.end(), 0U), ids.end());
  for (const auto &text : telegram_messages(avisos)) {
    HttpRequest request;
    if (!telegram_request(settings, text, request)) continue;
    this->queue_telegram_(request);
    // Un lote que se parte en varios mensajes comparte la suerte del que llegue primero: no se sigue qué aviso va en cuál.
    if (!ids.empty()) {
      if (this->tag_entregas_.size() >= 64) this->tag_entregas_.erase(this->tag_entregas_.begin());
      this->tag_entregas_[request.tag] = ids;
    }
  }
}

namespace {

// El token del bot va en la ruta del pedido (/bot<TOKEN>/sendMessage): de ahí sale el que produjo la respuesta,
// que puede no ser el guardado ahora si se cambió mientras el aviso estaba en vuelo.
std::string telegram_token_of(const std::string &path) {
  const std::string head = "/bot", tail = "/sendMessage";
  if (path.size() <= head.size() + tail.size() || path.compare(0, head.size(), head) != 0 ||
      path.compare(path.size() - tail.size(), tail.size(), tail) != 0)
    return "";
  return path.substr(head.size(), path.size() - head.size() - tail.size());
}

void redact(std::string &text, const std::string &secret) {
  for (size_t p = 0; !secret.empty() && (p = text.find(secret, p)) != std::string::npos; p += 3)
    text.replace(p, secret.size(), "***");  // Telegram a veces repite lo que le mandaron
}

size_t utf8_prefix_bytes(const std::string &text, size_t max_bytes) {
  size_t length = std::min(text.size(), max_bytes);
  while (length > 0 && length < text.size() &&
         (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
    --length;
  return length;
}

}  // namespace

void NotificationDelivery::complete(const HttpRequest &request, int status, const std::string &body,
                                       const MasterSettings &settings, uint32_t now_ms) {
  if (request.purpose != HttpRequest::Purpose::TELEGRAM || this->inflight_.erase(request.tag) == 0) return;
  Result result;
  result.status = status;
  result.at_ms = now_ms;
  uint32_t retry_after_s = 0;
  if (status <= 0) {
    result.detail = "sin conexión con Telegram";
  } else {
    JsonDocument doc;
    const bool json = !deserializeJson(doc, body) && doc.is<JsonObjectConst>();
    // Un 200 sólo cuenta si Telegram dice ok:true: un portal cautivo o un proxy también contestan 200.
    result.ok = status == 200 && json && doc["ok"].is<bool>() && doc["ok"].as<bool>();
    if (json && doc["description"].is<const char *>())
      result.detail = doc["description"].as<const char *>();
    // Un 429 trae cuánto esperar en parameters.retry_after (segundos).
    if (json && doc["parameters"]["retry_after"].is<int>() && doc["parameters"]["retry_after"].as<int>() > 0)
      retry_after_s = std::min<uint32_t>(static_cast<uint32_t>(doc["parameters"]["retry_after"].as<int>()),
                                         kTelegramEsperaMaxRetryAfterS);
    if (!result.ok && result.detail.empty() && status == 200)
      result.detail = "respuesta inesperada de Telegram";
    redact(result.detail, telegram_token_of(request.path));
    redact(result.detail, settings.telegram_token);
    if (result.detail.size() > 120)
      result.detail.resize(utf8_prefix_bytes(result.detail, 120));
  }
  const auto carried = this->tag_entregas_.find(request.tag);
  if (carried != this->tag_entregas_.end()) {
    for (auto &entrega : this->entregas_) {
      if (std::find(carried->second.begin(), carried->second.end(), entrega.id) == carried->second.end()) continue;
      // Lo que ya llegó no se desanota: un reintento posterior de otro lote no lo cambia.
      if (result.ok && !entrega.state.ok) { entrega.state.ok = true; entrega.state.ok_ms = now_ms; }
      entrega.state.failed = !entrega.state.ok;
    }
    if (result.ok) this->tag_entregas_.erase(carried);
  }
  if (request.tag != 0 && request.tag == this->telegram_last_tag_) {
    this->telegram_has_last_ = true;
    this->telegram_last_ = result;
  }
  if (request.tag != 0 && request.tag == this->telegram_tag_) {
    this->telegram_has_test_ = true;
    this->telegram_test_ = result;
    this->telegram_test_pending_ = false;
  }
  // Una prueba no reintenta: su resultado queda como está.
  if (this->telegram_test_tags_.erase(request.tag) > 0) return;
  // Un aviso que no salió: sin conexión, 429 y 5xx se reintentan; lo demás se descarta.
  const bool head = !this->telegram_retry_.empty() && this->telegram_retry_.front().request.tag == request.tag;
  const bool transient = status <= 0 || status == 429 || status >= 500;
  if (!result.ok && transient) {
    const uint8_t attempts = head ? this->telegram_retry_.front().attempts : 0;
    if (attempts < kTelegramReintentos) {
      const uint32_t wait_ms = status == 429 && retry_after_s > 0 ? retry_after_s * 1000U : kTelegramEsperaReintentoMs[attempts];
      const TelegramRetry retry{request, static_cast<uint8_t>(attempts + 1), now_ms + wait_ms, false};
      if (head) this->telegram_retry_.front() = retry;
      else this->telegram_retry_.push_back(retry);
      return;
    }
  }
  if (head) this->telegram_retry_.pop_front();
  if (!result.ok) this->telegram_dropped_++;
}

std::vector<HttpRequest> NotificationDelivery::take_outbox(uint32_t now_ms) {
  std::vector<HttpRequest> out;
  if (this->telegram_retry_.empty()) {
    out.swap(this->outbox_);
    for (const auto &r : out) this->inflight_.insert(r.tag);
    return out;
  }
  // Con un aviso esperando reintento, los avisos nuevos de Telegram se quedan en el outbox: el FIFO no se altera.
  // Las pruebas salen igual.
  std::vector<HttpRequest> held;
  for (auto &r : this->outbox_) {
    const bool aviso = this->telegram_test_tags_.count(r.tag) == 0;
    (aviso ? held : out).push_back(std::move(r));
  }
  this->outbox_.swap(held);
  auto &head = this->telegram_retry_.front();
  if (!head.sent && static_cast<int32_t>(now_ms - head.due_ms) >= 0) {
    head.sent = true;
    out.insert(out.begin(), head.request);
  }
  for (const auto &r : out) this->inflight_.insert(r.tag);
  return out;
}

void NotificationDelivery::notify(const MasterSettings &settings, const std::string &text, uint32_t now_ms,
                                  const std::string &key, uint32_t occurrence) {
  if (!telegram_configured(settings)) return;
  if (telegram_lote_.empty()) telegram_lote_desde_ms_ = now_ms;
  telegram_lote_.push_back(text);
  uint32_t id = 0;
  if (!key.empty()) {
    // Lo repetido de un aviso que sigue activo (otra vez «Sigue») va a la misma anotación.
    const auto same = std::find_if(entregas_.begin(), entregas_.end(),
                                   [&](const Entrega &e) { return e.key == key && e.occurrence == occurrence; });
    if (same != entregas_.end()) id = same->id;
    else {
      if (++entrega_id_ == 0) entrega_id_ = 1;
      id = entrega_id_;
      entregas_.push_back(Entrega{id, key, occurrence, Delivered{}});
      if (entregas_.size() > 128) entregas_.pop_front();
    }
  }
  telegram_lote_ids_.push_back(id);
}
const NotificationDelivery::Delivered *NotificationDelivery::delivered(const std::string &key, uint32_t occurrence) const {
  for (const auto &e : entregas_)
    if (e.key == key && e.occurrence == occurrence) return &e.state;
  return nullptr;
}
bool NotificationDelivery::test(const MasterSettings &settings, const std::string &text, uint32_t now_ms) {
  HttpRequest request;
  if (!telegram_request(settings, text, request)) return false;
  queue_telegram_(request);
  telegram_test_tags_.insert(request.tag);
  telegram_tag_ = request.tag;
  telegram_has_test_ = false;
  telegram_test_pending_ = true;
  telegram_test_ms_ = now_ms;
  return true;
}
bool NotificationDelivery::pending(uint32_t now_ms) const {
  return telegram_test_pending_ && ms_since(telegram_test_ms_, now_ms) < kWaitMs;
}
}  // namespace cp
