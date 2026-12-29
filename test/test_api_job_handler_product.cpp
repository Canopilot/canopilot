#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "harness.h"
#include "../components/cp_master/api_job_lifecycle.h"

namespace {

struct SemaphoreStub {};
std::atomic<unsigned> semaphore_deletes{0};
std::atomic<unsigned> semaphore_gives{0};
std::atomic<unsigned> file_frees{0};

void vSemaphoreDelete(SemaphoreStub *semaphore) {
  if (semaphore != nullptr) {
    semaphore_deletes.fetch_add(1);
    delete semaphore;
  }
}

int xSemaphoreGive(SemaphoreStub *semaphore) {
  if (semaphore != nullptr) semaphore_gives.fetch_add(1);
  return 1;
}

void heap_caps_free(void *memory) {
  if (memory != nullptr) {
    file_frees.fetch_add(1);
    delete[] static_cast<uint8_t *>(memory);
  }
}

struct Tracker { std::atomic<unsigned> destroyed{0}; };
struct FakeResponse { int status{200}; std::string content_type{"application/json"}; std::string body{"{\"ok\":true}"}; };

}  // namespace

namespace esphome::cp_master {

using SemaphoreHandle_t = SemaphoreStub *;

struct ApiJob {
  explicit ApiJob(std::shared_ptr<Tracker> tracker) : tracker(std::move(tracker)), done(new SemaphoreStub) {}
  ~ApiJob() { this->tracker->destroyed.fetch_add(1); }

  std::shared_ptr<Tracker> tracker;
  std::atomic<unsigned> references{2};
  std::atomic<int> state{API_JOB_PENDING};
  uint8_t *file{nullptr};
  size_t file_len{0};
  SemaphoreHandle_t done{nullptr};
  FakeResponse response;
};

class AsyncWebServerRequest {
 public:
  void send(int status, const char *content_type, const char *body) {
    this->status = status;
    this->content_type = content_type;
    this->body = body;
  }
  int status{0};
  std::string content_type;
  std::string body;
};

class CpMaster {
 public:
  static void finish_api_job_(ApiJob *job, bool completed);
  static void release_api_job_(ApiJob *job);
  bool timeout_api_job_(AsyncWebServerRequest *request, ApiJob *job);
};

#include "api_job_lifecycle_methods.inc"

}  // namespace esphome::cp_master

TEST_CASE("API handler exacto: timeout en PENDING responde no ejecutado y suelta una referencia") {
  using namespace esphome::cp_master;
  auto tracker = std::make_shared<Tracker>();
  const unsigned frees_before = file_frees.load(), sems_before = semaphore_deletes.load();
  const unsigned gives_before = semaphore_gives.load();
  auto *job = new ApiJob(tracker);
  job->file = new uint8_t[1]{'p'};
  AsyncWebServerRequest request;
  CpMaster master;

  CHECK(!master.timeout_api_job_(&request, job));
  CHECK_EQ(request.status, 503);
  CHECK(request.body.find("no se ejecutó") != std::string::npos);
  CHECK_EQ(job->state.load(), API_JOB_ABANDONED);
  CHECK_EQ(job->references.load(), 1U);
  CHECK_EQ(tracker->destroyed.load(), 0U);
  const bool completed = run_api_job(job->state, []() {});
  CHECK(!completed);
  CpMaster::finish_api_job_(job, completed);  // el loop extrae el pendiente abandonado
  CHECK_EQ(tracker->destroyed.load(), 1U);
  CHECK_EQ(semaphore_deletes.load() - sems_before, 1U);
  CHECK_EQ(file_frees.load() - frees_before, 1U);
  CHECK_EQ(semaphore_gives.load() - gives_before, 0U);
}

