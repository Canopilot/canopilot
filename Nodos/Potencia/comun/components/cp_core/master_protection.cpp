// Protección de salidas: lo que el nodo tiene que publicar antes de que un compresor pueda prender.
// El master pide el ajuste (piso apagado, o el perfil por rol en firmware anterior) y no habilita la salida hasta
// ver el valor en el SSE del endpoint vigente; el HTTP 200 sólo dice que el nodo recibió el pedido.

#include "master.h"
#include "proto_esphome.h"

#include <algorithm>

namespace cp {
namespace {

constexpr uint32_t kProtectionReplyMs = 30000;

bool is_switch(const EntityLink &link) { return link.entity.compare(0, 7, "switch/") == 0; }

std::string protection_number(const EntityLink &link, const char *suffix) {
  return "number/" + link.entity.substr(7) + " " + suffix;
}

bool tracked_protection(const EntityLink &link) {
  return link.entity != kCo2ValveEntity && link.role != "co2" && link.role != "co2_valvula";
}

// El ajuste que prueba que el nodo protege este compresor, o vacío si el link no es un compresor protegible.
std::string required_setting(const EntityLink &link, const std::map<std::string, DeviceGateway::Setting> *settings) {
  if (!is_switch(link) || !role_is_compressor(link.role) || !link.protection) return {};
  const auto floor = protection_number(link, "piso apagado");
  if (link.compressor_guard == CompressorGuard::FLOOR || (settings != nullptr && settings->count(floor) != 0))
    return floor;
  if (link.compressor_guard == CompressorGuard::LEGACY) return protection_number(link, "min apagado");
  return {};
}

bool observed_minimum(const std::string &entity, const std::map<std::string, DeviceGateway::Setting> *settings) {
  if (settings == nullptr) return false;
  const auto it = settings->find(entity);
  return it != settings->end() && it->second.value >= kCompressorMinOffS;
}

}  // namespace

void Master::sync_confirmed_protection_(const Device &device, const EntityLink &link, bool changed, bool protection_changed) {
  // El cambio de protección sólo hace reset en la salida; el firmware anterior sigue con el cambio de rol.
  if (this->sync_output_protection_(device, link, changed || protection_changed)) return;
  // Firmware anterior: conserva la propuesta por number; el nuevo usa el perfil completo.
  for (const auto &p : role_protections(link.role)) {
    const std::string entity = protection_number(link, p.suffix);
    if (changed || this->protection_writes_.count({device.id, entity}) != 0)
      this->queue_protection_(device, link, entity, p.value, changed);
  }
}

bool Master::sync_output_protection_(const Device &device, const EntityLink &link, bool reset) {
  if (device.status != DeviceStatus::CONFIRMED || !is_switch(link)) return false;
  const auto *settings = this->gateway_.settings_of(device.id);
  const std::string entity = protection_number(link, "piso apagado");
  if (settings == nullptr || settings->count(entity) == 0) return false;  // firmware anterior
  const float floor = role_is_compressor(link.role) && link.protection ? kCompressorMinOffS : 0.0f;
  // Conciliar nunca escribe el piso: sólo un cambio de rol o de protección (reset) lo escribe, y si el nodo ya lo tiene, no.
  if (reset && settings->at(entity).value != floor)
    this->queue_protection_(device, link, entity, floor, true);
  return true;
}

void Master::queue_protection_(const Device &device, const EntityLink &link, const std::string &entity,
                               float value, bool force) {
  const auto *settings = this->gateway_.settings_of(device.id);
  if (settings == nullptr || settings->count(entity) == 0) return;
  const auto key = std::make_pair(device.id, entity);
  const auto active = this->protection_writes_.find(key);
  // Un piso pendiente con el mismo valor no se vuelve a encolar: lo cierra su lectura al vencer, no el tiempo.
  const bool floor = is_floor_entity(entity);
  if (active != this->protection_writes_.end() && !active->second.failed && active->second.value == value &&
      (floor || ms_since(active->second.queued_ms, this->last_now_ms_) < kProtectionReplyMs)) return;

  const bool track = tracked_protection(link) && settings->at(entity).value != value;
  if (!force && !track && tracked_protection(link)) return;
  if (active != this->protection_writes_.end()) {
    const uint32_t superseded = active->second.tag;
    this->outbox_.erase(std::remove_if(this->outbox_.begin(), this->outbox_.end(), [&](const HttpRequest &queued) {
      return queued.purpose == HttpRequest::Purpose::PROTECTION && queued.tag == superseded;
    }), this->outbox_.end());
    this->protection_writes_.erase(active);
  }
  // Un valor ya publicado no necesita otro acuse. Al cambiar de rol se conserva el pedido de perfil.
  if (track) {
    if (++this->protection_tag_ == 0) ++this->protection_tag_;
    this->protection_writes_[key] = {link.key, value, this->protection_tag_, this->last_now_ms_, false};
  }
  HttpRequest request;
  std::string error;
  if (this->gateway_.build_setting(device.id, entity, value, request, error) != 0) {
    if (track) this->protection_writes_.at(key).failed = true;
    return;
  }
  if (std::any_of(this->outbox_.begin(), this->outbox_.end(), [&](const HttpRequest &queued) {
        return queued.device == request.device && queued.path == request.path;
      })) return;
  if (track) {
    request.purpose = HttpRequest::Purpose::PROTECTION;
    request.tag = this->protection_tag_;
  }
  this->outbox_.push_back(std::move(request));
}

void Master::on_protection_report_(const Device &device, const EsphomeState &state) {
  if (device.status != DeviceStatus::CONFIRMED || !state.ok || state.domain != "number" || !state.has_value) return;
  const std::string entity = "number/" + (state.device.empty() ? "" : state.device + "/") + state.name;
  const auto active = this->protection_writes_.find({device.id, entity});
  const bool was_pending = active != this->protection_writes_.end();
  if (was_pending && active->second.value == state.value) this->protection_writes_.erase(active);
  bool relevant = was_pending;
  for (const auto &link : device.links) {
    if (!is_switch(link)) continue;
    if (entity == protection_number(link, "min prendido") || entity == protection_number(link, "min apagado"))
      this->refresh_equipment_minimums_();
    if (entity == protection_number(link, "piso apagado")) {
      // El reporte del piso no reenvía el POST: sólo lo cierra su valor (arriba) o lo lee el vencimiento.
      relevant = true;
    }
    if (entity == protection_number(link, "min apagado") &&
        required_setting(link, this->gateway_.settings_of(device.id)) == entity) {
      if (state.value < kCompressorMinOffS) this->queue_protection_(device, link, entity, 300, false);
      relevant = true;
    }
  }
  if (relevant) this->refresh_protection_blocks_();
}

// Un piso pedido sin eco al vencer se lee (GET, sin escribir): el valor leído decide si cierra el pedido.
void Master::queue_protection_reads_(uint32_t now_ms) {
  for (auto &entry : this->protection_writes_) {
    ProtectionWrite &write = entry.second;
    if (write.failed || !is_floor_entity(entry.first.second)) continue;
    if (ms_since(std::max(write.queued_ms, write.read_ms), now_ms) < kProtectionReplyMs) continue;
    HttpRequest request;
    std::string error;
    if (this->gateway_.build_setting_read(entry.first.first, entry.first.second, request, error) != 0) continue;
    request.output = write.output;
    request.purpose = HttpRequest::Purpose::PROTECTION;
    request.tag = write.tag;
    write.read_ms = now_ms;
    this->outbox_.push_back(std::move(request));
  }
}

void Master::on_protection_response_(const HttpRequest &request, int status, const std::string &body) {
  if (request.method == "GET") {  // Lectura del piso: un error o un valor inválido deja el pedido como está.
    if (status < 200 || status >= 300) return;
    const EsphomeState state = parse_esphome_state(body);
    if (!state.ok || state.domain != "number" || !state.has_value) return;
    const std::string entity = "number/" + (state.device.empty() ? "" : state.device + "/") + state.name;
    const auto it = this->protection_writes_.find({request.device, entity});
    if (it == this->protection_writes_.end() || it->second.tag != request.tag) return;
    ProtectionWrite &write = it->second;
    write.has_read = true;
    write.read = state.value;
    this->gateway_.set_setting_value(request.device, entity, state.value);
    if (state.value == write.value) this->protection_writes_.erase(it);
    this->refresh_protection_blocks_();
    return;
  }
  if (status >= 200 && status < 300) return;  // El HTTP confirma el pedido. El valor llega por SSE.
  for (auto &entry : this->protection_writes_)
    if (entry.second.tag == request.tag) entry.second.failed = true;
}

void Master::discard_protection_writes_(const std::string &device, const std::string &output) {
  for (auto it = this->protection_writes_.begin(); it != this->protection_writes_.end();) {
    if (it->first.first != device || (!output.empty() && it->second.output != output)) {
      ++it;
      continue;
    }
    const uint32_t tag = it->second.tag;
    this->outbox_.erase(std::remove_if(this->outbox_.begin(), this->outbox_.end(), [tag](const HttpRequest &request) {
      return request.purpose == HttpRequest::Purpose::PROTECTION && request.tag == tag;
    }), this->outbox_.end());
    it = this->protection_writes_.erase(it);
  }
}

bool Master::drop_blocked_command_(const HttpRequest &request) {
  if (this->room_.command_allowed(request.command)) return false;
  // Si la salida se ve prendida no hay ON que reenviar: lo mandado se conserva.
  bool on = false;
  if (request.energizes && this->room_.output_waiting_protection(request.output) &&
      !(this->room_.observed(request.output, on) && on))
    this->room_.forget_sent(request.output);
  return true;
}

// Los mínimos de cada salida que publica su nodo, para el ciclo fijo de los controladores.
void Master::refresh_equipment_minimums_() {
  std::map<std::string, CycleEquipment> minimums;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.driver != DriverKind::ESPHOME) continue;
    const auto *settings = this->gateway_.settings_of(device.id);
    if (settings == nullptr) continue;
    for (const auto &link : device.links) {
      if (!is_switch(link) || link.key.empty()) continue;
      const auto ms = [&](const char *suffix) -> uint32_t {
        const auto it = settings->find(protection_number(link, suffix));
        // El mismo rango que acepta el nodo; un valor que no se entiende cuenta como sin dato.
        return it != settings->end() && it->second.value >= 0.0f && it->second.value <= 7200.0f ?
            static_cast<uint32_t>(it->second.value * 1000.0f) : 0U;
      };
      minimums[link.key] = {link.key, ms("min prendido"), ms("min apagado")};
    }
  }
  this->room_.set_equipment_minimums(std::move(minimums));
}

