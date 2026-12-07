#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;
namespace {
void configure(Master &m) {
  m.begin();
  m.registry().add_manual(DriverKind::TASMOTA, "192.0.2.1", "fixture");
  CHECK(m.registry().confirm("fixture", "", "cuarto", "", {{"POWER1", "fixture/r1", ""}}));
}
std::vector<HttpRequest> poll(Master &m, uint32_t now) {
  m.tick(at(10, 0), now);
  std::vector<HttpRequest> out;
  for (const auto &r : m.take_outbox()) if (r.purpose == HttpRequest::Purpose::POLL) out.push_back(r);
  return out;
}
}

TEST_CASE("tasmota: HTTP200 ilegible no renueva presencia ni inventa estado de salida") {
  for (const char *body : {"<html>portal</html>", "{", "[]", "{}", R"({"StatusSNS":false})", R"({"StatusSTS":[]})"}) {
    Master m(nullptr, nullptr, nullptr); configure(m);
    HttpRequest seed; seed.device = "fixture"; seed.purpose = HttpRequest::Purpose::POLL; seed.host = m.registry().find("fixture")->host; seed.port = m.registry().find("fixture")->port;
    m.on_response(seed, 200, R"({"POWER1":"ON"})", at(10, 0), 7);
    const auto out = poll(m, 1000); CHECK_EQ(out.size(), size_t{2});
    for (const auto &r : out) m.on_response(r, 200, body, at(10, 0), 2000);
    CHECK_EQ(m.registry().find("fixture")->last_seen_ms, uint32_t{7});
    bool on = false; CHECK(m.room().observed("fixture/r1", on)); CHECK(on);
  }
}

TEST_CASE("tasmota: un protocolo fallido activa backoff aunque el otro sondeo sea valido") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  auto out = poll(m, 1000); CHECK_EQ(out.size(), size_t{2});
  m.on_response(out.at(0), 200, "no es json", at(10, 0), 2000);
  m.on_response(out.at(1), 200, R"({"StatusSTS":{"POWER":"ON"}})", at(10, 0), 2000);
  CHECK(poll(m, 11000).empty());
  out = poll(m, 61000); CHECK_EQ(out.size(), size_t{2});
  for (const auto &r : out) m.on_response(r, 200, R"({"StatusSNS":{}})", at(10, 0), 62000);
  CHECK_EQ(poll(m, 71000).size(), size_t{2});
}

TEST_CASE("tasmota: Status valido sin sensores o reles conserva sondeo normal") {
  Master m(nullptr, nullptr, nullptr); configure(m);
  const auto out = poll(m, 1000); CHECK_EQ(out.size(), size_t{2});
  m.on_response(out.at(0), 200, R"({"StatusSNS":{}})", at(10, 0), 2000);
  m.on_response(out.at(1), 200, R"({"StatusSTS":{"Time":"fixture"}})", at(10, 0), 2000);
  CHECK_EQ(m.registry().find("fixture")->last_seen_ms, uint32_t{2000});
  bool on = false; CHECK(!m.room().observed("fixture/r1", on));
  CHECK_EQ(poll(m, 11000).size(), size_t{2});
}
