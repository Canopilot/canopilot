// Operaciones de enlaces, rótulos y virtuales. Sin HTTP, Store ni acceso a Master.
#include "master_internal.h"
#include "renames.h"

namespace cp {
using namespace detail;
namespace {
// Sólo la clave estable exacta /temp + /rh forma una pareja; nunca se deduce por orden o nombre entity.
struct ConfirmedTempRhGroup {
  std::string device;
  std::vector<std::string> points;
};

bool rol_presente(const std::vector<EntityLink> &links, const std::string &role) {
  return std::any_of(links.begin(), links.end(), [&](const EntityLink &l) { return l.role == role; });
}

bool rol_en_otros_confirmados(const DeviceRegistry &registry, const std::string &device_id, const std::string &role) {
  for (const auto &d : registry.devices()) {
    if (d.id == device_id || d.status != DeviceStatus::CONFIRMED) continue;
    if (rol_presente(d.links, role)) return true;
  }
  return false;
}

// Lo que este rol pasa de no operativo a operativo. Los links viejos de este equipo cuentan como «antes»;
// el payload los reemplaza, así que «después» mira los links nuevos y los de los otros equipos confirmados.
std::vector<std::string> transiciones_operativas(const std::string &device_id, const EntityLink &link,
                                                const std::vector<EntityLink> &viejos,
                                                const std::vector<EntityLink> &nuevos, const DeviceRegistry &registry,
                                                const std::vector<ZoneProgram> &programs,
                                                const std::vector<ControllerConfig> &controllers) {
  std::vector<std::string> efectos;
  const auto antes = [&](const std::string &role) {
    return rol_presente(viejos, role) || rol_en_otros_confirmados(registry, device_id, role);
  };
  const auto despues = [&](const std::string &role) {
    return rol_presente(nuevos, role) || rol_en_otros_confirmados(registry, device_id, role);
  };
  if (link.role.size() == 5 && link.role.compare(0, 4, "zona") == 0 && link.role[4] >= '1' && link.role[4] <= '8') {
    const int zone = link.role[4] - '0';
    if (zone >= 1 && static_cast<size_t>(zone) <= programs.size() && programs[static_cast<size_t>(zone - 1)].enabled &&
        !antes(link.role) && despues(link.role))
      efectos.push_back("el programa de la zona " + std::to_string(zone));
  }
  for (const auto &c : controllers) {
    if (!c.enabled) continue;
    bool cubre = false, ya = false, queda = false;
    for (const auto &o : c.outputs) {
      if (o.role == "aire") continue;  // un aire guardado en un ambiente no lo vuelve operativo: lo maneja la página Aire
      if (o.role == link.role) cubre = true;
      if (antes(o.role)) ya = true;
      if (despues(o.role)) queda = true;
    }
    if (cubre && !ya && queda) efectos.push_back("el ambiente «" + (c.name.empty() ? c.id : c.name) + "»");
  }
  return efectos;
}

std::vector<ConfirmedTempRhGroup> confirmed_temp_rh_groups(const DeviceRegistry &registry, const std::string &room) {
  struct Pair { bool temp{false}; bool rh{false}; };
  std::map<std::pair<std::string, std::string>, Pair> pairs;
  std::map<std::string, std::set<std::string>> prefix_owners;
  for (const auto &device : registry.devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.room != room) continue;
    for (const auto &link : device.links) {
      if (!link.role.empty()) continue;
      const size_t slash = link.key.rfind('/');
      if (slash == std::string::npos || slash == 0) continue;
      const std::string variable = link.key.substr(slash + 1);
      if (variable != "temp" && variable != "rh") continue;
      const std::string point = link.key.substr(0, slash);
      Pair &pair = pairs[{device.id, point}];
      if (variable == "temp") pair.temp = true;
      else pair.rh = true;
      prefix_owners[point].insert(device.id);
    }
  }

  std::map<std::string, std::vector<std::string>> points_by_device;
  // Si un prefijo aparece en varios equipos, no hay dueño inequívoco: se descartan sus grupos completos.
  std::set<std::string> ambiguous_devices;
  for (const auto &owner : prefix_owners) {
    if (owner.second.size() > 1)
      ambiguous_devices.insert(owner.second.begin(), owner.second.end());
  }
  for (const auto &entry : pairs) {
    if (entry.second.temp && entry.second.rh && prefix_owners[entry.first.second].size() == 1)
      points_by_device[entry.first.first].push_back(entry.first.second);
  }