// Un compresor con la protección puesta que el nodo no sabe proteger (otro driver, una entidad que no es switch/, o un
// nodo que no publicó nada) lo protege el master mismo: Room retiene su ON hasta kCompressorMinOffS desde el último OFF.
void Master::refresh_protection_blocks_() {
  std::set<std::string> blocked, guarded;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    const bool esphome = device.driver == DriverKind::ESPHOME;
    const auto *settings = esphome ? this->gateway_.settings_of(device.id) : nullptr;
    for (const auto &link : device.links) {
      if (!link_is_compressor(device, link) || !link.protection) continue;
      const auto required = esphome ? required_setting(link, settings) : std::string{};
      if (required.empty()) {
        guarded.insert(link.key);
        continue;
      }
      const bool writing = std::any_of(this->protection_writes_.begin(), this->protection_writes_.end(), [&](const auto &entry) {
        return entry.first.first == device.id && entry.second.output == link.key;
      });
      if (writing || !observed_minimum(required, settings)) blocked.insert(link.key);
    }
  }
  this->room_.set_protection_blocks(std::move(blocked));
  std::set<std::string> valves;
  for (const auto &device : this->registry_.devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.driver != DriverKind::ESPHOME) continue;
    for (const auto &link : device.links)
      if (this->gateway_.co2_port_pending(device, link)) valves.insert(link.key);
  }
  this->room_.set_valve_port_blocks(std::move(valves));
  this->room_.set_master_guard(std::move(guarded), static_cast<uint32_t>(kCompressorMinOffS * 1000.0f), this->last_now_ms_);
  this->refresh_equipment_minimums_();
}

