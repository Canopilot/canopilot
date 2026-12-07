#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "harness.h"
#include "hora_nodo.h"
#include "profile.h"

constexpr int HTTP_POST = 1;

class AsyncWebServerRequest {
 public:
  AsyncWebServerRequest(int method, size_t content_length) : method_(method), content_length_(content_length) {}

  int method() const { return this->method_; }
  size_t contentLength() const { return this->content_length_; }
  void send(int status, const char *, const char *body) { this->status_ = status; this->body_ = body; }

  int status_{0};
  std::string body_;

 private:
  int method_;
  size_t content_length_;
};

namespace esphome::cp_node {

uint32_t millis() { return 1234; }

class CpNode {
 public:
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
  void handleRequest(AsyncWebServerRequest *request);

  std::atomic<uint32_t> heartbeat_count_{0};
  std::atomic<uint32_t> heartbeat_ms_{0};
  std::atomic<uint32_t> heartbeat_epoch_{0};
  std::atomic<bool> heartbeat_est_{true};
  std::atomic<int32_t> heartbeat_light_off_in_s_{-1};
  std::atomic<int32_t> heartbeat_light_on_in_s_{-1};
  std::atomic<int32_t> heartbeat_light_on_s_{-1};
  std::atomic<uint8_t> mode_for_web_{0};
  // Diario de riego del nodo: el handler lo lee bajo este mutex.
  std::mutex journal_mutex_;
  std::string journal_for_web_;
  std::string heartbeat_reply_{R"({"ok":true,"fw":{"esphome":"2026.8.2","built":1793052012}})"};
  std::vector<int *> outputs_;
  char body_[192]{};
  size_t body_len_{0};
  bool body_overflow_{false};
};

#include "cp_node_http_handlers.inc"

}  // namespace esphome::cp_node

TEST_CASE("cp_node: un POST vacío tras body abortado sólo registra vida") {
  esphome::cp_node::CpNode node;
  const std::string previous = R"({"epoch":1790000000,"epoch_est":false})";
  AsyncWebServerRequest aborted(HTTP_POST, previous.size() + 8);
  node.handleBody(&aborted, reinterpret_cast<uint8_t *>(const_cast<char *>(previous.data())), previous.size(), 0,
                  aborted.contentLength());

  AsyncWebServerRequest empty(HTTP_POST, 0);
  node.handleRequest(&empty);

  CHECK_EQ(node.heartbeat_epoch_.load(), 0U);
  CHECK_EQ(node.heartbeat_light_off_in_s_.load(), -1);
  CHECK_EQ(node.heartbeat_count_.load(), 1U);
  CHECK_EQ(empty.status_, 200);
  CHECK_EQ(empty.body_, node.heartbeat_reply_);  // el latido contesta con el firmware armado en setup()
}

TEST_CASE("potencia luz: handler entrega plazo al loop y campo ausente lo revoca") {
  esphome::cp_node::CpNode node;
  for (const auto &body : {R"({"epoch":1790000000,"epoch_est":false,"light_off_in_s":600})",
                           R"({"epoch":1790000030,"epoch_est":false})"}) {
    const std::string json(body);
    AsyncWebServerRequest request(HTTP_POST, json.size());
    node.handleBody(&request, reinterpret_cast<uint8_t *>(const_cast<char *>(json.data())), json.size(), 0, json.size());
    node.handleRequest(&request);
    CHECK_EQ(node.heartbeat_light_off_in_s_.load(), node.heartbeat_count_.load() == 1 ? 600 : -1);
  }
}
