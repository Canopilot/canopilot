#include "harness.h"
#include "node_journal.h"

using namespace cp;
namespace {
WallTime jr(int64_t epoch, bool estimated = false) {
  WallTime w; w.valid = true; w.epoch_s = epoch; w.est = estimated; return w;
}
}

TEST_CASE("diario del nodo: conserva un pulso menor que el tick y separa estados de ordenes") {
  NodeJournal j({"bomba", "zona1"});
  j.observe(jr(1700000000), 0, 0, NodeMode::NORMAL);
  j.observe(jr(1700000000), 200, 2, NodeMode::NORMAL);
  j.observe(jr(1700000000), 300, 3, NodeMode::NORMAL);
  j.observe(jr(1700000000), 700, 2, NodeMode::NORMAL);
  j.observe(jr(1700000001), 1000, 0, NodeMode::NORMAL);
  CHECK_EQ(j.intervals().size(), size_t{5});
  CHECK_EQ(j.intervals()[2].on_mask, uint32_t{3});
  CHECK_EQ(ms_since(j.intervals()[2].start_ms, j.intervals()[2].end_ms), uint32_t{400});
}

TEST_CASE("diario del nodo: un reinicio restaura actividad sin unir el periodo apagado") {
  NodeJournal j({"zona1"}); j.observe(jr(1700000000), 0, 1, NodeMode::BACKUP);
  j.observe(jr(1700000001), 1000, 1, NodeMode::BACKUP);
  NodeJournal restart({"zona1"}); CHECK(restart.deserialize(j.serialize()));
  restart.observe(jr(1700000060), 0, 0, NodeMode::NORMAL);
  CHECK_EQ(restart.intervals().size(), size_t{2});
  CHECK_EQ(restart.intervals()[0].end_epoch, int64_t{1700000001});
  CHECK_EQ(restart.intervals()[1].session, uint32_t{2});
  CHECK_EQ(restart.intervals()[0].on_mask, uint32_t{1});
}

TEST_CASE("diario del nodo: tiempo estimado, cambio de reloj y demora dejan cobertura separada") {
  NodeJournal j({"zona1"});
  j.observe(jr(1700000000, true), 0, 1, NodeMode::BACKUP_NO_TIME);
  j.observe(jr(1700000001), 1000, 0, NodeMode::NORMAL);
  j.observe(jr(1700000002), 2000, 0, NodeMode::NORMAL);
  j.observe(jr(1700000060), 3000, 0, NodeMode::NORMAL);
  j.observe(jr(1700000064), 7000, 0, NodeMode::NORMAL);
  CHECK_EQ(j.intervals().size(), size_t{4});
  CHECK(j.intervals()[0].time == NodeJournal::TimeQuality::ESTIMATED);
  CHECK_EQ(j.intervals()[1].end_epoch, int64_t{1700000002});
  CHECK_EQ(j.intervals()[2].end_epoch, int64_t{1700000060});
}

TEST_CASE("diario del nodo: desconocido y cola perdida no inventan continuidad y soportan wrap") {
  NodeJournal j({"zona1"});
  j.observe({}, UINT32_MAX - 500, 1, NodeMode::BACKUP_NO_TIME);
  j.observe({}, 499, 1, NodeMode::BACKUP_NO_TIME);
  CHECK_EQ(ms_since(j.intervals()[0].start_ms, j.intervals()[0].end_ms), uint32_t{1000});
  j.gap(); j.observe({}, 500, 0, NodeMode::BACKUP_NO_TIME);
  CHECK_EQ(j.intervals().size(), size_t{2});
  CHECK_EQ(j.intervals()[0].start_epoch, int64_t{-1});
}

TEST_CASE("diario del nodo: IDs exactos y documento corrupto nunca reasignan la historia") {
  NodeJournal j({"zona1", "zona2"}); j.observe(jr(1700000000), 0, 1, NodeMode::NORMAL);
  const auto blob = j.serialize(); NodeJournal same({"zona1", "zona2"}); CHECK(same.deserialize(blob));
  NodeJournal renamed({"zona2", "zona1"}); CHECK(!renamed.deserialize(blob));
  CHECK(!same.deserialize(blob.substr(0, blob.size() - 1)));
  CHECK_EQ(same.intervals().size(), size_t{1});
  CHECK(!same.deserialize("{\"version\":1,\"revision\":0,\"session\":1,\"keys\":[\"zona1\",\"zona2\"],\"rows\":[[1,5,4,0,0,1,2,0,2]]}"));
  CHECK_EQ(same.intervals()[0].on_mask, uint32_t{1});
}

TEST_CASE("diario del nodo: retencion acotada no rellena la cobertura que se descarto") {
  NodeJournal j({"zona1"});
  for (uint32_t i = 0; i < 200; ++i) j.observe(jr(1700000000 + i), i * 1000, i % 2, NodeMode::NORMAL);
  CHECK_EQ(j.intervals().size(), NodeJournal::kCapacity);
  CHECK_EQ(j.intervals().front().start_epoch, int64_t{1700000072});
  NodeJournal copy({"zona1"}); CHECK(copy.deserialize(j.serialize()));
  CHECK_EQ(copy.intervals().size(), NodeJournal::kCapacity);
}

TEST_CASE("diario del nodo: conserva el origen de reloj sin cambiar su prioridad") {
  HoraNodo h;
  CHECK(h.ahora(0, false, 0).source == HoraNodo::Source::NONE);
  h.cargar_guardada(1700000000, 0);
  CHECK(h.ahora(1000, false, 0).source == HoraNodo::Source::SAVED);
  CHECK(h.ahora(1000, true, 1700000100).source == HoraNodo::Source::SNTP);
  h.latido(1700000200, true, 1000);
  CHECK(h.ahora(1000, true, 1700000100).source == HoraNodo::Source::SNTP);
  CHECK(h.ahora(1000, false, 0).source == HoraNodo::Source::MASTER);
  h.latido(1700000300, false, 1000);
  CHECK(h.ahora(1000, true, 1700000100).source == HoraNodo::Source::MASTER);
  NodeJournal j({"zona1"});
  j.observe(jr(1700000000), 0, 1, NodeMode::NORMAL, HoraNodo::Source::SNTP);
  j.observe(jr(1700000001), 1000, 1, NodeMode::NORMAL, HoraNodo::Source::MASTER);
  CHECK_EQ(j.intervals().size(), size_t{2});
  NodeJournal restored({"zona1"}); CHECK(restored.deserialize(j.serialize()));
  CHECK(restored.intervals()[0].source == HoraNodo::Source::SNTP);
  CHECK(restored.intervals()[1].source == HoraNodo::Source::MASTER);
}
