#include <filesystem>
#include <map>
#include <string>
#include <sys/stat.h>

#include "datalog.h"
#include "harness.h"
#include "master.h"
#include "profile.h"
#include "proto_esphome.h"

#include "../sim/master_host/history_reader.h"

namespace history_query_pc {
#include "audit-filelog.inc"
}  // namespace history_query_pc

namespace {
class AsyncWebServerRequest {
 public:
  bool hasArg(const char *name) const { return this->params_.find(name) != this->params_.end(); }
  std::string arg(const char *name) const {
    const auto it = this->params_.find(name);
    return it == this->params_.end() ? "" : it->second;
  }

  std::map<std::string, std::string> params_;
};

struct ApiJob {
  std::string query;
};

std::string esp_request_query(AsyncWebServerRequest *request) {
  ApiJob job_storage;
  ApiJob *job = &job_storage;
#include "cp_master_http_query.inc"
  return job->query;
}

constexpr int64_t kOffset = -3 * 3600;
cp::WallTime wall_at(int32_t day, int32_t sec) {
  return {true, static_cast<int64_t>(day) * 86400 + sec - kOffset, sec, day};
}

struct HistoryFixture {
  history_query_pc::FileLog log;
  cp::Master master{nullptr, &log, nullptr};
  const int32_t day = cp::days_from_civil(2026, 9, 13);
  cp::WallTime now = wall_at(day, 6 * 3600);

  HistoryFixture() {
    static unsigned counter = 0;
    this->log.dir = ".build/esp-history-query-" + std::to_string(++counter);
    std::filesystem::create_directories(this->log.dir);
    this->master.begin();
  }

  ~HistoryFixture() { std::filesystem::remove_all(this->log.dir); }

  void row(const std::string &key, const std::string &value) {
    cp::LogRecord record;
    record.time_valid = true;
    record.epoch_s = this->now.epoch_s - 60;
    record.day = this->day;
    record.sec_of_day = this->now.sec_of_day - 60;
    record.kind = cp::LogKind::SENSOR;
    record.id = key;
    record.value = value;
    this->log.append(record);
  }

  cp::ApiResponse request(const std::map<std::string, std::string> &params) {
    AsyncWebServerRequest request;
    request.params_ = params;
    const std::string query = esp_request_query(&request);
    return this->master.api("GET", "/cp/api/history", query, "", this->now, 0);
  }
};

JsonDocument parse(const cp::ApiResponse &response) {
  JsonDocument document;
  CHECK(!deserializeJson(document, response.body));
  return document;
}
}  // namespace

TEST_CASE("ESP history: query allowlist preserves existing and documented parameters") {
  AsyncWebServerRequest request;
  request.params_ = {{"key", "a/temp"}, {"date", "2026-10-10"}, {"hours", "6"},
                     {"observed", "1"}, {"keys", "a/temp,a/rh"}, {"limit", "9"},
                     {"since", "1757757600"}, {"n", "3"}, {"unexpected", "ignore-me"}};
  CHECK_EQ(esp_request_query(&request),
           "key=a%2Ftemp&date=2026-10-10&hours=6&observed=1&keys=a%2Ftemp%2Ca%2Frh&limit=9&since=1757757600&n=3");
}

// Ajustes pide /cp/api/alerts?history=0; el ESP tiene que dejar pasar el parámetro.
TEST_CASE("ESP history: query allowlist forwards history for alerts without history") {
  AsyncWebServerRequest request;
  request.params_ = {{"history", "0"}};
  CHECK_EQ(esp_request_query(&request), "history=0");
}

TEST_CASE("ESP history: keys and hours select the common chart response") {
  HistoryFixture fixture;
  fixture.row("a/temp", "23.5");
  const auto response = fixture.request({{"keys", "a/temp"}, {"hours", "6"}});
  CHECK_EQ(response.status, 200);
  auto document = parse(response);
  CHECK_EQ(document["hours"].as<int>(), 6);
  CHECK_EQ(document["series"]["a/temp"].size(), 1U);
  CHECK_NEAR(document["series"]["a/temp"][0][1].as<double>(), 23.5, .001);
}

TEST_CASE("ESP history: an explicitly empty hours reaches common validation") {
  HistoryFixture fixture;
  const auto response = fixture.request({{"keys", "a/temp"}, {"hours", ""}});
  CHECK_EQ(response.status, 400);
}

TEST_CASE("ESP history: observed includes a received state only when requested") {
  HistoryFixture fixture;
  fixture.master.room().on_device_state("a/out", true, fixture.now, 1000);
  const auto response = fixture.request({{"keys", "a/temp"}, {"hours", "6"}, {"observed", "1"}});
  CHECK_EQ(response.status, 200);
  auto document = parse(response);
  CHECK_EQ(document["events"].size(), 1U);
  CHECK(document["events"][0][4] == "observed");
  CHECK_EQ(document["events"][0][5].as<bool>(), true);
}
