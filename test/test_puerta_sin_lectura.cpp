// La puerta sin lectura vigente cuenta como abierta para el gas (con el corte por puerta prendido).
// Un binario publica sólo al cambiar, así que su último estado se toma por vigente. Si el nodo de la puerta se calla
// o el sensor pasa a unknown con la puerta cerrada, el master la sigue creyendo cerrada: alguien la abre y el gas
// sigue entrando. Eso corta el gas con su propio bloqueo (puerta_sin_lectura), que se suelta solo cuando la
// puerta vuelve a informar.
#include <string>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {
constexpr uint32_t kT0 = 1000000U;  // ms de arranque: lejos de cero
constexpr uint32_t kMin = 60000U;

struct Cuarto {
  cptest::FakeLog log;
  Master m{nullptr, &log, nullptr};
  explicit Cuarto(int door_min) {
    m.begin();
    const std::string body = R"({"co2_door_min":)" + std::to_string(door_min) + "}";
    CHECK_EQ(m.api("POST", "/cp/api/settings", "", body, at(10, 0), 0).status, 200);
    RoomConfig cfg;
    cfg.roles["co2_valvula"] = {"gas/valve"};
    cfg.roles["puerta"] = {"clima1/puerta"};
    m.room().configure(cfg);
    m.room().on_sensor("gas/co2", 800.0f, kT0, at(10, 0));
  }
  // Corre cada 10 s desde `desde` hasta `hasta`. Con `habla`, el nodo de la puerta sigue mandando su latido.
  void correr(uint32_t desde, uint32_t hasta, bool habla) {
    for (uint32_t ms = desde; ms <= hasta; ms += 10000U) {
      if (habla) m.room().on_device_seen("clima1", ms);
      m.room().tick(at(10, 0), ms);
    }
  }
  int eventos(const char *id) const {
    int n = 0;
    for (const auto &rec : log.records)
      if (rec.kind == LogKind::EVENT && rec.id == id && rec.value == "puerta_sin_lectura") n++;
    return n;
  }
  std::string state(uint32_t ms) { return m.api("GET", "/cp/api/state", "", "", at(10, 0), ms).body; }
  std::string alerts(uint32_t ms) { return m.api("GET", "/cp/api/alerts", "", "", at(10, 0), ms).body; }
};
}  // namespace

TEST_CASE("puerta sin lectura: el nodo de la puerta se calla con la puerta cerrada y el gas se corta") {
  Cuarto c(5);
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  c.correr(kT0, kT0 + 4 * kMin, false);
  CHECK(!c.m.room().co2_guard().blocked());  // callado hace menos que device_silent_min (5 min): todavía vale
  c.correr(kT0 + 4 * kMin + 10000U, kT0 + 6 * kMin, false);
  CHECK(c.m.room().co2_guard().has(Co2Block::DOOR_UNKNOWN));
  CHECK(!c.m.room().co2_guard().has(Co2Block::DOOR));  // no es «puerta abierta»
  CHECK(c.state(kT0 + 6 * kMin).find(R"("kind":"puerta_sin_lectura")") != std::string::npos);
  // El equipo callado ya avisa «Sin señal»: el bloqueo no suma otro aviso.
  CHECK(c.alerts(kT0 + 6 * kMin).find("co2-puerta_sin_lectura") == std::string::npos);
  // Vuelve a informar (cerrada): se suelta solo.
  const uint32_t vuelve = kT0 + 6 * kMin + 10000U;
  c.m.room().on_sensor("clima1/puerta", 0.0f, vuelve, at(10, 0));
  c.m.room().tick(at(10, 0), vuelve);
  CHECK(!c.m.room().co2_guard().blocked());
}

TEST_CASE("puerta sin lectura: el sensor de la puerta pasa a unknown y el gas se corta") {
  Cuarto c(5);
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  c.correr(kT0, kT0 + kMin, true);
  CHECK(!c.m.room().co2_guard().blocked());
  c.m.room().on_sensor_unknown("clima1/puerta", kT0 + kMin + 5000U);
  c.correr(kT0 + kMin + 10000U, kT0 + 2 * kMin, true);
  CHECK(c.m.room().co2_guard().has(Co2Block::DOOR_UNKNOWN));
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0 + 2 * kMin + 5000U, at(10, 0));
  c.correr(kT0 + 2 * kMin + 10000U, kT0 + 3 * kMin, true);
  CHECK(!c.m.room().co2_guard().blocked());
}

TEST_CASE("puerta sin lectura: una puerta que nunca informó no deja entrar gas") {
  Cuarto c(5);
  c.correr(kT0, kT0 + kMin, true);
  CHECK(c.m.room().co2_guard().has(Co2Block::DOOR_UNKNOWN));
}

TEST_CASE("puerta sin lectura: al arrancar, la espera de la primera lectura corta el gas pero no anota nada") {
  Cuarto c(5);
  c.m.room().tick(at(10, 0), kT0);
  CHECK(c.m.room().co2_guard().has(Co2Block::DOOR_UNKNOWN));
  c.m.room().tick(at(10, 0), kT0 + 1000U);
  CHECK(c.m.room().co2_guard().has(Co2Block::DOOR_UNKNOWN));
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0 + 1500U, at(10, 0));
  c.m.room().tick(at(10, 0), kT0 + 2000U);
  CHECK(!c.m.room().co2_guard().blocked());
  CHECK_EQ(c.eventos("co2-bloqueo"), 0);
  CHECK_EQ(c.eventos("co2-desbloqueo"), 0);
  // Ya informó: otra pérdida se anota en el acto, aunque siga dentro del primer minuto.
  c.m.room().on_sensor_unknown("clima1/puerta", kT0 + 3000U);
  c.m.room().tick(at(10, 0), kT0 + 4000U);
  CHECK_EQ(c.eventos("co2-bloqueo"), 1);
}

TEST_CASE("puerta sin lectura: si un minuto después de arrancar sigue sin informar, se anota una vez") {
  Cuarto c(5);
  c.correr(kT0, kT0 + kMin - 10000U, true);
  CHECK_EQ(c.eventos("co2-bloqueo"), 0);
  c.correr(kT0 + kMin, kT0 + 3 * kMin, true);
  CHECK_EQ(c.eventos("co2-bloqueo"), 1);
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0 + 3 * kMin + 5000U, at(10, 0));
  c.m.room().tick(at(10, 0), kT0 + 3 * kMin + 10000U);
  CHECK_EQ(c.eventos("co2-desbloqueo"), 1);
}

TEST_CASE("puerta sin lectura: cerrada y con el nodo hablando no bloquea (control)") {
  Cuarto c(5);
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  c.correr(kT0, kT0 + 30 * kMin, true);
  CHECK(!c.m.room().co2_guard().blocked());
}

TEST_CASE("puerta sin lectura: con co2_door_min en 0 la puerta callada no corta (control)") {
  Cuarto c(0);
  c.m.room().on_sensor("clima1/puerta", 0.0f, kT0, at(10, 0));
  c.correr(kT0, kT0 + 30 * kMin, false);
  CHECK(!c.m.room().co2_guard().blocked());
}
