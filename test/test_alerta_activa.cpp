#include "alerts.h"
#include "fakes.h"
#include "harness.h"

using namespace cp;

TEST_CASE("alertas: alerta activa actualiza texto sin mover inicio ni repetir aviso") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("humedad", "Humedad 80%", 1000));
  const auto initial = alerts.active().at("humedad");
  alerts.set_time(cptest::at(10, 1));
  CHECK(!alerts.raise("humedad", "Humedad 85%", 61000));
  CHECK_EQ(alerts.active().at("humedad").text, std::string("Humedad 85%"));
  CHECK_EQ(alerts.active().at("humedad").at_ms, initial.at_ms);
  CHECK_EQ(alerts.active().at("humedad").epoch_s, initial.epoch_s);
  CHECK_EQ(notifier.texts.size(), 1U);
  CHECK_EQ(alerts.history().size(), 1U);
  CHECK_EQ(alerts.history().front().text, std::string("Humedad 80%"));
  alerts.clear("humedad", 62000);
  CHECK(alerts.active().empty());
  CHECK_EQ(alerts.history().back().text, std::string("Humedad 85%"));
  CHECK(!alerts.history().back().active);
}

TEST_CASE("alertas: la causa se guarda, un raise sin causa no la borra y el cierre la copia") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "t", 1000, "dispositivos\npotencia"));
  CHECK_EQ(alerts.active().at("k").ref, std::string("dispositivos\npotencia"));
  CHECK(!alerts.raise("k", "t2", 61000));
  CHECK_EQ(alerts.active().at("k").text, std::string("t2"));
  CHECK_EQ(alerts.active().at("k").ref, std::string("dispositivos\npotencia"));
  CHECK(alerts.raise("k", "t3", 1000 + 10 * 60 * 1000, "riego\n1"));
  CHECK_EQ(alerts.active().at("k").ref, std::string("riego\n1"));
  alerts.clear("k", 700000);
  CHECK_EQ(alerts.history().front().ref, std::string("dispositivos\npotencia"));
  CHECK_EQ(alerts.history().back().ref, std::string("riego\n1"));
  CHECK(!alerts.history().back().active);
}

TEST_CASE("alertas: descartar sólo marca la ocurrencia que coincide con el activo") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "t", 1000));
  CHECK(!alerts.dismiss("k", 999));
  CHECK(!alerts.dismiss("otro", 1000));
  CHECK(!alerts.is_dismissed("k"));
  CHECK(alerts.dismiss("k", 1000));
  CHECK(alerts.is_dismissed("k"));
  CHECK_EQ(alerts.active().size(), 1U);
}

TEST_CASE("alertas: un aviso descartado sigue oculto al repetirse, sin tocar el anti-repetido") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "Humedad 80%", 1000));
  CHECK(alerts.dismiss("k", 1000));
  CHECK(!alerts.raise("k", "Humedad 85%", 61000));
  CHECK(alerts.is_dismissed("k"));
  CHECK_EQ(notifier.texts.size(), 1U);
  CHECK(alerts.raise("k", "Humedad 90%", 601000));
  CHECK(alerts.is_dismissed("k"));
  CHECK_EQ(alerts.active().at("k").at_ms, 1000U);
  CHECK_EQ(notifier.texts.size(), 2U);
}

TEST_CASE("alertas: cerrar y volver a fallar deja la ocurrencia nueva visible, no descartada") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "t", 1000));
  CHECK(alerts.dismiss("k", 1000));
  alerts.clear("k", 2000);
  CHECK(!alerts.is_dismissed("k"));
  CHECK(alerts.raise("k", "t", 700000));
  CHECK(!alerts.is_dismissed("k"));
  CHECK_EQ(alerts.active().at("k").at_ms, 700000U);
  CHECK(!alerts.dismiss("k", 1000));
}

TEST_CASE("alertas: descartar no cambia el historial") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "Humedad 80%", 1000));
  auto antes = alerts.history().size();
  CHECK(alerts.dismiss("k", 1000));
  CHECK_EQ(alerts.history().size(), antes);
  CHECK(alerts.history().back().active);
  CHECK_EQ(alerts.history().back().text, std::string("Humedad 80%"));
}

TEST_CASE("alertas: el equipo se conserva en repeticiones, cierre y vuelta") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.set_time(cptest::at(10, 0));
  CHECK(alerts.raise("k", "t", 1000, "", "cp-co2"));
  CHECK(!alerts.raise("k", "t2", 61000));
  CHECK_EQ(alerts.active().at("k").device, std::string("cp-co2"));
  alerts.clear("k", 62000);
  CHECK_EQ(alerts.history().back().device, std::string("cp-co2"));
  CHECK(alerts.raise("s", "Sin señal", 1000, "", "p"));
  alerts.recover("s", 2000);
  CHECK_EQ(alerts.history().back().device, std::string("p"));
  CHECK(alerts.raise("sin", "x", 1000));
  CHECK(alerts.active().at("sin").device.empty());
}

TEST_CASE("alertas: el aviso de equipo sin señal lleva el id del equipo") {
  cptest::FakeNotifier notifier;
  Alerts alerts(&notifier);
  alerts.watch_device("p", 1000);
  alerts.check_devices(1000 + kDefaultDeviceSilentMs);
  CHECK_EQ(alerts.active().count("sin-senal:p"), 1U);
  if (alerts.active().count("sin-senal:p")) CHECK_EQ(alerts.active().at("sin-senal:p").device, std::string("p"));
}
