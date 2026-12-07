#include "virtual_sensor.h"

#include <map>
#include <set>

#include "config_json.h"
#include "devices.h"

namespace cp {

namespace {

// Recorrido en profundidad por las dependencias: un virtual usa a otro cuando uno de sus puntos es el id del otro.
// Los usados salen antes que quien los usa. Volver a uno que todavía está abierto es un ciclo.
struct Walk {
  explicit Walk(const std::vector<VirtualSensor> &l) : list(l), state(l.size(), 0) {
    for (size_t i = 0; i < l.size(); i++)
      by_id[l[i].id] = i;
    for (size_t i = 0; i < l.size(); i++)
      visit(i);
  }

  void visit(size_t index) {
    if (state[index] != 0)
      return;
    state[index] = 1;
    for (const auto &point : list[index].source.points) {
      const auto dep = by_id.find(point);
      if (dep == by_id.end())
        continue;
      if (state[dep->second] == 1) {
        if (!cycle) {
          cycle = true;
          user = list[index].id;
          used = list[dep->second].id;
        }
        continue;  // corta la vuelta: no se cuelga
      }
      visit(dep->second);
    }
    state[index] = 2;
    order.push_back(index);
  }

  const std::vector<VirtualSensor> &list;
  std::map<std::string, size_t> by_id;
  std::vector<char> state;  // 0 sin ver, 1 abierto, 2 cerrado
  std::vector<size_t> order;
  bool cycle{false};
  std::string user;  // quien usa...
  std::string used;  // ...a un virtual que ya lo estaba esperando
};

}  // namespace

bool validate_virtuals(const std::vector<VirtualSensor> &list, std::string &error) {
  std::set<std::string> ids;
  for (const auto &v : list) {
    if (v.id.empty()) {
      error = "virtual sin id";
      return false;
    }
    // La clave más larga que publica es "<id>/temp": tiene que entrar en el largo de una clave.
    if (!valid_device_key(v.id + "/temp")) {
      error = "virtual " + v.id + ": el id es demasiado largo";
      return false;
    }
    if (!ids.insert(v.id).second) {
      error = "virtual repetido: " + v.id;
      return false;
    }
    const SourceOp op = v.source.op;
    if (op != SourceOp::AVERAGE && op != SourceOp::MIN && op != SourceOp::MAX && op != SourceOp::DIFF &&
        op != SourceOp::FIRST) {
      error = "virtual " + v.id + ": la operación tiene que ser average, min, max, diff o first (vino \"" + to_string(op) + "\")";
      return false;
    }
    if (v.source.points.empty()) {
      error = "virtual " + v.id + ": falta al menos un punto";
      return false;
    }
    if (op == SourceOp::DIFF && v.source.points.size() != 2) {
      error = "virtual " + v.id + ": la diferencia necesita exactamente 2 puntos (A - B)";
      return false;
    }
    for (const auto &point : v.source.points) {
      if (point.empty()) {
        error = "virtual " + v.id + ": hay un punto vacío";
        return false;
      }
    }
  }
  const Walk walk(list);
  if (walk.cycle) {
    error = walk.user == walk.used ? "virtual " + walk.user + ": no puede usarse a sí mismo como punto"
                                   : "los virtuales " + walk.used + " y " + walk.user + " se usan entre sí";
    return false;
  }
  return true;
}

std::vector<size_t> virtual_eval_order(const std::vector<VirtualSensor> &list) { return Walk(list).order; }

}  // namespace cp
