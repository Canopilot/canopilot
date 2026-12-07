// Confirmar un equipo y asignarle un rol. La propuesta se arma sobre copias (prepare_device_confirmation), se guarda
// entera en una sola unidad y recién entonces pasa a RAM y encola lo que va al nodo: un guardado fallido no deja el
// rol nuevo en memoria ni manda ajustes.

#include "master.h"
#include "master_internal.h"

#include <algorithm>

namespace cp {

detail::ConfigurationResult Master::confirm_device_(JsonObjectConst request, ApiCtx &c, size_t &rules_to_review,
                                                    size_t &tasks_to_review) {
  const detail::EquipmentConfigurationState state{this->registry_, this->room_settings_, this->rules_,
                                                  this->controllers_, this->virtuals_};
  detail::EquipmentConfirmation next;
  auto result = detail::prepare_device_confirmation(request, state, this->gateway_, next);
  if (result.status != 200) return result;

  // Lo que usaba una salida reasignada se revisa sobre copias y viaja en la misma unidad que el equipo: un corte o un
  // guardado fallido no deja nada a medias. Soltar la cola y el arbitraje de esas salidas espera al guardado.
  OutputReviewPlan review = this->plan_output_review_(*this->registry_.find(next.previous_id),
                                                      next.devices.find(next.id)->links);
  if (review.rules_count != 0) {  // la revisión cambia las reglas vigentes: la propuesta parte de ellas
    const detail::EquipmentConfigurationState reviewed{this->registry_, this->room_settings_, review.rules,
                                                       this->controllers_, this->virtuals_};
    next = {};
    result = detail::prepare_device_confirmation(request, reviewed, this->gateway_, next);
    if (result.status != 200) return result;
  }

  // Con revisión, reglas y tareas van en el mismo guardado que el equipo: en el formato por secciones no cabrían.
  const bool bundle = this->bundle_store_ || next.references_changed || review.rules_count != 0 || review.tasks_count != 0;
  const std::string snapshot = detail::write_backup({next.devices, this->unknown_devices_, this->room_.phases(),
      next.controllers, next.virtuals, next.rules, this->factory_rules_, review.tasks_count != 0 ? review.tasks : this->tasks_,
      this->shortcuts_, next.room, this->settings_});
  if (!this->persist_config_("devices", snapshot, bundle)) {
    if (this->store_newer_)
      return {500, std::string("la config guardada es de una versión más nueva de Canopilot") + master_detail::kNoSePisa};
    return {500, bundle ? "no se pudo guardar config" : "no se pudo guardar devices"};
  }
  rules_to_review = review.rules_count;
  tasks_to_review = review.tasks_count;
  if (review.tasks_count != 0) this->tasks_ = std::move(review.tasks);

  Device &proposed = *next.devices.find(next.id);
  const Device &previous = *this->registry_.find(next.previous_id);
  const bool endpoint_changed = previous.host != proposed.host || previous.port != proposed.port;
  if (endpoint_changed) ++proposed.endpoint_revision;
  for (const auto &old : next.previous_links) {
    if (!endpoint_changed && next.previous_id == next.id &&
        std::any_of(proposed.links.begin(), proposed.links.end(), [&](const EntityLink &link) {
          return link.entity == old.entity && link.key == old.key && link.role == old.role;
        })) continue;
    this->discard_protection_writes_(next.previous_id, old.key);
  }
  // Otro endpoint es otro nodo: lo que se vio del anterior no prueba nada, hay que volver a verlo.
  if (endpoint_changed && proposed.driver == DriverKind::ESPHOME) for (const auto &link : proposed.links) {
    if (!role_is_compressor(link.role) || link.entity.compare(0, 7, "switch/") != 0) continue;
    const std::string prefix = "number/" + link.entity.substr(7) + " ";
    this->gateway_.forget_setting(next.previous_id, prefix + "piso apagado");
    for (const auto &protection : role_protections(link.role))
      this->gateway_.forget_setting(next.previous_id, prefix + protection.suffix);
  }
  // Con el equipo guardado, la reasignación suelta la cola y el arbitraje; el registro todavía tiene los links anteriores.
  this->release_reviewed_outputs_(review.release, c.now_ms);
  this->registry_ = std::move(next.devices);
  this->room_settings_ = std::move(next.room);
  this->rules_ = std::move(next.rules);
  this->controllers_ = std::move(next.controllers);
  this->virtuals_ = std::move(next.virtuals);
  for (const auto &key : next.forget_signals) this->room_.forget_signal(key);
  if (next.previous_id != next.id) {
    this->new_irrigation_limits_.erase(next.previous_id);
    this->room_.alerts().forget_device(next.previous_id);
    this->gateway_.rename_device_id(next.previous_id, next.id);
  }
  this->apply_room_config_();

  const Device &confirmed = *this->registry_.find(next.id);
  if (confirmed.driver == DriverKind::ESPHOME) this->probe_cp_node_(confirmed);
  for (const auto &link : confirmed.links) {
    if (link.entity.compare(0, 7, "switch/") == 0) {
      const bool changed = std::none_of(next.previous_links.begin(), next.previous_links.end(), [&](const EntityLink &old) {
        return old.entity == link.entity && old.role == link.role;
      });
      const bool protection_changed = std::any_of(next.previous_links.begin(), next.previous_links.end(), [&](const EntityLink &old) {
        return old.entity == link.entity && old.role == link.role && old.protection != link.protection;
      });
      this->sync_confirmed_protection_(confirmed, link, changed, protection_changed);
    }
    // Sacar o volver a poner la protección de un compresor queda en el log.
    const auto antes = std::find_if(next.previous_links.begin(), next.previous_links.end(),
                                    [&](const EntityLink &old) { return old.entity == link.entity; });
    const bool estaba = antes == next.previous_links.end() || antes->protection;
    if (role_is_compressor(link.role) && estaba != link.protection)
      this->event_(link.key, link.protection ? "protección del compresor activada" : "protección del compresor desactivada",
                   "equipos", c.wall, c.now_ms);
  }
  this->refresh_protection_blocks_();
  return {};
}

bool Master::move_endpoint_(const std::string &id, DriverKind driver, const std::string &host, uint16_t port) {
  Device *device = this->registry_.find(id);
  if (device == nullptr || device->probe || this->registry_.by_host(driver, host, port) != nullptr) return false;
  const Device before = *device;
  device->host = host;
  device->port = port;
  if (driver != device->driver) {  // sólo un nuevo sin enlaces (devices/probe): lo visto con el otro protocolo no vale
    device->driver = driver;
    device->cp_node = false;
    device->seen_entities.clear(); device->entity_units.clear(); device->entity_values.clear();
    device->inventory_known = device->inventory_previous_known = device->inventory_collecting = false;
    device->inventory_previous_entities.clear();
  }
  // Otro endpoint: lo que llegue del anterior se descarta y los hosts reabren el stream (catálogo nuevo).
  ++device->endpoint_revision;
  device->contact_failed = false;
  if (!this->save_("devices")) {
    *this->registry_.find(id) = before;
    return false;
  }
  // Lo que se vio o se pidió en la dirección anterior no prueba nada en la nueva, como al confirmar con otro host.
  for (const auto &link : before.links) {
    this->discard_protection_writes_(id, link.key);
    if (before.driver != DriverKind::ESPHOME || !role_is_compressor(link.role) || link.entity.compare(0, 7, "switch/") != 0)
      continue;
    const std::string prefix = "number/" + link.entity.substr(7) + " ";
    this->gateway_.forget_setting(id, prefix + "piso apagado");
    for (const auto &protection : role_protections(link.role)) this->gateway_.forget_setting(id, prefix + protection.suffix);
  }
  this->gateway_.forget_polls(id);
  const Device &moved = *this->registry_.find(id);
  if (moved.driver == DriverKind::ESPHOME) this->probe_cp_node_(moved);
  this->refresh_protection_blocks_();
  return true;
}

}  // namespace cp
