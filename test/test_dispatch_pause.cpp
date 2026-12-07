#include <atomic>
#include <chrono>
#include <condition_variable>
#include <thread>
#include <functional>
#include <memory>
#include <mutex>
#include <sys/types.h>
#include "configured_store.h"
#include "master.h"
#include "fakes.h"
#include "harness.h"
#include "../sim/master_host/host_timing.h"
#include "../sim/master_host/device_dispatch.h"

// El callback extraído del host usa este transporte; no hay sockets ni esperas temporales.
namespace httplib {
struct Response { int status{200}; std::string body; };
using Result = std::shared_ptr<Response>;
static std::function<Result(const std::string &)> transport;
static std::function<bool(const std::string &)> connecting;
static std::function<void(const std::string &)> writing;
enum class Error { Success, Timeout };
struct Stream {
  Error get_error() const { return error_; }
  Error error_{Error::Success};
  virtual ~Stream() = default;
  virtual bool is_readable() const { return true; }
  virtual bool wait_readable() const { return true; }
  virtual bool wait_writable() const { return true; }
  virtual bool is_peer_alive() const { return true; }
  virtual ssize_t read(char *, size_t) { return 0; }
  virtual ssize_t write(const char *, size_t size) { return static_cast<ssize_t>(size); }
  virtual void get_remote_ip_and_port(std::string &, int &) const {}
  virtual void get_local_ip_and_port(std::string &, int &) const {}
  virtual int socket() const { return -1; }
  virtual time_t duration() const { return 0; }
  virtual void set_read_timeout(time_t, time_t = 0) {}
  virtual const char *buffered_data(size_t &size) const { size = 0; return nullptr; }
  virtual void consume_buffered(size_t) {}
};
namespace detail {
template <class Callback>
bool process_client_socket(int, time_t, time_t, time_t, time_t, time_t,
                           std::chrono::steady_clock::time_point, Callback callback) {
  struct Wire : Stream {
    ssize_t write(const char *data, size_t size) override {
      if (writing) writing(std::string(data, size));
      return static_cast<ssize_t>(size);
    }
  } wire;
  return callback(wire);
}
}
struct ClientImpl {
  ClientImpl(const std::string &, int) {}
  virtual ~ClientImpl() = default;
  void set_connection_timeout(int, int) {}
  void set_read_timeout(int, int) {}
  void set_basic_auth(const std::string &, const std::string &) {}
  Result Get(const std::string &path) { return send_(path, ""); }
  Result Post(const std::string &path, const std::string &body, const std::string &) { return send_(path, body); }
 protected:
  struct Socket { int sock{-1}; };
  time_t read_timeout_sec_{3}, read_timeout_usec_{0}, write_timeout_sec_{5}, write_timeout_usec_{0}, max_timeout_msec_{0};
  virtual bool process_socket(const Socket &, std::chrono::steady_clock::time_point start,
                              std::function<bool(Stream &)> callback) {
    return detail::process_client_socket(-1, 3, 0, 5, 0, 0, start, callback);
  }
 private:
  Result send_(const std::string &path, const std::string &body) {
    if (connecting && !connecting(path)) return {};
    Result result;
    const bool ok = process_socket(Socket{}, std::chrono::steady_clock::now(), [&](Stream &wire) {
      if (wire.write(path.data(), path.size()) < 0) return false;
      if (!body.empty() && wire.write(body.data(), body.size()) < 0) return false;
      if (!wire.wait_readable()) return false;
      result = transport(path);
      return static_cast<bool>(result);
    });
    return ok ? result : Result{};
  }
};
}
#include "../sim/master_host/dispatch_http_client.h"

