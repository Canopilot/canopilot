#pragma once

#include <atomic>
#include <functional>
#include <utility>

#include "proto_esphome.h"

namespace pc {

class SseConnections {
 public:
  using Handler = std::function<void(const cp::SseEvent &, uint32_t)>;

  cp::SseParser open(Handler handler) {
    // Cada conexión empieza con un volcado nuevo, aunque el host o el id SSE no cambien.
    uint32_t connection = ++this->next_;
    if (connection == 0) connection = ++this->next_;
    return cp::SseParser([handler = std::move(handler), connection](const cp::SseEvent &event) {
      handler(event, connection);
    });
  }

 private:
  std::atomic<uint32_t> next_{0};
};

}  // namespace pc
