// Log de eventos del master de PC (sim/master_host/pc_services.h): estado, eventos y acciones van a
// <data>/log/master.log, que rota al pasar 10 MB y conserva master.log.1 a .3.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "datalog.h"
#include "harness.h"
#include "../sim/master_host/pc_services.h"
#include "../sim/master_host/log_en_hilo.h"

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

TEST_CASE("log en hilo: con el disco trabado una nota no se da por guardada y el estado lo dice") {
  MasterLogFixture f;
  pc::LogEnHilo log;
  log.dir = f.dir;
  log.test_slow_ms = 600;
  log.saved_wait = std::chrono::milliseconds(50);
  log.late_after = std::chrono::milliseconds(200);
  log.start();
  log.append(MasterLogFixture::record(LogKind::EVENT, "nota"));
  CHECK(log.ready());
  CHECK(!log.saved());
  std::this_thread::sleep_for(std::chrono::milliseconds(250));
  CHECK(!log.ready());
  CHECK(log.last_error().find("1 ") != std::string::npos);
  log.saved_wait = std::chrono::milliseconds(3000);
  CHECK(log.saved());
  CHECK(log.last_error().empty());
}

TEST_CASE("log en hilo: con el disco lento append no espera, y no pierde ni desordena filas") {
  MasterLogFixture f;
  {
    pc::LogEnHilo log;
    log.dir = f.dir;
    log.test_slow_ms = 100;
    log.start();
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 8; ++i) log.append(MasterLogFixture::record(LogKind::EVENT, "fila-" + std::to_string(i)));
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK(ms < 400);  // en el momento serían 800
    CHECK(log.saved());
    CHECK(MasterLogFixture::read(f.master()).find("fila-7") != std::string::npos);
    log.append(MasterLogFixture::record(LogKind::EVENT, "fila-8"));
    // Un día sin filas pendientes se lee sin esperar.
    const auto t1 = std::chrono::steady_clock::now();
    log.read_day(1, [](const std::string &) {});
    CHECK(std::chrono::steady_clock::now() - t1 < std::chrono::milliseconds(60));
  }  // al cerrar escribe lo que quedaba
  const std::string text = MasterLogFixture::read(f.master());
  size_t last = 0;
  for (int i = 0; i < 9; ++i) {
    const size_t at = text.find("fila-" + std::to_string(i));
    CHECK(at != std::string::npos);
    CHECK((i == 0 || at > last));
    last = at;
  }
}
