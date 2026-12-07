// Master prepara un snapshot propio; la consulta sigue siendo sincrónica.
#include "master.h"
#include "master_internal.h"
#include "history_query.h"

namespace cp {

HistoryQueryContext Master::history_snapshot_(const std::string &query, const WallTime &wall) const {
  HistoryQueryContext context;
  context.parameters = query;
  context.wall = wall;
  context.metadata = {kChartSamples};
  // Copiar sólo las series pedidas, hasta el límite vigente. El servicio conserva toda la validación
  // y su precedencia de errores; preparar el snapshot no modifica parámetros ni descarta errores.
  const std::string keys = detail::query_param(query, "keys");
  size_t pos = 0;
  while (pos < keys.size() && context.recent_series.size() < 16) {
    const size_t comma = keys.find(',', pos);
    const std::string key = keys.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos);
    if (const auto *samples = this->chart_.series(key)) context.recent_series.emplace(key, *samples);
    if (comma == std::string::npos) break;
    pos = comma + 1;
  }
  context.recent_events.reserve(this->history_.size() + this->recent_events_.size());
  for (const auto &action : this->history_) context.recent_events.push_back(action.record);
  for (const auto &event : this->recent_events_) context.recent_events.push_back(event);
  if (detail::query_param(query, "observed") == "1")
    context.recent_observed.assign(this->recent_observed_.begin(), this->recent_observed_.end());
  return context;
}

std::optional<HistoryQueryContext> Master::prepare_history(const std::string &query, const WallTime &wall_in,
                                                        uint32_t now_ms) {
  bool requested = false;
  for (const char *key : {"hours", "keys", "from", "to"}) {
    detail::query_param(query, key, &requested);
    if (requested) break;
  }
  if (!requested) return std::nullopt;
  // Mismos efectos de api(GET history), todos antes de cruzar al worker de lectura.
  const WallTime wall = this->effective_wall_(wall_in, now_ms);
  this->capture_analysis_context_(wall, now_ms);
  this->last_wall_ = wall; this->last_now_ms_ = now_ms;
  this->update_shortcut_(wall, now_ms);
  auto context = this->history_snapshot_(query, wall);
  if (this->shortcut_active_(wall, now_ms) && this->room_.normal_levels() != this->shortcut_normal_levels_)
    this->save_shortcut_();
  this->capture_analysis_context_(wall, now_ms);
  return context;
}

ApiResponse Master::history_data_(const std::string &query, const WallTime &wall) {
  const auto context = this->history_snapshot_(query, wall);
  // Captura el backend, nunca Master; el servicio sólo recibe una capacidad de lectura y no la retiene.
  DataLog *const datalog = this->datalog_;
  const HistoryDayReader read_day = datalog == nullptr ? HistoryDayReader{} : HistoryDayReader{
      [datalog](int32_t day, const DataLog::ReadCallback &read) { return datalog->read_day(day, read); }};
  return query_history(context, read_day);
}

}  // namespace cp
