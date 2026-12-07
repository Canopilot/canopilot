// «Apagar si queda prendida sin dueño» destildado no aplica a la válvula de CO2, que sin dueño
// se apaga igual. Al riego le faltaba lo mismo: una bomba o una zona destildada, prendida a mano en el nodo o que
// quedó prendida tras un reinicio del master, seguía regando sin dueño y sin límite.
#include <string>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    if (!data.count(key)) return false;
    out = data[key];
    return true;
  }
  bool save(const std::string &key, const std::string &value) override {
    data[key] = value;
    return true;
  }
};

struct Riego {
  MemStore store;
  cptest::FakeLog log;
  Master m{&store, &log, nullptr};
  int64_t second{10 * 3600};
  uint32_t ms{1000};
  explicit Riego(const char *rol) {
    m.begin();
    CHECK_EQ(post("devices/add", R"({"id":"riego1","driver":"esphome","host":"127.0.0.9"})").status, 200);
    CHECK_EQ(post("devices/confirm", std::string(R"({"id":"riego1","kind":"riego","links":[
      {"entity":"switch/Salida","key":"riego1/salida","role":")") + rol + R"(","apagar_sin_dueno":false}]})").status,
             200);
    m.take_outbox();
  }
  WallTime wall() const { return cptest::at_second(second); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return m.api("POST", "/cp/api/" + path, "", body, wall(), ms);
  }
  // El nodo informa la salida prendida (a mano en el nodo, o restaurada tras un corte) y corren `s` segundos.
  bool apaga_tras_prendida(int s) {
    m.on_esphome_event("riego1", SseEvent{"state", R"({"id":"switch/Salida","name":"Salida","state":"ON","value":true})", ""},
                       wall(), ms);
    bool off = false;
    for (int i = 0; i < s; i++) {
      second++;
      ms += 1000;
      m.tick(wall(), ms);
      for (const auto &r : m.take_outbox())
        if (r.path.find("/switch/Salida/turn_off") != std::string::npos) off = true;
    }
    return off;
  }
};
}  // namespace

TEST_CASE("riego: una bomba destildada que queda prendida sin dueño se apaga igual") {
  Riego r("bomba");
  CHECK(r.apaga_tras_prendida(30));
}

TEST_CASE("riego: una zona destildada que queda prendida sin dueño se apaga igual") {
  Riego r("zona1");
  CHECK(r.apaga_tras_prendida(30));
}

TEST_CASE("riego: otra salida destildada sigue como la dejaron (control)") {
  Riego r("");
  CHECK(!r.apaga_tras_prendida(30));
}
