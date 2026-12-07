#include "harness.h"
#include "fakes.h"
#include "room.h"
#include "master.h"
#include "../sim/master_host/sim_clock.h"

TEST_CASE("soak: catch-up ticks retain midnight and alert epoch spacing") {
  pc::SimClock clock;
  clock.speed = 0;  // freeze the clock: deterministic boundary witness
  std::tm local{};
  local.tm_year = 2026 - 1900; local.tm_mon = 9; local.tm_mday = 2;
  local.tm_sec = 10; local.tm_isdst = -1;
  clock.epoch_at_start = static_cast<double>(std::mktime(&local));
  const auto before = clock.at_tick(0, 20000);
  const auto midnight = clock.at_tick(10000, 20000);
  const auto after = clock.at_tick(20000, 20000);
  std::printf("SOAK clock before_sod=%d midnight_sod=%d after_sod=%d epoch_gap=%lld\n",
              before.sec_of_day, midnight.sec_of_day, after.sec_of_day,
              static_cast<long long>(after.epoch_s - before.epoch_s));
  CHECK_EQ(before.sec_of_day, 86390);
  CHECK_EQ(midnight.sec_of_day, 0);
  CHECK_EQ(after.epoch_s - before.epoch_s, 20);
  CHECK_EQ(before.day + 1, midnight.day);
  clock.valid = false;
  CHECK(!clock.at_tick(0, 20000).valid);
}

TEST_CASE("soak: accelerated dispatch wakes before short commands expire") {
  std::printf("SOAK poll_pause_ms speed1=%d speed500=%d speed1000=%d\n",
              pc::SimClock::poll_pause_ms(1), pc::SimClock::poll_pause_ms(500),
              pc::SimClock::poll_pause_ms(1000));
  CHECK_EQ(pc::SimClock::poll_pause_ms(1), 50);
  CHECK_EQ(pc::SimClock::poll_pause_ms(500), 2);
  CHECK_EQ(pc::SimClock::poll_pause_ms(1000), 1);
  CHECK_EQ(pc::SimClock::poll_pause_ms(2000), 1);
}

TEST_CASE("soak: catch-up wall sample stays fixed while processing the batch") {
  pc::SimClock clock;
  clock.speed = 0;
  clock.epoch_at_start = 1700000000;
  const double sample = clock.epoch_now();
  const auto first = clock.at_tick(0, 20000, sample);
  clock.epoch_at_start += 19;  // 19 simulated seconds spent processing this batch
  const auto next = clock.at_tick(10000, 20000, sample);
  std::printf("SOAK batch processing_delay=19 tick_gap=10 wall_gap=%lld\n",
              static_cast<long long>(next.epoch_s - first.epoch_s));
  CHECK_EQ(next.epoch_s - first.epoch_s, 10);
}

TEST_CASE("soak: quiet ESPHome output observation expires during five minute irrigation") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  cp::RoomConfig config;
  config.irrigation.pump = "r/pump";
  config.irrigation.zone_valves = {"r/valve"};
  room.configure(config);
  room.irrigate_manual(1, 300000);
  room.tick(cptest::at(10, 0), 0);
  room.on_device_state("r/valve", true, cptest::at(10, 0, 1), 1000);
  room.tick(cptest::at(10, 0, 1), 1000);
  room.on_device_state("r/pump", true, cptest::at(10, 0, 2), 2000);
  room.tick(cptest::at(10, 3, 2), 182000);
  const auto cmds = io.to("r/pump");
  const bool cut = !cmds.empty() && !cmds.back().on;
  std::printf("SOAK REPORTED quiet_output cut_before_300s=%d running=%d cause=%s\n",
              cut, room.irrigation().running(), cmds.empty() ? "none" : cmds.back().cause.c_str());
  // This witness documents the existing limitation; it does not certify successful irrigation.
  CHECK(cut);
  CHECK(room.irrigation().running());
  CHECK(!cmds.empty() && cmds.back().cause.find("bomba sin") != std::string::npos);
}

