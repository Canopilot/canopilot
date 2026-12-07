// Conteo de en banda por franja guardado en el Store: sobrevive a un reinicio o a un corte de luz.
#include <string>
#include <vector>

#include "controller.h"
#include "harness.h"

using namespace cp;

namespace {
ControllerConfig cfg(const char *id) {
  ControllerConfig c;
  c.id = id;
  c.variable = Variable::RH;
  c.source = {SourceOp::SINGLE, {"clima1"}};
  c.targets = {{"vege", {50.0f, 50.0f}}};
  c.band = 5.0f;
  c.outputs = {{"deshumidificador", Direction::LOWERS}};
  return c;
}
DayCounts counts() {
  DayCounts t;
  t.day = {300, 400};
  t.night = {100, 120};
  t.last_day = {500, 720};
  t.last_night = {0, 0};
  return t;
}
}  // namespace

TEST_CASE("conteo guardado: dentro de 12 h vuelve igual y con su franja; el id que no existe se ignora") {
  std::vector<Controller> antes{Controller(cfg("hr"))};
  antes[0].restore_counts(counts(), 1);
  const std::string raw = band_counts_to_json(antes, 1000000);
  CHECK(!raw.empty());
  std::vector<Controller> despues{Controller(cfg("hr")), Controller(cfg("otro"))};
  band_counts_restore(despues, raw, 1000000 + 3600);
  CHECK_EQ(despues[0].today().day.in, 300u);
  CHECK_EQ(despues[0].today().day.total, 400u);
  CHECK_EQ(despues[0].today().night.total, 120u);
  CHECK_EQ(despues[0].today().last_day.total, 720u);
  CHECK_EQ(despues[0].counted_slot(), 1);
  CHECK_EQ(despues[1].today().day.total, 0u);
}

TEST_CASE("conteo guardado: entre 12 y 36 h lo contado pasa a la franja anterior; más de 36 h no restaura") {
  std::vector<Controller> antes{Controller(cfg("hr"))};
  antes[0].restore_counts(counts(), 1);
  const std::string raw = band_counts_to_json(antes, 1000000);
  std::vector<Controller> tarde{Controller(cfg("hr"))};
  band_counts_restore(tarde, raw, 1000000 + 20 * 3600);
  CHECK_EQ(tarde[0].today().day.total, 0u);
  CHECK_EQ(tarde[0].today().last_day.total, 400u);
  CHECK_EQ(tarde[0].today().last_night.total, 120u);
  CHECK_EQ(tarde[0].counted_slot(), -1);
  std::vector<Controller> viejo{Controller(cfg("hr"))};
  band_counts_restore(viejo, raw, 1000000 + 40 * 3600);
  CHECK_EQ(viejo[0].today().last_day.total, 0u);
  std::vector<Controller> roto{Controller(cfg("hr"))};
  band_counts_restore(roto, "{\"v\":1", 1000000);
  CHECK_EQ(roto[0].today().day.total, 0u);
}
