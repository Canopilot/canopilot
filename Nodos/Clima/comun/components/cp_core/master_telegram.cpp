#include "master.h"
#include "master_internal.h"
#include "proto_shelly_tasmota.h"

#include <cstring>

namespace cp {

using namespace detail;
using namespace master_detail;

namespace {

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

void Master::telegram_buscar_(const std::string &metodo, uint32_t now_ms) {
  HttpRequest r;
  r.device = "telegram";
  r.method = "GET";
  r.https = true;
  r.host = "api.telegram.org";
  r.port = 443;
  // offset=-10: los diez últimos mensajes al bot, que alcanzan para encontrar el chat sin pasar el tope de la respuesta.
  r.path = "/bot" + this->tg_busqueda_token_ + "/" + metodo + (metodo == "getUpdates" ? "?offset=-10&timeout=0" : "");
  r.purpose = HttpRequest::Purpose::TELEGRAM_CHATS;
  if (++this->tg_busqueda_tag_ == 0) this->tg_busqueda_tag_ = 1;
  r.tag = this->tg_busqueda_tag_;
  this->tg_busqueda_ = TgBusqueda::BUSCANDO;
  this->tg_busqueda_error_.clear();
  this->tg_busqueda_detalle_.clear();
  this->tg_busqueda_chats_.clear();
  this->tg_busqueda_ms_ = now_ms;
  this->outbox_.push_back(r);
}

void Master::telegram_buscar_done_(const HttpRequest &request, int status, const std::string &body) {
  if (request.tag != this->tg_busqueda_tag_ || this->tg_busqueda_ != TgBusqueda::BUSCANDO) return;  // una búsqueda vieja
  const auto error = [this](const char *que) { this->tg_busqueda_ = TgBusqueda::ERROR; this->tg_busqueda_error_ = que; };
  JsonDocument doc;
  const bool json = status > 0 && !deserializeJson(doc, body) && doc.is<JsonObjectConst>();
  const bool ok = status == 200 && json && doc["ok"].is<bool>() && doc["ok"].as<bool>();
  if (status <= 0) return error("sin_conexion");
  // Telegram contesta 401 a un token que no existe y 404 a uno con otra forma.
  if (status == 401 || status == 404) return error("token");
  // 409: el bot tiene un webhook, y con webhook getUpdates no anda.
  if (status == 409) return error("webhook");
  if (!ok) {
    error("telegram");
    if (json && doc["description"].is<const char *>()) this->tg_busqueda_detalle_ = doc["description"].as<const char *>();
    redact(this->tg_busqueda_detalle_, this->tg_busqueda_token_);
    if (this->tg_busqueda_detalle_.size() > 120) this->tg_busqueda_detalle_.resize(utf8_prefix_bytes(this->tg_busqueda_detalle_, 120));
    return;
  }
  // Se borró el webhook: ahora sí se buscan los mensajes.
  if (request.path.find("/deleteWebhook") != std::string::npos) return this->telegram_buscar_("getUpdates", this->tg_busqueda_ms_);
  // Los chats de los mensajes, del más nuevo al más viejo y sin repetir.
  std::vector<TelegramChat> chats;
  JsonArrayConst updates = doc["result"].as<JsonArrayConst>();
  for (size_t i = updates.size(); i-- > 0;) {
    for (const char *clave : {"message", "edited_message", "channel_post", "edited_channel_post", "my_chat_member"}) {
      JsonObjectConst chat = updates[i][clave]["chat"];
      if (chat.isNull() || !(chat["id"].is<int64_t>() || chat["id"].is<const char *>())) continue;
      const std::string id = chat["id"].is<int64_t>() ? std::to_string(chat["id"].as<int64_t>()) : chat["id"].as<std::string>();
      if (id.size() > 32 || std::any_of(chats.begin(), chats.end(), [&](const TelegramChat &c) { return c.id == id; })) continue;
      const auto texto = [](JsonVariantConst v) { return v.is<const char *>() ? v.as<std::string>() : std::string(); };
      std::string nombre = texto(chat["title"]);
      if (nombre.empty()) nombre = texto(chat["first_name"]) + (texto(chat["last_name"]).empty() ? "" : " " + texto(chat["last_name"]));
      if (nombre.empty() && !texto(chat["username"]).empty()) nombre = "@" + texto(chat["username"]);
      if (nombre.size() > 64) nombre.resize(utf8_prefix_bytes(nombre, 64));
      if (chats.size() < 10) chats.push_back({id, nombre, texto(chat["type"])});
    }
  }
  if (chats.empty()) return error("sin_mensajes");
  this->tg_busqueda_chats_ = std::move(chats);
  this->tg_busqueda_ = TgBusqueda::LISTO;
}

void Master::on_response(const HttpRequest &request, int status, const std::string &body, const WallTime &wall_in,
                         uint32_t now_ms) {
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  if (request.purpose == HttpRequest::Purpose::COMMAND && request.command.confirm != 0)
    this->room_.note_command_answer(request.command, status == 200, now_ms);
  if (request.purpose == HttpRequest::Purpose::PROTECTION) {
    this->on_protection_response_(request, status, body);
    return;
  }
  if (request.purpose == HttpRequest::Purpose::TELEGRAM) {
    this->delivery_.complete(request, status, body, this->settings_, now_ms);
    return;
  }
  if (request.purpose == HttpRequest::Purpose::TELEGRAM_CHATS) {
    this->telegram_buscar_done_(request, status, body);
    return;
  }
  if (request.purpose == HttpRequest::Purpose::COMMAND && request.assumed) {
    // IRHVAC: el Tasmota contesta {"IRHVAC":{...}} si mandó la orden; eso queda como estado asumido de la salida.
    JsonDocument doc;
    if (status == 200 && !deserializeJson(doc, body) && doc["IRHVAC"].is<JsonObjectConst>() &&
        this->room_.output_sent_on(request.output) == request.expected.on)
      this->room_.on_device_report(request.output, request.expected, wall, now_ms);
    return;
  }
  if (request.pulse_stage != HttpRequest::PulseStage::NONE) {
    auto pending = this->tasmota_pulse_pending_.find(request.output);
    if (pending == this->tasmota_pulse_pending_.end() || pending->second != request.tag) return;
    const bool allowed = this->room_.output_sent_on(request.output) && this->room_.command_allowed(request.command) &&
        request.command.current(now_ms);
    HttpRequest next;
    if (allowed && status == 200 && this->gateway_.continue_tasmota_pulse(request, body, next)) {
      this->outbox_.push_back(std::move(next));
      return;
    }
    this->tasmota_pulse_pending_.erase(pending);
    if (allowed) this->room_.forget_sent(request.output);
    return;
  }
  if (request.purpose == HttpRequest::Purpose::COMMAND && request.tag != 0) {
    auto pending = this->tasmota_pulse_pending_.find(request.output);
    if (pending != this->tasmota_pulse_pending_.end() && pending->second == request.tag)
      this->tasmota_pulse_pending_.erase(pending);
  }
  if (request.purpose == HttpRequest::Purpose::HEARTBEAT) {
    // Del latido sólo se lee el firmware: no cuenta como contacto (eso lo dicen el stream y los sondeos).
    // Una respuesta sin "fw" es un firmware anterior a esto: se olvida lo que había dicho.
    Device *d = this->registry_.find(request.device);
    JsonDocument doc;
    if (status != 200 || d == nullptr || d->host != request.host || d->port != request.port ||
        d->inventory_connection != request.tag ||
        deserializeJson(doc, body) || !doc.is<JsonObjectConst>())
      return;
    // Latido contestado por el arranque que se oye ahora: con hora real, desde acá el nodo acepta un ON a sus luces.
    JsonDocument sent;
    const bool real_time = !deserializeJson(sent, request.body) && sent["epoch"].is<int64_t>() &&
                           !(sent["epoch_est"] | false);
    this->room_.note_node_heartbeat(d->id, real_time, real_time ? sent["epoch"].as<int64_t>() : 0, wall, now_ms);
    JsonObjectConst fw = doc["fw"];
    const auto texto = [](JsonVariantConst v) {
      return v.is<const char *>() && std::strlen(v.as<const char *>()) <= 32 ? v.as<std::string>() : std::string();
    };
    d->fw_seen = !fw.isNull();
    d->fw_project = texto(fw["project"]);
    d->fw_version = texto(fw["version"]);
    d->fw_esphome = texto(fw["esphome"]);
    d->fw_built = fw["built"].is<int64_t>() && fw["built"].as<int64_t>() > 0 ? fw["built"].as<int64_t>() : 0;
    // Un latido de un stream posterior al pedido con la versión pedida cierra la actualización. Uno del stream con que se
    // pidió no: el nodo ya reiniciado puede contestarlo antes de que vuelva el stream, y hasta entonces no se lo oye (su
    // «sin señal» saltaría).
    if (d->inventory_connection != d->update_connection) firmware_update_done(*d, d->fw_version);
    // Un equipo confirmado aprende su tipo la primera vez que lo dice; después sólo Reasignar (confirm) lo cambia.
    if (d->status == DeviceStatus::CONFIRMED && d->fw_known_project.empty() && !d->fw_project.empty()) {
      d->fw_known_project = d->fw_project;
      this->save_("devices");
    }
    return;
  }
  if (request.purpose == HttpRequest::Purpose::POLL || request.purpose == HttpRequest::Purpose::PROBE) {
    const Device *current = this->registry_.find(request.device);
    if (current == nullptr || current->host != request.host || current->port != request.port)
      return;
  }
  if (request.purpose == HttpRequest::Purpose::PROBE && request.path == tasmota_command_url("Status 2")) {
    // El firmware IR de Tasmota (tasmota-ir) se nombra con «(ir)» en Version: ese manda IRHVAC.
    // Sólo aprende el firmware: la presencia la dan los sondeos.
    Device *d = this->registry_.find(request.device);
    JsonDocument doc;
    if (d != nullptr && d->driver == DriverKind::TASMOTA && status == 200 && !deserializeJson(doc, body) &&
        doc["StatusFWR"].is<JsonObjectConst>()) {
      const std::string version = doc["StatusFWR"]["Version"] | "";
      d->tasmota_ir = version.find("(ir)") != std::string::npos ? 1 : 0;
    }
    return;
  }
  bool protocol_ok = status == 200;
  if (protocol_ok && request.purpose == HttpRequest::Purpose::POLL) {
    const Device *device = this->registry_.find(request.device);
    if (device != nullptr && device->driver == DriverKind::TASMOTA) {
      JsonDocument doc;
      // Sin canales es un estado valido; HTML o un contenedor ajeno no prueban presencia.
      protocol_ok = !deserializeJson(doc, body) && doc.is<JsonObjectConst>() &&
          (doc["StatusSNS"].is<JsonObjectConst>() || doc["StatusSTS"].is<JsonObjectConst>() ||
           !parse_tasmota_outputs(body).empty());
    } else if (device != nullptr && device->driver == DriverKind::SHELLY && request.path == shelly_status_url()) {
      // Lo mismo para Shelly: un 200 de otro servidor no es un Shelly.
      JsonDocument doc;
      protocol_ok = !deserializeJson(doc, body) && doc.is<JsonObjectConst>() &&
          (doc["sys"].is<JsonObjectConst>() || !parse_shelly_status(body).empty());
    }
  }
  if (request.purpose == HttpRequest::Purpose::PROBE) {
    // La sonda del alta sólo cuenta /cp/node si contesta el nodo (con «mode»); un 200 cualquiera no prueba ESPHome.
    // Un firmware nuevo dice además su proyecto: con eso un alta sin nombre lo nombra por tipo. Uno viejo no lo trae.
    if (Device *probed = this->registry_.find(request.device); probed != nullptr && probed->probe) {
      JsonDocument doc;
      const bool nodo = protocol_ok && !deserializeJson(doc, body) && doc["mode"].is<const char *>();
      probed->probe_node_done = true;
      if (nodo && doc["project"].is<const char *>() && std::strlen(doc["project"].as<const char *>()) <= 32)
        probed->probe_project = doc["project"].as<std::string>();
      protocol_ok = nodo;
    }
  }
  if (request.purpose == HttpRequest::Purpose::POLL)
    this->gateway_.poll_done(request.device, protocol_ok);
  if (!protocol_ok) {
    if (request.purpose == HttpRequest::Purpose::POLL && status <= 0)
      if (auto *failed = this->registry_.find(request.device)) failed->contact_failed = true;
    if (request.purpose == HttpRequest::Purpose::POLL)
      if (auto *probe = this->registry_.find(request.device); probe != nullptr && probe->probe)
        probe->probe_status = status > 0 ? status : -1;
    return;
  }
  if (auto *d = this->registry_.find(request.device)) {
    d->seen(now_ms, wall.valid ? wall.epoch_s : 0);
    if (d->status == DeviceStatus::CONFIRMED) this->room_.on_device_seen(d->id, now_ms);
  }
  if (request.purpose == HttpRequest::Purpose::PROBE) {
    Device *probed = this->registry_.find(request.device);
    JsonDocument doc;
    if (probed != nullptr && !deserializeJson(doc, body) && doc["mode"].is<const char *>())
      probed->cp_node = true;
    return;
  }
  if (request.purpose != HttpRequest::Purpose::POLL)
    return;
  Device *device = this->registry_.find(request.device);
  if (device == nullptr)
    return;
  if (device->driver == DriverKind::SHELLY || device->driver == DriverKind::TASMOTA) {
    JsonDocument doc;
    std::vector<std::string> reported;
    bool full = false;
    if (!deserializeJson(doc, body) && doc.is<JsonObjectConst>()) {
      if (device->driver == DriverKind::SHELLY && request.path == shelly_status_url()) {
        for (const auto &relay : parse_shelly_status(body)) reported.push_back("switch:" + std::to_string(relay.id));
        full = !reported.empty() || doc["sys"].is<JsonObjectConst>();
      } else if (device->driver == DriverKind::TASMOTA && request.path == tasmota_command_url("Status 11") &&
          doc["StatusSTS"].is<JsonObjectConst>()) {
        for (const auto &relay : parse_tasmota_outputs(body)) reported.push_back("POWER" + std::to_string(relay.relay));
        // IRHVAC no aparece en el estado: lo suma el master si el firmware es el IR. Sin saberlo todavía, se conserva.
        const bool had = std::find(device->seen_entities.begin(), device->seen_entities.end(), kIrhvacEntity) !=
                         device->seen_entities.end();
        if (device->tasmota_ir == 1 || (device->tasmota_ir < 0 && had)) reported.push_back(kIrhvacEntity);
        full = true;
      }
    }
    if (full) {
      std::vector<std::string> previous;
      auto &seen = device->seen_entities;
      seen.erase(std::remove_if(seen.begin(), seen.end(), [&](const auto &entity) {
        EntityLink candidate;
        candidate.entity = entity;
        bool climate = false;
        if (!this->gateway_.output_link(*device, candidate, climate)) return false;
        previous.push_back(entity);
        return true;
      }), seen.end());
      std::sort(previous.begin(), previous.end());
      std::sort(reported.begin(), reported.end());
      for (const auto &entity : reported) this->registry_.saw_entity(device->id, entity);
      if (!device->inventory_known || previous != reported) {
        device->inventory_previous_known = device->inventory_known;
        device->inventory_previous_entities = std::move(previous);
        device->inventory_known = true;
        this->review_inventory_(*device, wall, now_ms);
        this->apply_room_config_();
      }
    }
  }
  if (device->driver == DriverKind::ESPHOME) {
    // Validar identidad y ruta: una lectura en vuelo no se aplica a un link reasignado.
    const EsphomeState st = parse_esphome_state(body);
    const std::string entity = st.name.empty() ? st.legacy_id :
        st.domain + "/" + (st.device.empty() ? st.name : st.device + "/" + st.name);
    const EntityLink *link = this->gateway_.link_for_wire_entity(*device, entity);
    if (st.ok && link != nullptr && !device->inventory_collecting &&
        (!device->inventory_known || std::find(device->seen_entities.begin(), device->seen_entities.end(), link->entity) != device->seen_entities.end()) &&
        link->key == request.output && !st.name.empty() &&
        request.path == esphome_action_url(st.domain, st.name, "", st.device))
      this->gateway_.on_esphome_event(request.device, SseEvent{"state", body, ""}, this->room_, wall, now_ms);
  } else if (device->driver == DriverKind::SHELLY) {
    this->gateway_.on_shelly_status(request.device, body, this->room_, wall, now_ms);
  } else if (device->driver == DriverKind::TASMOTA) {
    this->gateway_.on_tasmota_status(request.device, body, this->room_, wall, now_ms);
  }
  this->persist_irrigation_active_(now_ms);
}

std::vector<HttpRequest> Master::take_outbox() {
  // La API puede avanzar el reloj entre ticks: conservar el cierre de lotes al drenar.
  this->delivery_.tick(this->settings_, this->last_now_ms_);
  std::vector<HttpRequest> out;
  out.swap(this->outbox_);
  out.erase(std::remove_if(out.begin(), out.end(), [this](const HttpRequest &request) {
    if (request.purpose != HttpRequest::Purpose::COMMAND || !request.energizes) return false;
    if (this->drop_blocked_command_(request)) return true;
    if (request.tag == 0) return false;
    const auto pending = this->tasmota_pulse_pending_.find(request.output);
    return pending == this->tasmota_pulse_pending_.end() || pending->second != request.tag;
  }), out.end());
  for (auto &request : this->delivery_.take_outbox(this->last_now_ms_))
    out.push_back(std::move(request));
  return out;
}

}  // namespace cp
