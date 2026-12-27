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
  std::mutex calefactores_mutex_;
  bool llegaron_calefactores_{false};
  cp::Calefactores latido_calefactores_;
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

TEST_CASE("calefactor respaldo: el handler entrega la lista y un cuerpo que no entra no la toca, pero cuenta") {
  esphome::cp_node::CpNode node;
  const auto post = [&node](const std::string &json) {
    AsyncWebServerRequest request(HTTP_POST, json.size());
    // En dos partes, como puede llegar por la red.
    const size_t mitad = json.size() / 2;
    auto *data = reinterpret_cast<uint8_t *>(const_cast<char *>(json.data()));
    node.handleBody(&request, data, mitad, 0, json.size());
    node.handleBody(&request, data + mitad, json.size() - mitad, mitad, json.size());
    node.handleRequest(&request);
    CHECK_EQ(request.status_, 200);
  };
  const std::string base = R"({"epoch":1790000000,"epoch_est":false,"light_off_in_s":600)";
  post(base + R"(,"calef":"0000ffabcdef"})");
  CHECK(node.llegaron_calefactores_);
  CHECK_EQ(node.latido_calefactores_.n, 2U);
  CHECK(node.latido_calefactores_.tiene(0x0000FF) && node.latido_calefactores_.tiene(0xABCDEF));
  // Dañada: la lista no se toca y la hora y la luz valen.
  post(base + R"(,"calef":"0000f"})");
  CHECK_EQ(node.latido_calefactores_.n, 2U);
  CHECK_EQ(node.heartbeat_epoch_.load(), 1790000000U);
  CHECK_EQ(node.heartbeat_light_off_in_s_.load(), 600);
  // No entra en el búfer: el cuerpo se ignora entero y el latido cuenta.
  post(base + ",\"calef\":\"" + std::string(180, 'a') + "\"}");
  CHECK_EQ(node.latido_calefactores_.n, 2U);
  CHECK_EQ(node.heartbeat_count_.load(), 3U);
  // Sin el campo (un master anterior): tampoco se toca.
  node.llegaron_calefactores_ = false;
  post(base + "}");
  CHECK(!node.llegaron_calefactores_);
  CHECK_EQ(node.latido_calefactores_.n, 2U);
  // Vacía: ninguno.
  post(base + R"(,"calef":""})");
  CHECK(node.llegaron_calefactores_);
  CHECK_EQ(node.latido_calefactores_.n, 0U);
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
