// Prueba sim/master_host/camaras.h: foto a mano que no se da por guardada si el archivo falla al cerrar,
// y camaras.json que no se deja roto si la escritura se corta. Compila con sim/test_camaras.sh (cpp-httplib
// hace falta para camaras.h, y la suite de test/ no lo tiene en el include path).
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#else
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#endif

#include "master_host/camaras.h"
#include "harness.h"

namespace fs = std::filesystem;
using sim_camaras::Cameras;
using sim_camaras::Clock;

namespace {

const char *const kListaA = "[{\"id\":\"antes\",\"name\":\"Antes\"}]";
const char *const kListaB = "[{\"id\":\"despues\",\"name\":\"Despues\"},{\"id\":\"otra\",\"name\":\"Otra\"}]";

struct Fixture {
  fs::path dir;
  fs::path state;
  fs::path data;
  Fixture() {
#ifdef _WIN32
    const long pid = static_cast<long>(GetCurrentProcessId());
#else
    const long pid = static_cast<long>(getpid());
#endif
    // Carpeta propia de esta prueba, dentro de .build/test.
    dir = fs::path(".build/test") / ("camaras-fixture-" + std::to_string(pid));
    state = dir / "estado";
    data = dir / "datos";
    fs::remove_all(dir);
    fs::create_directories(state);
    fs::create_directories(data);
  }
  ~Fixture() { fs::remove_all(dir); }
};

// Igual que una llamada HTTP al Cameras: sin red, por route().
int call(Cameras &cams, const std::string &method, const std::string &path, const std::string &body) {
  httplib::Request req;
  req.method = method;
  req.path = path;
  req.body = body;
  httplib::Response res;
  cams.route(req, res);
  return res.status;
}

Clock noon() {
  Clock c;
  c.wall.valid = true;
  c.wall.day = 20000;
  c.wall.sec_of_day = 12 * 3600;
  return c;
}

// Cámara que responde un JPEG de 64 bytes en GET /, como esp32_camera_web_server en modo snapshot.
struct FakeCamera {
  httplib::Server svr;
  std::thread thread;
  std::string jpeg;
  int port = 0;
  FakeCamera(bool snapshot = true, int delay_ms = 0, bool complete = false) {
    jpeg = std::string("\xFF\xD8", 2) + std::string(62, 'x');
    if (complete) jpeg += "\xFF\xD9";
    svr.Get("/", [this, snapshot, delay_ms](const httplib::Request &, httplib::Response &res) {
      std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
      if (!snapshot) res.set_content("<html>camera setup</html>", "text/html");
      else res.set_content(jpeg, "image/jpeg");
    });
    port = svr.bind_to_any_port("127.0.0.1");
    thread = std::thread([this] { svr.listen_after_bind(); });
  }
  ~FakeCamera() {
    svr.stop();
    if (thread.joinable())
      thread.join();
  }
};

std::string lista_con_camara(int port) {
  return "[{\"id\":\"cam1\",\"name\":\"Patio\",\"host\":\"127.0.0.1\",\"port\":" + std::to_string(port) +
         ",\"photos_per_day\":0}]";
}

// Archivos regulares bajo una carpeta (vacío si no existe).
std::vector<fs::path> files_under(const fs::path &root) {
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_regular_file(ec))
      out.push_back(it->path());
  return out;
}

#ifndef _WIN32
// Tope de tamaño de archivo (sólo Linux): escribir más allá falla con EFBIG, como un disco lleno.
struct FsizeLimit {
  struct rlimit old_lim {};
  void (*old_sig)(int) = SIG_DFL;
  explicit FsizeLimit(rlim_t bytes) {
    getrlimit(RLIMIT_FSIZE, &old_lim);
    old_sig = std::signal(SIGXFSZ, SIG_IGN);
    struct rlimit lim {bytes, old_lim.rlim_max};
    setrlimit(RLIMIT_FSIZE, &lim);
  }
  ~FsizeLimit() {
    setrlimit(RLIMIT_FSIZE, &old_lim);
    std::signal(SIGXFSZ, old_sig);
  }
};
#endif

}  // namespace

