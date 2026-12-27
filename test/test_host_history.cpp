#include <future>
#include <fstream>
#include <filesystem>
#include <thread>
#include "harness.h"
#include "profile.h"
#include "../sim/master_host/pc_services.h"

namespace {
struct HostHistoryFixture {
  std::filesystem::path dir;
  pc::FileLog log;
  int32_t day{cp::days_from_civil(2026, 10, 31)};
  HostHistoryFixture() {
    dir = std::filesystem::path(".build/test") / ("host-history-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    log.dir = dir.string();
  }
  std::string path() const { return cp::daily_file_name(day, dir.string()); }
  cp::LogRecord record(int32_t file_day) const {
    return {true, static_cast<int64_t>(file_day) * 86400 + 60, file_day, 60, 0,
            cp::LogKind::SENSOR, "fixture/temp", "24", ""};
  }
  ~HostHistoryFixture() { std::filesystem::remove_all(dir); }
};
}

TEST_CASE("host history: lectura tiene fin fijo mientras append y rotacion avanzan") {
  HostHistoryFixture f;
  f.log.append(f.record(f.day));
  std::promise<void> entered, release;
  auto gate = release.get_future();
  std::vector<std::string> rows;
  auto reader = std::async(std::launch::async, [&] {
    return f.log.read_day(f.day, [&](const std::string &line) {
      rows.push_back(line);
      if (rows.size() == 1) { entered.set_value(); gate.wait(); }
    });
  });
  const bool started = entered.get_future().wait_for(std::chrono::seconds(3)) == std::future_status::ready;
  CHECK(started);
  auto writer = std::async(std::launch::async, [&] {
    f.log.append(f.record(f.day));
    f.log.append(f.record(f.day + 1)); // cambio de archivo diario
    return f.log.unsaved().pending == 0;
  });
  const bool advanced = writer.wait_for(std::chrono::seconds(3)) == std::future_status::ready;
  release.set_value(); // liberar siempre, incluso si un candado regresa y falla el oraculo
  CHECK(advanced);
  CHECK(writer.get()); CHECK(reader.get());
  CHECK_EQ(rows.size(), 2U); // header + fila anterior a abrir; el append pertenece a otra lectura
  rows.clear();
  CHECK(f.log.read_day(f.day, [&](const std::string &line) { rows.push_back(line); }));
  CHECK_EQ(rows.size(), 3U);
  std::filesystem::remove(cp::daily_file_name(f.day + 1, f.log.dir));
}

TEST_CASE("host history: handle abierto sobrevive rename reemplazo y eliminacion") {
  HostHistoryFixture f;
  f.log.append(f.record(f.day));
  const auto moved = f.path() + ".old";
  int count = 0;
  bool renamed = false, removed = false;
  CHECK(f.log.read_day(f.day, [&](const std::string &) {
    if (++count != 1) return;
    std::error_code ec;
    std::filesystem::rename(f.path(), moved, ec); renamed = !ec;
    if (renamed) {
      std::ofstream(f.path()) << cp::kCsvHeader << "\n";
      removed = std::filesystem::remove(moved, ec) && !ec;
    }
  }));
  CHECK(renamed); CHECK(removed); CHECK_EQ(count, 2);
  count = 0;
  CHECK(f.log.read_day(f.day, [&](const std::string &) { ++count; }));
  CHECK_EQ(count, 1);
}

TEST_CASE("host history: ausente cola incompleta y error real de lectura") {
  HostHistoryFixture f;
  int count = 0;
  CHECK(!f.log.read_day(f.day, [&](const std::string &) { ++count; }));
  CHECK_EQ(count, 0);
  { std::ofstream out(f.path(), std::ios::binary); out << cp::kCsvHeader << "\nunterminated,\"tail"; }
  CHECK(f.log.read_day(f.day, [&](const std::string &) { ++count; }));
  CHECK_EQ(count, 1);
  { std::ofstream out(f.path(), std::ios::binary); out << cp::kCsvHeader << "\n" << std::string(200000, 'x') << "\n"; }
  count = 0;
  // Truncar despues de abrir fuerza EOF antes del limite capturado: lectura fallida, sin latchear escritura.
  CHECK(!f.log.read_day(f.day, [&](const std::string &) {
    if (++count == 1) std::filesystem::resize_file(f.path(), 0);
  }));
  CHECK_EQ(f.log.unsaved().pending, 0U);
  CHECK(f.log.last_error().empty());
}

TEST_CASE("host history: CSV conserva comillas multilinea CRLF limite y cola incompleta") {
  HostHistoryFixture f;
  auto event = f.record(f.day); event.kind = cp::LogKind::EVENT;
  event.value = "comilla \" y coma,\nlarga " + std::string(20000, 'z');
  { std::ofstream out(f.path(), std::ios::binary);
    out << cp::kCsvHeader << "\r\n" << cp::csv_line(event, "Sala") << "\r\n";
    out << std::string(cp::kCsvRecordMaxBytes + 1, 'x') << "\n";
    out << cp::csv_line(f.record(f.day), "Sala") << "\ncola,\"sin cerrar";
  }
  std::vector<std::string> baseline, actual;
  CHECK(cp::stream_csv_file(f.path(), [&](const std::string &line) { baseline.push_back(line); }));
  CHECK(f.log.read_day(f.day, [&](const std::string &line) { actual.push_back(line); }));
  CHECK(actual == baseline); CHECK_EQ(actual.size(), 3U);
}
