// Log de eventos del master de PC (sim/master_host/pc_services.h): estado, eventos y acciones van a
// <data>/log/master.log, que rota al pasar 10 MB y conserva master.log.1 a .3.
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include "datalog.h"
#include "fakes.h"
#include "harness.h"
#include "profile.h"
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

namespace {
// Un directorio con el nombre del CSV: el disco anda, pero ese archivo no se deja abrir (como un CSV abierto en Excel).
struct CsvTrabado {
  std::string path;
  explicit CsvTrabado(const std::string &p) : path(p) { std::filesystem::create_directories(p); }
  ~CsvTrabado() { this->soltar(); }
  void soltar() {
    std::error_code ec;
    if (std::filesystem::is_directory(this->path, ec)) std::filesystem::remove(this->path, ec);
  }
};
LogRecord fila(int32_t day, const std::string &value) {
  LogRecord r = MasterLogFixture::record(LogKind::EVENT, value);
  r.time_valid = true;
  r.day = day;
  r.sec_of_day = 36000;
  r.epoch_s = static_cast<int64_t>(day) * 86400 + 36000 + 10800;
  return r;
}
// Los valores del CSV, en orden de archivo.
std::string valores(const std::string &path) {
  std::string out;
  stream_csv_file(path, [&](const std::string &line) {
    LogRecord r;
    if (read_csv_record(line, -10800, r)) out += r.value + " ";
  });
  return out;
}
}  // namespace

TEST_CASE("historial sin guardar: las filas que el disco no aceptó entran después, en orden y sin repetirse") {
  MasterLogFixture f;
  const int32_t day = days_from_civil(2026, 12, 27);
  const std::string path = daily_file_name(day, f.dir);
  f.log.append(fila(day, "a"));
  std::filesystem::rename(path, path + ".aparte");
  CsvTrabado trabado(path);
  f.log.append(fila(day, "b"));
  // El archivo del día ya preparado: la falla llega al abrir para agregar.
  f.log.append(fila(day, "c"));
  CHECK(!f.log.ready());
  CHECK(!f.log.last_error().empty());
  trabado.soltar();
  std::filesystem::rename(path + ".aparte", path);
  f.log.append(fila(day, "d"));
  CHECK_EQ(valores(path), std::string("a b c d "));
  CHECK(f.log.ready());
  CHECK(f.log.last_error().empty());
  f.log.append(fila(day, "e"));
  CHECK_EQ(valores(path), std::string("a b c d e "));
}

TEST_CASE("historial sin guardar: el archivo de un día que no se deja escribir no frena el del día siguiente") {
  MasterLogFixture f;
  const int32_t day = days_from_civil(2026, 12, 27);
  const std::string ayer = daily_file_name(day, f.dir), hoy = daily_file_name(day + 1, f.dir);
  CsvTrabado trabado(ayer);
  f.log.append(fila(day, "a"));
  f.log.append(fila(day + 1, "b"));
  f.log.append(fila(day + 1, "c"));
  CHECK_EQ(valores(hoy), std::string("b c "));
  CHECK(!f.log.ready());
  trabado.soltar();
  f.log.append(fila(day + 1, "d"));
  CHECK_EQ(valores(ayer), std::string("a "));
  CHECK_EQ(valores(hoy), std::string("b c d "));
  CHECK(f.log.ready());
}

TEST_CASE("historial sin guardar: en su hilo, append no espera al disco y la nota queda esperando") {
  MasterLogFixture f;
  const int32_t day = days_from_civil(2026, 12, 27);
  const std::string path = daily_file_name(day, f.dir);
  CsvTrabado trabado(path);
  pc::LogEnHilo log;
  log.dir = f.dir;
  log.start();
  const auto t0 = std::chrono::steady_clock::now();
  std::string esperado;
  for (int i = 0; i < 50; ++i) {
    log.append(fila(day, std::to_string(i)));
    esperado += std::to_string(i) + " ";
  }
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(500));
  CHECK(log.saved());
  CHECK(!log.ready());
  trabado.soltar();
  log.append(fila(day, "50"));
  CHECK(log.saved());
  CHECK_EQ(valores(path), esperado + "50 ");
}