namespace {
using State = pc::HttpOperation::State;
struct Barrier {
  std::mutex mutex;
  std::condition_variable cv;
  bool entered{false}, released{false};
  void arrive() {
    std::unique_lock<std::mutex> lock(mutex);
    entered = true;
    cv.notify_all();
    cv.wait(lock, [&] { return released; });
  }
  bool wait() {
    std::unique_lock<std::mutex> lock(mutex);
    return cv.wait_for(lock, std::chrono::seconds(2), [&] { return entered; });
  }
  void release() {
    std::lock_guard<std::mutex> lock(mutex);
    released = true;
    cv.notify_all();
  }
};
struct MemoryStore : cptest::ConfiguredStore {
  std::map<std::string, std::string> data;
  bool load(const std::string &key, std::string &out) override {
    auto it = data.find(key); if (it == data.end()) return false;
    out = it->second; return true;
  }
  bool save(const std::string &key, const std::string &value) override { data[key] = value; return true; }
};
struct DispatchFixture {
  MemoryStore store;
  cp::Master master{&store, nullptr, nullptr};
  std::mutex mutex;
  std::atomic<uint32_t> tick_ms{1000};
  pc::HostTiming timing{""};
  pc::HttpDispatchLedger http_dispatch;
  struct Clock {
    cp::WallTime now() const { return cptest::at(10, 0); }
    uint32_t millis() const { return 1000; }
  } clock;
  DispatchFixture() {
    httplib::connecting = {};
    httplib::writing = {};
    master.begin();
    CHECK_EQ(api("devices/add", R"({"id":"p","driver":"esphome","host":"127.0.0.1"})").status, 200);
    CHECK_EQ(api("devices/confirm", R"({"id":"p","kind":"potencia","links":[{"entity":"switch/Salida","key":"p/out","role":"extractor"}]})").status, 200);
    master.take_outbox();
  }
  pc::PendingHttp prepare(bool on = true, const std::string &output = "p/out") {
    std::lock_guard<std::mutex> lock(mutex);
    cp::HttpRequest r;
    r.device = "p"; r.output = output; r.host = "127.0.0.1";
    r.path = on ? "/old-on" : "/off"; r.energizes = on;
    r.command.output = r.output; r.command.on = on;
    return http_dispatch.prepare(std::move(r));
  }
  auto callback() {
#include "host-dispatch.inc"
    return send;
  }
  cp::ApiResponse api(const std::string &path, const std::string &body) {
    struct Request {
      std::string method, path, body;
      std::string get_header_value(const char *) const { return ""; }
    } req{"POST", "/cp/api/" + path, body};
    std::string query;
    cp::ApiResponse r;
    std::lock_guard<std::mutex> lock(mutex);
#include "host-dispatch-api.inc"
    return r;
  }
  void pause() { CHECK_EQ(api("shortcut", R"({"id":"fumigar"})").status, 200); }
  void resume() { CHECK_EQ(api("shortcut/stop", "{}").status, 200); }
};
}

TEST_CASE("dispatch pausa y reanudacion invalidan ON preparado antes de iniciar") {
  DispatchFixture f;
  auto pending = f.prepare();
  int sent = 0;
  httplib::transport = [&](const std::string &) { ++sent; return std::make_shared<httplib::Response>(); };
  Barrier before_dispatch;
  std::thread worker([&] { before_dispatch.arrive(); f.callback()(pending); });
  CHECK(before_dispatch.wait());
  f.pause();
  f.resume();
  before_dispatch.release();
  worker.join();
  CHECK_EQ(sent, 0);
  CHECK(pending->state() == State::CANCELLED);
  // Reanudar no resucita lo anterior. Sólo un despacho nuevo puede iniciar.
  auto fresh = f.prepare();
  f.callback()(fresh);
  CHECK_EQ(sent, 1);
  CHECK(fresh->state() == State::APPLIED);
}

TEST_CASE("dispatch pausa antes del inicio conserva OFF y salidas no afectadas") {
  DispatchFixture f;
  auto on = f.prepare();
  auto off = f.prepare(false);
  auto other = f.prepare(true, "other/out");
  int sent = 0;
  httplib::transport = [&](const std::string &) { ++sent; return std::make_shared<httplib::Response>(); };
  f.pause();
  f.callback()(on);
  f.callback()(off);
  f.callback()(other);
  CHECK(on->state() == State::CANCELLED);
  CHECK(off->state() == State::APPLIED);
  CHECK(other->state() == State::APPLIED);
  CHECK_EQ(sent, 2);
}

TEST_CASE("dispatch respuesta retenida permite tick y pausa antes de aplicar") {
  DispatchFixture f;
  auto pending = f.prepare();
  Barrier in_transport;
  httplib::transport = [&](const std::string &) {
    in_transport.arrive();
    return std::make_shared<httplib::Response>();
  };
  std::thread worker([&] { f.callback()(pending); });
  const bool entered = in_transport.wait();
  CHECK(entered);
  // La barrera publica STARTED; el worker no toca ese dato hasta que lo liberamos.
  if (entered) CHECK(pending->state() == State::STARTED);
  const bool acquired = f.mutex.try_lock();
  if (acquired) f.mutex.unlock();
  CHECK(acquired);
  if (acquired) {
    // Tick y API deben avanzar mientras el equipo retiene la respuesta.
    {
      std::lock_guard<std::mutex> lock(f.mutex);
      f.master.tick(f.clock.now(), 2000);
      f.tick_ms.store(2000);
    }
    f.pause();
    f.resume();
  }
  in_transport.release();
  worker.join();
  CHECK(pending->state() == State::OBSOLETE);
  CHECK_EQ(f.tick_ms.load(), 2000U);
  CHECK(!pending->start(f.master.room(), f.tick_ms)); // no se puede despachar dos veces
}

