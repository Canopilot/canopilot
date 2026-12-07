#include "gateway.h"
#include "harness.h"

TEST_CASE("atajos: ESP32 comprueba el plazo antes de abrir HTTP y al reintentar") {
  cp::HttpRequest r;
  auto run = std::make_shared<cp::ShortcutRun>("pausa");
  run->deadline(2000);
  r.command.shortcut = run;
  r.command.on = false;
  auto client = 0;
  int opens = 0;
  constexpr int ESP_OK = 0;
  uint32_t now_ms = 1999;
  [[maybe_unused]] const auto millis = [&]() { return now_ms; };
  const auto esp_http_client_open = [&](int, int) { ++opens; return ESP_OK; };
  const auto esp_http_client_write = [](int, const char *, size_t) {};
  const auto esp_http_client_fetch_headers = [](int) { return 0; };
  const auto esp_http_client_is_chunked_response = [](int) { return false; };
  const auto esp_http_client_get_status_code = [](int) { return 401; };
#include "esp-http-send.inc"
  CHECK_EQ(send_once(), 401);
  now_ms = 2000;
  CHECK_EQ(send_once(), -1);
  CHECK_EQ(opens, 1);
  r.co2_off = true;
  CHECK_EQ(send_once(), 401);  // Conducta anterior del OFF de CO₂ en transporte.
  CHECK_EQ(opens, 2);
}
