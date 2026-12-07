// "Descargar respaldo" navega a /cp/api/backup (web/index.html). Sin
// Content-Disposition: attachment el navegador muestra el JSON en la pestaña en vez de bajarlo.
// cp_master.cpp necesita ESP-IDF y no compila en el host: este test sólo mira el fuente, así que es un
// rojo más débil que uno de comportamiento. Corre desde la raíz del repo (tools/test.sh hace cd).
#include <fstream>
#include <sstream>
#include <string>

#include "harness.h"

namespace {
std::string fuente(const char *ruta) {
  std::ifstream in(ruta, std::ios::binary);
  std::ostringstream os;
  os << in.rdbuf();
  return os.str();
}
}  // namespace

TEST_CASE("backup: GET /cp/api/backup 200 se baja como archivo en el firmware") {
  const std::string src = fuente("components/cp_master/cp_master.cpp");
  CHECK(!src.empty());
  const auto rama = src.find("job->path == \"/cp/api/backup\"");
  const auto cabecera = src.find(
      "response->addHeader(\"Content-Disposition\", \"attachment; filename=\\\"canopilot-config.json\\\"\");");
  CHECK(rama != std::string::npos);
  CHECK(cabecera != std::string::npos);
  CHECK(rama < cabecera);
}
