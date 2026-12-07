// Límite de restauración: la preparación debe poder ejercerse sin una instancia de Master.
// Esta prueba de fuente sólo fija la separación; las siguientes prueban comportamiento por la API.
#include <fstream>
#include <sstream>
#include "harness.h"

namespace {
std::string source(const char *p) { std::ifstream in(p); std::ostringstream out; out << in.rdbuf(); return out.str(); }
}
TEST_CASE("restore boundary: Master delega preparacion y serializacion completas") {
  const auto src = source("components/cp_core/master.cpp");
  const auto start = src.find("ApiResponse Master::restore_(");
  const auto end = src.find("void Master::tick(", start);
  CHECK(start != std::string::npos); CHECK(end != std::string::npos);
  const auto restore = src.substr(start, end - start);
  CHECK(restore.find("prepare_restore(") != std::string::npos);
  CHECK(restore.find("read_devices(") == std::string::npos);
  CHECK(restore.find("read_room_settings(") == std::string::npos);
  const auto backup = src.substr(src.find("std::string Master::backup_json_() const"), start - src.find("std::string Master::backup_json_() const"));
  CHECK(backup.find("write_backup(") != std::string::npos);
}
