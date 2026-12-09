// Ciclo de vida del HTTP del host. COMMAND e invalidación usan el mutex del Master.
// Inicio, recepción y aplicación usan el mutex; conexión y lectura sólo usan datos propios.
// El transporte sólo devuelve status/body propios; nunca conserva referencias al Master.
#pragma once
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "master.h"

namespace pc {
class HttpOperation {
 public:
  enum class State { PREPARED, STARTED, RECEIVED, APPLIED, CANCELLED, OBSOLETE };
  explicit HttpOperation(cp::HttpRequest request) : request_(std::move(request)) {}
  const cp::HttpRequest &request() const { return request_; }
  State state() const { return state_; }
  bool energizing_command() const {
    return request_.purpose == cp::HttpRequest::Purpose::COMMAND && request_.energizes;
  }
  // Punto de inicio de COMMAND: autorización final bajo el mutex que acepta la pausa,
  // después de conectar y antes de escribir headers/body. Conectar no autoriza a enviar.
  // now_ms: reloj monotónico del host. Una orden de un atajo vencido, detenido o reemplazado no se escribe,
  // aunque el tick todavía no haya corrido.
  bool start(const cp::Room &room, uint32_t now_ms) {
    if (state_ != State::PREPARED) return false;
    if (request_.purpose == cp::HttpRequest::Purpose::COMMAND && !request_.shortcut_current(now_ms)) invalidate();
    if (energizing_command() && (room.output_paused(request_.output) || !room.command_allowed(request_.command))) invalidate();
    if (state_ == State::CANCELLED) return false;
    state_ = State::STARTED;
    return true;
  }
  void invalidate() {
    if (state_ == State::PREPARED) state_ = State::CANCELLED;
    else if (state_ == State::STARTED || state_ == State::RECEIVED) invalidated_ = true;
  }
  void receive(int status, std::string body) {
    // Una conexión fallida no llegó al gate de escritura, pero debe cerrar su operación.
    if (state_ != State::STARTED && !(state_ == State::PREPARED && status < 0)) return;
    status_ = status;
    body_ = std::move(body);
    state_ = State::RECEIVED;
  }
  void apply(cp::Master &master, const cp::WallTime &wall, uint32_t now_ms) {
    if (state_ != State::RECEIVED) return;
    if (invalidated_) {
      state_ = State::OBSOLETE;
      return;
    }
    master.on_response(request_, status_, body_, wall, now_ms);
    state_ = State::APPLIED;
  }
 private:
  const cp::HttpRequest request_;
  State state_{State::PREPARED};
  bool invalidated_{false};
  int status_{-1};
  std::string body_;
};
using PendingHttp = std::shared_ptr<HttpOperation>;

// Datos del despacho, no intención de la sala. Las referencias débiles no retienen colas canceladas.
class HttpDispatchLedger {
 public:
  PendingHttp prepare(cp::HttpRequest request) {
    auto op = std::make_shared<HttpOperation>(std::move(request));
    if (op->energizing_command()) pending_.push_back(op);
    return op;
  }
  // Invocar antes de soltar el mutex tras tick/API: incluye lo ya extraído del outbox,
  // las colas de DeviceDispatch y la operación iniciada. Reanudar nunca revierte la invalidación.
  void invalidate_paused(const cp::Room &room) {
    pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](const auto &weak) {
      auto op = weak.lock();
      if (!op) return true;
      const auto state = op->state();
      if (state == HttpOperation::State::APPLIED || state == HttpOperation::State::CANCELLED ||
          state == HttpOperation::State::OBSOLETE) return true;
      if (room.output_paused(op->request().output)) op->invalidate();
      return op->state() == HttpOperation::State::CANCELLED;
    }), pending_.end());
  }
 private:
  std::vector<std::weak_ptr<HttpOperation>> pending_;
};
}  // namespace pc
