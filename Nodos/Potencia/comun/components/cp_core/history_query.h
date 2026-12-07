// Consulta histórica sin estado vivo. El contexto posee sus datos y puede sobrevivir a Master.
#pragma once
#include "api_response.h"
#include "datalog.h"

namespace cp {
struct HistoryQueryMetadata {
  size_t chart_samples{kChartSamples};  // resolución del gráfico, preparada por el llamador
};

struct HistoryQueryContext {
  std::string parameters;
  WallTime wall;
  HistoryQueryMetadata metadata;
  std::map<std::string, std::deque<ChartRing::Sample>> recent_series;
  std::vector<LogRecord> recent_events;  // órdenes seguidas de eventos: conserva el orden de empate legado
  std::vector<LogRecord> recent_observed;
};

// Capacidad explícita de lectura CSV; llamada sincrónica, no se retiene ni se captura el contexto.
// false conserva la semántica de DataLog::read_day: día ausente/lectura no disponible.
using HistoryDayReader = std::function<bool(int32_t, const DataLog::ReadCallback &)>;
ApiResponse query_history(const HistoryQueryContext &context, const HistoryDayReader &read_day);
}  // namespace cp
