// Rutas de datos e historial de la API: history y data (GET). api_ las prueba despues de api_ajustes_;
// cada una compara metodo y path exactos.

#include <map>
#include <set>
#include <vector>

#include "master.h"
#include "master_internal.h"
#include "signal_table.h"

namespace cp {

using namespace detail;

namespace {

bool chart_variable_from_unit(const std::string &unit, std::string &variable) {
  if (unit == "°C" || unit == "°F" || unit == "C" || unit == "F") { variable = "temp"; return true; }
  if (unit == "ppm") { variable = "co2"; return true; }
  if (unit == "lx" || unit == "lux") { variable = "lux"; return true; }
  if (unit == "kPa") { variable = "vpd"; return true; }
  return false;
}

const char *chart_canonical_unit(const std::string &variable) {
  if (variable == "temp") return "°C";
  if (variable == "rh") return "%";
  if (variable == "co2") return "ppm";
  if (variable == "lux") return "lx";
  if (variable == "vpd") return "kPa";
  return "";
}

std::string chart_unit_of(const Device &device, const std::string &entity) {
  const auto observed = device.entity_units.find(entity);
  if (observed != device.entity_units.end() && !observed->second.empty()) return observed->second;
  if (device.driver == DriverKind::ZIGBEE2MQTT)
    for (const auto &e : device.zigbee_entities)
      if (e.property == entity && !e.unit.empty()) return e.unit;
  return "";
}

struct ChartCatalogRow {
  std::string key, point, variable, label, unit;
};

// Claves físicas confirmadas de la sala. El sufijo temp/rh/co2/lux es el contrato que ya existe;
// sin sufijo, sólo una unidad inequívoca asigna magnitud. "%" y el nombre no inventan humedad.
std::vector<ChartCatalogRow> chart_catalog(Master &master, const std::string &room_id,
                                            const std::map<std::string, std::string> &point_names) {
  std::vector<ChartCatalogRow> rows;
  std::set<std::string> seen;
  for (const auto &device : master.registry().devices()) {
    if (device.status != DeviceStatus::CONFIRMED || device.room != room_id) continue;
    for (const auto &link : device.links) {
      if (link.key.empty() || link.entity.rfind("binary_sensor/", 0) == 0) continue;
      bool climate = false;
      if (master.gateway().output_link(device, link, climate)) continue;
      std::string point, variable;
      Variable parsed = Variable::TEMP;
      if (split_signal_key(link.key, point, parsed)) variable = to_string(parsed);
      else if (!chart_variable_from_unit(chart_unit_of(device, link.entity), variable)) continue;
      else point = link.key;
      if (variable != "temp" && variable != "rh" && variable != "co2" && variable != "lux" && variable != "vpd") continue;
      if (!seen.insert(link.key).second) continue;
      const auto named = point_names.find(point);
      const std::string observed = chart_unit_of(device, link.entity);
      rows.push_back({link.key, point, variable,
                      !link.label.empty() ? link.label : named == point_names.end() ? "" : named->second,
                      observed.empty() ? chart_canonical_unit(variable) : observed});
    }
  }
  return rows;
}

}  // namespace

std::optional<ApiResponse> Master::api_datos_(ApiCtx &c) {
  [[maybe_unused]] const bool get = c.get;
  [[maybe_unused]] const bool post = c.post;
  [[maybe_unused]] const std::string &path = c.path;
  [[maybe_unused]] const std::string &query = c.query;
  [[maybe_unused]] const WallTime &wall = c.wall;
  [[maybe_unused]] const uint32_t now_ms = c.now_ms;
  [[maybe_unused]] const JsonObjectConst &req = c.req;
  [[maybe_unused]] std::string &error = c.error;
  [[maybe_unused]] const auto save = [this, &c](const std::string &section) { this->api_save_(c, section); };
  [[maybe_unused]] const auto ok = [this, &c]() { return this->api_ok_(c); };
  if (get && path == "/cp/api/history") {
    bool p4 = false;
    query_param(query, "hours", &p4);
    if (!p4) query_param(query, "keys", &p4);
    if (!p4) query_param(query, "from", &p4);
    if (!p4) query_param(query, "to", &p4);
    if (p4) return this->history_data_(query, wall);
    uint64_t limit = 100, since = 0;
    const auto limit_text = query_param(query, "limit");
    const auto since_text = query_param(query, "since");
    if ((!limit_text.empty() && (!unsigned_number(limit_text, limit, 256) || limit == 0)) ||
        (!since_text.empty() && !unsigned_number(since_text, since, std::numeric_limits<int64_t>::max())))
      return this->error_(400, "limit o since inválido");
    const auto key = query_param(query, "key");
    JsonDocument doc;
    auto actions = doc["actions"].to<JsonArray>();
    auto starts = doc["starts"].to<JsonObject>();
    doc["capacity"] = 256;
    auto events = doc["events"].to<JsonArray>();
    for (auto it = this->recent_events_.rbegin(); it != this->recent_events_.rend(); ++it) {
      const auto &r = *it;
      if ((!key.empty() && r.id != key) || (!since_text.empty() &&
          (!r.time_valid || r.epoch_s < static_cast<int64_t>(since))) || events.size() >= limit) continue;
      auto e = events.add<JsonObject>(); e["id"] = r.id; e["value"] = r.value; e["cause"] = r.cause;
      e["source"] = "event"; e["observed"] = nullptr;
      if (r.time_valid) e["epoch"] = r.epoch_s; else e["epoch"] = nullptr;
    }
    for (auto it = this->history_.rbegin(); it != this->history_.rend(); ++it) {
      const auto &r = it->record;
      if ((!key.empty() && r.id != key) || (!since_text.empty() &&
          (!r.time_valid || r.epoch_s < static_cast<int64_t>(since)))) continue;
      if (r.value == "on" || r.value == "off")
        starts[r.id] = starts[r.id].as<int>() + (it->start ? 1 : 0);
      if (actions.size() >= limit) continue;
      auto a = actions.add<JsonObject>();
      a["id"] = r.id; a["value"] = r.value; a["cause"] = r.cause; a["start"] = it->start;
      a["source"] = "command";
      a["observed"] = nullptr;
      if (r.time_valid) {
        a["epoch"] = r.epoch_s;
        char clock[16]; snprintf(clock, sizeof(clock), " %02d:%02d:%02d", r.sec_of_day / 3600,
                                (r.sec_of_day / 60) % 60, r.sec_of_day % 60);
        a["local"] = phase_date(r.day) + clock;
      } else { a["epoch"] = nullptr; a["local"] = nullptr; }
    }
    return ApiResponse{200, to_json(doc)};
  }

  // ---- datos y hora ----
  if (get && path == "/cp/api/data") {
    JsonDocument doc;
    const std::string key = query_param(query, "key");
    if (key.empty()) {
      std::set<std::string> known;
      for (const auto &k : this->chart_.keys()) known.insert(k);
      bool requested_hours = false;
      const auto hours_text = query_param(query, "hours", &requested_hours);
      bool requested_from = false, requested_to = false;
      const auto from_text = query_param(query, "from", &requested_from);
      const auto to_text = query_param(query, "to", &requested_to);
      const bool explicit_range = requested_from || requested_to;
      if (explicit_range && (!requested_from || !requested_to || requested_hours))
        return this->error_(400, "from y to deben enviarse juntos y sin hours");
      if (explicit_range || requested_hours) {
        if (!explicit_range && hours_text != "6" && hours_text != "24" && hours_text != "168")
          return this->error_(400, "hours debe ser 6, 24 o 168");
        int64_t from = 0, to = 0, duration = 0;
        int32_t first_day = 0, last_day = 0;
        if (!wall.valid) return this->error_(409, "falta hora válida");
        const int64_t wall_local = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day;
        if ((wall.epoch_s > 0 && wall_local < std::numeric_limits<int64_t>::min() + wall.epoch_s) ||
            (wall.epoch_s < 0 && wall_local > std::numeric_limits<int64_t>::max() + wall.epoch_s))
          return this->error_(409, "hora Master fuera del rango representable");
        const int64_t offset = wall_local - wall.epoch_s;
        if (explicit_range) {
          if (!signed_number(from_text, from) || !signed_number(to_text, to) || from >= to || to > wall.epoch_s ||
              (from < 0 && to > std::numeric_limits<int64_t>::max() + from))
            return this->error_(400, "rango from/to inválido");
          duration = to - from;
          if (duration > 7 * kSecondsPerDay) return this->error_(400, "el rango supera 7 días");
          const auto local_day = [&](int64_t epoch, int32_t &day) {
            if ((offset > 0 && epoch > std::numeric_limits<int64_t>::max() - offset) ||
                (offset < 0 && epoch < std::numeric_limits<int64_t>::min() - offset)) return false;
            const int64_t local = epoch + offset;
            int64_t value = local / kSecondsPerDay;
            if (local % kSecondsPerDay < 0) --value;
            if (value < static_cast<int64_t>(std::numeric_limits<int32_t>::min()) + 146098 ||
                value > static_cast<int64_t>(std::numeric_limits<int32_t>::max()) - 719469) return false;
            day = static_cast<int32_t>(value);
            return true;
          };
          if (!local_day(from, first_day) || !local_day(to, last_day))
            return this->error_(400, "fecha fuera del calendario de archivos");
          if (first_day < std::numeric_limits<int32_t>::min() + 146100 ||
              last_day > std::numeric_limits<int32_t>::max() - 719470)
            return this->error_(400, "fecha fuera del calendario de archivos");
          first_day -= 2;
          last_day += 2;
          doc["range_mode"] = "explicit-v1";
          doc["from"] = from;
          doc["to"] = to;
        } else {
        duration = std::atoi(hours_text.c_str()) * 3600;
        from = wall.epoch_s - duration;
        to = wall.epoch_s;
        first_day = wall.day - static_cast<int32_t>((duration + kSecondsPerDay - 1 - wall.sec_of_day) / kSecondsPerDay);
        last_day = wall.day;
        }
        const auto read = [&](const std::string &line) {
          LogRecord r;
          if (!read_csv_record(line, offset, r) || r.kind != LogKind::SENSOR || !r.time_valid ||
              r.epoch_s < from || r.epoch_s > to) return;
          char *end = nullptr;
          const float value = std::strtof(r.value.c_str(), &end);
          if (end != r.value.c_str() && *end == '\0' && std::isfinite(value)) known.insert(r.id);
        };
        if (this->datalog_ != nullptr)
          for (int32_t day = first_day; day <= last_day; ++day) this->datalog_->read_day(day, read);
      }
      JsonArray keys = doc["keys"].to<JsonArray>();
      for (const auto &k : known) keys.add(k);
      JsonArray catalog = doc["catalog"].to<JsonArray>();
      for (const auto &row : chart_catalog(*this, this->room_settings_.id, this->room_settings_.point_names)) {
        JsonObject item = catalog.add<JsonObject>();
        item["key"] = row.key;
        item["point"] = row.point;
        item["variable"] = row.variable;
        item["label"] = row.label;
        item["unit"] = row.unit;
      }
    } else {
      doc["key"] = key;
      JsonArray samples = doc["samples"].to<JsonArray>();
      if (const auto *series = this->chart_.series(key)) {
        for (const auto &s : *series) {
          JsonArray pair = samples.add<JsonArray>();
          pair.add(s.epoch_s);
          pair.add(s.value);
          if (std::isfinite(s.min) && std::isfinite(s.max)) { pair.add(s.min); pair.add(s.max); pair.add(s.n); }
          else { pair.add(nullptr); pair.add(nullptr); pair.add(nullptr); }
        }
      }
    }
    return ApiResponse{200, to_json(doc)};
  }
  return std::nullopt;
}

}  // namespace cp
