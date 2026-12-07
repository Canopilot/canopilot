#include "datalog.h"

#include <cstdio>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "profile.h"

namespace cp {

CivilDate civil_from_days(int32_t days) {
  days += 719468;
  const int32_t era = (days >= 0 ? days : days - 146096) / 146097;
  const uint32_t doe = static_cast<uint32_t>(days - era * 146097);
  const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int32_t y = static_cast<int32_t>(yoe) + era * 400;
  const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const uint32_t mp = (5 * doy + 2) / 153;
  const uint32_t d = doy - (153 * mp + 2) / 5 + 1;
  const uint32_t m = mp < 10 ? mp + 3 : mp - 9;
  return CivilDate{y + (m <= 2 ? 1 : 0), m, d};
}

const char *to_string(LogKind kind) {
  switch (kind) {
    case LogKind::SENSOR:
      return "sensor";
    case LogKind::STATE:
      return "state";
    case LogKind::EVENT:
      return "event";
    case LogKind::ACTION:
      return "action";
  }
  return "?";
}

namespace {

std::string csv_field(const std::string &s) {
  if (s.find_first_of(",\"\n\r") == std::string::npos)
    return s;
  std::string out = "\"";
  for (char c : s) {
    if (c == '"')
      out.push_back('"');
    out.push_back(c);
  }
  out.push_back('"');
  return out;
}

}  // namespace

std::string csv_line(const LogRecord &record, const std::string &room) {
  std::string ts;
  if (record.time_valid) {
    const CivilDate date = civil_from_days(record.day);
    const int64_t offset = static_cast<int64_t>(record.day) * kSecondsPerDay + record.sec_of_day - record.epoch_s;
    const auto zone_minutes = static_cast<unsigned>(std::abs(offset) / 60);
    char buf[64];
    snprintf(buf, sizeof(buf), "%04d-%02u-%02uT%02d:%02d:%02d%c%02u:%02u", static_cast<int>(date.year),
             static_cast<unsigned>(date.month), static_cast<unsigned>(date.day), static_cast<int>(record.sec_of_day / 3600),
             static_cast<int>((record.sec_of_day / 60) % 60), static_cast<int>(record.sec_of_day % 60),
             offset < 0 ? '-' : '+', zone_minutes / 60, zone_minutes % 60);
    ts = buf;
  }
  std::string stats = ",,,";
  if (record.aggregate) {
    char buf[96];
    snprintf(buf, sizeof(buf), ",%.7g,%.7g,%u", static_cast<double>(record.min),
             static_cast<double>(record.max), static_cast<unsigned>(record.n));
    stats = buf;
  }
  return ts + "," + csv_field(room) + "," + to_string(record.kind) + "," + csv_field(record.id) + "," +
         csv_field(record.value) + "," + csv_field(record.cause) + stats;
}

std::string daily_file_name(int32_t day, const std::string &dir) {
  const CivilDate date = civil_from_days(day);
  char buf[24];
  snprintf(buf, sizeof(buf), "/%04d-%02u-%02u.csv", static_cast<int>(date.year), static_cast<unsigned>(date.month),
           static_cast<unsigned>(date.day));
  return dir + buf;
}

bool prepare_csv_append(const std::string &path) {
  FILE *file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) return errno == ENOENT;
  bool quoted = false, oversized = false, tail = false;
  size_t bytes = 0;
  int c;
  while ((c = std::fgetc(file)) != EOF) {
    if (c == '\n' && (!quoted || oversized)) {
      quoted = false; oversized = false; tail = false; bytes = 0;
    } else {
      tail = true;
      if (!oversized) {
        if (c == '"') quoted = !quoted;
        if (++bytes > kCsvRecordMaxBytes) oversized = true;
      }
    }
  }
  bool ok = !std::ferror(file);
  if (std::fclose(file) != 0) ok = false;
  if (!ok || !tail) return ok;
  file = std::fopen(path.c_str(), "ab");
  if (file == nullptr) return false;
  // Cierra cualquier campo abierto y agrega mas columnas que el formato admite:
  // la fila incompleta sigue descartada, aunque le faltara solamente el newline.
  ok = std::fprintf(file, "%s,,,,,,,,,,\n", quoted && !oversized ? "\"" : "") >= 0;
  if (std::fclose(file) != 0) ok = false;
  return ok;
}

bool stream_csv_file(const std::string &path, const DataLog::ReadCallback &callback) {
  FILE *file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) return false;
  std::string line;
  bool quoted = false, oversized = false;
  int c;
  while ((c = std::fgetc(file)) != EOF) {
    if (c == '\n' && (!quoted || oversized)) {
      if (!oversized) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        callback(line);
      }
      line.clear(); quoted = false; oversized = false;
    } else if (!oversized) {
      if (c == '"') quoted = !quoted;
      if (line.size() < kCsvRecordMaxBytes) line.push_back(static_cast<char>(c));
      else { line.clear(); oversized = true; }
    }
  }
  // Sin newline, el último append puede no haber terminado: nunca se interpreta.
  const bool ok = !std::ferror(file);
  std::fclose(file);
  return ok;
}

