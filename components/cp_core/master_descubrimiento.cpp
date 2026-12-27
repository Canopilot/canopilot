// Descubrimiento y sondeo de equipos: mDNS, nombres repetidos y eventos de ESPHome.

#include "master.h"
#include "hora_nodo.h"
#include "master_internal.h"
#include "proto_esphome.h"
#include "signal_table.h"

namespace cp {

void Master::on_discovered(DriverKind driver, const std::string &host, const std::string &name, bool cp_node,
                           uint32_t now_ms, uint16_t port) {
  if (const Device *holder = this->registry_.name_clash(driver, host, name, now_ms)) {
    // Una vez por host y nombre: mientras el aviso esté activo no sale de nuevo.
    const std::string key = "nombre-repetido:" + host + ":" + name;
    if (this->room_.alerts().active().count(key) == 0)
      this->room_.alerts().raise(key, "Nombre repetido: " + name + " en " + host + ", ya está en " + holder->host, now_ms,
                                 "dispositivos\n" + holder->id);
    return;
  }
  if (!this->registry_.discovered(driver, host, name, cp_node, now_ms, port) || driver != DriverKind::ESPHOME)
    return;
  if (const Device *d = this->registry_.by_host(driver, host, port == 0 ? 80 : port))
    this->probe_cp_node_(*d);
}

void Master::on_mdns(MdnsService service, const std::string &host, const std::string &name, uint16_t port,
                     bool esphome_txt, uint32_t now_ms) {
  if (host.empty())
    return;
  if (service == MdnsService::SHELLY) {
    this->on_discovered(DriverKind::SHELLY, host, name, false, now_ms, port);
    return;
  }
  if (service == MdnsService::ESPHOMELIB) {
    const auto http = this->http_ports_.find(host);
    this->on_discovered(DriverKind::ESPHOME, host, name, false, now_ms, http != this->http_ports_.end() ? http->second : 80);
    return;
  }
  if (port == 0)
    port = 80;
  this->http_ports_[host] = port;
  if (esphome_txt) {
    this->on_discovered(DriverKind::ESPHOME, host, name, false, now_ms, port);
    return;
  }
  // _http sin TXT de ESPHome: lo anuncia cualquiera. Sólo corrige el puerto de un ESPHome ya visto en ese host.
  for (const auto &d : this->registry_.devices()) {
    if (d.driver != DriverKind::ESPHOME || d.host != host || d.port == port || d.name.empty())
      continue;
    const std::string device_name = d.name;
    this->registry_.discovered(DriverKind::ESPHOME, host, device_name, false, now_ms, port);
    for (const auto &moved : this->registry_.devices()) {
      if (moved.driver == DriverKind::ESPHOME && moved.name == device_name)
        this->probe_cp_node_(moved);  // en el puerto viejo el sondeo no pudo contestar
    }
    break;
  }
}

void Master::probe_cp_node_(const Device &device) {
  // GET /cp/node: si contesta con "mode", el ESPHome lleva cp_node y recibe latido.
  HttpRequest probe;
  probe.device = device.id;
  probe.host = device.host;
  probe.port = device.port;
  probe.user = device.user;
  probe.password = device.password;
  probe.path = "/cp/node";
  probe.purpose = HttpRequest::Purpose::PROBE;
  this->outbox_.push_back(probe);
}

void Master::on_mdns_report(MdnsReport report, uint32_t now_ms) {
  if (report == MdnsReport::OFF) {
    this->mdns_state_ = 1;
  } else if (report == MdnsReport::SEARCHING) {
    if (this->mdns_state_ != 3) this->mdns_state_ = 2;
  } else {
    this->mdns_state_ = 3;
    this->mdns_pass_ms_ = now_ms;
  }
}

namespace {

// Nombre por tipo de un alta sin nombre escrito: «potencia» + el primer número libre (id y rótulo sin repetir).
// El tipo es el proyecto que dice /cp/node o, en un firmware que no lo dice, lo que ya sabe el catálogo: un Clima
// por sus señales. Sin tipo, vacío: queda el nombre del alta («equipo1»).
struct TipoAlta { const char *base; const char *rotulo; };
constexpr TipoAlta kTiposAlta[] = {{"potencia", "Potencia"}, {"riego", "Riego"}, {"clima", "Clima"}, {"aire", "Aire"}};

// El firmware de fábrica del Riego se anuncia con la MAC al final (cp-riego-a1b2c3); la receta propia, con el nombre fijo
// cp-riego, y lo conserva.
bool riego_de_fabrica(const Device &d) { return d.cp_node && d.name.compare(0, 9, "cp-riego-") == 0; }

std::pair<std::string, std::string> nombre_por_tipo(const Device &d, const DeviceRegistry &registry) {
  std::string base = d.probe_project.rfind("canopilot.", 0) == 0 ? d.probe_project.substr(10) : "";
  if (base.empty() && riego_de_fabrica(d)) base = "riego";
  if (base.empty() && d.cp_node) {
    bool clima = d.kind == "clima";
    for (const auto &e : d.seen_entities) {
      const auto u = d.entity_units.find(e);  // sin unidad observada vale la del catálogo
      clima = clima || !climate_discovery_key(e, u == d.entity_units.end() ? "" : u->second).empty();
    }
    if (clima) base = "clima";
  }
  for (const auto &tipo : kTiposAlta) {
    if (base != tipo.base) continue;
    for (int n = 1; n < 1000; n++) {
      const std::string id = base + std::to_string(n), rotulo = std::string(tipo.rotulo) + " " + std::to_string(n);
      bool libre = true;
      for (const auto &otro : registry.devices())
        libre = libre && (&otro == &d || (otro.id != id && otro.label != rotulo));
      if (libre) return {id, rotulo};
    }
  }
  return {};
}

}  // namespace

void Master::review_probes_(uint32_t now_ms) {
  std::vector<std::string> done;
  for (const auto &d : this->registry_.devices()) {
    if (!d.probe) continue;
    const bool vencida = static_cast<int32_t>(now_ms - d.probe_deadline_ms) >= 0;
    // Sin nombre escrito, un ESPHome espera a saber su tipo: la respuesta de /cp/node y, si no dice su proyecto, una señal.
    // Con replace, espera la respuesta de /cp/node: el proyecto que dice es lo que distingue la misma unidad de otro tipo.
    const bool espera_tipo = d.driver == DriverKind::ESPHOME && (d.probe_auto_name || !d.probe_replace.empty());
    const bool tipo_listo = !espera_tipo ||
        (d.probe_node_done && (!d.probe_replace.empty() || !d.probe_project.empty() || d.inventory_has_state));
    if (d.seen_once ? (tipo_listo || vencida) : (d.probe_status != 0 || vencida))
      done.push_back(d.id);
  }
  for (const auto &id : done) {
    Device *d = this->registry_.find(id);
    ProbeResult result{d->id, to_string(d->driver), d->host, d->port, "no_response", {}, now_ms};
    if (!d->probe_replace.empty()) {
      // «Corregir dirección»: la sonda nunca pasa a equipo. Si contestó, el mismo equipo se muda de una vez, con su ID y sus
      // enlaces; un nodo que dice ser de otro tipo no es esa unidad y no se muda.
      const Device *target = this->registry_.find(d->probe_replace);
      result.replace = d->probe_replace;
      const std::string known = target == nullptr ? "" : !target->fw_known_project.empty() ? target->fw_known_project : target->fw_project;
      const std::string host = d->host, project = d->probe_project;
      const uint16_t port = d->port;
      const DriverKind driver = d->driver;
      const bool contesto = d->seen_once, existe = target != nullptr;
      if (!contesto && d->probe_status > 0) result.state = "other";
      this->gateway_.forget_polls(id);
      this->registry_.remove(id);
      if (contesto) {
        if (!existe) result.state = "error";
        else if (!project.empty() && !known.empty() && project != known) result.state = "different";
        else if (!this->move_endpoint_(result.replace, driver, host, port)) result.state = "error";
        else {
          result.state = "ok";
          result.id = result.replace;
          this->set_review_("move", result.replace, this->last_wall_);
        }
      }
      this->probe_results_.push_back(std::move(result));
      continue;
    }
    if (d->seen_once) {
      result.state = "ok";
      const auto nombre = d->probe_auto_name ? nombre_por_tipo(*d, this->registry_) : std::pair<std::string, std::string>{};
      if (!nombre.first.empty()) this->gateway_.forget_polls(id);
      this->registry_.promote_probe(id, nombre.first, nombre.second);
      if (!nombre.first.empty() && this->registry_.find(nombre.first) != nullptr) result.id = nombre.first;
      this->save_("devices");
    } else {
      if (d->probe_status > 0) result.state = "other";
      this->gateway_.forget_polls(id);
      this->registry_.remove(id);  // sin dar de baja su nombre: nunca fue un equipo del registro
    }
    this->probe_results_.push_back(std::move(result));
  }
  auto &results = this->probe_results_;
  results.erase(std::remove_if(results.begin(), results.end(), [&](const ProbeResult &r) {
    return ms_since(r.at_ms, now_ms) > kProbeResultKeepMs;
  }), results.end());
  if (results.size() > 8) results.erase(results.begin(), results.end() - 8);
}

// Un Clima se anuncia con la MAC al final (cp-clima-a1b2c3) porque puede haber varios por sala: apenas se sabe que es un
// Clima, toma el nombre de su tipo, «Clima 1» con id clima1, como el alta por IP. El Riego de fábrica (cp-riego-a1b2c3)
// hace lo mismo: «Riego 1» con id riego1. Potencia y Aire se anuncian con un nombre fijo, el que nombran las reglas de
// fábrica (cp-potencia), y lo conservan; también la receta propia del Riego (cp-riego).
void Master::name_discovered_() {
  bool renombrado = false;
  for (size_t i = 0; i < this->registry_.devices().size(); i++) {
    const Device &d = this->registry_.devices()[i];
    if (d.probe || d.status != DeviceStatus::NEW || (d.kind != "clima" && !riego_de_fabrica(d)) ||
        !d.label.empty() || d.id != d.name)
      continue;
    const auto nombre = nombre_por_tipo(d, this->registry_);
    const std::string anunciado = d.id;
    if (nombre.first.empty() || !this->registry_.name_new(anunciado, nombre.first, nombre.second))
      continue;
    this->gateway_.forget_polls(anunciado);
    renombrado = true;
  }
  if (renombrado) this->save_("devices");
}

void Master::write_discovery_(JsonObject root, uint32_t now_ms) const {
  static const char *const kMdns[] = {"unknown", "off", "searching", "done"};
  JsonObject mdns = root["mdns"].to<JsonObject>();
  mdns["state"] = kMdns[this->mdns_state_ < 4 ? this->mdns_state_ : 0];
  if (this->mdns_state_ == 3) mdns["age_s"] = ms_since(this->mdns_pass_ms_, now_ms) / 1000U;
  JsonArray probes = root["probes"].to<JsonArray>();
  for (const auto &d : this->registry_.devices()) {
    if (!d.probe) continue;
    JsonObject o = probes.add<JsonObject>();
    o["id"] = d.id; o["driver"] = to_string(d.driver); o["host"] = d.host; o["port"] = d.port; o["state"] = "probing";
    if (!d.probe_replace.empty()) o["replace"] = d.probe_replace;
  }
  for (const auto &r : this->probe_results_) {
    JsonObject o = probes.add<JsonObject>();
    o["id"] = r.id; o["driver"] = r.driver; o["host"] = r.host; o["port"] = r.port; o["state"] = r.state;
    if (!r.replace.empty()) o["replace"] = r.replace;
    o["age_s"] = ms_since(r.at_ms, now_ms) / 1000U;
  }
}

const char *Master::device_contact_(const Device &d, uint32_t now_ms) const {
  if (d.contact_failed || this->room_.alerts().device_silent(d.id, now_ms))
    return "silent";
  const bool stale = d.seen_once && ms_since(d.last_seen_ms, now_ms) > this->settings_.signal_max_age_s * 1000U;
  if (d.driver == DriverKind::ZIGBEE2MQTT) {
    if (!this->zigbee_.connected() || d.zigbee_offline) return d.seen_once ? "silent" : "pending";
    if (!d.zigbee_availability_known && stale) return "silent";
  } else if (stale) {
    // La misma vigencia que una lectura de clima (signal_max_age_s): un equipo de sólo salidas no espera al aviso.
    return "silent";
  }
  return d.seen_once ? "responding" : "pending";
}

void Master::review_inventory_(Device &device, const WallTime &wall, uint32_t now_ms) {
  if (device.status != DeviceStatus::CONFIRMED) return;
  std::vector<EntityLink> present;
  for (const auto &link : device.links) {
    if (link_reported(device, link)) {
      present.push_back(link);
      continue;
    }
    bool climate = false;
    if (this->gateway_.output_link(device, link, climate)) continue;
    this->room_.forget_signal(link.key);
    std::string point; Variable variable = Variable::TEMP;
    if (split_signal_key(link.key, point, variable)) this->room_.forget_signal(point + "/vpd");
  }
  if (present.size() == device.links.size()) return;
  const std::string path, query;
  std::string error, save_error;
  ApiCtx context{false, false, path, query, wall, now_ms, {}, error, save_error};
  size_t reviewed_rules = 0, reviewed_tasks = 0;
  this->review_output_changes_(device, present, context, reviewed_rules, reviewed_tasks);
}

void Master::on_esphome_event(const std::string &device_id, const SseEvent &event, const WallTime &wall_in,
                              uint32_t now_ms, uint32_t sse_connection, std::optional<uint32_t> endpoint_revision) {
  const Device *before = this->registry_.find(device_id);
  if (endpoint_revision && (before == nullptr || before->endpoint_revision != *endpoint_revision)) return;
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  this->last_wall_ = wall; this->last_now_ms_ = now_ms;
  const size_t links = before == nullptr ? 0 : before->links.size();
  const std::string kind_before = before == nullptr ? std::string() : before->kind;
  if (before != nullptr && sse_connection != 0 && before->inventory_connection != sse_connection) {
    // Una muestra del equipo anterior no puede gobernar mientras vuelve el inventario en la misma IP.
    for (const auto &link : before->links) {
      bool climate = false;
      if (this->gateway_.output_link(*before, link, climate)) continue;
      this->room_.forget_signal(link.key);
      std::string point; Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable)) this->room_.forget_signal(point + "/vpd");
    }
  }
  const bool inventory_restart = before != nullptr && sse_connection != 0 && before->inventory_connection != sse_connection;
  this->gateway_.begin_inventory(device_id, sse_connection, now_ms);
  if (inventory_restart) {
    if (before->inventory_previous_known) {
      for (const auto &link : before->links) {
        bool climate = false;
        if (this->gateway_.output_link(*before, link, climate)) this->room_.block_output(link.key);
      }
    }
    if (before->status == DeviceStatus::CONFIRMED && before->cp_node) {
      this->gateway_.heartbeat(*before, now_ms, this->outbox_);
      this->outbox_.back().body = con_calefactores(this->heartbeat_body_(wall, now_ms), *before);
    }
  }
  this->gateway_.on_esphome_event(device_id, event, this->room_, wall, now_ms);
  this->persist_irrigation_active_(now_ms);
  if (Device *device = this->registry_.find(device_id)) {
    if (event.event == "state" && (event.data.find("Zona max abierta") != std::string::npos ||
                                  event.data.find("Zona min abierta") != std::string::npos)) {
      this->apply_new_irrigation_limit_(*device);
      this->review_irrigation_limit_(*device, false);
    }
    // El primer ping puede preceder al volcado. El siguiente llega una vez que el stream recorrió sus entidades.
    if (event.event == "ping" && device->inventory_collecting && device->inventory_has_state &&
        ms_since(device->inventory_started_ms, now_ms) >= 2000U) {
      device->inventory_collecting = false;
      device->inventory_known = !device->inventory_truncated;
      if (device->inventory_known) this->review_inventory_(*device, wall, now_ms);
      this->apply_new_irrigation_limit_(*device);
      this->review_irrigation_limit_(*device, true);
      this->apply_room_config_();
    }
  }
  this->note_light_power_(device_id, event, sse_connection, wall, now_ms);
  const Device *after = this->registry_.find(device_id);
  // La familia de un Clima por IP se asigna al ver el catálogo, antes de que haya enlaces.
  if (after != nullptr && (after->links.size() != links || after->kind != kind_before)) this->save_("devices");
  // También al primer volcado/reconectar: confirmar con el nodo ausente no pierde la asignación.
  if (after != nullptr && event.event == "state" && event.data.find("number") != std::string::npos)
    this->on_protection_report_(*after, parse_esphome_state(event.data));
  // El puerto de la válvula: confirmarlo (o perderlo) cambia si la salida con el rol puede abrir.
  if (after != nullptr && event.event == "state" && event.data.find(kCo2PortSelectName) != std::string::npos)
    this->refresh_protection_blocks_();
  if (after != nullptr && event.event == "state" &&
      (event.data.find(kCo2PortSelectName) != std::string::npos || event.data.find(" NC\"") != std::string::npos))
    this->review_valve_contact_();
}

}  // namespace cp
