// Rutas de ajustes de la API: backup (GET y POST), wifi, telegram, telegram/test, telegram/buscar, telegram/webhook,
// telegram/elegir, room (GET y POST) y settings (GET y POST).
// api_ las prueba despues de api_control_; cada una compara metodo y path exactos.
#include <algorithm>
#include <cstdio>

#include "master.h"
#include "master_internal.h"
#include "config_json.h"
#include "phase.h"

namespace cp {

using namespace detail;

namespace {

size_t utf8_character_count(const std::string &text) {
  size_t count = 0;
  for (const unsigned char byte : text)
    if ((byte & 0xC0) != 0x80) ++count;
  return count;
}

// La forma de un token de @BotFather: el número del bot, dos puntos y unas 35 letras, números, - o _.
bool forma_de_token(const std::string &token) {
  const size_t dos_puntos = token.find(':');
  if (dos_puntos == std::string::npos || dos_puntos == 0 || dos_puntos > 15) return false;
  for (size_t i = 0; i < dos_puntos; ++i)
    if (token[i] < '0' || token[i] > '9') return false;
  const size_t resto = token.size() - dos_puntos - 1;
  if (resto < 30 || resto > 64) return false;
  for (size_t i = dos_puntos + 1; i < token.size(); ++i) {
    const char c = token[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
  }
  return true;
}

std::string sin_espacios(const std::string &text) {
  const size_t a = text.find_first_not_of(" \t\r\n"), b = text.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : text.substr(a, b - a + 1);
}

}  // namespace

std::optional<ApiResponse> Master::api_ajustes_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };

  if (get && path == "/cp/api/backup") return ApiResponse{200, this->backup_json_()};
  if (post && path == "/cp/api/backup") return this->restore_(req, true, wall, now_ms);