bool read_csv_record(const std::string &line, int64_t utc_offset_s, LogRecord &record) {
  std::vector<std::string> fields;
  size_t pos = 0;
  while (true) {
    if (fields.size() == 9) return false;
    std::string field;
    if (pos < line.size() && line[pos] == '"') {
      ++pos;
      bool closed = false;
      while (pos < line.size()) {
        const char c = line[pos++];
        if (c != '"') field.push_back(c);
        else if (pos < line.size() && line[pos] == '"') { field.push_back('"'); ++pos; }
        else { closed = true; break; }
      }
      if (!closed || (pos < line.size() && line[pos] != ',')) return false;
    } else {
      while (pos < line.size() && line[pos] != ',') {
        if (line[pos] == '"' || line[pos] == '\n' || line[pos] == '\r') return false;
        field.push_back(line[pos++]);
      }
    }
    fields.push_back(std::move(field));
    if (pos == line.size()) break;
    ++pos;
  }
  if ((fields.size() != 6 && fields.size() != 9) || fields[3].empty()) return false;
  const auto &ts = fields[0];
  const bool legacy = ts.size() == 19 && ts[10] == ' ';
  if (!legacy && !((ts.size() == 25 || (ts.size() == 20 && ts[19] == 'Z')) && ts[10] == 'T')) return false;
  for (size_t i = 0; i < 19; ++i) {
    const char separator = i == 4 || i == 7 ? '-' : i == 10 ? (legacy ? ' ' : 'T') : i == 13 || i == 16 ? ':' : 0;
    if (separator ? ts[i] != separator : ts[i] < '0' || ts[i] > '9') return false;
  }
  const auto number = [&](size_t start, size_t length) {
    int n = 0;
    for (size_t i = start; i < start + length; ++i) n = n * 10 + ts[i] - '0';
    return n;
  };
  const int year = number(0, 4), month = number(5, 2), day = number(8, 2);
  if (!legacy) {
    utc_offset_s = 0;
    if (ts.size() == 25) {
      if ((ts[19] != '+' && ts[19] != '-') || ts[22] != ':' ||
          ts[20] < '0' || ts[20] > '9' || ts[21] < '0' || ts[21] > '9' ||
          ts[23] < '0' || ts[23] > '9' || ts[24] < '0' || ts[24] > '9') return false;
      const int zh = number(20, 2), zm = number(23, 2);
      if (zh > 23 || zm > 59) return false;
      utc_offset_s = (zh * 3600 + zm * 60) * (ts[19] == '-' ? -1 : 1);
    }
  }
  const int hour = number(11, 2), minute = number(14, 2), second = number(17, 2);
  if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31 ||
      hour > 23 || minute > 59 || second > 59) return false;
  const int32_t local_day = days_from_civil(year, month, day);
  const auto date = civil_from_days(local_day);
  if (date.year != year || date.month != static_cast<unsigned>(month) ||
      date.day != static_cast<unsigned>(day)) return false;
  LogKind kind;
  if (fields[2] == "sensor") kind = LogKind::SENSOR;
  else if (fields[2] == "state") kind = LogKind::STATE;
  else if (fields[2] == "event") kind = LogKind::EVENT;
  else if (fields[2] == "action") kind = LogKind::ACTION;
  else return false;
  record = LogRecord{};
  record.time_valid = true;
  record.day = local_day;
  record.sec_of_day = hour * 3600 + minute * 60 + second;
  record.epoch_s = static_cast<int64_t>(local_day) * kSecondsPerDay + record.sec_of_day - utc_offset_s;
  record.kind = kind;
  record.id = std::move(fields[3]);
  record.value = std::move(fields[4]);
  record.cause = std::move(fields[5]);
  if (fields.size() == 9 && (!fields[6].empty() || !fields[7].empty() || !fields[8].empty())) {
    if (kind != LogKind::SENSOR) return false;
    char *end = nullptr;
    record.min = std::strtof(fields[6].c_str(), &end);
    if (end == fields[6].c_str() || *end || !std::isfinite(record.min)) return false;
    record.max = std::strtof(fields[7].c_str(), &end);
    if (end == fields[7].c_str() || *end || !std::isfinite(record.max) || record.min > record.max) return false;
    uint64_t n = 0;
    if (fields[8].empty()) return false;
    for (char c : fields[8]) {
      if (c < '0' || c > '9') return false;
      n = n * 10 + c - '0';
      if (n > std::numeric_limits<uint32_t>::max()) return false;
    }
    record.n = static_cast<uint32_t>(n); record.aggregate = true;
  }
  return true;
}

void ChartRing::add(const std::string &key, int64_t epoch_s, float value, float min, float max, uint32_t n) {
  auto &series = this->series_[key];
  series.push_back(Sample{epoch_s, value, min, max, n});
  while (series.size() > this->capacity_)
    series.pop_front();
}

std::string record_file_name(const LogRecord &record, const std::string &dir) {
  return record.time_valid ? daily_file_name(record.day, dir) : dir + "/sin-hora.csv";
}

const std::deque<ChartRing::Sample> *ChartRing::series(const std::string &key) const {
  const auto it = this->series_.find(key);
  return it == this->series_.end() ? nullptr : &it->second;
}

std::vector<std::string> ChartRing::keys() const {
  std::vector<std::string> out;
  for (const auto &kv : this->series_)
    out.push_back(kv.first);
  return out;
}

}  // namespace cp