  std::vector<ConfirmedTempRhGroup> groups;
  for (auto &entry : points_by_device) {
    if (ambiguous_devices.count(entry.first) != 0 || entry.second.size() != 2) continue;
    std::sort(entry.second.begin(), entry.second.end());
    groups.push_back({entry.first, std::move(entry.second)});
  }
  return groups;
}


std::string virtual_clash(const DeviceRegistry &devices, const VirtualSensor &v) {
  for (const auto &d : devices.devices()) {
    if (v.id == d.id || v.id.compare(0, d.id.size() + 1, d.id + "/") == 0)
      return "el virtual " + v.id + " choca con el equipo " + d.id + ": elegir otro id";
    for (const auto &l : d.links) {
      if (l.key.compare(0, v.id.size() + 1, v.id + "/") == 0)
        return "el virtual " + v.id + " choca con la clave " + l.key + " del equipo " + d.id + ": elegir otro id";
    }
  }
  return "";
}

std::string device_clash(const std::vector<VirtualSensor> &virtuals, const std::string &device_id,
                         const std::vector<EntityLink> &links) {
  for (const auto &v : virtuals) {
    if (v.id == device_id || v.id.compare(0, device_id.size() + 1, device_id + "/") == 0)
      return "el nombre " + device_id + " choca con el sensor virtual " + v.id + ": elegir otro nombre";
    for (const auto &l : links) {
      if (l.key.compare(0, v.id.size() + 1, v.id + "/") == 0)
        return "la clave " + l.key + " choca con el sensor virtual " + v.id + ": ese nombre es del virtual";
    }
  }
  return "";
}

std::string minusculas(std::string s) {
  for (char &c : s) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
  return s;
}

std::string familia_publicada(const Device &d) {
  if (d.fw_project == "canopilot.potencia") return "potencia";
  if (d.fw_project == "canopilot.riego") return "riego";
  if (d.status != DeviceStatus::CONFIRMED) return "";
  const std::string kind = minusculas(d.kind);
  return kind == "potencia" || kind == "riego" ? kind : "";
}

// Encaje del rol en la entidad y la familia. Vacío si entra. Los textos son los que devuelve confirmar.
// exigir_ajuste_co2: confirmar pide «CO2 tope por hora»; el listado no. La web deshabilita co2_valvula, no co2.
std::string role_place_error(const Device &device, const EntityLink &link, const std::string &familia, bool ajuste_co2,
                             bool exigir_ajuste_co2, const DeviceGateway &gateway) {
  bool clima = false;
  const bool salida = gateway.output_link(device, link, clima);
  if ((link.role == "co2" || link.role == "co2_valvula") && link.entity != "switch/Valvula CO2") {
    bool tope_pulso = false;
    const bool salida_comun = link.role == "co2_valvula" && familia == "potencia" &&
                              link.entity.compare(0, 14, "switch/Salida ") == 0;
    if (salida_comun) {
      const std::string nombre = link.entity.substr(7) + " max prendido";
      // Con el select «Puerto de la válvula CO2» que ofrece este canal, la válvula se maneja por switch/Valvula CO2
      // (su tope de pulso y por hora, en el firmware) y la salida común nunca la abre (DeviceGateway::build_command).
      const std::string canal = "CH" + link.entity.substr(14);
      if (const auto *ajustes = gateway.settings_of(device.id))
        for (const auto &par : *ajustes) {
          if (par.second.name == nombre && std::isfinite(par.second.value) && par.second.value >= 1.0f &&
              par.second.value <= 60.0f)
            tope_pulso = true;
          if (par.second.is_select && par.second.name == kCo2PortSelectName &&
              std::find(par.second.options.begin(), par.second.options.end(), canal) != par.second.options.end())
            tope_pulso = true;
        }
    }
    if (!salida_comun || !tope_pulso || !link.apagar_sin_dueno)
      return "el rol " + link.role + " va en switch/Valvula CO2, o en una switch/Salida N del " +
             "Potencia con «Salida N max prendido» entre 1 y 60 s y apagado sin dueño: " + link.entity + " no";
  }
  if (link.role == "aire" && !aire_output(device, link.entity))
    return "el rol aire va sólo en un equipo Aire por IR (switch/Aire o climate/): " + link.entity + " no";
  const bool zona = link.role.size() == 5 && link.role.compare(0, 4, "zona") == 0 && link.role[4] >= '1' && link.role[4] <= '8';
  if (salida && familia == "potencia" && (link.role == "bomba" || zona))
    return "Salida " + link.entity + ": ese rol no corresponde a un equipo de potencia";
  if (salida && familia == "riego") {
    static constexpr const char *salidas_riego_no[] = {"luz", "deshumidificador", "humidificador", "aire", "calefactor",
                                                       "extractor", "ventilador", "co2", "co2_valvula"};
    if (std::find(std::begin(salidas_riego_no), std::end(salidas_riego_no), link.role) != std::end(salidas_riego_no))
      return "Salida " + link.entity + ": ese rol no corresponde a un equipo de riego";
  }
  if (link.entity == "switch/Valvula CO2") {
    if (link.role.empty()) {
      if (!link.apagar_sin_dueno)
        return "la válvula de CO2 sin rol tiene que apagarse si no tiene dueño";
    } else if (link.role == "co2_valvula" || link.role == "co2") {
      if (exigir_ajuste_co2 && !ajuste_co2)
        return "para el rol " + link.role + " el equipo tiene que publicar el ajuste CO2 tope por hora";
    } else {
      return "switch/Valvula CO2 sólo admite el rol de válvula de CO2 o ninguno";
    }
    return "";
  }
  if (familia != "potencia") return "";
  if (link.entity == "switch/Lámparas") {
    if (!link.role.empty()) return "switch/Lámparas es alimentación: no lleva rol";
  } else if (link.entity == "switch/Luces" || link.entity.compare(0, 6, "light/") == 0) {
    if (!link.role.empty() && link.role != "luz" && link.role != "otro")
      return link.entity + " sólo admite los roles luz, Otro o ninguno";
  }
  return "";
}

std::string clave_de_senal(const Device &device, const std::string &entity) {
  for (const auto &link : device.links)
    if (link.entity == entity && !link.key.empty()) return link.key;
  std::string unit;
  const auto observed = device.entity_units.find(entity);
  if (observed != device.entity_units.end()) unit = observed->second;
  return climate_discovery_key(entity, unit, nullptr);
}

}  // namespace