TEST_CASE("historial sin guardar: con el disco colgado y la cola llena se pierde la más vieja, sin frenar el tick") {
  MasterLogFixture f;
  const int32_t day = days_from_civil(2026, 12, 27);
  const auto sensor = [&](int i) {
    LogRecord r = fila(day, std::to_string(i));
    r.kind = LogKind::SENSOR;  // no va a master.log: la prueba escribe la mitad
    return r;
  };
  pc::LogEnHilo log;
  log.dir = f.dir;
  log.test_slow_ms = 1500;
  log.saved_wait = std::chrono::milliseconds(60000);
  log.start();
  log.append(sensor(0));
  std::this_thread::sleep_for(std::chrono::milliseconds(200));  // la 0 ya se está escribiendo
  const int total = static_cast<int>(pc::LogEnHilo::kMaxQueued) + 3;
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 1; i < total; ++i) log.append(sensor(i));
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(1000));
  CHECK_EQ(log.unsaved().lost, 3U);
  log.test_slow_ms = 0;
  CHECK(log.saved());
  std::string esperado = "0 ";
  for (int i = 4; i < total; ++i) esperado += std::to_string(i) + " ";
  CHECK(valores(daily_file_name(day, f.dir)) == esperado);
}
TEST_CASE("historial sin guardar: el master avisa al minuto y cierra el aviso cuando se guardó") {
  MasterLogFixture f;
  Master m(nullptr, &f.log, nullptr);
  m.begin();
  WallTime w = cptest::at(10, 0);
  uint32_t ms = 1000;
  const auto correr = [&](int s) {
    for (int i = 0; i < s; ++i, ++w.sec_of_day, ++w.epoch_s, ms += 1000) m.tick(w, ms);
  };
  const std::string key = "historial-sin-guardar";
  correr(5);
  CHECK(m.room().alerts().active().count(key) == 0);
  std::filesystem::remove(daily_file_name(w.day, f.dir));
  CsvTrabado trabado(daily_file_name(w.day, f.dir));
  f.log.append(fila(w.day, "a"));
  correr(30);
  CHECK(m.room().alerts().active().count(key) == 0);  // un archivo abierto un rato no es un aviso
  correr(40);
  const auto &active = m.room().alerts().active();
  CHECK(active.count(key) == 1);
  if (active.count(key) == 1)
    CHECK(active.at(key).text.find("El historial no se puede guardar en el disco: ") == 0);
  trabado.soltar();
  f.log.append(fila(w.day, "b"));
  correr(2);
  CHECK(m.room().alerts().active().count(key) == 0);
}

TEST_CASE("historial sin guardar: un riego a mano o una nota que espera el disco contesta 200 y entra una sola vez") {
  struct Caso { const char *path, *body, *valor; };
  for (const bool en_hilo : {false, true}) {
    for (const Caso &caso : {Caso{"irrigation/hand", R"({"liters":2.5})", "a mano 2.5 L"}, Caso{"note", R"({"text":"poda"})", "poda"}}) {
      MasterLogFixture f;
      pc::LogEnHilo log;
      log.dir = f.dir;
      if (en_hilo) log.start();
      Master m(nullptr, &log, nullptr);
      m.begin();
      WallTime w = cptest::at(10, 0, 0, 20700);
      w.epoch_s = fila(w.day, "").epoch_s;
      const std::string csv = daily_file_name(w.day, f.dir);
      const auto pedir = [&](const std::string &body) {
        return m.api("POST", std::string("/cp/api/") + caso.path, "", body, w, 1000).status;
      };
      CsvTrabado trabado(csv);
      CHECK_EQ(pedir(caso.body), 200);
      CHECK_EQ(pedir(caso.body), 503);  // con una esperando no se acepta otra, ni queda anotada
      trabado.soltar();
      log.append(fila(w.day, "despues"));
      CHECK(log.saved());
      const std::string todo = valores(csv);
      CHECK(todo.find(caso.valor) != std::string::npos);
      CHECK_EQ(todo.find(caso.valor), todo.rfind(caso.valor));
    }
  }
}

