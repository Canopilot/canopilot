// Las líneas [telegram], [hora] y [sntp] del master de PC salen a stdout (y de ahí a master.log) con la hora local.
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include "harness.h"
#include "../sim/master_host/log_hora.h"

namespace {
std::string fuente(const char *ruta) {
  std::ifstream in(ruta, std::ios::binary);
  std::ostringstream os;
  os << in.rdbuf();
  return os.str();
}
}  // namespace

TEST_CASE("log del host: hora_local es AAAA-MM-DD HH:MM:SS en hora local") {
  const std::time_t t = 1757750400;
  const std::tm *local = std::localtime(&t);
  char esperado[24];
  std::strftime(esperado, sizeof(esperado), "%Y-%m-%d %H:%M:%S", local);
  const std::string text = pc::hora_local(t);
  CHECK_EQ(text, std::string(esperado));
  CHECK_EQ(text.size(), 19U);
  CHECK_EQ(text[4], '-'); CHECK_EQ(text[7], '-'); CHECK_EQ(text[10], ' '); CHECK_EQ(text[13], ':'); CHECK_EQ(text[16], ':');
}

TEST_CASE("log del host: [telegram], [hora] y [sntp] salen por log_stdout, con la hora por delante") {
  const std::string src = fuente("sim/master_host/main.cpp");
  CHECK(!src.empty());
  for (const char *tag : {"[telegram]", "[hora]", "[sntp]"}) {
    const std::string marca = std::string("\"") + tag;
    int veces = 0;
    for (size_t at = src.find(marca); at != std::string::npos; at = src.find(marca, at + 1)) {
      ++veces;
      const size_t inicio = src.rfind('\n', at) + 1;
      const std::string linea = src.substr(inicio, src.find('\n', at) - inicio);
      CHECK(linea.find("pc::log_stdout(") != std::string::npos);
      if (linea.find("pc::log_stdout(") == std::string::npos) std::fprintf(stderr, "      sin hora: %s\n", linea.c_str());
    }
    CHECK(veces >= 1);
  }
}