std::map<std::string, std::vector<std::string>> detail::admitted_roles(const Device &device, const std::string &entity,
                                                                        const DeviceGateway &gateway) {
  std::map<std::string, std::vector<std::string>> out;
  EntityLink probe;
  probe.entity = entity;
  bool clima = false;
  const bool salida = gateway.output_link(device, probe, clima);
  std::vector<std::string> familias;
  if (salida) {
    const std::string fija = familia_publicada(device);
    if (!fija.empty()) familias.push_back(fija);
    else {
      familias.push_back("potencia");
      familias.push_back("riego");
    }
  } else {
    familias.push_back("");
  }
  const std::string key = clave_de_senal(device, entity);
  size_t count = 0;
  const char *const *catalogo = salida ? output_role_names(count) : sensor_role_names(count);
  for (const auto &familia : familias) {
    std::vector<std::string> roles;
    for (size_t i = 0; i < count; ++i) {
      EntityLink link;
      link.entity = entity;
      link.role = catalogo[i];
      link.key = key.empty() ? "x" : key;
      link.apagar_sin_dueno = true;
      if (!role_place_error(device, link, familia, false, false, gateway).empty()) continue;
      if (!salida && link.role == "luz_sensor") {
        EntityLink con_clave = link;
        con_clave.key = "x/lux";
        if (sensor_role_allowed(device, con_clave, gateway)) {
          con_clave.key = "x/temp";
          if (!sensor_role_allowed(device, con_clave, gateway)) out["/lux"].push_back(link.role);
        }
      }
      if (!sensor_role_allowed(device, link, gateway)) continue;
      // El selector de la válvula, en 3782cd8, sólo ofrecía co2_valvula. Confirmar co2 sigue en role_place_error.
      if (entity == kCo2ValveEntity && link.role == "co2") continue;
      roles.emplace_back(catalogo[i]);
    }
    out.emplace(familia, std::move(roles));
  }
  return out;
}

std::string detail::valve_contact_error(const std::string &channel, bool known) {
  if (!known)
    return channel + ": el nodo todavía no dijo si está en NA o en NC, y la válvula de CO₂ va en NA. Probar en unos segundos";
  return channel + " está en NC: la válvula de CO₂ va en NA. Pasarlo a NA antes de poner la válvula ahí";
}

bool detail::co2_sensor_linked(const DeviceRegistry &devices, const DeviceGateway &gateway,
                               const std::string &device_id, const std::vector<EntityLink> &links) {
  const auto sensor = [&gateway](const Device &d, const EntityLink &l) {
    bool climate = false;
    return l.key.size() > 4 && l.key.compare(l.key.size() - 4, 4, "/co2") == 0 &&
           !gateway.output_link(d, l, climate);
  };
  for (const auto &d : devices.devices()) {
    if (d.id == device_id) {
      if (std::any_of(links.begin(), links.end(), [&](const EntityLink &l) { return sensor(d, l); })) return true;
      continue;
    }
    if (d.status != DeviceStatus::CONFIRMED) continue;
    if (std::any_of(d.links.begin(), d.links.end(), [&](const EntityLink &l) { return sensor(d, l); })) return true;
  }
  return false;
}

static bool valid_label(JsonVariantConst v) {
  return v.isUnbound() || (v.is<const char *>() && v.as<std::string>().size() <= kMaxLabelLength);
}

ConfigurationResult detail::add_device(JsonObjectConst req, DeviceRegistry &devices, EquipmentConfigurationEffects &effects,
                                       bool probe) {
  DriverKind driver = DriverKind::TASMOTA;
  if (req["driver"] == "zigbee2mqtt")
    return ConfigurationResult{400, "Zigbee se descubre por bridge/devices del broker configurado"};
  std::string host = req["host"].is<const char *>() ? req["host"].as<const char *>() : "";
  const bool port_present = !req["port"].isUnbound();
  if (port_present && (!req["port"].is<uint16_t>() || req["port"].as<uint16_t>() == 0))
    return ConfigurationResult{400, "puerto explícito inválido"};
  uint16_t port = port_present ? req["port"].as<uint16_t>() : 80;
  if (host.empty()) return ConfigurationResult{400, "Falta la IP del equipo"};
  if (!driver_from_string(req["driver"].is<const char *>() ? req["driver"].as<const char *>() : "", driver))
    return ConfigurationResult{400, "No se reconoce el tipo de equipo: elegir Tasmota, Shelly o ESPHome"};
  // «ip:puerto» en el campo de la IP se parte acá: el host nunca lleva «:» (IPv6 tampoco se guarda).
  const size_t colon = host.find(':');
  if (colon != std::string::npos) {
    const std::string tail = host.substr(colon + 1);
    const bool digits = !tail.empty() && tail.size() <= 5 && tail.find_first_not_of("0123456789") == std::string::npos;
    const unsigned long typed = digits ? std::stoul(tail) : 0;
    if (colon == 0 || tail.find(':') != std::string::npos || !digits || typed == 0 || typed > 65535)
      return ConfigurationResult{400, "La IP no es válida: escribirla como 192.168.1.50 y el puerto en su campo"};
    if (port_present && port != typed)
      return ConfigurationResult{400, "La IP trae el puerto " + tail + " y el campo Puerto dice " + std::to_string(port)};
    port = static_cast<uint16_t>(typed);
    host.resize(colon);
  }
  const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
  // Un nombre que ya anunció otro host se rechaza: si no, el alta lo repetiría con sufijo.
  if (!id.empty() && !host.empty()) {
    for (const auto &d : devices.devices()) {
      if (d.name == id && d.host != host)
        return ConfigurationResult{400, "Nombre repetido: " + id + " en " + host + ", ya está en " + d.host};
    }
  }
  if (const Device *there = devices.by_host(driver, host, port)) {
    if (probe && there->probe) return {};  // doble clic u otro navegador: la misma sonda sigue en curso
    return ConfigurationResult{400, "Ya hay un equipo en " + host + ":" + std::to_string(port) + " (" + (there->name.empty() ? there->id : there->name) + ")"};
  }
  if (!valid_label(req["label"])) return ConfigurationResult{400, "el nombre visible tiene que ser texto de hasta 128 bytes"};
  const std::string label = req["label"].isUnbound() ? "" : req["label"].as<std::string>();
  if (!devices.add_manual(driver, host, id, port, label, probe))
    return ConfigurationResult{400, "No se pudo agregar: el registro está lleno o la IP no es válida"};
  // Un ESPHome agregado por IP también puede llevar cp_node: se pregunta igual que al descubrirlo.
  const Device *added = devices.by_host(driver, host, port);
  if (added != nullptr && driver == DriverKind::ESPHOME)
    effects.probe_device(*added);
  return {};
}

