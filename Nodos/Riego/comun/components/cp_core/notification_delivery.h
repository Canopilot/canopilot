// Entrega de Telegram sin red: recibe avisos, tiempo y resultados explícitos del transporte.
#pragma once
#include <deque>
#include <set>
#include <string>
#include <vector>
#include "config_json.h"
#include "gateway.h"
namespace cp {
bool telegram_configured(const MasterSettings &settings);
bool telegram_request(const MasterSettings &settings, const std::string &text, HttpRequest &out);
class NotificationDelivery {
 public:
  struct Result {
    bool ok{false};
    int status{0};
    std::string detail;
    uint32_t at_ms{0};
  };
  static constexpr uint32_t kWaitMs = 20000;
  void notify(const MasterSettings &settings, const std::string &text, uint32_t now_ms);
  bool test(const MasterSettings &settings, const std::string &text, uint32_t now_ms);
  // Cierra los lotes vencidos; no ejecuta HTTP ni interviene en las decisiones de Room.
  void tick(const MasterSettings &settings, uint32_t now_ms);
  std::vector<HttpRequest> take_outbox(uint32_t now_ms);
  void complete(const HttpRequest &request, int status, const std::string &body,
                const MasterSettings &settings, uint32_t now_ms);
  bool pending(uint32_t now_ms) const;
  // Restaurar configuración descarta los pedidos en cola, como la cola compartida anterior.
  // El lote abierto y los reintentos conservan su ciclo de vida.
  void discard_queued() {
    for (const auto &request : outbox_) telegram_test_tags_.erase(request.tag);
    outbox_.clear();
  }
  const Result *last() const { return telegram_has_last_ ? &telegram_last_ : nullptr; }
  const Result *test_result() const { return telegram_has_test_ ? &telegram_test_ : nullptr; }
  uint32_t dropped() const { return telegram_dropped_; }
 private:
  void queue_telegram_(HttpRequest &request);

  std::vector<HttpRequest> outbox_;
  // Cómo salió el último aviso de Telegram (de prueba o de una alerta): sólo el status y la descripción del
  // error de Telegram, nunca el token ni la URL, que lleva el token.
  bool telegram_has_last_{false};
  Result telegram_last_;
  bool telegram_has_test_{false};
  Result telegram_test_;
  uint32_t telegram_tag_{0};  // etiqueta de la última prueba mandada: sólo su respuesta la completa
  uint32_t telegram_last_tag_{0};  // todos los avisos: sólo la respuesta del envío más nuevo actualiza last
  bool telegram_test_pending_{false};
  uint32_t telegram_test_ms_{0};
  // Avisos que no salieron y esperan reintento, en orden de envío: el primero bloquea a los que siguen.
  struct TelegramRetry {
    HttpRequest request;
    uint8_t attempts;  // reintentos ya hechos (0: falló el primer envío)
    uint32_t due_ms;   // desde cuándo puede salir de nuevo
    bool sent;         // ya salió otra vez y espera su respuesta
  };
  std::deque<TelegramRetry> telegram_retry_;
  std::set<uint32_t> inflight_;  // sólo una respuesta por pedido efectivamente entregado al transporte
  std::set<uint32_t> telegram_test_tags_;  // pruebas en vuelo: no reintentan ni esperan detrás de un aviso
  uint32_t telegram_dropped_{0};           // avisos sin enviar desde el arranque (tope, reintentos agotados o rechazo)
  std::vector<std::string> telegram_lote_;  // avisos que esperan el fin de su lote (kTelegramLoteMs), en orden
  uint32_t telegram_lote_desde_ms_{0};      // desde cuándo corre el lote abierto
};
}  // namespace cp