void Master::write_protection_updates_(ArduinoJson::JsonObject object, const Device &device, uint32_t now_ms) const {
  if (device.status != DeviceStatus::CONFIRMED || device.driver != DriverKind::ESPHOME) return;
  const auto *settings = this->gateway_.settings_of(device.id);
  ArduinoJson::JsonArray updates;
  // read: el valor que leyó el master del piso (null si no hubo lectura).
  const auto add = [&] (const std::string &entity, const std::string &output, float value, const char *state, const float *read) {
    if (updates.isNull()) updates = object["protection_updates"].to<ArduinoJson::JsonArray>();
    auto row = updates.add<ArduinoJson::JsonObject>();
    row["entity"] = entity;
    row["output"] = output;
    row["value"] = value;
    row["state"] = state;
    if (read != nullptr) row["read"] = *read;
    else row["read"] = nullptr;
  };
  for (const auto &entry : this->protection_writes_) {
    if (entry.first.first != device.id) continue;
    const auto &write = entry.second;
    add(entry.first.second, write.output, write.value,
        (write.failed || ms_since(write.queued_ms, now_ms) >= kProtectionReplyMs) ? "failed" : "pending",
        write.has_read ? &write.read : nullptr);
  }
  for (const auto &link : device.links) {
    const std::string required = required_setting(link, settings);
    if (!required.empty() && !observed_minimum(required, settings) &&
        this->protection_writes_.count({device.id, required}) == 0) {
      // Bloqueada sin pedido: nadie escribe el piso hasta que la persona lo confirme; read es lo que el master tiene en caché.
      const float *read = settings != nullptr && settings->count(required) != 0 ? &settings->at(required).value : nullptr;
      add(required, link.key, kCompressorMinOffS, "differs", read);
    }
  }
}

}  // namespace cp