TEST_CASE("historial sin guardar: un riego a mano o una nota que se perdió contesta 503") {
  MasterLogFixture f;
  struct Chica : cptest::FakeLog {
    std::string path;
    CsvWriter csv{CsvWriter::Limits{40, 0, 8}};
    void append(const LogRecord &r) override { this->csv.write(this->path, csv_line(r, "Sala"), 0); }
    bool saved() override { return this->csv.kept(); }
  } log;
  log.path = f.dir + "/dia.csv";
  Master m(nullptr, &log, nullptr);
  m.begin();
  WallTime w = cptest::at(10, 0, 0, 20700);
  w.epoch_s = fila(w.day, "").epoch_s;
  const auto pedir = [&](const char *path, const char *body) {
    return m.api("POST", std::string("/cp/api/") + path, "", body, w, 1000).status;
  };
  CsvTrabado trabado(log.path);
  CHECK_EQ(pedir("irrigation/hand", "{}"), 503);
  CHECK_EQ(pedir("note", R"({"text":"poda"})"), 503);
  CHECK_EQ(log.csv.pending(), 0U);
  trabado.soltar();
  CHECK_EQ(pedir("note", R"({"text":"poda"})"), 200);
  CHECK_EQ(valores(log.path), "poda ");
}

TEST_CASE("historial sin guardar: una fila perdida con la cola vacía también avisa") {
  struct Cuenta : cptest::FakeLog {
    Unsaved filas;
    Unsaved unsaved() const override { return this->filas; }
  } log;
  Master m(nullptr, &log, nullptr);
  m.begin();
  WallTime w = cptest::at(10, 0);
  uint32_t ms = 1000;
  const auto correr = [&](int s) {
    for (int i = 0; i < s; ++i, ++w.sec_of_day, ++w.epoch_s, ms += 1000) m.tick(w, ms);
  };
  const auto aviso = [&]() -> std::string {
    const auto &activos = m.room().alerts().active();
    const auto it = activos.find("historial-sin-guardar");
    return it == activos.end() ? "" : it->second.text;
  };
  correr(2);
  CHECK_EQ(aviso(), "");
  log.filas = {0, 1};  // más grande que la memoria: se pierde sin pasar por la cola
  correr(2);
  CHECK_EQ(aviso(), "Se perdió 1 fila del historial: la tarjeta SD no la aceptó y no entró en la memoria");
  correr(3590);
  CHECK(!aviso().empty());
  correr(20);
  CHECK_EQ(aviso(), "");
  log.filas = {2, 2};  // la cola llena un rato corto, que se vacía antes del minuto
  correr(20);
  CHECK_EQ(aviso(), "");
  log.filas = {0, 3};
  correr(2);
  CHECK_EQ(aviso(), "Se perdieron 2 filas del historial: la tarjeta SD no las aceptó y no entraron en la memoria");
  // Con ese aviso abierto vuelve a fallar: es el mismo aviso y se cierra cuando se vació la cola.
  log.filas = {5, 3};
  correr(70);
  CHECK(aviso().find("5 filas en memoria; se perdieron 2 filas") != std::string::npos);
  log.filas = {0, 3};
  correr(2);
  CHECK_EQ(aviso(), "");
}

TEST_CASE("log en hilo: con el disco trabado una nota espera en la cola y el estado lo dice") {
  MasterLogFixture f;
  pc::LogEnHilo log;
  log.dir = f.dir;
  log.test_slow_ms = 600;
  log.saved_wait = std::chrono::milliseconds(50);
  log.late_after = std::chrono::milliseconds(200);
  log.start();
  log.append(MasterLogFixture::record(LogKind::EVENT, "nota"));
  CHECK(log.ready());
  CHECK(log.saved());  // no se perdió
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