TEST_CASE("camaras: foto a mano con disco bien queda guardada completa") {
  Fixture f;
  FakeCamera cam;
  CHECK(cam.port > 0);
  Cameras cams("", f.data.string());
  cams.start(noon);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(cam.port)), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/cam1/photo", ""), 200);
  const std::vector<fs::path> fotos = files_under(f.data / "fotos" / "cam1");
  CHECK_EQ(fotos.size(), std::size_t{1});
  if (fotos.size() == 1) {
    std::ifstream in(fotos[0], std::ios::binary);
    const std::string guardado((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(guardado == cam.jpeg);
  }
}

TEST_CASE("camaras: guardar con el temporal bloqueado conserva la lista anterior") {
  Fixture f;
  {
    Cameras cams(f.state.string(), "");
    CHECK_EQ(call(cams, "POST", "/cp/api/cameras", kListaA), 200);
  }
  // Un directorio con el nombre del temporal impide escribirlo: el guardado tiene que fallar sin tocar camaras.json.
  fs::create_directory(f.state / "camaras.json.tmp");
  {
    Cameras cams(f.state.string(), "");
    CHECK(call(cams, "POST", "/cp/api/cameras", kListaB) != 200);
  }
  Cameras reloaded(f.state.string(), "");
  const std::vector<cp::camera::Config> lista = cp::camera::read_config(reloaded.config_json());
  CHECK_EQ(lista.size(), std::size_t{1});
  if (lista.size() == 1)
    CHECK(lista[0].id == "antes");
}

#ifndef _WIN32
TEST_CASE("camaras: corte al escribir la lista no deja camaras.json roto") {
  Fixture f;
  {
    Cameras cams(f.state.string(), "");
    CHECK_EQ(call(cams, "POST", "/cp/api/cameras", kListaA), 200);
  }
  int status = 0;
  {
    // 32 bytes: la lista nueva (más larga) no entra y la escritura se corta a mitad.
    FsizeLimit limit(32);
    Cameras cams(f.state.string(), "");
    status = call(cams, "POST", "/cp/api/cameras", kListaB);
  }
  CHECK(status != 200);
  CHECK(!fs::exists(f.state / "camaras.json.tmp"));
  // Al arrancar, la lista tiene que ser la anterior y no una lista vacía por JSON cortado.
  Cameras reloaded(f.state.string(), "");
  const std::vector<cp::camera::Config> lista = cp::camera::read_config(reloaded.config_json());
  CHECK_EQ(lista.size(), std::size_t{1});
  if (lista.size() == 1)
    CHECK(lista[0].id == "antes");
}

TEST_CASE("camaras: foto con error al cerrar el archivo no se da por guardada") {
  Fixture f;
  FakeCamera cam;
  Cameras cams("", f.data.string());
  cams.start(noon);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(cam.port)), 200);
  int status = 0;
  {
    // 16 bytes: la foto de 64 bytes cabe en el buffer y la falla aparece recién al cerrar el archivo.
    FsizeLimit limit(16);
    status = call(cams, "POST", "/cp/api/cameras/cam1/photo", "");
  }
  CHECK(status != 200);
  // No puede quedar una foto a medias con nombre de foto válido.
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{0});
}
#endif

namespace {

std::string lista_con_tomas(int port, int tomas) {
  return "[{\"id\":\"cam1\",\"name\":\"Patio\",\"host\":\"127.0.0.1\",\"port\":" + std::to_string(port) +
         ",\"photos_per_day\":" + std::to_string(tomas) + "}]";
}

// Reloj falso: día 20000, segundo del día y luz que se cambian desde el test (el hilo los lee cada tick).
sim_camaras::ClockFn reloj(std::atomic<int32_t> &sec, std::atomic<int32_t> &on_min, std::atomic<int32_t> &min_on) {
  return [&sec, &on_min, &min_on] {
    Clock c;
    c.wall.valid = true;
    c.wall.day = 20000;
    c.wall.sec_of_day = sec.load();
    c.light.on_minute = on_min.load();
    c.light.minutes_on = min_on.load();
    return c;
  };
}

}  // namespace

// Con 4 tomas y luz de 06 a 18, la de 07:30 usa la posición 0 de la marca. Con 2 tomas la posición 0 es la de 09:00:
// tiene que salir aunque la marca vieja diga que ya se hizo.
TEST_CASE("camaras: al cambiar la cantidad de tomas la de 09:00 sale aunque la de 07:30 ya se hizo") {
  Fixture f;
  FakeCamera cam;
  std::atomic<int32_t> sec{7 * 3600 + 30 * 60}, on_min{6 * 60}, min_on{12 * 60};
  Cameras cams(f.state.string(), f.data.string());
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_tomas(cam.port, 4)), 200);
  cams.start(reloj(sec, on_min, min_on));
  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{1});
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_tomas(cam.port, 2)), 200);
  sec = 9 * 3600;
  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{2});
}

// Con 4 tomas y luz de 06 a 18 se hace la de 07:30. Con la luz de 08 a 20 la primera toma es la de 09:30, que también es
// la posición 0: tiene que salir.
TEST_CASE("camaras: al cambiar la luz la marca de tomas hechas no tapa las del horario nuevo") {
  Fixture f;
  FakeCamera cam;
  std::atomic<int32_t> sec{7 * 3600 + 30 * 60}, on_min{6 * 60}, min_on{12 * 60};
  Cameras cams(f.state.string(), f.data.string());
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_tomas(cam.port, 4)), 200);
  cams.start(reloj(sec, on_min, min_on));
  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{1});
  on_min = 8 * 60;
  sec = 9 * 3600 + 30 * 60;
  std::this_thread::sleep_for(std::chrono::milliseconds(1500));
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{2});
}

