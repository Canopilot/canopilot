// Consulta sincrónica por hours, keys o rango from/to sobre CSV y snapshots propios.

#include "history_query.h"
#include "api_json.h"
#include "config_json.h"
#include "output_duty.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>

namespace cp {

using namespace detail;

ApiResponse query_history(const HistoryQueryContext &context, const HistoryDayReader &read_day) {
  const auto &query = context.parameters;
  const auto &wall = context.wall;
  const auto error = [](int status, const std::string &message) {
    JsonDocument doc;
    doc["ok"] = false;
    doc["error"] = message;
    return ApiResponse{status, to_json(doc)};
  };
  const std::string hours_text = query_param(query, "hours");
  bool has_from = false, has_to = false, has_hours = false;
  const std::string from_text = query_param(query, "from", &has_from);
  const std::string to_text = query_param(query, "to", &has_to);
  query_param(query, "hours", &has_hours);
  const bool explicit_range = has_from || has_to;
  if (explicit_range && (!has_from || !has_to || has_hours))
    return error(400, "from y to deben enviarse juntos y sin hours");
  if (!explicit_range && hours_text != "6" && hours_text != "24" && hours_text != "168")
    return error(400, "hours debe ser 6, 24 o 168");
  if (!wall.valid) return error(409, "falta hora válida");
  const bool include_observed = query_param(query, "observed") == "1";
  const int hours = explicit_range ? 0 : std::atoi(hours_text.c_str());
  const int64_t duration = explicit_range ? 0 : hours * 3600;
  int64_t from = wall.epoch_s - duration;
  int64_t query_to = wall.epoch_s;
  int64_t width = duration / context.metadata.chart_samples;
  size_t bucket_count = context.metadata.chart_samples;
  if (explicit_range) {
    if (!signed_number(from_text, from) || !signed_number(to_text, query_to) || from >= query_to ||
        query_to > wall.epoch_s || (from < 0 && query_to > std::numeric_limits<int64_t>::max() + from))
      return error(400, "rango from/to inválido");
    const int64_t span = query_to - from;
    if (span > 7 * kSecondsPerDay) return error(400, "el rango supera 7 días");
    width = std::max<int64_t>(60, (span + static_cast<int64_t>(context.metadata.chart_samples) - 1) /
                                      static_cast<int64_t>(context.metadata.chart_samples));
    bucket_count = static_cast<size_t>((span + width - 1) / width);
  }
  const int64_t wall_local = static_cast<int64_t>(wall.day) * kSecondsPerDay + wall.sec_of_day;
  if ((wall.epoch_s > 0 && wall_local < std::numeric_limits<int64_t>::min() + wall.epoch_s) ||
      (wall.epoch_s < 0 && wall_local > std::numeric_limits<int64_t>::max() + wall.epoch_s))
    return error(409, "hora Master fuera del rango representable");
  const int64_t offset = wall_local - wall.epoch_s;
  int32_t first_day = wall.day - static_cast<int32_t>((duration + kSecondsPerDay - 1 - wall.sec_of_day) /
                                                      kSecondsPerDay);
  int32_t query_last_day = wall.day;
  if (explicit_range) {
    const auto local_day = [&](int64_t epoch, int32_t &day) {
      if ((offset > 0 && epoch > std::numeric_limits<int64_t>::max() - offset) ||
          (offset < 0 && epoch < std::numeric_limits<int64_t>::min() - offset)) return false;
      const int64_t local = epoch + offset;
      int64_t value = local / kSecondsPerDay;
      if (local % kSecondsPerDay < 0) --value;
      // civil_from_days performs signed 32-bit calendar arithmetic; keep its margins valid too.
      if (value < static_cast<int64_t>(std::numeric_limits<int32_t>::min()) + 146096 ||
          value > static_cast<int64_t>(std::numeric_limits<int32_t>::max()) - 719468) return false;
      day = static_cast<int32_t>(value);
      return true;
    };
    if (!local_day(from, first_day) || !local_day(query_to, query_last_day) ||
        first_day < std::numeric_limits<int32_t>::min() + 146100 ||
        query_last_day < std::numeric_limits<int32_t>::min() + 146096 ||
        query_last_day > std::numeric_limits<int32_t>::max() - 719471)
      return error(400, "fecha fuera del calendario de archivos");
  }
  // El offset histórico puede mover el día local un día hacia cada lado. El ancla diaria permite
  // encontrar el predecessor leyendo sólo el día previo al margen de la ventana.
  const int32_t first_file_day = first_day - (explicit_range ? 2 : 1);
  const int32_t last_file_day = query_last_day + (explicit_range ? 2 : 1);
  const int32_t context_first_file_day = explicit_range ? first_day - 4 : first_file_day - 1;
  const int32_t context_last_file_day = explicit_range ? query_last_day + 3 : last_file_day;

  struct Bucket {
    double sum{0};  // promedio legado (una fila pesa uno)
    double weighted_sum{0};
    double min{std::numeric_limits<double>::infinity()};
    double max{-std::numeric_limits<double>::infinity()};
    uint64_t weight{0};
    uint64_t n{0};
    uint64_t samples{0};
    uint32_t count{0};
    uint32_t coverage_mask{0};
    uint32_t derived_samples{0};
  };
  struct Series {
    std::vector<Bucket> buckets;
    const std::deque<ChartRing::Sample> *recent{nullptr};
    int64_t recent_min_epoch_s{0};
    int64_t recent_max_epoch_s{0};
    bool has_recent_finite{false};
  };
  struct ContextSnapshot {
    int64_t at{0};
    int32_t utc_offset_s{0};
    Phase phase;
    std::string value;
    std::string signature;
    uint64_t seq{0};
    bool ambiguous{false};
    bool boundary_ambiguous{false};
  };
  struct CycleStats {
    double weighted_sum{0};
    uint64_t weight{0};
    uint64_t n{0};
    uint64_t samples{0};
    double min{std::numeric_limits<double>::infinity()};
    double max{-std::numeric_limits<double>::infinity()};
  };
  struct CycleCoverage {
    // 2 bits/minuto: 0 sin cobertura, 1 día, 2 noche, 3 desconocido/ambiguo.
    std::array<uint32_t, 631> states{};
  };
  std::map<std::string, Series> series;
  const std::string keys = query_param(query, "keys");
  size_t pos = 0;
  while (pos < keys.size()) {
    const size_t comma = keys.find(',', pos);
    const std::string key = keys.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
    if (key.empty() || key.size() > 128) return error(400, "clave inválida");
    if (series.find(key) == series.end()) {
      if (series.size() == 16) return error(400, "máximo 16 claves");
      auto &s = series[key];
      s.buckets.resize(bucket_count);
      const auto recent = context.recent_series.find(key);
      if (recent != context.recent_series.end()) s.recent = &recent->second;
      if (s.recent != nullptr) {
        for (const auto &sample : *s.recent) {
          if (!std::isfinite(sample.value)) continue;
          if (!s.has_recent_finite) {
            s.recent_min_epoch_s = sample.epoch_s;
            s.recent_max_epoch_s = sample.epoch_s;
            s.has_recent_finite = true;
          } else {
            s.recent_min_epoch_s = std::min(s.recent_min_epoch_s, sample.epoch_s);
            s.recent_max_epoch_s = std::max(s.recent_max_epoch_s, sample.epoch_s);
          }
        }
      }
    }
    if (comma == std::string::npos) break;
    pos = comma + 1;
    if (pos == keys.size()) return error(400, "clave inválida");
  }
  bool stats_present = false;
  const std::string stats_text = query_param(query, "stats", &stats_present);
  if (stats_present && stats_text != "1" && stats_text != "0")
    return error(400, "stats debe ser 0 o 1");
  const bool include_stats = stats_text == "1";

  std::vector<const LogRecord *> recent_events;
  for (const auto &e : context.recent_events) recent_events.push_back(&e);
  if (include_observed) for (const auto &e : context.recent_observed) recent_events.push_back(&e);
  std::vector<const LogRecord *> context_events;
  if (include_stats) context_events = recent_events;
  std::sort(recent_events.begin(), recent_events.end(), [](const LogRecord *a, const LogRecord *b) {
    return a->epoch_s < b->epoch_s;
  });
  if (include_stats) {
    std::stable_sort(context_events.begin(), context_events.end(), [](const LogRecord *a, const LogRecord *b) {
      return a->epoch_s < b->epoch_s;
    });
  }

  std::vector<ContextSnapshot> contexts;
  const auto add_context = [&](const LogRecord &record) {
    if (!record.time_valid || record.kind != LogKind::EVENT || record.id != "analysis_context" ||
        record.epoch_s > query_to + 60 || record.epoch_s < from - 2 * kSecondsPerDay)
      return;
    JsonDocument saved;
    if (deserializeJson(saved, record.value) || !saved["v"].is<int>() || saved["v"].as<int>() != 1 ||
        !saved["utc_offset_s"].is<int64_t>() || !saved["phase"].is<JsonObjectConst>() ||
        !saved["controllers"].is<JsonObjectConst>() ||
        !saved["controllers"]["controllers"].is<JsonArrayConst>())
      return;
    const int64_t offset_s = saved["utc_offset_s"].as<int64_t>();
    if (offset_s < -kSecondsPerDay || offset_s > kSecondsPerDay) return;
    Phase phase;
    std::string error;
    // Son objetivos efectivos y la cuantización de un intermedio puede llevar el VPD a cero.
    if (!read_phase(saved["phase"].as<JsonObjectConst>(), phase, error, true)) return;
    for (const auto &existing : contexts)
      if (existing.at == record.epoch_s && existing.value == record.value) return;
    uint64_t seq = 0;
    if (!saved["seq"].isNull()) {
      if (!saved["seq"].is<uint64_t>() || saved["seq"].as<uint64_t>() == 0) return;
      seq = saved["seq"].as<uint64_t>();
    }
    saved.remove("seq");
    const std::string signature = to_json(saved);
    contexts.push_back(ContextSnapshot{record.epoch_s, static_cast<int32_t>(offset_s), std::move(phase),
                                       record.value, signature, seq, false});
  };
  if (include_stats && read_day) {
    for (int32_t day = context_first_file_day; day <= context_last_file_day; ++day) {
      read_day(day, [&](const std::string &line) {
        LogRecord record;
        if (read_csv_record(line, offset, record)) add_context(record);
      });
    }
  }
  if (include_stats)
    for (const auto *record : context_events) add_context(*record);
  std::stable_sort(contexts.begin(), contexts.end(), [](const ContextSnapshot &a, const ContextSnapshot &b) {
    return a.at != b.at ? a.at < b.at : a.seq < b.seq;
  });
  // Un empate legado contradictorio no demuestra cuál fue el contexto efectivo.
  for (size_t begin = 0; begin < contexts.size();) {
    size_t end = begin + 1;
    bool ambiguous = false;
    while (end < contexts.size() && contexts[end].at == contexts[begin].at && contexts[end].seq == contexts[begin].seq) {
      ambiguous = ambiguous || contexts[end].signature != contexts[begin].signature;
      ++end;
    }
    for (size_t i = begin; i < end; ++i) contexts[i].ambiguous = ambiguous;
    begin = end;
  }
  // Los registros sólo conservan segundos. Si los snapshots de un segundo
  // describen una transición (incluso A→B→A), no se puede ordenar una muestra
  // de ese mismo segundo respecto de ella. Snapshots con la misma firma no
  // introducen una frontera nueva.
  for (size_t begin = 0; begin < contexts.size();) {
    size_t end = begin + 1;
    while (end < contexts.size() && contexts[end].at == contexts[begin].at) ++end;
    bool boundary_ambiguous = false;
    const std::string *prior_signature = begin == 0 ? nullptr : &contexts[begin - 1].signature;
    for (size_t i = begin; i < end; ++i) {
      if ((prior_signature != nullptr && contexts[i].signature != *prior_signature) ||
          contexts[i].signature != contexts[begin].signature)
        boundary_ambiguous = true;
    }
    if (boundary_ambiguous)
      for (size_t i = begin; i < end; ++i) contexts[i].boundary_ambiguous = true;
    begin = end;
  }
  std::vector<ContextSnapshot> response_contexts;
  if (include_stats) {
    const ContextSnapshot *predecessor = nullptr;
    for (const auto &context : contexts) {
      if (context.at < from) predecessor = &context;
      if (context.at >= from && context.at <= query_to) response_contexts.push_back(context);
    }
    if (predecessor != nullptr) response_contexts.insert(response_contexts.begin(), *predecessor);
  }

  const auto context_at = [&](int64_t epoch) -> const ContextSnapshot * {
    const auto it = std::upper_bound(contexts.begin(), contexts.end(), epoch,
        [](int64_t value, const ContextSnapshot &context) { return value < context.at; });
    return it == contexts.begin() ? nullptr : &*std::prev(it);
  };
  const auto phase_cycle = [&](const ContextSnapshot *context, int64_t epoch) {
    if (context == nullptr || context->ambiguous ||
        (context->boundary_ambiguous && epoch == context->at)) return DutyCycle::UNKNOWN;
    int32_t local_sec = static_cast<int32_t>((epoch + context->utc_offset_s) % kSecondsPerDay);
    if (local_sec < 0) local_sec += kSecondsPerDay;
    const LightSchedule schedule{context->phase.lights_on_minute, context->phase.light_minutes};
    return schedule_is_on(schedule, local_sec) ? DutyCycle::DAY : DutyCycle::NIGHT;
  };
  const auto classify_sample = [&](int64_t epoch, uint32_t n, bool aggregate) {
    const ContextSnapshot *context = context_at(epoch);
    const DutyCycle start = phase_cycle(context, epoch);
    if (start == DutyCycle::UNKNOWN || !aggregate || n == 0) return start;
    const int64_t end = epoch + 60;
    for (const auto &next : contexts)
      if (next.at > epoch && next.at < end && (next.ambiguous || next.signature != context->signature))
        return DutyCycle::UNKNOWN;
    if (phase_cycle(context_at(end - 1), end - 1) != start) return DutyCycle::UNKNOWN;
    return start;
  };

  std::map<std::string, std::array<CycleStats, 3>> cycle_stats;
  std::map<std::string, CycleCoverage> cycle_coverage;
  const auto floor_minute = [](int64_t epoch) {
    int64_t minute = epoch / 60;
    if (epoch % 60 < 0) --minute;
    return minute;
  };
  const auto add_sample = [&](Series &s, const std::string &key, int64_t epoch, float value,
                              float min, float max, uint32_t n, bool aggregate,
                              bool add_legacy_sample, bool add_stats_sample) {
    const size_t bucket = std::min(bucket_count - 1, static_cast<size_t>((epoch - from) / width));
    auto &target = s.buckets[bucket];
    if (add_legacy_sample) {
      target.sum += value;
      ++target.count;
    }
    if (!include_stats || !add_stats_sample) return;
    const uint64_t receptions = aggregate ? n : 1U;
    const uint64_t weight = aggregate && n > 0 ? n : 1U;
    const double sample_min = std::isfinite(min) ? min : value;
    const double sample_max = std::isfinite(max) ? max : value;
    target.weighted_sum += static_cast<double>(value) * weight;
    target.weight += weight;
    target.n += receptions;
    ++target.samples;
    target.min = std::min(target.min, sample_min);
    target.max = std::max(target.max, sample_max);
    const int64_t minute = floor_minute(epoch);
    if (aggregate && n > 0) {
      const int64_t minute_start = minute * 60;
      const int64_t overlap_start = std::max(from, minute_start);
      const int64_t overlap_end = std::min(query_to, minute_start + 60);
      if (overlap_end > overlap_start) {
        const size_t first_bucket = static_cast<size_t>((overlap_start - from) / width);
        const size_t last_bucket = static_cast<size_t>((overlap_end - 1 - from) / width);
        for (size_t covered = first_bucket; covered <= last_bucket && covered < bucket_count; ++covered) {
          const int64_t bucket_start = from + static_cast<int64_t>(covered) * width;
          const int64_t base_minute = floor_minute(bucket_start);
          const int64_t bit = minute - base_minute + 1;
          if (bit >= 0 && bit < 32) s.buckets[covered].coverage_mask |= uint32_t{1} << bit;
        }
      }
    }
    if (aggregate && n == 0) ++target.derived_samples;
    const DutyCycle cycle = classify_sample(epoch, n, aggregate);
    const size_t index = cycle == DutyCycle::DAY ? 0U : cycle == DutyCycle::NIGHT ? 1U : 2U;
    CycleStats &total = cycle_stats[key][index];
    total.weighted_sum += static_cast<double>(value) * weight;
    total.weight += weight;
    total.n += receptions;
    ++total.samples;
    total.min = std::min(total.min, sample_min);
    total.max = std::max(total.max, sample_max);
    if (aggregate && n > 0) {
      const int64_t query_minute = floor_minute(from);
      const int64_t bit = minute - query_minute;
      if (bit >= 0 && bit <= 10080) {
        CycleCoverage &coverage = cycle_coverage[key];
        const size_t word = static_cast<size_t>(bit) / 16U;
        const size_t shift = (static_cast<size_t>(bit) % 16U) * 2U;
        const uint32_t old_state = (coverage.states[word] >> shift) & 3U;
        const uint32_t new_state = static_cast<uint32_t>(index + 1U);
        const uint32_t state = old_state == 0 ? new_state : old_state == new_state ? old_state : 3U;
        coverage.states[word] = (coverage.states[word] & ~(3U << shift)) | (state << shift);
      }
    }
  };
  JsonDocument doc;
  if (!explicit_range) doc["hours"] = hours;
  doc["from"] = from;
  doc["to"] = query_to;
  doc["bucket_s"] = width;
  // Cada cuánto guarda el historial una muestra (no el balde de dibujo): la web lo dice mientras junta muestras.
  doc["sample_s"] = kSensorLogEveryMs / 1000U;
  if (explicit_range) doc["range_mode"] = "explicit-v1";
  std::string result = to_json(doc);
  result.pop_back();
  result += ",\"events\":[";
  bool first_event = true;
  const auto add_event = [&](const LogRecord &r) {
    if (r.id == "analysis_context" || r.id == "master") return;  // «master,arranque» es para el informe, no para el gráfico
    // Serializa directamente al cuerpo final: no retiene un árbol JSON de 7 días de eventos.
    if (!first_event) result += ',';
    first_event = false;
    doc.clear();
    auto tuple = doc.to<JsonArray>();
    tuple.add(r.epoch_s); tuple.add(r.id); tuple.add(r.value); tuple.add(r.cause);
    tuple.add(r.kind == LogKind::ACTION ? "command" : r.kind == LogKind::STATE ? "observed" : "event");
    if (r.kind == LogKind::STATE && (r.value == "on" || r.value == "off")) tuple.add(r.value == "on");
    else tuple.add(nullptr);  // Una orden/evento no prueba el estado observado.
    result += to_json(doc);
  };
  const auto in_range = [&](const LogRecord &r) {
    return r.time_valid && r.epoch_s >= from && r.epoch_s <= query_to;
  };
  const auto read = [&](const std::string &line) {
    LogRecord r;
    if (!read_csv_record(line, offset, r) || !in_range(r)) return;
    if (r.kind == LogKind::SENSOR) {
      const auto it = series.find(r.id);
      if (it == series.end()) return;
      const Series &s = it->second;
      const auto *ring = s.recent;
      if (ring != nullptr && s.has_recent_finite && r.epoch_s >= s.recent_min_epoch_s &&
          r.epoch_s <= s.recent_max_epoch_s &&
          std::any_of(ring->begin(), ring->end(), [&](const ChartRing::Sample &sample) {
            return sample.epoch_s == r.epoch_s && std::isfinite(sample.value);
          })) return;
      char *end = nullptr;
      const float value = std::strtof(r.value.c_str(), &end);
      if (end == r.value.c_str() || *end != '\0' || !std::isfinite(value)) return;
      // Una muestra con la misma hora en RAM ya salió por el prefiltro de arriba (add_sample con ambos
      // flags en false no agregaba nada), así que no se recorre el ring otra vez.
      // La RAM tiene la misma prioridad en el gráfico y en las estadísticas.
      add_sample(it->second, r.id, r.epoch_s, value, r.min, r.max, r.n, r.aggregate,
                 true, true);
    } else if (r.kind == LogKind::ACTION || r.kind == LogKind::EVENT ||
               (include_observed && r.kind == LogKind::STATE)) {
      // Evita duplicar el append persistido de una acción/evento todavía en RAM.
      for (const auto *e : recent_events)
        if (e->time_valid && e->kind == r.kind && e->epoch_s == r.epoch_s && e->id == r.id &&
            e->value == r.value && e->cause == r.cause) return;
      add_event(r);
    }
  };
  if (read_day)
    for (int32_t day = first_file_day; day <= last_file_day; ++day) read_day(day, read);
  for (const auto *e : recent_events) if (in_range(*e)) add_event(*e);
  const auto coverage_seconds = [](uint32_t mask, int64_t base_minute, int bit_minute_offset,
                                   int64_t clip_start, int64_t clip_end) {
    uint64_t seconds = 0;
    for (int bit = 0; bit < 32; ++bit) {
      if ((mask & (uint32_t{1} << bit)) == 0) continue;
      const int64_t minute_start = (base_minute + bit - bit_minute_offset) * 60;
      const int64_t overlap_start = std::max(clip_start, minute_start);
      const int64_t overlap_end = std::min(clip_end, minute_start + 60);
      if (overlap_end > overlap_start) seconds += static_cast<uint64_t>(overlap_end - overlap_start);
    }
    return seconds;
  };
  // El punto exacto `to` se incluye como muestra, pero el intervalo temporal de cobertura
  // termina en `to`: no suma un segundo ficticio después del borde.
  const int64_t selected_end = query_to;
  result += "],\"series\":{";
  bool first_series = true;
  for (auto &entry : series) {
    auto &s = entry.second;
    if (s.recent != nullptr)
      for (const auto &sample : *s.recent) {
        if (sample.epoch_s < from || sample.epoch_s > query_to || !std::isfinite(sample.value)) continue;
        const bool aggregate = std::isfinite(sample.min) && std::isfinite(sample.max);
        add_sample(s, entry.first, sample.epoch_s, sample.value, sample.min, sample.max, sample.n,
                   aggregate, true, true);
      }
    if (!first_series) result += ',';
    first_series = false;
    doc.clear();
    doc.set(entry.first);
    result += to_json(doc);
    result += ":[";
    bool first_sample = true;
    for (size_t i = 0; i < s.buckets.size(); ++i) {
      const auto &bucket = s.buckets[i];
      if (bucket.count == 0) continue;
      if (!first_sample) result += ',';
      first_sample = false;
      doc.clear();
      auto pair = doc.to<JsonArray>();
      pair.add(from + static_cast<int64_t>(i) * width);
      const double average = include_stats ? bucket.weighted_sum / bucket.weight : bucket.sum / bucket.count;
      pair.add(average);
      if (include_stats) {
        pair.add(bucket.min);
        pair.add(bucket.max);
        pair.add(bucket.n);
        pair.add(bucket.samples);
        const int64_t bucket_start = from + static_cast<int64_t>(i) * width;
        const int64_t bucket_end = std::min(selected_end, bucket_start + width);
        const int64_t base_minute = floor_minute(bucket_start);
        pair.add(coverage_seconds(bucket.coverage_mask, base_minute, 1,
                                  std::max(from, bucket_start), bucket_end));
        pair.add(bucket.weight);
        pair.add(bucket.derived_samples);
      }
      result += to_json(doc);
    }
    result += ']';
  }
  result += '}';
  if (include_stats) {
    result += ",\"contexts\":[";
    for (size_t i = 0; i < response_contexts.size(); ++i) {
      if (i != 0) result += ',';
      JsonDocument saved, item;
      if (deserializeJson(saved, response_contexts[i].value)) continue;
      JsonObject object = item.to<JsonObject>();
      object["at"] = response_contexts[i].at;
      object["utc_offset_s"] = response_contexts[i].utc_offset_s;
      if (response_contexts[i].ambiguous) object["ambiguous"] = true;
      if (response_contexts[i].boundary_ambiguous) object["boundary_ambiguous"] = true;
      object["phase"].set(saved["phase"]);
      object["controllers"].set(saved["controllers"]);
      result += to_json(item);
    }
    result += "],\"cycle_stats\":{";
    bool first_key = true;
    constexpr const char *cycle_names[] = {"day", "night", "unknown"};
    for (const auto &entry : series) {
      if (!first_key) result += ',';
      first_key = false;
      JsonDocument key_doc;
      key_doc.set(entry.first);
      result += to_json(key_doc);
      result += ":{";
      const auto totals_it = cycle_stats.find(entry.first);
      for (size_t i = 0; i < 3; ++i) {
        if (i != 0) result += ',';
        JsonDocument name_doc;
        name_doc.set(cycle_names[i]);
        result += to_json(name_doc);
        result += ':';
        JsonDocument values;
        JsonObject object = values.to<JsonObject>();
        const CycleStats empty;
        const CycleStats &total = totals_it == cycle_stats.end() ? empty : totals_it->second[i];
        if (total.samples == 0) {
          object["avg"] = nullptr;
          object["min"] = nullptr;
          object["max"] = nullptr;
        } else {
          object["avg"] = total.weighted_sum / total.weight;
          object["min"] = total.min;
          object["max"] = total.max;
        }
        object["n"] = total.n;
        object["samples"] = total.samples;
        uint64_t coverage = 0;
        const int64_t base_minute = floor_minute(from);
        const auto coverage_it = cycle_coverage.find(entry.first);
        if (coverage_it != cycle_coverage.end()) {
          for (size_t minute = 0; minute <= 10080; ++minute) {
            const size_t word = minute / 16U;
            const size_t shift = (minute % 16U) * 2U;
            const uint32_t state = (coverage_it->second.states[word] >> shift) & 3U;
            if (state != i + 1U) continue;
            const int64_t minute_start = (base_minute + static_cast<int64_t>(minute)) * 60;
            const int64_t overlap_start = std::max(from, minute_start);
            const int64_t overlap_end = std::min(selected_end, minute_start + 60);
            if (overlap_end > overlap_start) coverage += static_cast<uint64_t>(overlap_end - overlap_start);
          }
        }
        object["coverage_s"] = coverage;
        result += to_json(values);
      }
      result += '}';
    }
    result += "},\"selection_stats\":{";
    first_key = true;
    for (const auto &entry : series) {
      if (!first_key) result += ',';
      first_key = false;
      JsonDocument key_doc;
      key_doc.set(entry.first);
      result += to_json(key_doc);
      result += ':';
      CycleStats total;
      const auto totals_it = cycle_stats.find(entry.first);
      if (totals_it != cycle_stats.end()) {
        for (const auto &cycle : totals_it->second) {
          total.weighted_sum += cycle.weighted_sum;
          total.weight += cycle.weight;
          total.n += cycle.n;
          total.samples += cycle.samples;
          total.min = std::min(total.min, cycle.min);
          total.max = std::max(total.max, cycle.max);
        }
      }
      uint64_t derived_samples = 0;
      for (const auto &bucket : entry.second.buckets) derived_samples += bucket.derived_samples;
      uint64_t coverage = 0;
      const int64_t base_minute = floor_minute(from);
      const auto coverage_it = cycle_coverage.find(entry.first);
      if (coverage_it != cycle_coverage.end()) {
        for (size_t minute = 0; minute <= 10080; ++minute) {
          const size_t word = minute / 16U;
          const size_t shift = (minute % 16U) * 2U;
          const uint32_t state = (coverage_it->second.states[word] >> shift) & 3U;
          if (state == 0) continue;
          const int64_t minute_start = (base_minute + static_cast<int64_t>(minute)) * 60;
          const int64_t overlap_start = std::max(from, minute_start);
          const int64_t overlap_end = std::min(selected_end, minute_start + 60);
          if (overlap_end > overlap_start) coverage += static_cast<uint64_t>(overlap_end - overlap_start);
        }
      }
      JsonDocument values;
      JsonObject object = values.to<JsonObject>();
      if (total.samples == 0) {
        object["avg"] = nullptr;
        object["min"] = nullptr;
        object["max"] = nullptr;
      } else {
        object["avg"] = total.weighted_sum / total.weight;
        object["min"] = total.min;
        object["max"] = total.max;
      }
      object["n"] = total.n;
      object["samples"] = total.samples;
      object["coverage_s"] = coverage;
      object["weight"] = total.weight;
      object["derived_samples"] = derived_samples;
      result += to_json(values);
    }
    result += '}';
  }
  result += '}';
  return ApiResponse{200, std::move(result)};
}

}  // namespace cp
