// Los docs apuntan a rutas que existen (ARQUITECTURA.md).
#include <fstream>
#include <sstream>
#include <string>
#include "harness.h"
static std::string leer(const char *ruta) {
  std::stringstream ss;
  ss << std::ifstream(ruta).rdbuf();
  return ss.str();
}
static bool existe(const char *ruta) { return std::ifstream(ruta).good(); }
TEST_CASE("docs: ARQUITECTURA apunta a rutas reales") {
  std::string arq = leer("docs/ARQUITECTURA.md");
  CHECK(arq.find("ZIGBEE-IMPLEMENTACION.md") == std::string::npos);
  CHECK(arq.find("rules_engine.h") == std::string::npos && arq.find("phase_schedule.cpp") == std::string::npos);
  CHECK(existe("components/cp_core/rules.h") && existe("components/cp_core/rules.cpp"));
  CHECK(existe("components/cp_core/phase.h") && existe("components/cp_core/phase.cpp"));
}