namespace {

// GET por route() que además devuelve el cuerpo de la respuesta.
std::string get_body(Cameras &cams, const std::string &path, int &status) {
  httplib::Request req;
  req.method = "GET";
  req.path = path;
  httplib::Response res;
  cams.route(req, res);
  status = res.status;
  return res.body;
}

}  // namespace

// Una cámara nueva no hereda fotos: la carpeta de una cámara quitada sigue en disco, y un alta con ese id se rechaza.
TEST_CASE("camaras: alta con el id de una cámara quitada que tiene fotos se rechaza con 409") {
  Fixture f;
  FakeCamera cam;
  Cameras cams("", f.data.string());
  cams.start(noon);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(cam.port)), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/cam1/photo", ""), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", "[]"), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(cam.port)), 409);
  CHECK_EQ(cp::camera::read_config(cams.config_json()).size(), std::size_t{0});
  CHECK_EQ(files_under(f.data / "fotos" / "cam1").size(), std::size_t{1});
}

// Guarda: editar una cámara que ya está en la lista no es un alta, aunque tenga fotos.
TEST_CASE("camaras: editar una cámara con fotos sigue guardando") {
  Fixture f;
  FakeCamera cam;
  Cameras cams("", f.data.string());
  cams.start(noon);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(cam.port)), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/cam1/photo", ""), 200);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_tomas(cam.port, 2)), 200);
}

// Lo que la web usa para saltear ids al dar de alta: carpetas de fotos sin cámara en la lista, sólo nombres de id válidos.
TEST_CASE("camaras: GET photo-ids lista las carpetas de fotos que no están en la lista") {
  Fixture f;
  Cameras cams("", f.data.string());
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras", lista_con_camara(8080)), 200);
  // Carpetas después del alta: cam1 está en la lista; cam2 sobra; tmp_x no es un id válido.
  fs::create_directories(f.data / "fotos" / "cam1");
  fs::create_directories(f.data / "fotos" / "cam2");
  fs::create_directories(f.data / "fotos" / "tmp_x");
  int status = 0;
  const std::string body = get_body(cams, "/cp/api/cameras/photo-ids", status);
  CHECK_EQ(status, 200);
  CHECK_EQ(body, std::string("[\"cam2\"]"));
}

// Un respaldo no es un alta: restaurar una cámara que tiene carpeta de fotos no da 409.
TEST_CASE("camaras: restaurar un respaldo con una cámara que tiene fotos no da 409") {
  Fixture f;
  Cameras cams("", f.data.string());
  fs::create_directories(f.data / "fotos" / "cam1");
  httplib::Response res;
  cams.replace(lista_con_camara(8080), res);
  CHECK_EQ(res.status, 200);
  CHECK_EQ(cp::camera::read_config(cams.config_json()).size(), std::size_t{1});
}

TEST_CASE("camaras: probar un JPEG no registra la camara ni crea fotos") {
  Fixture f;
  FakeCamera cam(true, 0, true);
  Cameras cams(f.state.string(), f.data.string());
  const std::string body = "{\"host\":\"127.0.0.1\",\"port\":" + std::to_string(cam.port) + "}";
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/probe", body), 200);
  CHECK_EQ(cams.config_json(), std::string("[]"));
  CHECK(!fs::exists(f.state / "camaras.json"));
  CHECK(files_under(f.data).empty());
}

TEST_CASE("camaras: la prueba distingue formato y timeout y deja reintentar") {
  Fixture f;
  FakeCamera html(false);
  FakeCamera lenta(true, 6000, true);
  FakeCamera cortada;
  FakeCamera jpeg(true, 0, true);
  Cameras cams(f.state.string(), f.data.string());
  const auto probar = [&](int port) {
    return call(cams, "POST", "/cp/api/cameras/probe",
                "{\"host\":\"127.0.0.1\",\"port\":" + std::to_string(port) + "}");
  };
  CHECK_EQ(probar(html.port), 422);
  CHECK_EQ(probar(cortada.port), 422);
  CHECK_EQ(probar(lenta.port), 504);
  CHECK_EQ(probar(jpeg.port), 200);
  CHECK_EQ(cams.config_json(), std::string("[]"));
}

TEST_CASE("camaras: la prueba rechaza host y puerto mal formados") {
  Fixture f;
  Cameras cams(f.state.string(), f.data.string());
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/probe", "{\"host\":\"127.0.0.1/snapshot\",\"port\":8080}"), 400);
  CHECK_EQ(call(cams, "POST", "/cp/api/cameras/probe", "{\"host\":\"127.0.0.1\",\"port\":65536}"), 400);
}

int main() {
  int failed = 0;
  for (const auto &test : cptest::cases()) {
    cptest::failures_in_case() = 0;
    test.fn();
    const bool bad = cptest::failures_in_case() != 0;
    failed += bad;
    std::printf("%s %s\n", bad ? "FAIL" : "PASS", test.name);
  }
  std::printf("%zu tests: %zu passed, %d failed\n", cptest::cases().size(), cptest::cases().size() - failed, failed);
  return failed ? 1 : 0;
}