  if (post && path == "/cp/api/wifi") {
    const std::string ssid = req["ssid"].is<const char *>() ? req["ssid"].as<const char *>() : "";
    const std::string password = req["password"].is<const char *>() ? req["password"].as<const char *>() : "";
    // Clave de 8 a 63 caracteres. Sin clave la red es abierta: se pide con open:true (la web lo confirma).
    const bool open = req["open"].is<bool>() && req["open"].as<bool>();
    if (ssid.empty() || ssid.size() > 32)
      return this->error_(400, "la red tiene que tener entre 1 y 32 caracteres");
    if (password.empty() && !open)
      return this->error_(400, "sin clave la red es abierta: hay que pedirla con open: true");
    if (!password.empty() && open)
      return this->error_(400, "una red abierta no lleva clave");
    if (!password.empty() && (password.size() < 8 || password.size() > 63))
      return this->error_(400, "la clave WiFi tiene que tener entre 8 y 63 caracteres (sin clave: open: true)");
    if (this->wifi_saver_ == nullptr)
      return this->error_(501, "este master no maneja el WiFi");
    this->wifi_saver_->save_wifi(ssid, password);
    JsonDocument doc;
    doc["ok"] = true;
    doc["message"] = "el master se reinicia en la red nueva";
    return ApiResponse{200, to_json(doc)};
  }
  // La prueba: el texto va al chat guardado; su resultado llega a /telegram como test.
  const auto mandar_prueba = [this, now_ms](const std::string &text) {
    return this->delivery_.test(this->settings_, text, now_ms);
  };
  if (get && path == "/cp/api/telegram") {
    JsonDocument doc;
    doc["configured"] = telegram_configured(this->settings_);
    doc["pending"] = this->delivery_.pending(now_ms);
    doc["sin_enviar"] = this->delivery_.dropped();
    // last: el último aviso, de prueba o de una alerta; test: la última prueba, sin resultado hasta que ella conteste.
    const auto write_result = [now_ms](JsonObject o, const NotificationDelivery::Result &r) {
      o["ok"] = r.ok;
      o["status"] = r.status;
      o["detail"] = r.detail;
      o["age_s"] = (now_ms - r.at_ms) / 1000;
    };
    if (this->delivery_.last())
      write_result(doc["last"].to<JsonObject>(), *this->delivery_.last());
    else
      doc["last"] = nullptr;
    if (this->delivery_.test_result())
      write_result(doc["test"].to<JsonObject>(), *this->delivery_.test_result());
    else
      doc["test"] = nullptr;
    // La búsqueda del chat: el estado, el error y los chats que le escribieron al bot. Nunca el token.
    JsonObject b = doc["busqueda"].to<JsonObject>();
    const bool vencida = this->tg_busqueda_ == TgBusqueda::BUSCANDO && now_ms - this->tg_busqueda_ms_ >= kTelegramEsperaMs;
    const TgBusqueda e = vencida ? TgBusqueda::ERROR : this->tg_busqueda_;
    b["estado"] = e == TgBusqueda::BUSCANDO ? "buscando" : e == TgBusqueda::LISTO ? "listo" : e == TgBusqueda::ERROR ? "error" : "nada";
    if (e == TgBusqueda::ERROR) b["error"] = vencida ? std::string("sin_conexion") : this->tg_busqueda_error_;
    if (e == TgBusqueda::ERROR && !vencida && !this->tg_busqueda_detalle_.empty()) b["detalle"] = this->tg_busqueda_detalle_;
    JsonArray chats = b["chats"].to<JsonArray>();
    if (e == TgBusqueda::LISTO)
      for (const auto &c : this->tg_busqueda_chats_) {
        JsonObject o = chats.add<JsonObject>();
        o["id"] = c.id;
        o["nombre"] = c.nombre;
        o["tipo"] = c.tipo;
      }
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/telegram/test") {
    HttpRequest request;
    // Con "text" (la acción "Avisar por Telegram" de una regla) se prueba ese mensaje, con sus valores resueltos.
    if (!req["text"].isUnbound() && !req["text"].is<const char *>())
      return this->error_(400, "el texto del aviso tiene que ser texto");
    const std::string custom = req["text"].is<const char *>() ? req["text"].as<const char *>() : "";
    if (utf8_character_count(custom) > 1000)
      return this->error_(400, "el texto del aviso es demasiado largo");
    if (!mandar_prueba(custom.empty() ? "Canopilot: aviso de prueba (" + this->room_.config().id + ")"
                                      : this->room_.expand_text(custom, wall, now_ms)))
      return this->error_(400, "cargá el token del bot y el chat de Telegram");
    return ok();
  }
  // Telegram sin el JSON: pegás el token, le escribís al bot y el master busca el chat (getUpdates). Sin token busca con
  // el guardado. El token queda en memoria hasta elegir el chat.
  if (post && path == "/cp/api/telegram/buscar") {
    if (!req["token"].isUnbound() && !req["token"].isNull() && !req["token"].is<const char *>())
      return this->error_(400, "el token tiene que ser texto", "telegram_token");
    std::string token = req["token"].is<const char *>() ? sin_espacios(req["token"].as<std::string>()) : "";
    if (token.empty() || token == "***") token = this->settings_.telegram_token;
    if (token.empty())
      return this->error_(400, "pegá el token que te dio @BotFather", "telegram_token");
    if (!forma_de_token(token))
      return this->error_(400, "ese token no tiene la forma de los de @BotFather: números, dos puntos y unas 35 letras", "telegram_token");
    this->tg_busqueda_token_ = token;
    this->telegram_buscar_("getUpdates", now_ms);
    return ok();
  }
  // Con un webhook configurado getUpdates no anda: se borra sólo a pedido (la web avisa que otra app puede usarlo).
  if (post && path == "/cp/api/telegram/webhook") {
    if (this->tg_busqueda_token_.empty())
      return this->error_(400, "primero buscá el chat con el token");
    this->telegram_buscar_("deleteWebhook", now_ms);
    return ok();
  }
  // El chat elegido de la búsqueda: se guardan el token y el chat, y sale la prueba.
  if (post && path == "/cp/api/telegram/elegir") {
    const std::string chat = req["chat"].is<const char *>() ? req["chat"].as<std::string>()
                           : req["chat"].is<int64_t>() ? std::to_string(req["chat"].as<int64_t>()) : "";
    if (this->tg_busqueda_ != TgBusqueda::LISTO || this->tg_busqueda_token_.empty() ||
        std::none_of(this->tg_busqueda_chats_.begin(), this->tg_busqueda_chats_.end(),
                     [&](const TelegramChat &c) { return c.id == chat; }))
      return this->error_(400, "ese chat no salió en la búsqueda: buscá de nuevo", "telegram_chat");
    this->settings_.telegram_token = this->tg_busqueda_token_;
    this->settings_.telegram_chat = chat;
    const bool saved = this->save_("settings");
    this->tg_busqueda_ = TgBusqueda::NADA;
    this->tg_busqueda_token_.clear();
    this->tg_busqueda_chats_.clear();
    mandar_prueba("Canopilot: aviso de prueba (" + this->room_.config().id + ")");
    if (!saved) return this->error_(500, "Aplicado, pero no se pudo guardar: rige hasta que el master reinicie");
    return ok();
  }