ConfigurationResult detail::prepare_device_confirmation(JsonObjectConst req, const EquipmentConfigurationState &state,
                                                        const DeviceGateway &gateway, EquipmentConfirmation &next) {
  const std::string id = req["id"].is<const char *>() ? req["id"].as<const char *>() : "";
  // links tiene que venir como lista (vacía sí vale): si no, el registro la tomaría como vacía y borraría el cableado.
  if (!req["links"].is<JsonArrayConst>()) return ConfigurationResult{400, "links tiene que ser una lista, aunque sea vacía"};
  // Una sala vacía deja el equipo fuera de la sala. Sin room, el registro usa el del master.
  if (req["room"].is<const char *>() && std::string(req["room"].as<const char *>()).empty())
    return ConfigurationResult{400, "la sala no puede estar vacía"};
  // Un room que no es el del master no existe: 404, como una salida o un equipo inexistente.
  if (req["room"].is<const char *>() && std::string(req["room"].as<const char *>()) != state.room.id)
    return ConfigurationResult{404, "no existe esa sala"};
  if (!valid_label(req["label"])) return ConfigurationResult{400, "el nombre visible tiene que ser texto de hasta 128 bytes"};
  const auto *zigbee_device = state.devices.find(id);
  std::vector<EntityLink> links;
  for (JsonObjectConst l : req["links"].as<JsonArrayConst>()) {
    EntityLink link{l["entity"].is<const char *>() ? l["entity"].as<const char *>() : "",
                    l["key"].is<const char *>() ? l["key"].as<const char *>() : "",
                    l["role"].is<const char *>() ? l["role"].as<const char *>() : ""};
    // Un campo que no viene se conserva por entidad aunque se haya renombrado la clave de la sala. La web manda
    // apagar_sin_dueno sólo para las salidas, y dimmable sólo para light/.
    const EntityLink *previo = nullptr;
    if (const Device *before = state.devices.find(id))
      for (const auto &old : before->links)
        if (old.entity == link.entity || old.key == link.key) {
          previo = &old;
          break;
        }
    if (!valid_label(l["label"])) return ConfigurationResult{400, "el nombre visible de la entidad tiene que ser texto de hasta 128 bytes"};
    if (l["label"].is<const char *>()) link.label = l["label"].as<const char *>();
    else if (previo) link.label = previo->label;
    if (link.role == "otro") {
      const auto first = link.label.find_first_not_of(" \t\r\n");
      if (first == std::string::npos) return ConfigurationResult{400, "el rol Otro necesita un título"};
      link.label = link.label.substr(first, link.label.find_last_not_of(" \t\r\n") - first + 1);
    }
    if (l["apagar_sin_dueno"].is<bool>()) link.apagar_sin_dueno = l["apagar_sin_dueno"].as<bool>();
    else if (previo) link.apagar_sin_dueno = previo->apagar_sin_dueno;
    if (l["dimmable"].is<bool>()) link.dimmable = l["dimmable"].as<bool>();
    else if (previo) link.dimmable = previo->dimmable;
    if (!l["no_use"].isUnbound() && !l["no_use"].is<bool>())
      return ConfigurationResult{400, "no_use tiene que ser verdadero o falso"};
    link.no_use = l["no_use"].is<bool>() ? l["no_use"].as<bool>() : (previo && previo->no_use);
    if (link.no_use && !link.role.empty())
      return ConfigurationResult{400, "una salida marcada No la uso no puede tener función"};
    if (link.no_use) link.apagar_sin_dueno = true;
    if (!l["offset"].isUnbound()) {
      const float offset = l["offset"].is<float>() ? l["offset"].as<float>() : NAN;
      if (!std::isfinite(offset) || std::fabs(offset) > kMaxSensorOffset)
        return ConfigurationResult{400, "la corrección del sensor tiene que ser un número entre -1000 y 1000"};
      link.offset = offset;
    }
    else if (previo) link.offset = previo->offset;
    // Un campo que no viene conserva la protección del compresor. Sólo una salida compresora puede quedar sin ella:
    // con otro rol vuelve a venir prendida, para que un compresor nuevo nunca herede un «sin protección» ajeno.
    if (!l["protection"].isUnbound() && !l["protection"].is<bool>())
      return ConfigurationResult{400, "protection tiene que ser verdadero o falso"};
    link.protection = l["protection"].is<bool>() ? l["protection"].as<bool>() : (previo == nullptr || previo->protection);
    if (!role_is_compressor(link.role)) link.protection = true;
    if (link.entity.empty() || !valid_device_key(link.key))
      return ConfigurationResult{400, "cada link necesita entity y una key de hasta 64 caracteres"};
    if (zigbee_device && zigbee_device->driver == DriverKind::ZIGBEE2MQTT &&
        std::none_of(zigbee_device->zigbee_entities.begin(), zigbee_device->zigbee_entities.end(),
                     [&](const auto &e) { return e.property == link.entity; }))
      return ConfigurationResult{400, "entidad Zigbee ausente en exposes"};
    links.push_back(link);
  }
  // Familia: el proyecto del firmware manda; si falta, el kind pedido (sin distinguir mayúsculas) o el guardado.
  // Un kind que contradice al proyecto se rechaza. Sin familia conocida no se valida por familia; las reservas por entidad aplican siempre.
  // Las entidades reservadas de potencia se validan acá, antes de cualquier efecto.
  const Device *before_device = state.devices.find(id);
  const std::string kind_pedido = minusculas(req["kind"].is<const char *>() ? req["kind"].as<const char *>() : "");
  const std::string kind_guardar =
      !kind_pedido.empty() ? kind_pedido : (before_device != nullptr ? minusculas(before_device->kind) : std::string());
  if (before_device != nullptr) {
    const std::string proyecto = before_device->fw_project == "canopilot.potencia" ? "potencia"
                                 : before_device->fw_project == "canopilot.riego"  ? "riego"
                                                                                   : "";
    if (!kind_pedido.empty() && !proyecto.empty() && kind_pedido != proyecto)
      return ConfigurationResult{400, "el firmware es de " + proyecto + " y el kind pedido es " + kind_pedido + ": no coinciden"};
    const std::string familia = !proyecto.empty() ? proyecto : kind_guardar;
    const bool ajuste_co2 = [&] {
      const auto *ajustes = gateway.settings_of(id);
      if (ajustes == nullptr) return false;
      for (const auto &par : *ajustes)
        if (par.second.name == "CO2 tope por hora") return true;
      return false;
    }();
    // La válvula va en switch/Valvula CO2 (tope por hora en el firmware) o en una salida común del Potencia que corte
    // sola: «Salida N max prendido» publicado entre 1 y 60 s, y apagado sin dueño. Sirve para sacarla de un relé roto.
    // La válvula de gas se valida siempre, aunque el equipo no tenga familia conocida.
    for (const auto &link : links) {
      const std::string error = role_place_error(*before_device, link, familia, ajuste_co2, true, gateway);
      if (!error.empty()) return ConfigurationResult{400, error};
    }
    for (const auto &link : links) {
      if (!sensor_role_allowed(*before_device, link, gateway))
        return ConfigurationResult{400, "Entidad " + link.entity + ": el rol " + link.role +
            " no corresponde a su tipo o magnitud"};
    }
  }
  if (req["new_id"].is<const char *>() && !std::string(req["new_id"].as<const char *>()).empty() &&
      !valid_device_key(req["new_id"].as<const char *>()))
    return ConfigurationResult{400, "el nombre del equipo tiene que tener hasta 64 caracteres"};
  const std::string requested_id = req["new_id"].is<const char *>() ? req["new_id"].as<const char *>() : "";
  const std::string device_name = requested_id.empty() ? id : requested_id;
  for (const auto &other : state.devices.devices()) {
    if (other.id == id)
      continue;
    for (const auto &link : links) {
      for (const auto &owned : other.links) {
        if (link.key == owned.key)
          return ConfigurationResult{400, "la clave " + link.key + " ya pertenece al equipo " + other.id};
      }
    }
  }
  for (size_t i = 0; i < links.size(); i++) {
    for (size_t j = i + 1; j < links.size(); j++) {
      if (links[i].key == links[j].key)
        return ConfigurationResult{400, "el equipo " + device_name + " tiene la clave " + links[i].key + " repetida (en " +
                                     links[i].entity + " y en " + links[j].entity +
                                     "): cada entidad necesita una clave propia"};
    }
  }
  const std::string clash = device_clash(state.virtuals, device_name, links);
  if (!clash.empty())
    return ConfigurationResult{400, clash};
  // Sin un sensor de CO2 en la sala no se arma una válvula de gas: asignar el rol se rechaza. La que ya lo tenía lo
  // conserva; si el sensor se cae, la sala igual no la abre (Room::gas_safe_).
  for (const auto &link : links) {
    if (link.role != "co2_valvula" && link.role != "co2") continue;
    bool ya = false;
    if (const Device *before = state.devices.find(id))
      for (const auto &old : before->links) ya = ya || (old.entity == link.entity && old.role == link.role);
    if (!ya && !co2_sensor_linked(state.devices, gateway, id, links))
      return ConfigurationResult{400, "sin un sensor de CO2 en la sala no se puede asignar el rol " + link.role + " a " +
                                   link.key + ": dar de alta primero el sensor de CO2 (una lectura <punto>/co2)"};
    // La válvula va en NA. A la que ya estaba en NC se le avisa (Master::review_valve_contact_). En un alta el contacto se
    // escribe después de confirmar: queda el mismo aviso, y ni el master ni el nodo la mudan a un borne en NC.
    if (ya || before_device == nullptr || before_device->status != DeviceStatus::CONFIRMED) continue;
    const std::string canal = gateway.co2_valve_channel(*before_device, link);
    if (gateway.contact_refuses_valve(id, canal))
      return ConfigurationResult{409, valve_contact_error(canal, gateway.contact_nc(id, canal).has_value())};
  }
  // La función se pide sólo cuando el rol nuevo vuelve operativo un programa o un ambiente que todavía no tiene salida.
  // Un 400 de acá no confirma ni manda órdenes. `funcion` igual al rol se acepta aunque no haga falta; si no coincide, no.
  std::vector<EntityLink> viejos;
  if (const Device *before = state.devices.find(id)) viejos = before->links;
  size_t i_link = 0;
  for (JsonObjectConst l : req["links"].as<JsonArrayConst>()) {
    const EntityLink &link = links[i_link++];
    if (!l["funcion"].isUnbound()) {
      const std::string funcion = l["funcion"].is<const char *>() ? l["funcion"].as<const char *>() : "";
      if (funcion != link.role)
        return ConfigurationResult{400, "la función de " + link.entity + " tiene que coincidir con el rol"};
    }
    const std::vector<std::string> efectos =
        transiciones_operativas(id, link, viejos, links, state.devices, state.room.programs, state.controllers);
    if (efectos.empty() || !l["funcion"].isUnbound()) continue;
    std::string texto;
    for (size_t i = 0; i < efectos.size(); i++) {
      if (i) texto += " y ";
      texto += efectos[i];
    }
    return ConfigurationResult{400, "elegir la función de " + link.entity + ": asignarla vuelve operativo " + texto};
  }
  // Host y puerto son opcionales: sin ellos el equipo conserva su endpoint. Un cambio se valida antes de tocar nada.
  const bool host_given = !req["host"].isUnbound();
  if (host_given && (!req["host"].is<const char *>() || std::string(req["host"].as<const char *>()).empty()))
    return ConfigurationResult{400, "el host no puede estar vacío"};
  const bool port_given = !req["port"].isUnbound();
  if (port_given && (!req["port"].is<uint16_t>() || req["port"].as<uint16_t>() == 0))
    return ConfigurationResult{400, "el puerto tiene que estar entre 1 y 65535"};
  const std::string new_host = host_given ? req["host"].as<const char *>() : "";
  const uint16_t new_port = port_given ? req["port"].as<uint16_t>() : 0;
  const Device *endpoint = state.devices.find(id);
  if (endpoint != nullptr && (host_given || port_given)) {
    const std::string host_after = host_given ? new_host : endpoint->host;
    const uint16_t port_after = port_given ? new_port : endpoint->port;
    if (host_after != endpoint->host || port_after != endpoint->port) {
      // Un Zigbee se identifica por su IEEE y el bridge: cambiarle el host lo desconecta de sus mensajes.
      if (endpoint->driver == DriverKind::ZIGBEE2MQTT)
        return ConfigurationResult{400, "un equipo Zigbee no cambia de host ni de puerto"};
      for (const auto &other : state.devices.devices()) {
        if (other.id != id && other.host == host_after && other.port == port_after)
          return ConfigurationResult{400, "ya hay un equipo en " + host_after + ":" + std::to_string(port_after) + ": " +
                                       other.id};
      }
    }
  }
  // Con el rol de la válvula en una Salida N y el select de puerto en el nodo, switch/Valvula CO2 es esa misma válvula
  // (DeviceGateway::wire_entity): un link aparte sin rol sobra y no se guarda.
  if (const auto *ajustes = gateway.settings_of(id)) {
    bool puerto = false;
    for (const auto &par : *ajustes) puerto = puerto || (par.second.is_select && par.second.name == kCo2PortSelectName);
    const bool rol_en_salida = std::any_of(links.begin(), links.end(), [](const EntityLink &l) {
      return (l.role == "co2_valvula" || l.role == "co2") && l.entity.compare(0, 14, "switch/Salida ") == 0;
    });
    if (puerto && rol_en_salida)
      links.erase(std::remove_if(links.begin(), links.end(),
                                 [](const EntityLink &l) { return l.entity == kCo2ValveEntity && l.role.empty(); }),
                  links.end());
  }
  const Device *before = state.devices.find(id);
  if (before == nullptr || !valid_device_key(device_name) || (device_name != id && state.devices.find(device_name)))
    return ConfigurationResult{404, "no existe ese dispositivo o el id nuevo ya está usado"};
  std::vector<EntityLink> replacement_links;
  if (!req["replace_references"].isUnbound()) {
    if (!req["replace_references"].is<const char *>() || before->status != DeviceStatus::NEW)
      return ConfigurationResult{400, "el traslado de referencias sólo corresponde al alta de un repuesto"};
    const std::string archived_id = req["replace_references"].as<const char *>();
    const std::string host_after = host_given ? new_host : before->host;
    const uint16_t port_after = port_given ? new_port : before->port;
    const Device *archived = nullptr;
    for (const auto &candidate : state.devices.archived_outputs()) {
      if (candidate.id == archived_id && !host_after.empty() && candidate.host == host_after &&
          candidate.port == port_after && candidate.driver == before->driver) {
        archived = &candidate;
        break;
      }
    }
    if (!archived) return ConfigurationResult{409, "el equipo quitado ya no coincide con esta dirección"};
    size_t matched_replacement_links = 0;
    for (const auto &old : archived->links) {
      if (old.entity.compare(0, 7, "sensor/") != 0 && old.entity.compare(0, 14, "binary_sensor/") != 0) continue;
      replacement_links.push_back(old);
      const auto target = std::find_if(links.begin(), links.end(), [&](const EntityLink &link) { return link.entity == old.entity; });
      if (target == links.end()) continue;
      ++matched_replacement_links;
      for (const auto &other : state.devices.devices()) {
        if (other.id == id || other.status != DeviceStatus::CONFIRMED) continue;
        for (const auto &owned : other.links)
          if (owned.key == old.key) return ConfigurationResult{409, "la señal anterior ya pertenece a otro equipo: " + old.key};
      }
    }
    if (matched_replacement_links == 0) return ConfigurationResult{409, "no hay señales coincidentes para trasladar"};
  }
  const auto old_links = before->links;
  next.devices = state.devices;
  if (!next.devices.confirm(id, requested_id, state.room.id, kind_guardar, links))
    return ConfigurationResult{404, "no existe ese dispositivo o el id nuevo ya está usado"};
  next.previous_id = id;
  next.id = device_name;
  next.previous_links = old_links;
  next.room = state.room;
  next.rules = state.rules;
  next.controllers = state.controllers;
  next.virtuals = state.virtuals;
  Device &confirmed = *next.devices.find(next.id);
  if (req["cp_node"].is<bool>()) confirmed.cp_node = req["cp_node"].as<bool>();
  // Piso apagado de un compresor: lo que el nodo ya publicó manda; si no, se hereda de lo que había en esa borne.
  if (confirmed.driver == DriverKind::ESPHOME) for (auto &link : confirmed.links) {
    if (!role_is_compressor(link.role) || link.entity.compare(0, 7, "switch/") != 0) continue;
    for (const auto &old : next.previous_links)
      if (old.entity == link.entity) link.compressor_guard = old.compressor_guard;
    const auto *settings = gateway.settings_of(id);
    const std::string prefix = "number/" + link.entity.substr(7);
    if (settings != nullptr && settings->count(prefix + " piso apagado") != 0)
      link.compressor_guard = CompressorGuard::FLOOR;
    else if (link.compressor_guard == CompressorGuard::NONE &&
             ((settings != nullptr && settings->count(prefix + " min apagado") != 0) ||
              (confirmed.cp_node && confirmed.kind == "potencia" && link.entity.compare(0, 14, "switch/Salida ") == 0)))
      link.compressor_guard = CompressorGuard::LEGACY;
  }
  // «No usar» del alta: con el campo se reemplaza la lista; sin él se conserva. Lo enlazado nunca queda en ella.
  if (req["unused"].is<JsonArrayConst>()) {
    confirmed.unused_entities.clear();
    for (JsonVariantConst e : req["unused"].as<JsonArrayConst>()) {
      const std::string entity = e.is<const char *>() ? e.as<const char *>() : "";
      if (!entity.empty() && entity.size() <= 256 && confirmed.unused_entities.size() < kMaxUnusedEntities &&
          std::find(confirmed.unused_entities.begin(), confirmed.unused_entities.end(), entity) == confirmed.unused_entities.end())
        confirmed.unused_entities.push_back(entity);
    }
  }
  auto &unused = confirmed.unused_entities;
  unused.erase(std::remove_if(unused.begin(), unused.end(), [&](const std::string &entity) {
    return std::any_of(confirmed.links.begin(), confirmed.links.end(), [&](const EntityLink &l) { return l.entity == entity; });
  }), unused.end());
  if (req["label"].is<const char *>()) confirmed.label = req["label"].as<const char *>();
  if (host_given) confirmed.host = new_host;
  if (port_given) confirmed.port = new_port;
  if (confirmed.driver == DriverKind::ZIGBEE2MQTT) confirmed.cp_node = false;
  // Credenciales del equipo (Shelly con auth, Tasmota con WebPassword). "***" deja la clave que había,
  // y con la clave sin cambios un usuario vacío tampoco borra el guardado (la web puede no traerlo).
  const bool keep_password = !req["password"].is<const char *>() || req["password"] == "***";
  if (req["user"].is<const char *>() && !(keep_password && req["user"] == ""))
    confirmed.user = req["user"].as<const char *>();
  if (!keep_password) confirmed.password = req["password"].as<const char *>();

  for (const auto &link : confirmed.links) {
    if (link.entity.compare(0, 7, "sensor/") != 0 && link.entity.compare(0, 14, "binary_sensor/") != 0)
      continue;
    const bool same_source = std::any_of(next.previous_links.begin(), next.previous_links.end(), [&](const EntityLink &old) {
      return old.entity == link.entity && old.key == link.key;
    });
    if (same_source) continue;  // Renombrar el mismo equipo conserva su dato.
    next.forget_signals.push_back(link.key);
    std::string point;
    Variable variable;
    if (split_signal_key(link.key, point, variable) && (variable == Variable::TEMP || variable == Variable::RH))
      next.forget_signals.push_back(point + "/vpd");
  }
  // Renombrar el equipo arrastra los slots de puntos que apuntaban a él.
  if (id != next.id) for (auto &entry : next.room.point_slots) {
    if (entry.second.device != id) continue;
    entry.second.device = next.id;
    next.references_changed = true;
  }
  // Renombrar un equipo o la clave de un sensor arrastra controladores, virtuales y reglas.
  std::vector<std::string> keys_after;
  for (const auto &device : next.devices.devices()) {
    if (device.status != DeviceStatus::CONFIRMED) continue;
    for (const auto &link : device.links) keys_after.push_back(link.key);
  }
  const auto &rename_from = replacement_links.empty() ? old_links : replacement_links;
  const auto renamed = apply_renames(plan_renames(rename_from, confirmed.links, keys_after),
                                     next.rules, next.controllers, next.virtuals);
  next.references_changed |= renamed.rules || renamed.controllers || renamed.virtuals;
  return {};
}

