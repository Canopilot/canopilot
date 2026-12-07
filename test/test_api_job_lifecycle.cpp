#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include "../components/cp_master/api_job_lifecycle.h"
#include "../components/cp_master/api_request_body.h"
#include "harness.h"

TEST_CASE("API job abandoned before the loop is not executed") {
  std::atomic<int> state{2};
  bool mutated = false;
  const bool completed = esphome::cp_master::run_api_job(state, [&]() { mutated = true; });
  CHECK(!completed);
  CHECK(!mutated);
  CHECK_EQ(state.load(), 2);
}

TEST_CASE("API timeout distinguishes work that started from work still pending") {
  using namespace esphome::cp_master;
  std::atomic<int> state{API_JOB_PENDING};
  std::mutex mutex;
  std::condition_variable cv;
  bool entered = false;
  bool release = false;
  bool mutated = false;
  bool completed = true;
  int state_at_work = API_JOB_PENDING;
  int timeout_result = 0;  // 1 = not started, 2 = uncertain, 3 = resolved

  std::thread loop([&]() {
    completed = run_api_job(state, [&]() {
      std::unique_lock<std::mutex> lock(mutex);
      state_at_work = state.load();
      entered = true;
      cv.notify_all();
    cv.wait_for(lock, std::chrono::seconds(5), [&]() { return release; });
      mutated = true;
    });
  });

  {
    std::unique_lock<std::mutex> lock(mutex);
    CHECK(cv.wait_for(lock, std::chrono::seconds(5), [&]() { return entered; }));
  }
  // This is the handler's bounded timeout transition. Keep the literal RUNNING value so
  // this acceptance test also compiles against the pre-fix helper and fails by assertion.
  int expected = API_JOB_PENDING;
  if (state.compare_exchange_strong(expected, API_JOB_ABANDONED)) {
    timeout_result = 1;
  } else {
    expected = 3;
    if (state.compare_exchange_strong(expected, API_JOB_ABANDONED)) timeout_result = 2;
    else timeout_result = expected == API_JOB_RESOLVED ? 3 : 2;
  }
  {
    std::lock_guard<std::mutex> lock(mutex);
    release = true;
  }
  cv.notify_all();
  loop.join();

  CHECK_EQ(state_at_work, 3);
  CHECK_EQ(timeout_result, 2);
  CHECK(mutated);
  CHECK(!completed);
  CHECK_EQ(state.load(), API_JOB_ABANDONED);
}

TEST_CASE("empty POST cannot take a body left by an incomplete request") {
  std::string body_buffer = "{\"minutes\":60}";  // fragment received before httpd_req_recv fails
  const std::string body = esphome::cp_master::take_api_request_body(body_buffer, true, 0);
  CHECK(body.empty());
  CHECK(body_buffer.empty());
}

TEST_CASE("POST de otro origen se rechaza; sin Origin o del mismo host pasa") {
  using esphome::cp_master::api_origin_allowed;
  CHECK(api_origin_allowed("", "192.168.1.5"));
  CHECK(api_origin_allowed("http://192.168.1.5", "192.168.1.5"));
  CHECK(api_origin_allowed("http://192.168.1.5:80", "192.168.1.5"));
  CHECK(api_origin_allowed("http://Canopilot.local", "canopilot.local:80"));
  CHECK(api_origin_allowed("http://127.0.0.1:8080", "127.0.0.1:8080"));
  CHECK(!api_origin_allowed("http://127.0.0.1:8081", "127.0.0.1:8080"));
  CHECK(!api_origin_allowed("https://malo.example", "192.168.1.5"));
  CHECK(!api_origin_allowed("null", "192.168.1.5"));
  CHECK(!api_origin_allowed("http://192.168.1.5.malo.example", "192.168.1.5"));
}

TEST_CASE("a complete POST takes its buffered body") {
  std::string body_buffer = "{\"minutes\":60}";
  const std::string body = esphome::cp_master::take_api_request_body(body_buffer, true, 14);
  CHECK_EQ(body, std::string("{\"minutes\":60}"));
  CHECK(body_buffer.empty());
}
