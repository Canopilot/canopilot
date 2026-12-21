#include "config_json.h"
#include "config_codec.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cp {
namespace {

const Named DIRECTIONS[] = {{"lowers", static_cast<int>(Direction::LOWERS)},
                            {"raises", static_cast<int>(Direction::RAISES)}};

}  // namespace

void write_controllers(JsonObject root, const std::vector<ControllerConfig> &controllers) {
  JsonArray arr = root["controllers"].to<JsonArray>();
  for (const auto &c : controllers) {
    JsonObject o = arr.add<JsonObject>();
    o["id"] = c.id;
    o["name"] = c.name;
    o["variable"] = to_string(c.variable);
    JsonObject src = o["source"].to<JsonObject>();
    src["op"] = to_string(c.source.op);
    JsonArray points = src["points"].to<JsonArray>();
    for (const auto &p : c.source.points)
      points.add(p);
    JsonArray targets = o["targets"].to<JsonArray>();
    for (const auto &t : c.targets) {
      JsonObject to = targets.add<JsonObject>();
      to["phase"] = t.phase;
      put_float_or_null(to, "day", t.target.day);
      put_float_or_null(to, "night", t.target.night);
    }
    o["band"] = c.band;
    if (c.band_piso) o["band_piso"] = true;
    JsonArray outputs = o["outputs"].to<JsonArray>();
    for (const auto &out : c.outputs) {
      JsonObject oo = outputs.add<JsonObject>();
      oo["role"] = out.role;
      oo["direction"] = to_table(static_cast<int>(out.direction), DIRECTIONS, TABLE_SIZE(DIRECTIONS));
      if (out.keys) {
        JsonArray keys = oo["keys"].to<JsonArray>();
        for (const auto &k : *out.keys) keys.add(k);
      }
    }
    o["enabled"] = c.enabled;
    o["pulse_s"] = c.pulse_ms / 1000.0f;
    o["pulse_max_s"] = c.pulse_max_ms / 1000.0f;
    o["wait_s"] = c.wait_ms / 1000.0f;
    if (c.variable == Variable::CO2) o["co2_night"] = c.co2_night;
    if (c.avg_ms > 0) o["avg_s"] = c.avg_ms / 1000.0f;
    if (c.cycle_ms > 0) o["cycle_s"] = c.cycle_ms / 1000.0f;
  }
}