ConfigurationResult detail::update_virtuals(JsonObjectConst req, EquipmentConfigurationState state,
                                            EquipmentConfigurationEffects &effects) {
  std::string error;
  std::vector<VirtualSensor> list;
  if (!read_virtuals(req, list, error, false))
    return ConfigurationResult{400, error};
  for (const auto &v : list) {
    const std::string clash = virtual_clash(state.devices, v);
    if (!clash.empty())
      return ConfigurationResult{400, clash};
  }
  KeyRenames renames;
  if (!req["renames"].isUnbound()) {
    if (!req["renames"].is<JsonObjectConst>())
      return ConfigurationResult{400, "renames tiene que ser un objeto de nombres viejos a nuevos"};
    std::set<std::string> destinations;
    for (JsonPairConst pair : req["renames"].as<JsonObjectConst>()) {
      const std::string old_id = pair.key().c_str();
      const std::string new_id = pair.value().is<const char *>() ? pair.value().as<const char *>() : "";
      bool old_exists = false, new_exists = false;
      for (const auto &v : state.virtuals)
        old_exists = old_exists || v.id == old_id;
      for (const auto &v : list)
        new_exists = new_exists || v.id == new_id;
      if (!old_exists || !new_exists || !destinations.insert(new_id).second)
        return ConfigurationResult{400, "renombre de virtual no válido: " + old_id + " -> " + new_id};
      renames.points[old_id] = new_id;
      for (const Variable variable : kVirtualVariables)
        renames.keys[signal_key(old_id, variable)] = signal_key(new_id, variable);
    }
  }
  auto rules = state.rules;
  auto controllers = state.controllers;
  const RenamesApplied applied = apply_renames(renames, rules, controllers, list);
  if (!validate_virtuals(list, error))
    return ConfigurationResult{400, error};
  std::set<std::string> points;
  for (const auto &v : list)
    points.insert(v.id);
  for (const auto &device : state.devices.devices()) {
    if (device.status != DeviceStatus::CONFIRMED)
      continue;
    for (const auto &link : device.links) {
      std::string point;
      Variable variable = Variable::TEMP;
      if (split_signal_key(link.key, point, variable))
        points.insert(point);
    }
  }
  for (const auto &v : list) {
    for (const auto &point : v.source.points) {
      if (points.count(point) == 0)
      {
        bool retained = false;
        for (const auto &previous : state.virtuals) {
          const auto renamed_id = renames.points.find(previous.id);
          const std::string &id = renamed_id == renames.points.end() ? previous.id : renamed_id->second;
          if (id != v.id) continue;
          for (const auto &old_point : previous.source.points) {
            const auto renamed_point = renames.points.find(old_point);
            if ((renamed_point == renames.points.end() ? old_point : renamed_point->second) == point) retained = true;
          }
        }
        if (!retained) return ConfigurationResult{400, "virtual " + v.id + ": no existe el punto " + point};
      }
    }
  }
  state.rules = std::move(rules);
  state.controllers = std::move(controllers);
  state.virtuals = list;
  if (applied.rules)
    effects.persist_rules();
  if (applied.controllers)
    effects.persist_controllers();
  effects.persist_virtuals();
  effects.apply();
  return {};
}

