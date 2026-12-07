// Cómo se leen los avisos en Telegram: ⚠️ al abrir, «⚠️ Sigue:» al repetir, ✅ con su propio texto al cerrarse,
// y el sin lectura sin repetir el nombre cuando equipo y sensor se llaman igual («CO₂ · CO2»).
#include <map>
#include <string>

#include "fakes.h"
#include "harness.h"
#include "configured_store.h"
#include "master.h"

using namespace cp;

namespace {
struct MemStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &section, std::string &out) override {
    const auto it = data.find(section);
    if (it == data.end()) return false;
    out = it->second;
    return true;
  }
  bool save(const std::string &section, const std::string &value) override {
    data[section] = value;
    return true;
  }
};
}  // namespace

TEST_CASE("avisos texto: sin señal abre con ⚠️, repite con «Sigue» y vuelve con ✅ y los minutos callado") {
  cptest::FakeNotifier notify;
  Alerts alerts{&notify, 600000, 300000};
  alerts.set_names({{"cp-co2", "CO₂"}});
  alerts.watch_device("cp-co2", 0);
  alerts.check_devices(300000);
  CHECK(notify.texts.size() == 1U && notify.texts[0] == "⚠️ CO₂ sin señal");
  alerts.check_devices(900000);
  CHECK(notify.texts.size() == 2U && notify.texts[1] == "⚠️ Sigue: CO₂ sin señal");
  alerts.device_seen("cp-co2", 960000);
  CHECK(notify.texts.size() == 3U && notify.texts[2] == "✅ CO₂ volvió tras 16 min sin señal");
}

TEST_CASE("avisos texto: un aviso que se cierra y se abre es otra ocurrencia: no dice «Sigue»") {
  cptest::FakeNotifier notify;
  Alerts alerts{&notify, 600000, 300000};
  CHECK(alerts.raise("k", "Algo", 0, "", "", "Algo resuelto"));
  alerts.recover("k", 1000);
  CHECK(alerts.raise("k", "Algo", 700000));
  CHECK_EQ(notify.texts.size(), 3U);
  if (notify.texts.size() == 3U) {
    CHECK_EQ(notify.texts[1], std::string("✅ Algo resuelto"));
    CHECK_EQ(notify.texts[2], std::string("⚠️ Algo"));
  }
}

TEST_CASE("avisos texto: sin texto de vuelta, el cierre dice «Se resolvió: <aviso>»") {
  cptest::FakeNotifier notify;
  Alerts alerts{&notify, 600000, 300000};
  CHECK(alerts.raise("k", "Algo", 0));
  alerts.recover("k", 1000);
  CHECK(notify.texts.size() == 2U && notify.texts[1] == "✅ Se resolvió: Algo");
}

TEST_CASE("avisos texto: equipo y sensor con el mismo nombre (CO₂ y CO2) van una sola vez en el sin lectura") {
  MemStore store;
  cptest::FakeLog log;
  Master master{&store, &log, nullptr};
  master.begin();
  master.on_discovered(DriverKind::ESPHOME, "192.0.2.1", "cp-co2", true, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "", R"({"id":"cp-co2","new_id":"cp-co2","links":[
      {"entity":"sensor/CO2","key":"clima/co2"}]})", cptest::at_second(0), 0).status, 200);
  for (uint32_t ms = 0; ms <= 606000; ms += 6000) {
    master.room().on_device_seen("cp-co2", ms);
    master.tick(cptest::at_second(ms / 1000), ms);
  }
  const auto &active = master.room().alerts().active();
  CHECK_EQ(active.count("sin-lectura:clima/co2"), 1U);
  if (active.count("sin-lectura:clima/co2"))
    CHECK_EQ(active.at("sin-lectura:clima/co2").text, std::string("CO₂ sin lectura hace 10 min"));
}