TEST_CASE("dispatch respuesta tardia tras pausa y reanudacion no restaura intencion") {
  // Las dos intercalaciones de recepción y pausa conservan la invalidación.
  for (bool received_before_pause : {false, true}) {
    DispatchFixture f;
    CHECK_EQ(f.api("manual", R"({"output":"p/out","on":true})").status, 200);
    auto pending = f.prepare();
    {
      std::lock_guard<std::mutex> lock(f.mutex);
      CHECK(pending->start(f.master.room(), f.tick_ms));
      if (received_before_pause) pending->receive(200, "old reply");
    }
    Barrier reply;
    std::thread worker([&] {
      reply.arrive();
      std::lock_guard<std::mutex> lock(f.mutex);
      if (!received_before_pause) pending->receive(200, "old reply");
      pending->apply(f.master, f.clock.now(), 9000);
    });
    CHECK(reply.wait());
    f.pause();
    f.resume();
    auto *device = f.master.registry().find("p");
    const auto seen_before = device->last_seen_ms;
    reply.release();
    worker.join();
    CHECK(pending->state() == State::OBSOLETE);
    CHECK_EQ(device->last_seen_ms, seen_before); // on_response(200) habría actualizado presencia a 9000
    const auto intention = f.master.room().arbiter().resolve("p/out");
    CHECK(!intention.known || !intention.on);
    pending->apply(f.master, f.clock.now(), 10000);
    CHECK_EQ(device->last_seen_ms, seen_before);
  }
}

TEST_CASE("dispatch respuesta conserva snapshot y errores no se convierten en exito") {
  DispatchFixture f;
  cp::HttpRequest source;
  source.device = "p"; source.path = "/snapshot"; source.host = "127.0.0.1";
  auto pending = f.http_dispatch.prepare(source);
  source.path = "/mutated";
  std::string sent;
  httplib::transport = [&](const std::string &path) { sent = path; return httplib::Result{}; };
  const auto before = f.master.registry().find("p")->last_seen_ms;
  f.callback()(pending);
  CHECK_EQ(sent, std::string("/snapshot"));
  CHECK(pending->state() == State::APPLIED);
  CHECK_EQ(f.master.registry().find("p")->last_seen_ms, before);
}

TEST_CASE("dispatch pausa invalida ON que esperaba en cola sin necesitar otro comando") {
  DispatchFixture f;
  auto on = f.prepare();
  cp::HttpRequest poll;
  poll.purpose = cp::HttpRequest::Purpose::POLL;
  poll.host = "127.0.0.1"; poll.path = "/blocked-poll";
  auto blocked = f.http_dispatch.prepare(poll);
  poll.path = "/fence";
  auto fence_op = f.http_dispatch.prepare(poll);
  Barrier blocked_reply, fence;
  int on_sent = 0;
  httplib::transport = [&](const std::string &path) {
    if (path == "/blocked-poll") blocked_reply.arrive();
    else if (path == "/fence") fence.arrive();
    else ++on_sent;
    return std::make_shared<httplib::Response>();
  };
  {
    pc::DeviceDispatch dispatch([&](const pc::PendingHttp &op) { f.callback()(op); });
    dispatch.submit(blocked);
    CHECK(blocked_reply.wait());
    dispatch.submit(on);
    dispatch.submit(fence_op);
    f.pause();
    f.resume();
    blocked_reply.release();
    CHECK(fence.wait()); // la cola pasó por el ON cancelado; no depende de un sleep
    fence.release();
  }
  CHECK_EQ(on_sent, 0);
  CHECK(on->state() == State::CANCELLED);
  CHECK(blocked->state() == State::APPLIED);
  CHECK(fence_op->state() == State::APPLIED);
}

TEST_CASE("dispatch sondeo tardio conserva observacion sin recuperar el manual anterior") {
  DispatchFixture f;
  CHECK_EQ(f.api("manual", R"({"output":"p/out","on":true})").status, 200);
  cp::HttpRequest poll;
  poll.purpose = cp::HttpRequest::Purpose::POLL;
  poll.device = "p"; poll.output = "p/out"; poll.host = "127.0.0.1";
  poll.path = "/switch/Salida";
  auto pending = f.http_dispatch.prepare(poll);
  Barrier response;
  httplib::transport = [&](const std::string &) {
    response.arrive();
    auto result = std::make_shared<httplib::Response>();
    result->body = R"({"name_id":"switch/Salida","state":"ON","value":true})";
    return result;
  };
  std::thread worker([&] { f.callback()(pending); });
  CHECK(response.wait());
  f.pause();
  f.resume();
  response.release();
  worker.join();
  CHECK(pending->state() == State::APPLIED); // telemetría: no es la intención de un COMMAND
  bool observed = false;
  CHECK(f.master.room().observed("p/out", observed));
  CHECK(observed);
  const auto intention = f.master.room().arbiter().resolve("p/out");
  CHECK(!intention.known || !intention.on);
}

