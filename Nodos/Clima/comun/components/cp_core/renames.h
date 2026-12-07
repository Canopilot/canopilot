// Renombres: al volver a confirmar un equipo con otro nombre o con otras claves, lo que apuntaba a las claves viejas
// (fuentes de controladores, virtuales, reglas) pasa a apuntar a las nuevas.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "controller.h"
#include "devices.h"
#include "rules.h"
#include "virtual_sensor.h"

namespace cp {

struct KeyRenames {
  std::map<std::string, std::string> keys;    // clave vieja -> nueva: sensores y salidas
  std::map<std::string, std::string> points;  // punto viejo -> nuevo: sólo cuando el punto entero se mudó
  bool empty() const { return this->keys.empty(); }
};

// Cada entidad conserva su identidad, así que las claves nuevas se emparejan por entidad. `keys_after` son todas las
// claves de los equipos confirmados ya con el cambio. Un punto se mueve si todas sus claves originales fueron
// al mismo punto nuevo, incluso en un intercambio; si una quedó o fueron a destinos distintos, se queda.
KeyRenames plan_renames(const std::vector<EntityLink> &before, const std::vector<EntityLink> &after,
                        const std::vector<std::string> &keys_after);

struct RenamesApplied {
  bool rules{false};
  bool controllers{false};
  bool virtuals{false};
};

// Reescribe las claves de las reglas (Cuando, Si, Hacer; la señal `<salida>_duty` sigue a su salida) y los puntos
// de controladores y virtuales. Dice qué listas tocó, para guardar sólo esas.
RenamesApplied apply_renames(const KeyRenames &renames, std::vector<Rule> &rules,
                             std::vector<ControllerConfig> &controllers, std::vector<VirtualSensor> &virtuals);

}  // namespace cp
