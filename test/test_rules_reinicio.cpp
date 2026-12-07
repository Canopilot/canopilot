// La marca del último día disparado de una regla de hora sobrevive al reinicio del master.
#include <map>
#include <string>
#include "fakes.h"
#include "configured_store.h"
#include "harness.h"
#include "master.h"

namespace {
using namespace cp;
using cptest::at;

struct ReinicioStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &s, std::string &v) override {
    auto i = data.find(s);
    if (i == data.end()) return false;
    v = i->second;
    return true;
  }
  bool save(const std::string &s, const std::string &v) override { data[s] = v; return true; }
};

const char *kRiego8 =
    R"({"id":"riego8","name":"riego 8","enabled":true,"when":{"kind":"time","at":"08:00"},"do":[{"kind":"notify","text":"riego 8"}]})";

void configure_telegram(Master &m) {
  m.api("POST", "/cp/api/settings", "", R"({"telegram_token":"123:ABC","telegram_chat":"-100"})", at(10, 0), 0);
}

// Cuántos avisos "riego 8" salieron hacia Telegram (el lote sale 5 s después del aviso).
size_t riegos_enviados(Master &m) {
  size_t n = 0;
  for (const HttpRequest &req : m.take_outbox())
    if (req.body.find("riego 8") != std::string::npos) n++;
  return n;
}
}  // namespace

TEST_CASE("reinicio: una regla de hora que ya disparo hoy no repite tras reiniciar y llegar la hora tarde") {
  ReinicioStore store;
  Master first(&store, nullptr, nullptr);
  first.begin();
  configure_telegram(first);
  CHECK_EQ(first.api("POST", "/cp/api/rules", "", std::string("{\"rules\":[") + kRiego8 + "]}", at(10, 0), 0).status, 200);
  first.tick(at(7, 55), 1000);
  first.tick(at(8, 0), 2000);  // dispara a las 8
  first.tick(at(8, 1), 8000);  // sale el lote de Telegram
  CHECK_EQ(riegos_enviados(first), 1U);

  Master restarted(&store, nullptr, nullptr);
  restarted.begin();
  configure_telegram(restarted);
  restarted.tick(cptest::no_time(), 1000);  // arranque sin hora
  restarted.tick(at(8, 30), 2000);          // la hora llega tarde: el riego de las 8 ya corrió hoy
  restarted.tick(at(8, 31), 8000);
  CHECK_EQ(riegos_enviados(restarted), 0U);
}