TEST_CASE("dispatch conexion retenida permite tick y pausa cancela escritura tras reanudar") {
  DispatchFixture f;
  auto pending = f.prepare();
  Barrier connection;
  int sent = 0;
  httplib::connecting = [&](const std::string &) { connection.arrive(); return true; };
  httplib::writing = [&](const std::string &) { ++sent; };
  httplib::transport = [&](const std::string &) { return std::make_shared<httplib::Response>(); };
  std::thread worker([&] { f.callback()(pending); });
  CHECK(connection.wait());
  const bool acquired = f.mutex.try_lock();
  if (acquired) {
    f.master.tick(f.clock.now(), 2000);
    f.tick_ms.store(2000);
    f.mutex.unlock();
    f.pause();
    f.resume();
  }
  CHECK(acquired);
  connection.release();
  worker.join();
  CHECK_EQ(sent, 0);
  CHECK(pending->state() == State::CANCELLED);
}

TEST_CASE("dispatch escritura de headers y body comparte mutex con pausa") {
  DispatchFixture f;
  cp::HttpRequest request;
  request.host = "127.0.0.1"; request.device = "p"; request.output = "p/out";
  request.method = "POST"; request.path = "/on"; request.body = "body ON"; request.energizes = true;
  auto pending = f.http_dispatch.prepare(request);
  Barrier body, reply;
  int writes = 0;
  httplib::writing = [&](const std::string &data) { ++writes; if (data == "body ON") body.arrive(); };
  httplib::transport = [&](const std::string &) { reply.arrive(); return std::make_shared<httplib::Response>(); };
  std::thread worker([&] { f.callback()(pending); });
  CHECK(body.wait());
  const bool acquired_during_send = f.mutex.try_lock();
  if (acquired_during_send) f.mutex.unlock();
  CHECK(!acquired_during_send);
  body.release();
  CHECK(reply.wait());
  const bool acquired_during_reply = f.mutex.try_lock();
  if (acquired_during_reply) f.mutex.unlock();
  CHECK(acquired_during_reply);
  if (acquired_during_reply) f.pause();
  reply.release();
  worker.join();
  CHECK_EQ(writes, 2);
  CHECK(pending->state() == State::OBSOLETE);
}

TEST_CASE("dispatch errores de conexion y timeout terminan una sola vez sin presencia falsa") {
  for (bool connection_error : {true, false}) {
    DispatchFixture f;
    auto pending = f.prepare();
    int writes = 0;
    httplib::connecting = [&](const std::string &) { return !connection_error; };
    httplib::writing = [&](const std::string &) { ++writes; };
    httplib::transport = [&](const std::string &) { return httplib::Result{}; };
    const auto before = f.master.registry().find("p")->last_seen_ms;
    f.callback()(pending);
    CHECK(pending->state() == State::APPLIED);
    CHECK_EQ(writes, connection_error ? 0 : 1);
    CHECK_EQ(f.master.registry().find("p")->last_seen_ms, before);
    CHECK(!pending->start(f.master.room(), f.tick_ms));
    pending->receive(200, "must not apply");
    pending->apply(f.master, f.clock.now(), 9000);
    CHECK_EQ(f.master.registry().find("p")->last_seen_ms, before);
    const bool acquired = f.mutex.try_lock();
    CHECK(acquired);
    if (acquired) f.mutex.unlock();
  }
}

TEST_CASE("dispatch gate libera al leer o fallar y rechaza toda escritura posterior") {
  httplib::writing = {};
  for (int read_path = 0; read_path < 5; ++read_path) {
    httplib::Stream wire;
    wire.error_ = httplib::Error::Timeout;
    int releases = 0;
    {
      pc::HttpWriteStream gated(wire, [&] { ++releases; });
      CHECK_EQ(gated.write("headers", 7), 7);
      CHECK_EQ(gated.write("body", 4), 4);
      CHECK(gated.get_error() == httplib::Error::Timeout);
      CHECK_EQ(releases, 0);
      char byte = 0;
      size_t size = 0;
      if (read_path == 0) gated.read(&byte, 1);
      if (read_path == 1) gated.wait_readable();
      if (read_path == 2) gated.is_readable();
      if (read_path == 3) gated.buffered_data(size);
      if (read_path < 4) {
        CHECK_EQ(releases, 1);
        CHECK_EQ(gated.write("late ON", 7), -1);
      }
    }
    CHECK_EQ(releases, 1);
  }
}