bool read_controllers(JsonObjectConst root, std::vector<ControllerConfig> &out, std::string &error) {
  if (!root["controllers"].is<JsonArrayConst>()) {
    error = "falta la lista de controladores";
    return false;
  }
  std::vector<ControllerConfig> list;
  for (JsonObjectConst o : root["controllers"].as<JsonArrayConst>()) {
    ControllerConfig c;
    c.id = str(o["id"]);
    if (!valid_key(c.id)) {
      error = "controlador sin id";
      return false;
    }
    c.name = str(o["name"]);
    const size_t first = c.name.find_first_not_of(" \t\r\n\f\v");
    if (first == std::string::npos)
      c.name.clear();
    else
      c.name = c.name.substr(first, c.name.find_last_not_of(" \t\r\n\f\v") - first + 1);
    // UTF-8: contar caracteres, no los bytes de las letras acentuadas.
    size_t length = 0;
    for (unsigned char ch : c.name)
      if ((ch & 0xC0) != 0x80) ++length;
    if (length > 40) {
      error = "el nombre del controlador tiene que tener hasta 40 caracteres";
      return false;
    }
    const std::string &label = c.name.empty() ? c.id : c.name;
    READ_ENUM(o["variable"], VARIABLES, Variable, c.variable, "variable");
    READ_ENUM(o["source"]["op"], SOURCE_OPS, SourceOp, c.source.op, "fuente");
    for (JsonVariantConst p : o["source"]["points"].as<JsonArrayConst>())
      c.source.points.push_back(str(p));
    if (!o["targets"].isUnbound() && !o["targets"].is<JsonArrayConst>()) {
      error = "controlador " + label + ": objetivos tiene que ser una lista";
      return false;
    }
    for (JsonVariantConst item : o["targets"].as<JsonArrayConst>()) {
      if (!item.is<JsonObjectConst>()) {
        error = "controlador " + label + ": objetivo tiene que ser un objeto";
        return false;
      }
      JsonObjectConst t = item.as<JsonObjectConst>();
      PhaseTarget pt;
      pt.phase = str(t["phase"]);
      const auto target = [&](JsonVariantConst value, float &out) {
        // Null o ausencia representan una casilla vacia que hereda la fase.
        if (value.isNull()) { out = NAN; return true; }
        if (!finite_number(value, out)) {
          error = "controlador " + label + ": objetivo tiene que ser un numero finito o null";
          return false;
        }
        // Mismos limites publicados por el editor; no cambiar la politica de CO2.
        const bool invalid = (c.variable == Variable::TEMP && (out < 0.0f || out > 50.0f)) ||
                             (c.variable == Variable::RH && (out < 1.0f || out > 100.0f)) ||
                             (c.variable == Variable::VPD && (out <= 0.0f || out > 5.0f));
        if (invalid) {
          error = "controlador " + label + ": objetivo fuera del rango de su variable";
          return false;
        }
        return true;
      };
      if (!target(t["day"], pt.target.day) || !target(t["night"], pt.target.night))
        return false;
      if (!valid_key(pt.phase)) {
        error = "controlador " + label + ": objetivo sin fase";
        return false;
      }
      c.targets.push_back(pt);
    }
    if (!finite_number(o["band"], c.band)) {
      error = "controlador " + label + ": la banda tiene que ser un numero";
      return false;
    }
    // Config vieja con banda chica: no es error (dejaría la sala sin control al arrancar); se usa el piso.
    if (c.band < band_floor(c.variable)) {
      c.band = band_floor(c.variable);
      c.band_piso = true;
    }
    for (JsonObjectConst oo : o["outputs"].as<JsonArrayConst>()) {
      ControllerOutput co;
      co.role = str(oo["role"]);
      if (!valid_key(co.role)) {
        error = "controlador " + label + ": salida sin rol";
        return false;
      }
      // El sentido lo pone la física (role_effect); el de la config sólo cuenta donde el usuario lo elige.
      const RoleEffect effect = role_effect(co.role, c.variable);
      if (effect == RoleEffect::NONE) {
        error = "controlador " + label + ": \"" + co.role + "\" no regula " + variable_phrase(c.variable);
        return false;
      }
      if (effect == RoleEffect::CHOOSE)
        READ_ENUM(oo["direction"], DIRECTIONS, Direction, co.direction, "sentido");
      else
        co.direction = effect == RoleEffect::RAISES ? Direction::RAISES : Direction::LOWERS;
      // Ausente = todas las del rol. Presente = lista de claves, sin repetir: la API valida que existan en el rol.
      if (!oo["keys"].isUnbound()) {
        if (!oo["keys"].is<JsonArrayConst>()) {
          error = "controlador " + label + ": las claves de la salida tienen que ser una lista";
          return false;
        }
        std::vector<std::string> keys;
        for (JsonVariantConst k : oo["keys"].as<JsonArrayConst>()) {
          const std::string key = str(k);
          if (!valid_key(key) || std::find(keys.begin(), keys.end(), key) != keys.end()) {
            error = "controlador " + label + ": clave de salida inválida o repetida";
            return false;
          }
          keys.push_back(key);
        }
        co.keys = keys;
      }
      c.outputs.push_back(co);
    }
    c.enabled = o["enabled"].is<bool>() ? o["enabled"].as<bool>() : true;
    float f = 0.0f;
    c.leaf_offset_c = finite_number(o["leaf_offset"], f) ? f : 0.0f;
    if (!o["pulse_s"].isUnbound() && (!finite_number(o["pulse_s"], f) || f <= 0.0f)) {
      error = "controlador " + label + ": el pulso tiene que ser un numero finito mayor que 0";
      return false;
    }
    if (!o["wait_s"].isUnbound() && (!finite_number(o["wait_s"], f) || f < 0.0f)) {
      error = "controlador " + label + ": la espera tiene que ser un numero finito no negativo";
      return false;
    }
    if (finite_number(o["pulse_s"], f) && f > 0.0f) {
      // Techo de kPulsoCo2MaxS: el del «CO2 pulso máximo» del nodo.
      if (c.variable == Variable::CO2 && f > kPulsoCo2MaxS) {
        error = "controlador " + label + ": el pulso de CO2 no puede pasar de " + std::to_string(static_cast<int>(kPulsoCo2MaxS)) + " s";
        return false;
      }
      c.pulse_ms = static_cast<uint32_t>(std::lround(f * 1000.0f));
      // Un pulso que redondea a 0 ms no corta nada: el CO2 caeria a la histeresis, sin corte de pulso.
      if (c.variable == Variable::CO2 && c.pulse_ms == 0) {
        error = "controlador " + label + ": el pulso de CO2 es demasiado corto";
        return false;
      }
    }
    // Pulso máximo del CO2 proporcional: ausente o 0 = pulso fijo. Mismo techo que el pulso.
    if (!o["pulse_max_s"].isUnbound()) {
      if (!finite_number(o["pulse_max_s"], f) || f < 0.0f || f > kPulsoCo2MaxS) {
        error = "controlador " + label + ": el pulso maximo tiene que ir de 0 a " + std::to_string(static_cast<int>(kPulsoCo2MaxS)) + " s";
        return false;
      }
      c.pulse_max_ms = static_cast<uint32_t>(std::lround(f * 1000.0f));
      if (c.pulse_max_ms > 0 && c.pulse_max_ms < c.pulse_ms) {
        error = "controlador " + label + ": el pulso maximo no puede ser menor que el pulso";
        return false;
      }
    }
    // Ausente = no inyecta de noche (el default seguro). Presente, tiene que ser true o false.
    if (!o["co2_night"].isUnbound()) {
      if (!o["co2_night"].is<bool>()) {
        error = "controlador " + label + ": co2_night tiene que ser true o false";
        return false;
      }
      c.co2_night = o["co2_night"].as<bool>();
    }
    // Promedio de la medición: ausente o 0 = la lectura cruda. Si no, de 120 a 1800 s.
    if (!o["avg_s"].isUnbound()) {
      if (!finite_number(o["avg_s"], f) || (f != 0.0f && (f < kAvgMinS || f > kAvgMaxS))) {
        error = "controlador " + label + ": el promedio tiene que ser 0 o de 120 a 1800 s";
        return false;
      }
      c.avg_ms = static_cast<uint32_t>(std::lround(f * 1000.0f));
    }
    // Ciclo fijo: ausente o 0 = histéresis. Con salidas que suben y otras que bajan pelearían entre ellas.
    if (!o["cycle_s"].isUnbound()) {
      if (!finite_number(o["cycle_s"], f) || (f != 0.0f && (f < kCycleMinS || f > kCycleMaxS))) {
        error = "controlador " + label + ": el ciclo fijo tiene que ser 0 o de 600 a 3600 s";
        return false;
      }
      if (f != 0.0f && c.variable == Variable::CO2) {
        error = "controlador " + label + ": el CO2 no lleva ciclo fijo";
        return false;
      }
      const bool mixed = std::any_of(c.outputs.begin(), c.outputs.end(), [&](const ControllerOutput &co) {
        return co.direction != c.outputs.front().direction;
      });
      if (f != 0.0f && mixed) {
        error = "controlador " + label + ": el ciclo fijo no admite salidas que suben y salidas que bajan a la vez";
        return false;
      }
      c.cycle_ms = static_cast<uint32_t>(std::lround(f * 1000.0f));
    }
    if (finite_number(o["wait_s"], f) && f >= 0.0f) {
      const double wait_ms = static_cast<double>(f) * 1000.0;
      if (wait_ms > static_cast<double>(std::numeric_limits<uint32_t>::max())) {
        error = "controlador " + label + ": la espera supera el rango de milisegundos";
        return false;
      }
      c.wait_ms = static_cast<uint32_t>(std::llround(wait_ms));
    }
    for (const auto &other : list) {
      if (other.id == c.id) {
        error = "controlador repetido: " + label;
        return false;
      }
    }
    list.push_back(std::move(c));
  }
  out = std::move(list);
  return true;
}

}  // namespace cp