  if (get && path == "/cp/api/room") {
    JsonDocument doc;
    write_room_settings(doc.to<JsonObject>(), this->room_settings_);
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/room") {
    RoomSettings next;
    if (!validate_room_update(req, this->room_settings_, next, error))
      return this->error_(400, error);
    if (!next.light_power_key.empty() && !this->confirmed_output_(next.light_power_key))
      return this->error_(400, "light_power_key no es una salida confirmada");
    if (!next.light_power_key.empty() && !this->disable_duplicate_light_rule_())
      return this->error_(503, "no se pudo deshabilitar la regla Lámparas antes del día");
    ConfigurationAdapter configuration(*this, c);
    persist_room_update(next, this->room_settings_, this->registry_, configuration);
    configuration.apply();
    return ok();
  }
  if (post && path == "/cp/api/light/level") {
    if (!req["phase"].is<const char *>()) return this->error_(400, "falta la fase");
    if (this->room_.phases().active().name != req["phase"].as<const char *>())
      return this->error_(409, "cambió la fase");
    const auto pct = req["pct"];
    if (pct.isUnbound() || (!pct.isNull() && (!pct.is<int>() || pct.as<int>() < 1 || pct.as<int>() > 100)))
      return this->error_(400, "el nivel debe ser un entero de 1 a 100, o null para volver a la fase");
    if (!pct.isNull() && (this->room_.light().mode() != LightMode::SCHEDULE || this->room_.config().dimmable_outputs.empty()))
      return this->error_(409, "el nivel temporal requiere una luz regulable por horario");
    const int previous = this->room_.phase_light_override();
    const int64_t previous_until = this->room_.phase_light_override_until();
    const int next = pct.isNull() ? -1 : pct.as<int>();
    if (next == previous) return ok();
    this->room_.set_phase_light_override(next, this->room_.next_light_schedule_off(wall));
    this->api_save_(c, "phases", false);
    if (!c.save_error.empty()) {
      this->room_.set_phase_light_override(previous, previous_until);
      return ok();
    }
    // Queda fuera del historial de ajustes (persist_config_): sin este evento no habría rastro de quién lo puso o sacó.
    JsonDocument ev;
    ev["phase"] = this->room_.phases().active().name;
    if (next >= 1) ev["pct"] = next; else ev["pct"] = nullptr;
    if (previous >= 1) ev["before"] = previous; else ev["before"] = nullptr;
    this->event_("nivel-temporal", to_json(ev), req["actor"] | "web", wall, now_ms);
    return ok();
  }
  // Gas de CO2: segundos de válvula (hoy y desde el tubo), litros y kg sólo con el caudal cargado (co2_flow_l_min), y
  // los días que quedan sólo con el contenido del tubo, el caudal y 3 días enteros de datos.
  if (get && path == "/cp/api/co2/usage") {
    const Co2Usage &usage = this->room_.co2_usage();
    const float flow = this->settings_.co2_flow_l_min;
    const auto liters = [&](double seconds) { return seconds * static_cast<double>(flow) / 60.0; };
    JsonDocument doc;
    const auto valve = this->room_.config().roles.find("co2_valvula");
    doc["gas"] = usage.tube().active || (valve != this->room_.config().roles.end() && !valve->second.empty());
    if (flow > 0.0f) doc["flow_l_min"] = flow; else doc["flow_l_min"] = nullptr;
    JsonObject today = doc["today"].to<JsonObject>();
    const double today_s = wall.valid ? usage.day_valve_s(wall.day) : 0.0;
    today["valve_s"] = today_s;
    if (flow > 0.0f) today["liters"] = liters(today_s); else today["liters"] = nullptr;
    const Co2Tube &tube = usage.tube();
    if (!tube.active) {
      doc["tube"] = nullptr;
    } else {
      JsonObject t = doc["tube"].to<JsonObject>();
      t["since"] = tube.since_epoch;
      t["valve_s"] = tube.valve_s;
      if (flow > 0.0f) {
        t["liters"] = liters(tube.valve_s);
        t["kg"] = liters(tube.valve_s) * kCo2KgPerLiter;
      } else {
        t["liters"] = nullptr;
        t["kg"] = nullptr;
      }
      if (tube.weight_kg > 0.0f) t["weight_kg"] = tube.weight_kg; else t["weight_kg"] = nullptr;
      if (tube.content_kg > 0.0f) t["content_kg"] = tube.content_kg; else t["content_kg"] = nullptr;
      const double left = wall.valid ? usage.tube_days_left(wall.day, flow) : NAN;
      if (std::isfinite(left)) t["days_left"] = left; else t["days_left"] = nullptr;
    }
    std::string body;
    serializeJson(doc, body);
    return ApiResponse{200, body};
  }
  // «Puse tubo nuevo»: la cuenta del tubo arranca de cero con la fecha del master. Cuerpo: {weight_kg?, content_kg?, actor?},
  // cada uno mayor que 0 y hasta 500 kg. Sólo registro: ninguna orden a equipos cambia.
  if (post && path == "/cp/api/co2/tube") {
    const JsonVariantConst weight = req["weight_kg"], content = req["content_kg"];
    const auto valid = [](const JsonVariantConst &v) {
      return v.isNull() || (v.is<float>() && !v.is<bool>() && v.as<float>() > 0.0f && v.as<float>() <= 500.0f);
    };
    if (!valid(weight) || !valid(content)) return this->error_(400, "weight_kg y content_kg: mayores que 0 y hasta 500 kg");
    if (!wall.valid || wall.est) return this->error_(409, "sin hora del master: no se puede anotar el tubo");
    const float w = weight.isNull() ? 0.0f : weight.as<float>(), c = content.isNull() ? 0.0f : content.as<float>();
    this->room_.co2_usage().new_tube(wall.epoch_s, wall.day, w, c);
    const bool saved = this->save_co2_usage_();
    std::string value = "nuevo";
    char buf[48];
    if (w > 0.0f) { snprintf(buf, sizeof(buf), " %.6g kg", static_cast<double>(w)); value += buf; }
    if (c > 0.0f) { snprintf(buf, sizeof(buf), " de %.6g kg", static_cast<double>(c)); value += buf; }
    this->event_("tubo", value, req["actor"] | "web", wall, now_ms);
    if (!saved) return this->error_(500, "Aplicado, pero no se pudo guardar: rige hasta que el master reinicie");
    return ok();
  }
  // Distancia lámpara → copa (cm): la medición lleva su fecha, que pone el master. max_cm es el aviso opcional (null = sin aviso).
  // Cuerpo: {cm?, max_cm?, actor?}; cada campo, un número de 1 a 500 o null (cm null = sin medir).
  if (post && path == "/cp/api/light/height") {
    const JsonVariantConst cm = req["cm"], max_cm = req["max_cm"];
    const auto valid = [](const JsonVariantConst &v) {
      return v.isNull() || (v.is<float>() && !v.is<bool>() && v.as<float>() >= 1.0f && v.as<float>() <= kMaxLampHeightCm);
    };
    if (cm.isUnbound() && max_cm.isUnbound()) return this->error_(400, "falta cm o max_cm");
    if (!valid(cm) || !valid(max_cm)) return this->error_(400, "cm y max_cm: un número de 1 a 500, o null");
    RoomSettings next = this->room_settings_;
    const bool measured = !cm.isUnbound();
    if (measured) {
      next.lamp_height_cm = cm.isNull() ? 0.0f : cm.as<float>();
      // Sin hora real la medición queda sin fecha: nunca se inventa.
      next.lamp_height_at = next.lamp_height_cm > 0.0f && wall.valid && !wall.est ? wall.epoch_s : 0;
    }
    if (!max_cm.isUnbound()) next.lamp_height_max_cm = max_cm.isNull() ? 0.0f : max_cm.as<float>();
    const RoomSettings before = this->room_settings_;
    this->room_settings_ = next;
    this->api_save_(c, "room");
    if (!c.save_error.empty()) {
      this->room_settings_ = before;
      return ok();
    }
    this->room_.set_lamp_height_alert(next.lamp_height_cm, next.lamp_height_max_cm);
    if (measured) {
      char buf[24];
      if (next.lamp_height_cm > 0.0f) snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(next.lamp_height_cm));
      else snprintf(buf, sizeof(buf), "sin medir");
      this->event_("altura", buf, req["actor"] | "web", wall, now_ms);
    }
    return ok();
  }
  if (post && path == "/cp/api/light/maintenance") {
    if (!req["on"].is<bool>())
      return this->error_(400, "falta on");
    const bool on = req["on"].as<bool>();
    int64_t until = 0;
    if (!req["minutes"].isUnbound()) {
      if (!on || !req["minutes"].is<uint32_t>() || req["minutes"].as<uint32_t>() != 30)
        return this->error_(400, "el corte temporario es de 30 minutos");
      if (this->room_.config().light_power_key.empty())
        return this->error_(409, "no hay salida de alimentación de luz");
      if (this->room_settings_.light_maintenance && !this->room_settings_.light_maintenance_until)
        return this->error_(409, "la alimentación está cortada hasta Reanudar");
      if (!wall.valid || wall.epoch_s <= 0)
        return this->error_(409, "el corte temporario necesita hora en el master");
      until = wall.epoch_s + 30 * 60;
    }
    if (!this->set_light_maintenance_(on, until))
      return this->error_(503, "no se pudo guardar el estado de la alimentación");
    return ok();
  }
  if (get && path == "/cp/api/settings") {
    JsonDocument doc;
    write_master_settings(doc.to<JsonObject>(), this->settings_, false);
    this->write_mqtt_status_(doc["mqtt"].to<JsonObject>());
    return ApiResponse{200, to_json(doc)};
  }
  if (post && path == "/cp/api/aire/equipment")
    return this->confirm_aire_equipment_(req, wall, now_ms);
  if (get && path == "/cp/api/aire/vendors") {
    // Las marcas de IRHVAC (Tasmota IR): la página Aire las ofrece para elegir la del equipo.
    JsonDocument doc;
    JsonArray list = doc["vendors"].to<JsonArray>();
    size_t count = 0;
    const char *const *vendors = irhvac_vendors(count);
    for (size_t i = 0; i < count; i++) list.add(vendors[i]);
    std::string body;
    serializeJson(doc, body);
    return ApiResponse{200, body};
  }
  if (post && path == "/cp/api/settings") {
    if (!req["aire"]["equipment"].isUnbound())
      return this->error_(400, "guardá el equipo con el asistente de Aire");
    const auto forced_off = req["aire"]["forced_off"];
    if (!forced_off.isUnbound() && (!forced_off.is<bool>() || forced_off.as<bool>() != this->settings_.aire.forced_off))
      return this->error_(400, "usá Forzar apagado o Soltar en Aire");
    MasterSettings next;
    if (!validate_settings_update(req, this->settings_, next, error)) {
      const size_t rango = error.find(" fuera de rango");
      return this->error_(400, error, rango == std::string::npos ? "" : error.substr(0, rango));
    }
    if (auto invalid = this->validate_aire_fixed_(req["aire"].as<JsonObjectConst>(), next.aire)) return *invalid;
    ConfigurationAdapter configuration(*this, c);
    const bool saved = persist_settings_update(next, this->settings_, configuration);
    configuration.apply();
    // Aplicado en RAM pero sin persistir: 500 con texto de advertencia (la web lo pinta como aviso, no como error).
    if (!saved) return this->error_(500, "Aplicado, pero no se pudo guardar: rige hasta que el master reinicie");
    return ok();
  }
  return std::nullopt;
}

}  // namespace cp
