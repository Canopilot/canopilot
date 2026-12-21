// Catálogo de configuración: no depende de valores ni de la edad de las lecturas.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>
#include "gateway.h"
#include "virtual_sensor.h"

namespace cp { namespace detail {
struct ConfigurationCatalog {
  std::set<std::string> sensors;
  std::set<std::string> outputs;
  std::map<std::string, std::set<std::string>> role_outputs;  // rol -> salidas confirmadas de ese rol (para `keys`)
  std::map<std::string, std::vector<std::string>> output_groups;  // título -> salidas Otro confirmadas de la sala
  std::set<std::string> dimmable_outputs;
  std::set<std::string> climate_outputs;
  std::map<std::string, std::set<Variable>> points;
  std::vector<std::string> irrigation_outputs;
  // salida -> ajustes que una regla puede cambiar (kRuleSettings) -> opciones; vacías = el nodo todavía no las publicó
  std::map<std::string, std::map<std::string, std::vector<std::string>>> rule_settings;
  bool supports(const std::string &point, Variable variable) const;
  // Opciones de un ajuste que una regla puede cambiar en esa salida; nullptr = esa salida no lo tiene.
  const std::vector<std::string> *rule_options(const std::string &output, const std::string &entity) const;
};
ConfigurationCatalog configuration_catalog(const DeviceRegistry &devices, const DeviceGateway &gateway,
    const std::vector<VirtualSensor> &virtuals, const std::string &room);
bool sensor_role_allowed(const Device &device, const EntityLink &link, const DeviceGateway &gateway);
// puerta, falla, flujo, luz_sensor. El orden es el que se publica.
const char *const *sensor_role_names(size_t &count);
// Clave -> roles que admite la entidad. "" en una señal; "potencia" y/o "riego" en una salida.
// "/lux" enumera los roles de señal que dependen de que la clave termine en /lux.
// El rol vacío no entra. Sale de la política de confirmar, al responder; no se guarda.
// switch/Valvula CO2 no publica co2: confirmar ese rol sigue en role_place_error.
std::map<std::string, std::vector<std::string>> admitted_roles(const Device &device, const std::string &entity,
                                                              const DeviceGateway &gateway);
std::vector<std::string> riego_outputs(const DeviceRegistry &registry, const std::string &room);
} }  // namespace cp::detail
