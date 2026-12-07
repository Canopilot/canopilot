// Contrato documental de Potencia sin master: ejecutar desde la raiz del repo.
#include <fstream>
#include <iterator>
#include <string>
#include "harness.h"

static std::string respaldo(const char *ruta) {
  std::ifstream archivo(ruta);
  CHECK(archivo.good());
  const std::string texto((std::istreambuf_iterator<char>(archivo)), {});
  const auto inicio = texto.find("### 5.8 ");
  CHECK(inicio != std::string::npos);
  if (inicio == std::string::npos) return {};
  const auto fin = texto.find("### 5.9 ", inicio);
  CHECK(fin != std::string::npos);
  return texto.substr(inicio, fin - inicio);
}

static void contrato(const std::string &texto) {
  CHECK(texto.find("180 s") != std::string::npos);
  CHECK(texto.find("RAM") != std::string::npos);
  CHECK(texto.find("OFF") != std::string::npos);
}

TEST_CASE("potencia docs: sin master seccion 5.8 ES") {
  const auto texto = respaldo("docs/SISTEMA.md");
  CHECK(texto.find("la luz y el riego siguen su perfil") == std::string::npos);
  CHECK(texto.find("puede restaurar su encendido al arrancar") == std::string::npos);
  contrato(texto);
  CHECK(texto.find("ya estaban encendidas") != std::string::npos);
  CHECK(texto.find("ninguna luz") != std::string::npos);
  CHECK(texto.find("latido") != std::string::npos);
  CHECK(texto.find("riego conserva") != std::string::npos);
  CHECK(texto.find("master vivo") != std::string::npos);
}

TEST_CASE("potencia docs: sin master seccion 5.8 EN") {
  const auto texto = respaldo("docs/SISTEMA.en.md");
  CHECK(texto.find("lights and the irrigation follow their profile") == std::string::npos);
  CHECK(texto.find("can restore it to ON at boot") == std::string::npos);
  contrato(texto);
  CHECK(texto.find("already on") != std::string::npos);
  CHECK(texto.find("no light") != std::string::npos);
  CHECK(texto.find("heartbeat") != std::string::npos);
  CHECK(texto.find("irrigation keeps") != std::string::npos);
  CHECK(texto.find("live master") != std::string::npos);
}
