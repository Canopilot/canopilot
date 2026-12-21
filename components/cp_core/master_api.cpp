#include "master.h"
#include "master_internal.h"

namespace cp {

using namespace detail;
using namespace master_detail;

ApiResponse Master::error_(int status, const std::string &message) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  return ApiResponse{status, to_json(doc)};
}

ApiResponse Master::error_(int status, const std::string &message, const std::string &campo) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  if (!campo.empty()) doc["campo"] = campo;
  return ApiResponse{status, to_json(doc)};
}

ApiResponse Master::api(const std::string &method, const std::string &path, const std::string &query,
                        const std::string &body, const WallTime &wall_in, uint32_t now_ms,
                        const std::string &authorization) {
  // Estas rutas y los rechazos no actualizan el reloj ni el contexto de análisis.
  if (method == "GET" && path == "/cp/api/ping") return {200, R"({"ok":true})"};
  if (!this->authorized(authorization))
    return this->error_(401, "falta la contraseña");
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  if (method != "POST" || path == "/cp/api/history")
    this->capture_analysis_context_(wall, now_ms);
  JsonDocument req;
  if (method == "POST" && !body.empty() && (deserializeJson(req, body) || !req.is<JsonObject>()))
    return this->error_(400, "el cuerpo no es un objeto JSON");
  for (const char *key : {"actor", "reason", "motivo"})
    if (!req[key].isUnbound() && (!req[key].is<const char *>() || req[key].as<std::string>().size() > 256))
      return this->error_(400, std::string(key) + " debe ser texto de hasta 256 bytes");
  const std::string actor = req["actor"] | "web";
  const std::string reason = req["reason"].is<const char *>() ? req["reason"].as<std::string>() : (req["motivo"] | "");
  const auto before = this->audit_config_;
  const auto saves = this->config_saves_;
  this->api_saving_ = true;
  auto response = this->api_(method, path, query, body, wall, now_ms);
  this->api_saving_ = false;
  if (this->shortcut_active_(wall, now_ms) && this->room_.normal_levels() != this->shortcut_normal_levels_)
    this->save_shortcut_();
  if (saves != this->config_saves_) this->config_event_(before, this->audit_config_, actor, reason, wall, now_ms);
  this->capture_analysis_context_(wall, now_ms);
  return response;
}

void Master::api_save_(ApiCtx &c, const std::string &section, bool rige) {
  if (this->save_(section) || !c.save_error.empty()) return;
  const std::string nueva = this->store_newer_ ? std::string("la config guardada es de una versión más nueva de Canopilot") + kNoSePisa : "";
  if (rige) c.save_error = "Aplicado, pero no se pudo guardar " + section + ": " + (nueva.empty() ? "rige hasta que el master reinicie" : nueva);
  else c.save_error = nueva.empty() ? "no se pudo guardar " + section : nueva;
}

ApiResponse Master::api_ok_(ApiCtx &c) {
  if (!c.save_error.empty())
    return this->error_(500, c.save_error);
  JsonDocument doc;
  doc["ok"] = true;
  return ApiResponse{200, to_json(doc)};
}

ApiResponse Master::api_(const std::string &method, const std::string &path, const std::string &query,
                        const std::string &body, const WallTime &wall, uint32_t now_ms) {
  this->last_wall_ = wall; this->last_now_ms_ = now_ms;
  this->update_shortcut_(wall, now_ms);
  const bool get = method == "GET";
  const bool post = method == "POST";
  JsonDocument in;
  if (post && !body.empty() && (deserializeJson(in, body) || !in.is<JsonObjectConst>()))
    return this->error_(400, "el cuerpo no es un objeto JSON");
  const JsonObjectConst req = in.as<JsonObjectConst>();
  std::string error;

  std::string save_error;
  ApiCtx c{get, post, path, query, wall, now_ms, req, error, save_error};
  if (auto general = this->api_general_(c)) return std::move(*general);
  if (auto manual = this->api_manual_(c)) return std::move(*manual);
  if (auto riego = this->api_riego_(c)) return std::move(*riego);
  if (auto equipos = this->api_equipos_(c)) return std::move(*equipos);
  if (auto fases = this->api_fases_(c)) return std::move(*fases);
  if (auto control = this->api_control_(c)) return std::move(*control);
  if (auto ajustes = this->api_ajustes_(c)) return std::move(*ajustes);
  if (auto datos = this->api_datos_(c)) return std::move(*datos);

  return this->error_(404, "no existe " + method + " " + path);
}

}  // namespace cp
