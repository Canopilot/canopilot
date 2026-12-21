// La página del master de PC (sim/master_host/pagina_web.h): el gzip embebido sólo si es el mismo archivo que el del
// disco, ETag, y el disco releído cuando cambia. El HTTP real lo prueba sim/pwa-http.mjs.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include "../components/cp_master/web_index_gz.h"
#include "../sim/master_host/pagina_web.h"
#include "harness.h"

namespace {

using esphome::cp_master::CP_WEB_INDEX_GZ;

void escribir(const std::filesystem::path &p, const std::string &s) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f << s;
}

}  // namespace

TEST_CASE("pagina web: crc32 de gzip") {
  CHECK_EQ(pc::crc32_gzip("123456789"), 0xCBF43926U);
  CHECK_EQ(pc::crc32_gzip(""), 0U);
}

TEST_CASE("pagina web: el gzip embebido es el de web/index.html") {
  pc::PaginaWeb web("web/index.html", CP_WEB_INDEX_GZ, sizeof(CP_WEB_INDEX_GZ));
  const auto p = web.leer();
  CHECK(!p->html.empty());
  CHECK(p->embebida);
  CHECK(web.leer() == p);  // sin cambios en el disco no relee
}

TEST_CASE("pagina web: otro archivo en el disco va plano, y al cambiar se relee") {
  const auto dir = std::filesystem::temp_directory_path() / "cp-pagina-web";
  std::filesystem::create_directories(dir);
  const auto archivo = dir / "index.html";
  escribir(archivo, "<html>uno</html>");
  pc::PaginaWeb web(archivo.u8string(), CP_WEB_INDEX_GZ, sizeof(CP_WEB_INDEX_GZ));
  const auto uno = web.leer();
  CHECK_EQ(uno->html, std::string("<html>uno</html>"));
  CHECK(!uno->embebida);
  escribir(archivo, "<html>dos y mas</html>");
  const auto dos = web.leer();
  CHECK_EQ(dos->html, std::string("<html>dos y mas</html>"));
  CHECK(dos->etag != uno->etag);
  std::filesystem::remove_all(dir);
}

TEST_CASE("pagina web: Accept-Encoding y If-None-Match") {
  CHECK(pc::acepta_gzip("gzip, deflate, br, zstd"));
  CHECK(pc::acepta_gzip("br;q=1.0, gzip;q=0.8"));
  CHECK(!pc::acepta_gzip("br, gzip;q=0"));
  CHECK(!pc::acepta_gzip("gzip;q=0.0"));
  CHECK(!pc::acepta_gzip(""));
  CHECK(!pc::acepta_gzip("x-gzip"));
  CHECK(pc::etag_coincide("W/\"a\", W/\"b\"", "W/\"b\""));
  CHECK(pc::etag_coincide("*", "W/\"b\""));
  CHECK(!pc::etag_coincide("W/\"bb\"", "W/\"b\""));
  CHECK(!pc::etag_coincide("", "W/\"b\""));
}
