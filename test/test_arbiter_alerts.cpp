#include "alerts.h"
#include "arbiter.h"
#include "fakes.h"
#include "harness.h"

using namespace cp;

TEST_CASE("árbitro: precedencia manual > regla con duración > controlador > respaldo") {
  Arbiter a;
  const std::string out = "potencia1/deshumidificador";
  a.claim(out, Owner::BACKUP, "respaldo", true, "respaldo", 0);
  CHECK(a.resolve(out).owner == Owner::BACKUP);
  a.claim(out, Owner::CONTROLLER, "controlador:hr", false, "controlador:hr", 0);
  CHECK(a.resolve(out).owner == Owner::CONTROLLER);
  CHECK(!a.resolve(out).on);
  a.claim(out, Owner::RULE, "regla:r1", true, "regla:r1", 0, 600000);
  CHECK(a.resolve(out).owner == Owner::RULE);
  CHECK(a.resolve(out).on);
  a.claim(out, Owner::MANUAL, "manual", false, "manual", 0);
  Resolution r = a.resolve(out);
  CHECK(r.owner == Owner::MANUAL);
  CHECK(!r.on);
  CHECK_EQ(r.cause, std::string("manual"));

  a.release(out, Owner::MANUAL, "manual");
  CHECK(a.resolve(out).owner == Owner::RULE);
  a.release(out, Owner::RULE, "regla:r1");
  CHECK(a.resolve(out).owner == Owner::CONTROLLER);
  a.release(out, Owner::CONTROLLER, "controlador:hr");
  CHECK(a.resolve(out).owner == Owner::BACKUP);
}

TEST_CASE("árbitro: una acción con duración se apaga sola y vuelve a la base") {
  Arbiter a;
  const std::string out = "potencia1/extractor";
  a.set_base(out, false, "regla:noche", 0);
  a.claim(out, Owner::RULE, "regla:ventilar", true, "regla:ventilar", 1000, 10U * 60U * 1000U);
  a.expire(1000 + 10U * 60U * 1000U - 1);
  CHECK(a.resolve(out).on);
  a.expire(1000 + 10U * 60U * 1000U);
  const Resolution r = a.resolve(out);
  CHECK(!r.on);
  CHECK(r.owner == Owner::BASE);
  CHECK_EQ(r.cause, std::string("regla:noche"));
}

TEST_CASE("árbitro: la duración se cumple aunque millis dé la vuelta (T22)") {
  Arbiter a;
  const uint32_t start = 0xFFFFFFFFU - 30000U;
  a.claim("x/y", Owner::RULE, "regla:r", true, "regla:r", start, 60000);
  a.expire(start + 59000U);
  CHECK(a.resolve("x/y").on);
  a.expire(start + 60000U);
  CHECK(!a.resolve("x/y").known);
}

TEST_CASE("árbitro: en controlador gana prendido si alguno lo pide; soltar uno no suelta al otro") {
  Arbiter a;
  const std::string out = "potencia1/deshumidificador";
  a.claim(out, Owner::CONTROLLER, "controlador:hr", true, "controlador:hr (demand)", 0);
  a.claim(out, Owner::CONTROLLER, "controlador:vpd", false, "controlador:vpd (in_band)", 0);
  CHECK(a.resolve(out).on);
  CHECK_EQ(a.resolve(out).claimant, std::string("controlador:hr"));
  a.release(out, Owner::CONTROLLER, "controlador:vpd");
  CHECK(a.resolve(out).known);
  CHECK(a.resolve(out).owner == Owner::CONTROLLER);
  a.release(out, Owner::CONTROLLER, "controlador:hr");
  CHECK(!a.resolve(out).known);
}

TEST_CASE("árbitro: en regla gana el reclamo más reciente y al vencer vuelve el anterior") {
  Arbiter a;
  const std::string out = "potencia1/extractor";
  a.claim(out, Owner::RULE, "regla:ventilar", true, "regla:ventilar", 0, 3600000);
  a.claim(out, Owner::RULE, "regla:pausa", false, "regla:pausa", 600000, 600000);
  CHECK(!a.resolve(out).on);
  a.expire(1200000);
  CHECK(a.resolve(out).on);
  CHECK_EQ(a.resolve(out).cause, std::string("regla:ventilar"));
  CHECK_EQ(a.resolve(out).since_ms, 0U);
}

TEST_CASE("alertas: el mismo aviso no se repite antes de 10 min") {
  cptest::FakeNotifier n;
  Alerts alerts(&n);
  const uint32_t ten_min = 10U * 60U * 1000U;
  CHECK(alerts.raise("sin-flujo:bomba", "sin flujo", 0));
  CHECK(!alerts.raise("sin-flujo:bomba", "sin flujo", 1000));
  CHECK(!alerts.raise("sin-flujo:bomba", "sin flujo", ten_min - 1));
  CHECK(alerts.raise("otra", "otra cosa", 2000));  // otro aviso sí sale
  CHECK(alerts.raise("sin-flujo:bomba", "sin flujo", ten_min));
  CHECK_EQ(n.texts.size(), 3U);
}

TEST_CASE("alertas: la vuelta de millis no silencia un aviso (T22)") {
  cptest::FakeNotifier n;
  Alerts alerts(&n);
  CHECK(alerts.raise("k", "texto", 5000));
  alerts.sweep(5000 + 10U * 60U * 1000U);
  // 49,7 días después millis vuelve a valer 5000.
  CHECK(alerts.raise("k", "texto", 5000));
}

TEST_CASE("alertas: dispositivo sin señal a los 5 min, avisa con anti-repetición") {
  cptest::FakeNotifier n;
  Alerts alerts(&n);
  alerts.device_seen("clima1", 0);
  alerts.check_devices(5U * 60U * 1000U - 1);
  CHECK_EQ(n.texts.size(), 0U);
  alerts.check_devices(5U * 60U * 1000U);
  CHECK_EQ(n.texts.size(), 1U);
  alerts.check_devices(6U * 60U * 1000U);
  CHECK_EQ(n.texts.size(), 1U);
  alerts.device_seen("clima1", 7U * 60U * 1000U);  // volvió
  CHECK(!alerts.device_silent("clima1", 7U * 60U * 1000U));
}

TEST_CASE("alertas: repetición 0 avisa una sola vez mientras siga activo, y de nuevo si vuelve a pasar") {
  cptest::FakeNotifier n;
  Alerts alerts(&n, 0);
  const uint32_t hora = 60U * 60U * 1000U;
  alerts.device_seen("riego", 0);
  for (uint32_t t = 5U * 60U * 1000U; t <= 14U * hora; t += 60U * 1000U) {
    alerts.check_devices(t);
    alerts.sweep(t);
  }
  CHECK_EQ(n.texts.size(), 1U);
  CHECK_EQ(alerts.history().size(), 1U);
  alerts.device_seen("riego", 14U * hora + 1);  // volvió: se cierra el aviso
  alerts.check_devices(14U * hora + 6U * 60U * 1000U);  // se vuelve a callar: es otro aviso
  CHECK_EQ(n.texts.size(), 3U);  // sin señal, «Volvió: …» y el nuevo sin señal
  CHECK_EQ(n.texts[2], n.texts[0]);
}
