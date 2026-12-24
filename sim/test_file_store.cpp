// Prueba el FileStore real del host, sin arrancar HTTP ni servicios.
#define main cp_host_unused_main
#include "master_host/main.cpp"
#undef main

#include <filesystem>
#include "harness.h"

namespace fs = std::filesystem;

namespace {
struct Fixture {
  fs::path dir;
  FileStore store;
  Fixture() {
#ifdef _WIN32
    dir = ".build/test/file-store-fixture-" + std::to_string(GetCurrentProcessId());
#else
    dir = ".build/test/file-store-fixture-" + std::to_string(getpid());
#endif
    fs::create_directories(dir);
    store.dir = dir.string();
    std::ofstream(dir / "devices.json", std::ios::binary) << "old";
  }
  ~Fixture() {
    // Solo estos archivos de fixture, dentro del repo.
    fs::remove(dir / "devices.json.tmp");
    fs::remove(dir / "devices.json.ilegible");
    fs::remove(dir / "devices.json");
    fs::remove(dir);
  }
  std::string content() {
    std::string data;
    CHECK(store.load("devices", data));
    return data;
  }
};
}

TEST_CASE("FileStore: failure to write temporary preserves original") {
  Fixture f;
  fs::create_directory(f.dir / "devices.json.tmp");
  CHECK(!f.store.save("devices", "new"));
  CHECK_EQ(f.content(), std::string("old"));
}

TEST_CASE("FileStore: successful replacement consumes an incomplete temporary") {
  Fixture f;
  std::ofstream(f.dir / "devices.json.tmp", std::ios::binary) << "{\"devices\":";
  const std::string complete = "{\"devices\":[]}";
  CHECK(f.store.save("devices", complete));
  CHECK_EQ(f.content(), complete);
  CHECK(!fs::exists(f.dir / "devices.json.tmp"));
}

TEST_CASE("FileStore: una config ilegible queda copiada antes de que un guardado la pise") {
  Fixture f;
  const fs::path copia = f.dir / "devices.json.ilegible";
  const std::string sana = "{\"devices\":[]}";
  std::string data;
  const auto contenido = [](const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
  };
  CHECK(f.store.save("devices", sana));
  CHECK(f.store.read_status("devices", data) == cp::StoreRead::FOUND);
  CHECK(!fs::exists(copia));  // sana: sin copia
  // Cortada a la mitad, en ceros y un JSON que no es objeto.
  for (const std::string &rota : {std::string("{\"devices\":[{\"id\":"), std::string(64, '\0'), std::string("[]")}) {
    std::ofstream(f.dir / "devices.json", std::ios::binary | std::ios::trunc) << rota;
    CHECK(f.store.read_status("devices", data) == cp::StoreRead::FOUND);  // el master la informa como siempre
    CHECK(f.store.save("devices", sana));
    CHECK_EQ(contenido(copia), rota);
  }
  // Una lectura suelta (load) no copia.
  fs::remove(copia);
  std::ofstream(f.dir / "devices.json", std::ios::binary | std::ios::trunc) << "rota";
  CHECK(f.store.load("devices", data));
  CHECK(!fs::exists(copia));
}

#ifdef _WIN32
TEST_CASE("FileStore: failed replacement preserves original and cleans temporary") {
  Fixture f;
  const HANDLE reader = CreateFileW((f.dir / "devices.json").wstring().c_str(), GENERIC_READ,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
  CHECK(reader != INVALID_HANDLE_VALUE);
  if (reader == INVALID_HANDLE_VALUE) return;
  CHECK(!f.store.save("devices", "new"));
  CHECK_EQ(f.content(), std::string("old"));
  CHECK(!fs::exists(f.dir / "devices.json.tmp"));
  CloseHandle(reader);
}
#endif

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
