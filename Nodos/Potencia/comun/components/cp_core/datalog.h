// Datos del master: una línea CSV por registro, un archivo
// por día, y un ring chico en RAM para el gráfico corto de la web.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cmath>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "clock.h"
#include "io.h"

namespace cp {

// Por defecto: los sensores se registran cada 60 s.
constexpr uint32_t kSensorLogEveryMs = 60000;
// Gráfico corto: 6 h a una muestra por minuto por sensor.
constexpr size_t kChartSamples = 360;

struct CivilDate {
  int32_t year;
  uint32_t month;
  uint32_t day;
};

// Fecha civil de un número de día desde 1970-01-01 (Howard Hinnant).
CivilDate civil_from_days(int32_t days);

constexpr const char *kCsvHeader = "ts,room,kind,id,value,cause,min,max,n";

// Timestamp ISO 8601 con offset obtenido de día/segundo local menos epoch UTC. Sin hora válida,
// ts queda vacío. Los campos con coma, comillas o salto de línea van entre comillas.
std::string csv_line(const LogRecord &record, const std::string &room);

// "/sd/cp/2026-09-13.csv"
std::string daily_file_name(int32_t day, const std::string &dir = "/sd/cp");
// Sin hora se conserva el registro con ts vacío; nunca se inventa una fecha.
std::string record_file_name(const LogRecord &record, const std::string &dir = "/sd/cp");

// Lector compartido por PC y SD: un registro a la vez. El límite contempla auditorías de config completas.
constexpr size_t kCsvRecordMaxBytes = 256 * 1024;
// Soporta campos CSV entre comillas (incluidos saltos de línea) y descarta la cola incompleta.
bool stream_csv_file(const std::string &path, const DataLog::ReadCallback &callback);
// Antes del primer append al archivo: invalida y separa una cola sin terminar; no modifica filas completas.
bool prepare_csv_append(const std::string &path);
// Se leen 6 columnas viejas o 9 nuevas. utc_offset_s sólo se aplica al timestamp viejo sin zona.
// false para header, ts vacío, fecha inválida o CSV corrupto.
bool read_csv_record(const std::string &line, int64_t utc_offset_s, LogRecord &record);

const char *to_string(LogKind kind);

class ChartRing {
 public:
  explicit ChartRing(size_t capacity = kChartSamples) : capacity_(capacity) {}

  struct Sample {
    int64_t epoch_s;
    float value;
    float min{NAN};
    float max{NAN};
    uint32_t n{0};  // con min/max finitos: snapshot derivado, sin recepciones
  };

  void add(const std::string &key, int64_t epoch_s, float value, float min = NAN, float max = NAN, uint32_t n = 0);
  const std::deque<Sample> *series(const std::string &key) const;
  std::vector<std::string> keys() const;

 private:
  size_t capacity_;
  std::map<std::string, std::deque<Sample>> series_;
};

}  // namespace cp