ConfigurationResult detail::assign_point_slots(const DeviceRegistry &devices, RoomSettings &room, PointConfigurationEffects &effects) {
  const auto groups = confirmed_temp_rh_groups(devices, room.id);
  const auto previous = room.point_slots;
  auto next = previous;
  bool changed = false;
  for (const auto &group : groups) {
    bool collision = false;
    std::vector<const PointSlotAssignment *> assigned;
    for (const auto &point : group.points) {
      const auto found = next.find(point);
      if (found == next.end()) {
        assigned.push_back(nullptr);
      } else if (found->second.device != group.device) {
        collision = true;
        break;
      } else {
        assigned.push_back(&found->second);
      }
    }
    if (collision) continue;

    const size_t current_count = static_cast<size_t>(assigned[0] != nullptr) + static_cast<size_t>(assigned[1] != nullptr);
    size_t device_count = 0;
    bool stale_assignment = false;
    for (const auto &entry : next) {
      if (entry.second.device != group.device) continue;
      ++device_count;
      if (entry.first != group.points[0] && entry.first != group.points[1]) stale_assignment = true;
    }
    if (stale_assignment || device_count > 2) continue;

    if (current_count == 2) continue;  // Ya tiene A/B: una reconfirmación nunca cambia la asignación estable.
    if (current_count == 1) {
      const size_t assigned_index = assigned[0] != nullptr ? 0 : 1;
      const size_t missing_index = 1 - assigned_index;
      const std::string other_slot = assigned[assigned_index]->slot == "A" ? "B" : "A";
      if ((assigned[assigned_index]->slot != "A" && assigned[assigned_index]->slot != "B") ||
          device_count != 1 || next.size() >= kMaxPointSlots)
        continue;
      next[group.points[missing_index]] = PointSlotAssignment{group.device, other_slot};
      changed = true;
      continue;
    }
    if (device_count != 0 || next.size() + 2 > kMaxPointSlots) continue;
    next[group.points[0]] = PointSlotAssignment{group.device, "A"};
    next[group.points[1]] = PointSlotAssignment{group.device, "B"};
    changed = true;
  }

  if (changed) {
    room.point_slots = next;
    if (!effects.persist_room()) {
      room.point_slots = previous;
      return ConfigurationResult{500, "no se pudo guardar room"};
    }
  }
  if (next.empty()) return ConfigurationResult{409, "no se pudieron asignar parejas temp/rh sin ambigüedades"};
  return {};
}

ConfigurationResult detail::update_point_name(JsonObjectConst req, RoomSettings &room, PointConfigurationEffects &effects) {
  if (!req["point"].is<const char *>() || !req["name"].is<const char *>())
    return ConfigurationResult{400, "point y name tienen que ser texto"};
  const std::string point = req["point"].as<std::string>();
  const std::string name = req["name"].as<std::string>();
  if (point.empty() || point.size() + 5 > 64)
    return ConfigurationResult{400, "punto no válido"};
  if (name.size() > 64)
    return ConfigurationResult{400, "el nombre visible admite hasta 64 bytes"};
  const bool clear = name.find_first_not_of(" \t\r\n") == std::string::npos;
  if (!clear && room.point_names.count(point) == 0 &&
      room.point_names.size() >= kMaxPointNames)
    return ConfigurationResult{400, "ya hay 64 nombres de punto guardados"};
  const auto previous = room.point_names;
  if (clear) room.point_names.erase(point);
  else room.point_names[point] = name;
  if (!effects.persist_room()) {
    room.point_names = previous;
    return ConfigurationResult{500, "no se pudo guardar room"};
  }
  effects.apply_names(room.point_names);
  return {};
}

}  // namespace cp
