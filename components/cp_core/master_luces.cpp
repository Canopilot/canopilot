// Luces: mantenimiento de luces y potencia reportada por el equipo. La protección de salidas vive en master_protection.cpp.

#include "master.h"
#include "master_internal.h"
#include "proto_esphome.h"

#include <algorithm>
#include <cmath>

namespace cp {

bool Master::confirmed_output_(const std::string &key) const {
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (!this->registry_.link_for_key(key, device, link) || device->status != DeviceStatus::CONFIRMED) return false;
  bool climate = false;
  return this->gateway_.output_link(*device, *link, climate);
}

bool Master::disable_duplicate_light_rule_() {
  Rule *rule = nullptr;
  for (auto &candidate : this->rules_)
    if (candidate.id == "lamparas-antes-del-dia") rule = &candidate;
  if (rule == nullptr || !rule->enabled) return true;
  rule->enabled = false;
  if (!this->save_("rules")) {
    rule->enabled = true;
    return false;
  }
  return true;
}

void Master::latch_light_maintenance_() {
  this->room_.set_light_maintenance(true);
  if (this->room_settings_.light_maintenance && this->room_settings_.light_maintenance_until == 0) return;
  this->room_settings_.light_maintenance = true;
  this->room_settings_.light_maintenance_until = 0;
  this->save_("room");
}

void Master::clear_light_maintenance_() {
  if (!this->room_settings_.light_maintenance && !this->room_.light_maintenance()) return;
  this->room_settings_.light_maintenance = false;
  this->room_settings_.light_maintenance_until = 0;
  this->room_.set_light_maintenance(false);
  this->save_("room");
}

// Si no se pudo guardar no se reintenta en cada tick: la fecha que ya está en el disco lo termina igual al volver.
void Master::persist_light_level_(const WallTime &wall, uint32_t now_ms) {
  const int ended = this->room_.take_ended_light_override();
  const int64_t until = this->room_.phase_light_override_until();
  if (ended < 1 && until == this->light_level_until_saved_) return;
  this->save_("phases");
  this->light_level_until_saved_ = until;
  if (ended < 1) return;
  JsonDocument ev;
  ev["phase"] = this->room_.phases().active().name;
  ev["pct"] = nullptr;
  ev["before"] = ended;
  this->event_("nivel-temporal", detail::to_json(ev), "horario", wall, now_ms);
}

bool Master::set_light_maintenance_(bool on, int64_t until) {
  const bool previous_on = this->room_settings_.light_maintenance;
  const int64_t previous_until = this->room_settings_.light_maintenance_until;
  if (previous_on != on || previous_until != until) {
    this->room_settings_.light_maintenance = on;
    this->room_settings_.light_maintenance_until = until;
    if (!this->save_("room")) {
      this->room_settings_.light_maintenance = previous_on;
      this->room_settings_.light_maintenance_until = previous_until;
      return false;
    }
  }
  this->room_.set_light_maintenance(on);
  return true;
}

bool Master::light_cut_output_(const std::string &output) const {
  if (output.empty()) return false;
  const std::string &power = this->room_.config().light_power_key;
  if (!power.empty() && output == power) return true;
  const auto &roles = this->room_.config().roles;
  const auto role = roles.find("luz");
  return role != roles.end() && std::find(role->second.begin(), role->second.end(), output) != role->second.end();
}

Master::LightAdvance Master::light_advance_() const {
  LightAdvance advance;
  const std::string &key = this->room_.config().light_power_key;
  if (key.empty()) return advance;
  const bool dimmer = !this->room_.config().dimmable_outputs.empty();
  if (!dimmer) {
    advance.has_seconds = true;
    return advance;
  }
  const auto source = this->room_.config().output_sources.find(key);
  const auto *settings = source == this->room_.config().output_sources.end()
                             ? nullptr
                             : this->gateway_.settings_of(source->second.device);
  if (settings == nullptr) {
    advance.unknown = true;
    return advance;
  }
  const auto escalonar = settings->find("switch/Escalonar lámparas");
  const auto espera = settings->find("number/Espera entre lámparas");
  const bool escalonar_ok = escalonar != settings->end() && std::isfinite(escalonar->second.value);
  if (!escalonar_ok) {
    advance.unknown = true;
    return advance;
  }
  if (escalonar->second.value < 0.5f) {
    advance.has_seconds = true;
    return advance;
  }
  if (espera == settings->end() || !std::isfinite(espera->second.value) || espera->second.value < 0.5f ||
      espera->second.value > 120.0f) {
    advance.unknown = true;
    return advance;
  }
  advance.has_seconds = true;
  advance.seconds = 3.0 * static_cast<double>(espera->second.value);
  return advance;
}

void Master::note_light_power_(const std::string &device_id, const SseEvent &event, uint32_t sse_connection,
                               const WallTime &wall, uint32_t now_ms) {
  const std::string &key = this->room_.config().light_power_key;
  if (key.empty() || event.event != "state") return;
  const auto source = this->room_.config().output_sources.find(key);
  if (source == this->room_.config().output_sources.end() || source->second.device != device_id) return;
  this->room_.note_power_stream(sse_connection, wall, now_ms);
  const EsphomeState state = parse_esphome_state(event.data);
  if (!state.ok) return;
  if (state.domain == "sensor" && (state.name == "Prendido" || state.name == "Uptime")) {
    // Al volver de un hueco llega antes o después que el OFF: el corte puede decidirse con cualquiera de los dos.
    if (!state.has_value || !this->room_.note_power_uptime(state.value)) return;
  } else {
    std::string entity = state.legacy_id;
    if (!state.name.empty())
      entity = state.domain + "/" + (state.device.empty() ? state.name : state.device + "/" + state.name);
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    if (!this->registry_.link_for_key(key, device, link) || entity != link->entity) return;
    if (state.domain != "switch" && state.domain != "light" && state.domain != "fan") return;
    bool on = false;
    if (state.state == "ON" || state.state == "on") on = true;
    else if (state.state == "OFF" || state.state == "off") on = false;
    else if (state.has_value) on = state.value != 0.0f;
    else return;
    if (!this->room_.note_power_report(on, wall)) return;
  }
  this->room_settings_.light_maintenance = true;
  this->save_("room");
  // Desde acá el horario no prende la luz hasta Reanudar: que no se descubra al otro día.
  auto &alerts = this->room_.alerts();
  alerts.raise("luz-mantenimiento",
               alerts.display_name(key) + " se apagó en el equipo: la luz queda en mantenimiento hasta «Reanudar alimentación»",
               now_ms, "", device_id, "Alimentación de la luz reanudada");
}

}  // namespace cp
