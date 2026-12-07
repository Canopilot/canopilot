// GET /alerts dice qué vigila cada aviso (watch) y adónde salen (notify). La web lo lee y no
// deduce la cobertura de los sensores: on = configurado con lectura vigente, no_source = configurado sin lectura,
// off = apagado en Ajustes. Puerta y falla sólo aparecen con un sensor de ese rol.
// La luz de noche dice si vio una salida prendida o luz medida (test_avisos_luz_noche).
#include <string>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
constexpr uint32_t kT0 = 1000000U;

std::string alerts(Master &m, uint32_t ms) { return m.api("GET", "/cp/api/alerts", "", "", at(10, 0), ms).body; }
bool has(const std::string &body, const std::string &id, const std::string &state) {
  return body.find(R"({"id":")" + id + R"(","state":")" + state + R"("})") != std::string::npos;
}
}  // namespace

TEST_CASE("avisos vigilancia: de fábrica la temperatura está apagada, la humedad sin lectura y sin Telegram no hay destino") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  m.room().configure(RoomConfig{});
  const std::string b = alerts(m, kT0);
  CHECK(has(b, "temp_high", "off"));
  CHECK(has(b, "temp_low", "off"));
  CHECK(has(b, "rh_high", "no_source"));  // de fábrica avisa desde 85 %, pero no hay sensor
  CHECK(b.find(R"("id":"door")") == std::string::npos);  // sin sensor de puerta no se lista
  // notify suma local_only, vacío sin corte por puerta.
  CHECK(b.find(R"("notify":{"telegram":false,"failed":false,"local_only":[]})") != std::string::npos);
}

TEST_CASE("avisos vigilancia: con límite, la temperatura vigila sólo con lectura vigente") {
  Master m{nullptr, nullptr, nullptr};
  m.begin();
  CHECK_EQ(m.api("POST", "/cp/api/settings", "", R"({"temp_high_c":30,"rh_high_pct":80,"door_open_min":10})", at(10, 0), 0).status, 200);
  RoomConfig cfg;
  cfg.roles["puerta"] = {"clima1/puerta"};
  m.room().configure(cfg);
  std::string b = alerts(m, kT0);
  CHECK(has(b, "temp_high", "no_source"));
  CHECK(has(b, "temp_low", "off"));
  CHECK(has(b, "rh_high", "no_source"));
  CHECK(has(b, "door", "no_source"));  // la puerta nunca informó
  m.room().on_sensor("clima1/temp", 25.0f, kT0, at(10, 0));
  m.room().on_sensor("clima1/rh", 60.0f, kT0, at(10, 0));
  m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  b = alerts(m, kT0 + 1000U);
  CHECK(has(b, "temp_high", "on"));
  CHECK(has(b, "rh_high", "on"));
  CHECK(has(b, "door", "on"));
}
