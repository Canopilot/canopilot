#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
namespace {
JsonDocument state_of(Master &m, uint32_t ms) {
  const auto response = m.api("GET", "/cp/api/state", "", "", cptest::at(10, 0), ms);
  CHECK_EQ(response.status, 200);
  JsonDocument doc;
  CHECK(!deserializeJson(doc, response.body));
  return doc;
}
}

TEST_CASE("el estado expone los descartes del transporte, en 0 al arrancar") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  auto state = state_of(m, 1000);
  CHECK(state["dropped"].is<uint32_t>());
  CHECK_EQ(state["dropped"].as<uint32_t>(), 0U);
}

TEST_CASE("los descartes que informa el componente llegan al estado") {
  Master m(nullptr, nullptr, nullptr);
  m.begin();
  m.set_transport_drops(7);
  auto state = state_of(m, 1000);
  CHECK_EQ(state["dropped"].as<uint32_t>(), 7U);
}