TEST_CASE("API handler exacto: timeout en RUNNING es incierto y el loop conserva propiedad hasta terminar") {
  using namespace esphome::cp_master;
  auto tracker = std::make_shared<Tracker>();
  const unsigned frees_before = file_frees.load(), sems_before = semaphore_deletes.load();
  const unsigned gives_before = semaphore_gives.load();
  auto *job = new ApiJob(tracker);
  job->file = new uint8_t[1]{'r'};
  AsyncWebServerRequest request;
  CpMaster master;
  std::mutex mutex;
  std::condition_variable cv;
  bool entered = false, finish = false, worker_wait_expired = false;
  bool completed = true;
  std::thread worker([&]() {
    completed = run_api_job(job->state, [&]() {
      std::unique_lock<std::mutex> lock(mutex);
      entered = true;
      cv.notify_all();
      worker_wait_expired = !cv.wait_for(lock, std::chrono::seconds(5), [&]() { return finish; });
      job->response.body = "mutación terminada";
    });
    CpMaster::finish_api_job_(job, completed);
  });
  {
    std::unique_lock<std::mutex> lock(mutex);
    CHECK(cv.wait_for(lock, std::chrono::seconds(5), [&]() { return entered; }));
  }
  CHECK_EQ(job->state.load(), API_JOB_RUNNING);
  CHECK(!master.timeout_api_job_(&request, job));
  CHECK_EQ(request.status, 503);
  CHECK(request.body.find("resultado incierto") != std::string::npos);
  CHECK(request.body.find("consultar el estado") != std::string::npos);
  CHECK_EQ(job->references.load(), 1U);
  CHECK_EQ(tracker->destroyed.load(), 0U);
  {
    std::lock_guard<std::mutex> lock(mutex);
    finish = true;
  }
  cv.notify_all();
  worker.join();
  CHECK(!worker_wait_expired);
  CHECK(!completed);
  job = nullptr;  // el loop soltó la última referencia al finalizar
  CHECK_EQ(tracker->destroyed.load(), 1U);
  CHECK_EQ(semaphore_deletes.load() - sems_before, 1U);
  CHECK_EQ(file_frees.load() - frees_before, 1U);
  CHECK_EQ(semaphore_gives.load() - gives_before, 0U);
}

TEST_CASE("API handler exacto: RESOLVED antes de Give usa respuesta lista sin tomar un wait infinito") {
  using namespace esphome::cp_master;
  auto tracker = std::make_shared<Tracker>();
  const unsigned frees_before = file_frees.load(), sems_before = semaphore_deletes.load();
  const unsigned gives_before = semaphore_gives.load();
  auto *job = new ApiJob(tracker);
  job->file = new uint8_t[1]{'x'};
  job->file_len = 1;
  CHECK(run_api_job(job->state, [&]() { job->response.body = "listo"; }));
  CHECK_EQ(job->state.load(), API_JOB_RESOLVED);

  AsyncWebServerRequest request;
  CpMaster master;
  CHECK(master.timeout_api_job_(&request, job));  // timeout venció después de RESOLVED, antes de Give
  CHECK_EQ(request.status, 0);
  CHECK_EQ(job->response.body, std::string("listo"));
  CHECK_EQ(job->references.load(), 2U);
  CHECK_EQ(tracker->destroyed.load(), 0U);

  // El loop alcanza Give exactamente una vez y suelta su referencia; httpd aún puede leer el buffer.
  CpMaster::finish_api_job_(job, true);
  CHECK_EQ(semaphore_gives.load() - gives_before, 1U);
  CHECK_EQ(job->references.load(), 1U);
  CHECK_EQ(tracker->destroyed.load(), 0U);
  CHECK_EQ(job->file[0], static_cast<uint8_t>('x'));
  heap_caps_free(job->file);
  job->file = nullptr;
  CpMaster::release_api_job_(job);
  CHECK_EQ(tracker->destroyed.load(), 1U);
  CHECK_EQ(semaphore_deletes.load() - sems_before, 1U);
  CHECK_EQ(file_frees.load() - frees_before, 1U);
}