TEST_CASE("soak: irrigation reconfirms an earlier interlock OFF before closing the valve") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  cp::RoomConfig config;
  config.irrigation.pump = "r/pump";
  config.irrigation.zone_valves = {"r/valve"};
  room.configure(config);
  room.irrigate_manual(1, 300000);
  room.tick(cptest::at(10, 0), 0);
  room.on_device_state("r/valve", true, cptest::at(10, 0, 1), 1000);
  room.tick(cptest::at(10, 0, 1), 1000);
  room.on_device_state("r/pump", true, cptest::at(10, 0, 2), 2000);
  room.tick(cptest::at(10, 3, 2), 182000);
  room.on_device_state("r/pump", false, cptest::at(10, 3, 3), 183000);
  const size_t before = io.to("r/pump").size();
  room.tick(cptest::at(10, 5, 1), 301000);
  const auto commands = io.to("r/pump");
  const bool refreshed = commands.size() > before && !commands.back().on;
  // Drop the first reconfirmation: an older fresh OFF cannot acknowledge it.
  room.tick(cptest::at(10, 5, 2), 302000);
  CHECK_EQ(std::string(room.irrigation().stage()), "pump_stopped");
  CHECK(!io.to("r/valve").empty() && io.to("r/valve").back().on);
  room.tick(cptest::at(10, 5, 7), 307000);
  const auto retries = io.to("r/pump");
  CHECK(retries.size() > commands.size());
  for (size_t i = before; i < retries.size(); ++i) CHECK(!retries[i].on);
  // The fake only acknowledges commands that were actually emitted.
  if (retries.size() > commands.size())
    room.on_device_state("r/pump", false, cptest::at(10, 5, 7), 307001);
  room.tick(cptest::at(10, 5, 8), 308000);
  const auto valves = io.to("r/valve");
  if (!valves.empty() && !valves.back().on)
    room.on_device_state("r/valve", false, cptest::at(10, 5, 9), 309000);
  room.tick(cptest::at(10, 5, 10), 310000);
  bool valve_on = false;
  for (const auto &o : room.output_views(310000))
    if (o.key == "r/valve") valve_on = o.on;
  std::printf("SOAK OFF refreshed=%d running=%d stage=%s valve_on=%d\n",
              refreshed, room.irrigation().running(), room.irrigation().stage(), valve_on);
  CHECK(refreshed);
  CHECK(!room.irrigation().running());
  CHECK(!valve_on);
  const size_t completed_commands = io.to("r/pump").size();
  room.tick(cptest::at(11, 0), 3600000);
  CHECK_EQ(io.to("r/pump").size(), completed_commands);
}

TEST_CASE("soak: quiet ESPHome irrigation reads actual outputs for all 300 seconds") {
  cp::Master master(nullptr, nullptr, nullptr);
  master.begin();
  const auto wall = cptest::at(10, 0);
  master.on_discovered(cp::DriverKind::ESPHOME, "127.0.0.1", "r", true, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "", R"({"id":"r","kind":"riego","links":[
    {"entity":"switch/Bomba","key":"alias/pump","role":"bomba"},
    {"entity":"switch/Zona 1","key":"alias/valve","role":"zona1"}]})", wall, 0).status, 200);
  master.take_outbox();
  master.room().irrigate_manual(1, 300000);
  master.tick(wall, 0);
  master.on_esphome_event("r", {"state", R"({"id":"switch/Zona 1","value":true})", ""}, wall, 1000);
  master.tick(wall, 1000);
  master.on_esphome_event("r", {"state", R"({"id":"switch/Bomba","value":true})", ""}, wall, 2000);
  unsigned reads = 0, cuts = 0;
  for (uint32_t ms = 2000; ms <= 300000; ms += 1000) {
    master.on_esphome_event("r", {"ping", "{}", ""}, wall, ms);
    master.tick(wall, ms);
    for (const auto &request : master.take_outbox()) {
      if (request.purpose == cp::HttpRequest::Purpose::POLL) {
        CHECK_EQ(request.method, "GET");
        CHECK(request.path == "/switch/Bomba" || request.path == "/switch/Zona%201");
        reads++;
        master.on_response(request, 200, request.path == "/switch/Bomba"
            ? R"({"id":"switch/Bomba","value":true})" : R"({"id":"switch/Zona 1","value":true})", wall, ms);
      }
      if (request.purpose == cp::HttpRequest::Purpose::COMMAND && request.output == "alias/pump" && !request.energizes)
        cuts++;
    }
  }
  std::printf("SOAK quiet_reads=%u early_cuts=%u stage=%s\n", reads, cuts, master.room().irrigation().stage());
  CHECK(reads >= 8);
  CHECK_EQ(cuts, 0U);
  CHECK_EQ(std::string(master.room().irrigation().stage()), "pumping");
  master.tick(wall, 301000);
  CHECK_EQ(std::string(master.room().irrigation().stage()), "pump_stopped");
  // Pings and failed reads cannot certify a valve that stopped reporting its state.
  for (uint32_t ms = 302000; ms <= 483000; ms += 1000) {
    master.on_esphome_event("r", {"ping", "{}", ""}, wall, ms);
    master.tick(wall, ms);
    for (const auto &request : master.take_outbox())
      if (request.purpose == cp::HttpRequest::Purpose::POLL) master.on_response(request, 503, "", wall, ms);
  }
  bool on = false;
  CHECK(!master.room().observed("alias/valve", on));
}
