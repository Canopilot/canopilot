// Los assets PWA de components/cp_master/web_pwa_gz.h llevan el header gzip canónico que escribe
// tools/embed_web.mjs: magic 1f 8b, mtime 0 y byte de OS fijo (3 = Unix). Si el byte de OS cambia,
// el header depende del sistema donde se regeneró (Windows escribe 10).
#include <cstdint>
#include <string>

#include "../components/cp_master/web_pwa_gz.h"
#include "harness.h"

using namespace esphome::cp_master;

static bool header_canonico(const CpWebAsset &a) {
  if (a.size < 10) return false;
  const uint8_t *h = a.data;
  return h[0] == 0x1f && h[1] == 0x8b && h[4] == 0 && h[5] == 0 && h[6] == 0 && h[7] == 0 &&
         h[9] == 0x03;
}

TEST_CASE("web-pwa-gz: los assets son los 5 esperados") {
  CHECK(sizeof(CP_WEB_PWA_ASSETS) / sizeof(CP_WEB_PWA_ASSETS[0]) == 5);
}

TEST_CASE("web-pwa-gz: header gzip canonico (magic, mtime 0, OS 3) en cada asset") {
  for (const CpWebAsset &a : CP_WEB_PWA_ASSETS)
    if (!header_canonico(a))
      cptest::report(__FILE__, __LINE__,
                     std::string(a.path) + ": header gzip no canonico (byte OS o mtime)");
}
