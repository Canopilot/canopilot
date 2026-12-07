#pragma once

#include <atomic>
#include <utility>

namespace esphome::cp_master {

enum ApiJobState : int { API_JOB_PENDING = 0, API_JOB_RESOLVED = 1, API_JOB_ABANDONED = 2, API_JOB_RUNNING = 3 };

// Host-testable part of the HTTPD/loop ownership handshake.
template <typename Work>
bool run_api_job(std::atomic<int> &state, Work &&work) {
  int expected = API_JOB_PENDING;
  if (!state.compare_exchange_strong(expected, API_JOB_RUNNING)) return false;
  std::forward<Work>(work)();
  expected = API_JOB_RUNNING;
  return state.compare_exchange_strong(expected, API_JOB_RESOLVED);
}

}  // namespace esphome::cp_master
