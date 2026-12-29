#include "config_json.h"

#include <cmath>
#include <limits>

#include "config_codec.h"
#include "config_json_internal.h"
#include "vpd.h"

namespace cp {

using namespace config_json_detail;

// ---- fases --------------------------------------------------------------------------------------

// La franja lleva la temperatura y UNA humedad: "vpd" (kPa, de hoja con offset) o "rh" (%). La otra sale aparte, como
// "derived_rh" / "derived_vpd", sólo para mostrarla: al leer se ignora, así que el GET se puede devolver tal cual.
void write_setpoint(JsonObject o, const ClimateSetpoint &sp, float leaf_offset_c) {
  o["temp"] = sp.temp_c;
  if (sp.by == HumidityBy::VPD) {
    o["vpd"] = sp.vpd_kpa;
    const float rh = (saturation_vapor_pressure_kpa(sp.temp_c + leaf_offset_c) - sp.vpd_kpa) /
                     saturation_vapor_pressure_kpa(sp.temp_c) * 100.0f;
    if (std::isfinite(rh) && rh >= 0.0f && rh <= 100.0f) o["derived_rh"] = std::round(rh * 10.0f) / 10.0f;
  } else {
    o["rh"] = sp.rh_pct;
    const float vpd = vpd_leaf_raw_kpa(sp.temp_c, sp.rh_pct, leaf_offset_c);
    if (std::isfinite(vpd)) o["derived_vpd"] = std::round(vpd * 100.0f) / 100.0f;
  }
}

bool read_setpoint(JsonVariantConst v, const std::string &phase, const char *franja, ClimateSetpoint &out,
                   std::string &error, bool effective_targets = false) {
  const std::string where = "fase " + phase + ", " + franja + ": ";
  float temp = 0.0f;
  if (!v.is<JsonObjectConst>() || !finite_number(v["temp"], temp)) {
    error = "fase " + phase + ": faltan objetivos de clima de día o de noche";
    return false;
  }
  const bool has_vpd = !v["vpd"].isNull();
  const bool has_rh = !v["rh"].isNull();
  if (has_vpd == has_rh) {
    error = where + (has_vpd ? "fijar la humedad por VPD o por HR, no las dos" : "falta la humedad: VPD o HR");
    return false;
  }
  float value = 0.0f;
  if (!finite_number(v[has_vpd ? "vpd" : "rh"], value)) {
    error = where + (has_vpd ? "el VPD tiene que ser un número (kPa)" : "la HR tiene que ser un número (%)");
    return false;
  }
  if (temp < 0.0f || temp > 50.0f) {
    error = where + "la temperatura tiene que estar entre 0 y 50 C";
    return false;
  }
  if (!has_vpd && (value < 1.0f || value > 100.0f)) {
    error = where + "la HR tiene que estar entre 1 y 100 %";
    return false;
  }
  const float saturation = saturation_vapor_pressure_kpa(temp);
  // ArduinoJson serializa float con seis decimales. Aceptar tambien el limite
  // redondeado evita que GET -> POST rechace su propio valor de saturacion.
  const float wire_saturation = static_cast<float>(std::round(static_cast<double>(saturation) * 1000000.0) / 1000000.0);
  const float upper = wire_saturation > saturation ? wire_saturation : saturation;
  if (has_vpd && !effective_targets && value > upper) {
    error = where + "el VPD supera el maximo posible a esa temperatura";
    return false;
  }
  out = has_vpd ? setpoint_by_vpd(temp, value) : setpoint_by_rh(temp, value);
  return true;
}

static void write_final(JsonObject sp, const ClimateSetpoint &start, const ClimateRamp &ramp) {
  if (!ramp.temp.final && !ramp.humidity.final) return;
  const auto final = sp["final"].to<JsonObject>();
  if (ramp.temp.final) final["temp"] = *ramp.temp.final;
  if (ramp.humidity.final) final[start.by == HumidityBy::VPD ? "vpd" : "rh"] = *ramp.humidity.final;
}

static bool read_final(JsonVariantConst final, const ClimateSetpoint &start, const std::string &name,
                       const char *period, ClimateRamp &ramp, std::string &error) {
  if (final.isNull()) return true;
  const bool by_vpd = start.by == HumidityBy::VPD;
  const char *humidity = by_vpd ? "vpd" : "rh";
  if (!final.is<JsonObjectConst>() || !final[by_vpd ? "rh" : "vpd"].isNull()) {
    error = "fase " + name + ", " + period + ": el final usa el mismo modo de humedad que el inicio";
    return false;
  }
  const bool has_temp = !final["temp"].isNull(), has_humidity = !final[humidity].isNull();
  if (!has_temp && !has_humidity) return true;
  JsonDocument composed;
  composed["temp"] = start.temp_c;
  composed[humidity] = by_vpd ? start.vpd_kpa : start.rh_pct;
  if (has_temp) composed["temp"].set(final["temp"]);
  if (has_humidity) composed[humidity].set(final[humidity]);
  ClimateSetpoint end;
  if (!read_setpoint(composed.as<JsonObjectConst>(), name, period, end, error)) return false;
  if (by_vpd && (end.vpd_kpa <= 0.0f || end.vpd_kpa > 5.0f)) {
    error = "fase " + name + ": VPD final fuera de 0-5 kPa";
    return false;
  }
  if (has_temp) ramp.temp.final = end.temp_c;
  if (has_humidity) ramp.humidity.final = by_vpd ? end.vpd_kpa : end.rh_pct;
  return true;
}

static void write_ramp_anchor(JsonObject phase, const char *period, const char *key, const RampValue &ramp) {
  if (!ramp.anchor) return;
  phase["ramp_anchor"][period][key]["day"] = ramp.anchor->day;
  phase["ramp_anchor"][period][key]["value"] = ramp.anchor->value;
}

static void read_ramp_anchor(JsonVariantConst anchor, RampValue &ramp, float min, float max) {
  float value = 0.0f;
  const int32_t day = anchor["day"].as<int32_t>();
  if (anchor["day"].is<int32_t>() && day > 0 && day < std::numeric_limits<int32_t>::max() &&
      finite_number(anchor["value"], value) && value >= min && value <= max)
    ramp.anchor = RampAnchor{day, value};
}

void write_phase_targets(JsonObject o, const Phase &p, int32_t ramp_day, float leaf_offset_c) {
  write_setpoint(o["day"].to<JsonObject>(), phase_setpoint(p, true, ramp_day), leaf_offset_c);
  write_setpoint(o["night"].to<JsonObject>(), phase_setpoint(p, false, ramp_day), 0.0f);
}

void write_phase(JsonObject o, const Phase &p, float leaf_offset_c, std::optional<int32_t> ramp_day) {
  o["name"] = p.name;
  if (p.next.empty()) o["next"] = nullptr;
  else o["next"] = p.next;
  if (p.started_on.empty()) o["started_on"] = nullptr;
  else o["started_on"] = p.started_on;
  o["lights_on"] = hhmm(p.lights_on_minute);
  o["light_minutes"] = p.light_minutes;
  if (ramp_day) {
    write_phase_targets(o, p, *ramp_day, leaf_offset_c);
  } else {
    if (p.duration_days > 0) o["duration_days"] = p.duration_days;
    const auto day = o["day"].to<JsonObject>(), night = o["night"].to<JsonObject>();
    write_setpoint(day, p.day, leaf_offset_c);
    write_setpoint(night, p.night, 0.0f);
    write_final(day, p.day, p.day_ramp);
    write_final(night, p.night, p.night_ramp);
  }
  // Ausente: no se escribe la clave. null en el JSON viejo y en los fixtures no es un nivel.
  if (p.light_pct >= 1) o["light_pct"] = p.light_pct;
}

bool read_phase(JsonObjectConst o, Phase &out, std::string &error, bool effective_targets) {
  Phase p;
  p.name = str(o["name"]);
  if (!o["next"].isNull()) {
    if (!o["next"].is<const char *>()) {
      error = "next tiene que ser el nombre de una fase o null"; return false;
    }
    p.next = str(o["next"]);
  }
  if (!o["started_on"].isNull()) {
    int32_t day = 0;
    if (!o["started_on"].is<const char *>() || !parse_phase_date(str(o["started_on"]), day)) {
      error = "started_on debe ser una fecha AAAA-MM-DD válida"; return false;
    }
    p.started_on = str(o["started_on"]);
  }
  if (!valid_key(p.name) || !parse_hhmm(o["lights_on"], p.lights_on_minute) || !o["light_minutes"].is<int>()) {
    error = "fase sin nombre, hora de prendido (HH:MM) o minutos de luz";
    return false;
  }
  p.light_minutes = o["light_minutes"].as<int>();
  if (!read_setpoint(o["day"], p.name, "de día", p.day, error, effective_targets) ||
      !read_setpoint(o["night"], p.name, "de noche", p.night, error, effective_targets) ||
      !read_final(o["day"]["final"], p.day, p.name, "final de día", p.day_ramp, error) ||
      !read_final(o["night"]["final"], p.night, p.name, "final de noche", p.night_ramp, error))
    return false;
  if (!o["duration_days"].isNull()) {
    if (!o["duration_days"].is<int32_t>() || o["duration_days"].as<int32_t>() < 1) {
      error = "duration_days tiene que ser un entero positivo";
      return false;
    }
    p.duration_days = o["duration_days"].as<int32_t>();
  }
  if (!o["light_pct"].isUnbound() && !o["light_pct"].isNull()) {
    if (o["light_pct"].is<bool>() || !o["light_pct"].is<float>()) {
      error = "light_pct tiene que ser un entero de 1 a 100";
      return false;
    }
    const float n = o["light_pct"].as<float>();
    if (!std::isfinite(n) || n < 1.0f || n > 100.0f || std::fabs(n - std::round(n)) > 0.0001f) {
      error = "light_pct tiene que ser un entero de 1 a 100";
      return false;
    }
    p.light_pct = static_cast<int>(std::lround(n));
  }
  if (!phase_is_valid(p, effective_targets)) {
    error = "fase " + p.name + ": minutos de luz fuera de 0-1440, o VPD fuera de 0-5 kPa";
    return false;
  }
  out = p;
  return true;
}

void write_phases(JsonObject root, const PhaseTable &phases, float leaf_offset_c, bool include_anchors) {
  root["active"] = phases.active().name;
  root["advanced"] = phases.advanced();
  root["automatic"] = phases.automatic();
  root["gradient"] = phases.gradient();
  if (phases.scheduled_name().empty()) root["scheduled"] = nullptr;
  else {
    auto s = root["scheduled"].to<JsonObject>();
    s["name"] = phases.scheduled_name(); s["on"] = phases.scheduled_on();
    // La hora sólo va si la hay: una programación sin hora queda como estaba.
    if (!phases.scheduled_at().empty()) s["at"] = phases.scheduled_at();
  }
  JsonArray arr = root["phases"].to<JsonArray>();
  for (const auto &p : phases.phases()) {
    const JsonObject row = arr.add<JsonObject>();
    write_phase(row, p, leaf_offset_c);
    if (include_anchors) {
      write_ramp_anchor(row, "day", "temp", p.day_ramp.temp);
      write_ramp_anchor(row, "day", "humidity", p.day_ramp.humidity);
      write_ramp_anchor(row, "night", "temp", p.night_ramp.temp);
      write_ramp_anchor(row, "night", "humidity", p.night_ramp.humidity);
    }
  }
  JsonArray cyc = root["cycle"].to<JsonArray>();
  for (const auto &e : phases.cycle()) {
    JsonObject o = cyc.add<JsonObject>();
    o["phase"] = e.phase;
    if (e.started_on.empty()) o["started_on"] = nullptr;
    else o["started_on"] = e.started_on;
  }
}

static void inherit_final(JsonObject band, const ClimateSetpoint &previous, const ClimateRamp &ramp) {
  const auto final = band["final"].as<JsonVariantConst>();
  if (!final.isUnbound() && !final.is<JsonObjectConst>()) return;
  const char *humidity = previous.by == HumidityBy::VPD ? "vpd" : "rh";
  if (final["temp"].isUnbound() && ramp.temp.final) band["final"]["temp"] = *ramp.temp.final;
  if (!band[humidity].isNull() && final[humidity].isUnbound() && ramp.humidity.final)
    band["final"][humidity] = *ramp.humidity.final;
}

bool read_phases(JsonObjectConst root, PhaseTable &out, std::string &error, bool restore_anchors) {
  for (const char *key : {"automatic", "gradient"}) {
    if (!root[key].isUnbound() && !root[key].is<bool>()) {
      error = std::string(key) + " tiene que ser booleano"; return false;
    }
  }
  if (!root["phases"].is<JsonArrayConst>() || root["phases"].as<JsonArrayConst>().size() == 0) {
    error = "falta la lista de fases";
    return false;
  }
  std::vector<Phase> phases;
  for (JsonObjectConst o : root["phases"].as<JsonArrayConst>()) {
    const Phase *old = out.find(str(o["name"]));
    JsonDocument merged;
    if (!restore_anchors && old != nullptr) {
      // Los clientes anteriores al degradé mandan las franjas y los horarios completos, sin estos campos.
      merged.set(o);
      if (o["duration_days"].isUnbound() && old->duration_days > 0) merged["duration_days"] = old->duration_days;
      inherit_final(merged["day"].as<JsonObject>(), old->day, old->day_ramp);
      inherit_final(merged["night"].as<JsonObject>(), old->night, old->night_ramp);
      o = merged.as<JsonObjectConst>();
    }
    Phase p;
    if (!read_phase(o, p, error))
      return false;
    if (restore_anchors) {
      const auto anchor = o["ramp_anchor"];
      const auto restore = [&](const char *period, const ClimateSetpoint &sp, ClimateRamp &ramp) {
        read_ramp_anchor(anchor[period]["temp"], ramp.temp, 0.0f, 50.0f);
        const bool vpd = sp.by == HumidityBy::VPD;
        read_ramp_anchor(anchor[period]["humidity"], ramp.humidity, vpd ? 0.0f : 1.0f, vpd ? 5.0f : 100.0f);
      };
      restore("day", p.day, p.day_ramp);
      restore("night", p.night, p.night_ramp);
    }
    if (old != nullptr) {
      if (o["started_on"].isUnbound()) p.started_on = old->started_on;
      if (o["light_pct"].isUnbound()) p.light_pct = old->light_pct;
      if (!restore_anchors && o["next"].isUnbound()) p.next = old->next;
    }
    for (const auto &old : phases) if (old.name == p.name) {
      error = "fase repetida: " + p.name; return false;
    }
    phases.push_back(p);
  }
  // Validar el plan completo antes de reemplazar nada: admite referencias hacia adelante,
  // pero ni destinos ausentes ni ciclos (también los desconectados de la fase activa).
  const auto find = [&](const std::string &name) -> const Phase * {
    for (const auto &phase : phases) if (phase.name == name) return &phase;
    return nullptr;
  };
  for (const auto &phase : phases) {
    const Phase *cursor = &phase;
    size_t steps = 0;
    while (!cursor->next.empty()) {
      const Phase *target = find(cursor->next);
      if (target == nullptr) {
        error = "fase " + cursor->name + ": la fase siguiente no existe: " + cursor->next; return false;
      }
      if (++steps >= phases.size()) {
        error = "el plan de fases no puede tener ciclos"; return false;
      }
      cursor = target;
    }
  }
  PhaseTable table;
  table.set_advanced(root["advanced"] | out.advanced());
  table.set_automatic(root["automatic"].is<bool>() ? root["automatic"].as<bool>() : !restore_anchors && out.automatic());
  table.set_gradient(root["gradient"].is<bool>() ? root["gradient"].as<bool>() : !restore_anchors && out.gradient());
  for (const auto &p : phases)
    table.upsert(p);
  // Las de fábrica que no vinieron se borran (salvo que sea la única o la activa).
  // Sin active en el body sigue la activa de ahora si está en la lista (guardar la tabla no cambia de fase).
  bool sigue = false;
  for (const auto &p : phases) sigue = sigue || p.name == out.active().name;
  const std::string active = str(root["active"], (sigue ? out.active().name : phases.front().name).c_str());
  bool listed_active = false;
  for (const auto &p : phases) listed_active = listed_active || p.name == active;
  if (!listed_active) { error = "la fase activa no está en la lista"; return false; }
  if (!table.activate(active)) {
    error = "la fase activa \"" + active + "\" no está en la lista";
    return false;
  }
  for (const auto &p : std::vector<Phase>(table.phases())) {
    bool listed = false;
    for (const auto &q : phases)
      listed = listed || q.name == p.name;
    if (!listed)
      table.remove(p.name);
  }
  // El orden es el de la lista: lo elige el usuario (POST /phases/order) y se guarda tal cual. La tabla arranca con
  // las de fábrica en su lugar y upsert agrega las nuevas al final: se reordena a la lista.
  std::vector<std::string> order;
  for (const auto &p : phases) order.push_back(p.name);
  if (!table.reorder(order)) { error = "orden de fases inválido"; return false; }
  if (root["scheduled"].isUnbound()) {
    if (table.find(out.scheduled_name())) table.schedule(out.scheduled_name(), out.scheduled_on(), out.scheduled_at());
  } else if (!root["scheduled"].isNull()) {
    if (!root["scheduled"].is<JsonObjectConst>() ||
        !table.schedule(str(root["scheduled"]["name"]), str(root["scheduled"]["on"]), str(root["scheduled"]["at"]))) {
      error = "programación de fase inválida"; return false;
    }
  }
  // Historial de pasadas: si el body lo trae, se reemplaza; si no, se conserva el de la tabla.
  // Sólo sin la clave cycle, con historial vacío y la activa fechada, se siembra la pasada de la activa.
  if (!root["cycle"].isUnbound()) {
    if (!root["cycle"].is<JsonArrayConst>()) { error = "cycle debe ser una lista"; return false; }
    for (JsonObjectConst o : root["cycle"].as<JsonArrayConst>()) {
      CycleEntry e;
      e.phase = str(o["phase"]);
      if (!valid_key(e.phase)) { error = "pasada de ciclo sin fase"; return false; }
      if (!o["started_on"].isNull()) {
        int32_t day = 0;
        if (!o["started_on"].is<const char *>() || !parse_phase_date(str(o["started_on"]), day)) {
          error = "started_on de la pasada debe ser una fecha AAAA-MM-DD válida"; return false;
        }
        e.started_on = str(o["started_on"]);
      }
      table.add_cycle_entry(e);
    }
  } else {
    for (const auto &e : out.cycle()) table.add_cycle_entry(e);
    if (table.cycle().empty() && !table.active().started_on.empty())
      table.add_cycle_entry(CycleEntry{table.active().name, table.active().started_on});
  }
  out = table;
  return true;
}

}  // namespace cp
