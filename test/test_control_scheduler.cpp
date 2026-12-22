#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include "master.h"
#include "fakes.h"
#include "harness.h"

#include "../sim/master_host/device_dispatch.h"

namespace {
struct ModelClock {
  const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  const double speed = 1.0;
  // x10: 250 ms reales modelan las esperas de 2500 ms del witness original.
  uint32_t millis() const {
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count() * 10);
  }
  cp::WallTime now() const { return cptest::at_second(10 * 3600 + millis() / 1000); }
  double epoch_now() const { return static_cast<double>(now().epoch_s); }
  cp::WallTime at_tick(uint32_t tick, uint32_t, double) const {
    return cptest::at_second(10 * 3600 + tick / 1000);
  }
};
void host_ticks(cp::Master &master, ModelClock &clock, uint32_t &last, bool &first) {
  // El bloque real marca el latido del ping y, sólo en sim/test_ping.sh y sim/test_trabado.sh, alarga el tick: acá nada de eso.
  struct { void marcar(int64_t) {} } latido;
  const int tick_lento_ms = 0;
  int trabado_s = 0;
#include "host-tick.inc"
}
}

TEST_CASE("control seguridad: cuatro equipos lentos no frenan corte de bomba") {
  cp::Master master(nullptr, nullptr, nullptr);
  master.begin();
  for (int i = 0; i < 4; ++i) {
    const std::string name = "slow" + std::to_string(i);
    master.registry().add_manual(cp::DriverKind::SHELLY, "127.0.0.1", name, uint16_t(19100 + i));
    master.registry().confirm(name, "", "Sala", "", {});
  }
  master.on_discovered(cp::DriverKind::ESPHOME, "127.0.0.1", "cp-riego", true, 0, 19110);
  auto response = master.api("POST", "/cp/api/devices/confirm", "",
      R"({"id":"cp-riego","new_id":"riego1","room":"Sala","kind":"riego","links":[{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"}]})",
      cptest::at(10, 0), 0);
  CHECK_EQ(response.status, 200);
  master.take_outbox();
  CHECK(master.room().irrigate_manual(1, 1000));
  ModelClock clock;
  std::mutex mutex;
  std::atomic<int> on_ms{-1}, off_ms{-1}, polls{0};
  uint32_t last = 0;
  bool first = true;
  {
    pc::DeviceDispatch transport([&](const pc::PendingHttp &operation) {
      const auto &q = operation->request();
      if (q.purpose == cp::HttpRequest::Purpose::POLL) {
        ++polls;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
      }
      std::lock_guard<std::mutex> lock(mutex);
      if (q.purpose == cp::HttpRequest::Purpose::COMMAND) {
        if (q.path.find("turn_on") != std::string::npos) {
          on_ms.store(int(clock.millis()));
          master.room().on_device_state("riego1/bomba", true, clock.now(), clock.millis());
        }
        if (q.path.find("turn_off") != std::string::npos) {
          off_ms.store(int(clock.millis()));
          master.room().on_device_state("riego1/bomba", false, clock.now(), clock.millis());
        }
      }
      master.on_response(q, q.purpose == cp::HttpRequest::Purpose::POLL ? -1 : 200, "", clock.now(), clock.millis());
    });
    auto run = [&]() {
      std::vector<cp::HttpRequest> out;
      {
        std::lock_guard<std::mutex> lock(mutex);
        host_ticks(master, clock, last, first);
        out = master.take_outbox();
      }
      for (const auto &q : out) transport.submit(std::make_shared<pc::HttpOperation>(q));
    };
    do {
      run();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (clock.millis() < 5000);
    run(); // en el baseline entrega el OFF recién después de las cuatro esperas
  }
  std::printf("bomba: pump_ON_model_ms=%d pump_OFF_model_ms=%d slow_polls=%d\n", on_ms.load(), off_ms.load(), polls.load());
  CHECK_EQ(polls.load(), 4);
  CHECK(on_ms.load() >= 0 && off_ms.load() >= 1000);
  CHECK(off_ms.load() - on_ms.load() <= 2000);

  // Un ON que seguía en cola al vencer no debe salir después del corte.
  std::mutex gate_mutex;
  std::condition_variable gate_cv;
  bool release = false;
  std::atomic<bool> entered{false};
  std::atomic<int> queued_on{0}, queued_off{0};
  std::thread watchdog([&]() {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    { std::lock_guard<std::mutex> lock(gate_mutex); release = true; }
    gate_cv.notify_all();
  });
  {
    pc::DeviceDispatch transport([&](const pc::PendingHttp &operation) {
      const auto &q = operation->request();
      if (q.purpose == cp::HttpRequest::Purpose::POLL) {
        entered.store(true);
        std::unique_lock<std::mutex> lock(gate_mutex);
        gate_cv.wait(lock, [&]() { return release; });
      } else {
        if (q.path == "on") ++queued_on;
        if (q.path == "off") ++queued_off;
      }
    });
    cp::HttpRequest poll;
    poll.host = "127.0.0.1"; poll.port = 19111; poll.purpose = cp::HttpRequest::Purpose::POLL;
    transport.submit(std::make_shared<pc::HttpOperation>(poll));
    while (!entered.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    cp::HttpRequest command = poll;
    command.purpose = cp::HttpRequest::Purpose::COMMAND;
    command.output = "valve"; command.path = "on";
    transport.submit(std::make_shared<pc::HttpOperation>(command));
    command.path = "off";
    transport.submit(std::make_shared<pc::HttpOperation>(command));
    { std::lock_guard<std::mutex> lock(gate_mutex); release = true; }
    gate_cv.notify_all();
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (queued_off.load() == 0 && std::chrono::steady_clock::now() < end)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  watchdog.join();
  CHECK_EQ(queued_on.load(), 0);
  CHECK_EQ(queued_off.load(), 1);
}

TEST_CASE("control seguridad: bomba espera valvula observada con HTTP separado") {
  cptest::FakeIo io;
  cp::Room room(&io, nullptr, nullptr);
  cp::RoomConfig config;
  config.irrigation.pump = "pump";
  config.irrigation.zone_valves = {"valve"};
  room.configure(config);
  room.irrigate_manual(1, 1000);
  room.tick(cptest::at(10, 0), 0);
  room.tick(cptest::at(10, 0, 1), 1000);
  CHECK(io.to("pump").empty() || !io.to("pump").back().on);
  room.on_device_state("valve", true, cptest::at(10, 0, 2), 2000);
  room.tick(cptest::at(10, 0, 2), 2000);
  CHECK(!io.to("pump").empty() && io.to("pump").back().on);
  room.tick(cptest::at(10, 0, 3), 3000);
  CHECK(!io.to("pump").empty() && !io.to("pump").back().on);

  cptest::FakeIo manual_io;
  cp::Room manual(&manual_io, nullptr, nullptr);
  manual.configure(config);
  manual.on_device_state("pump", false, cptest::at(10, 0), 0);
  manual.manual("valve", true, 0);
  manual.manual("pump", true, 0);
  manual.tick(cptest::at(10, 0), 0);
  CHECK(!manual_io.to("pump").empty() && !manual_io.to("pump").back().on);
}

TEST_CASE("endpoint replacement: OFF cancels queued ON at old endpoint") {
  std::mutex mu;
  std::condition_variable cv;
  bool entered = false, release = false, off_sent = false, barrier = false;
  std::atomic<bool> stale_on{false};
  auto wait_for = [&](bool &flag) {
    std::unique_lock<std::mutex> lock(mu);
    return cv.wait_for(lock, std::chrono::seconds(2), [&] { return flag; });
  };

  {
    pc::DeviceDispatch dispatch([&](const pc::PendingHttp &operation) {
      const auto &r = operation->request();
      if (r.path == "/block") {
        std::unique_lock<std::mutex> lock(mu);
        entered = true;
        cv.notify_all();
        cv.wait(lock, [&] { return release; });
      } else if (r.path == "/new-off") {
        std::lock_guard<std::mutex> lock(mu);
        off_sent = true;
        cv.notify_all();
      } else if (r.path == "/old-on") {
        stale_on.store(true);
      } else if (r.path == "/barrier") {
        std::lock_guard<std::mutex> lock(mu);
        barrier = true;
        cv.notify_all();
      }
    });

    cp::HttpRequest block;
    block.host = "old"; block.port = 19111;
    block.purpose = cp::HttpRequest::Purpose::POLL;
    block.path = "/block";
    dispatch.submit(std::make_shared<pc::HttpOperation>(block));
    const bool got_entered = wait_for(entered);
    CHECK(got_entered);
    if (!got_entered) {
      { std::lock_guard<std::mutex> lock(mu); release = true; }
      cv.notify_all();
      return;
    }

    auto on = block;
    on.purpose = cp::HttpRequest::Purpose::COMMAND;
    on.output = "pump/out"; on.energizes = true; on.path = "/old-on";
    dispatch.submit(std::make_shared<pc::HttpOperation>(on));

    auto fence = block;
    fence.path = "/barrier";
    dispatch.submit(std::make_shared<pc::HttpOperation>(fence));

    auto off = on;
    off.host = "new"; off.port = 19112;
    off.energizes = false; off.path = "/new-off";
    dispatch.submit(std::make_shared<pc::HttpOperation>(off));
    const bool got_off = wait_for(off_sent);
    CHECK(got_off);

    { std::lock_guard<std::mutex> lock(mu); release = true; }
    cv.notify_all();
    CHECK(wait_for(barrier));
  }

  CHECK(!stale_on.load());
}
