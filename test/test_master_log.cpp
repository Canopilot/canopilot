// Log de eventos del master de PC (sim/master_host/pc_services.h): estado, eventos y acciones van a
// <data>/log/master.log, que rota al pasar 10 MB y conserva master.log.1 a .3.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "datalog.h"
#include "harness.h"
#include "../sim/master_host/pc_services.h"

using namespace cp;

namespace {
constexpr size_t kCap = 10 * 1024 * 1024;

struct MasterLogFixture {
  static inline unsigned counter = 0;
  pc::FileLog log;
  std::string dir;
  MasterLogFixture() {
    dir = ".build/master-log-" + std::to_string(++counter);
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    log.dir = dir;
  }
  ~MasterLogFixture() { std::filesystem::remove_all(dir); }
  std::string master() const { return dir + "/log/master.log"; }
  static LogRecord record(LogKind kind, const std::string &value) {
    LogRecord r;
    r.kind = kind;
    r.id = "t1";
    r.value = value;
    return r;
  }
  static size_t size_of(const std::string &path) {
    std::error_code ec;
    const auto n = std::filesystem::file_size(path, ec);
    return ec ? 0 : static_cast<size_t>(n);
  }
  static std::string read(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  }
};
}  // namespace

TEST_CASE("master log: estado, evento y accion van a master.log; sensor no") {
  MasterLogFixture f;
  f.log.append(MasterLogFixture::record(LogKind::STATE, "estado-x"));
  f.log.append(MasterLogFixture::record(LogKind::EVENT, "evento-x"));
  f.log.append(MasterLogFixture::record(LogKind::ACTION, "accion-x"));
  f.log.append(MasterLogFixture::record(LogKind::SENSOR, "sensor-x"));
  const std::string text = MasterLogFixture::read(f.master());
  CHECK(text.find("estado-x") != std::string::npos);
  CHECK(text.find("evento-x") != std::string::npos);
  CHECK(text.find("accion-x") != std::string::npos);
  CHECK(text.find("sensor-x") == std::string::npos);
}

TEST_CASE("master log: al pasar 10 MB rota y conserva master.log.1 a .3") {
  MasterLogFixture f;
  const std::string big(1000, 'x');  // ~45 MB en total: cuatro rotaciones
  for (int i = 0; i < 45000; ++i)
    f.log.append(MasterLogFixture::record(LogKind::EVENT, big + std::to_string(i)));
  const std::string base = f.master();
  CHECK(std::filesystem::exists(base));
  CHECK(std::filesystem::exists(base + ".1"));
  CHECK(std::filesystem::exists(base + ".2"));
  CHECK(std::filesystem::exists(base + ".3"));
  CHECK(!std::filesystem::exists(base + ".4"));
  CHECK(MasterLogFixture::size_of(base) <= kCap);
  CHECK(MasterLogFixture::size_of(base + ".1") <= kCap);
  // Rota al llegar al tope y no antes: un archivo lleno queda a menos de 2 KB del límite.
  CHECK(MasterLogFixture::size_of(base + ".1") + 2048 > kCap);
  // La última escritura quedó en el archivo vigente.
  CHECK(MasterLogFixture::read(base).find(big + "44999") != std::string::npos);
}
