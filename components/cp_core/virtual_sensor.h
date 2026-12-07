// Sensores virtuales: una cuenta (promedio, mínimo, máximo o diferencia) entre puntos que ya existen. El cuarto
// los publica como cualquier sensor: `<id>/temp`, `<id>/rh`, `<id>/co2` y `<id>/lux`, de las variables que
// tengan sus puntos. VPD sale de temp y rh del virtual, como en cualquier punto; en un min, máx o diff, sale del
// VPD de cada miembro (con su T y su HR) y la operación va sobre esos VPD.
#pragma once
#include <string>
#include <vector>

#include "controller.h"

namespace cp {

struct VirtualSensor {
  std::string id;
  Source source;  // op AVERAGE, MIN, MAX, FIRST o DIFF (A - B, con exactamente dos puntos); los puntos pueden ser otros virtuales
  // Sólo FIRST: principal y respaldo miden el mismo aire (mismo tubo). Si difieren de más, aviso. Un respaldo en otro
  // lugar (bajo canopy) difiere de verdad: ahí va en false.
  bool same_air{false};
  std::string name;  // Rótulo visible; el id conserva la identidad y las referencias. Al final: no rompe la inicialización por llaves.
};

// Lo que un virtual publica. VPD no: no se guarda.
constexpr Variable kVirtualVariables[] = {Variable::TEMP, Variable::RH, Variable::CO2, Variable::LUX};

// false y un mensaje en español si la lista no cierra: ids vacíos, largos o repetidos, operación que no sea
// average/min/max/diff, puntos que faltan o sobran, o virtuales que se piden entre sí.
bool validate_virtuals(const std::vector<VirtualSensor> &list, std::string &error);

// Índices en el orden en que hay que evaluarlos: cada virtual después de los virtuales que usa. Ante un ciclo
// (validate_virtuals no lo deja pasar) corta la vuelta en vez de colgarse.
std::vector<size_t> virtual_eval_order(const std::vector<VirtualSensor> &list);

}  // namespace cp
