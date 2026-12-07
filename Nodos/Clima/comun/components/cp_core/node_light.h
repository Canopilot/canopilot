#pragma once

#include "hora_nodo.h"

namespace cp {

// MASTER: manda el master. CONTINUE: sólo se conserva lo ya prendido. ON: el horario contado prende. OFF: apagado.
enum class NodeLightAction : uint8_t { MASTER, CONTINUE, OFF, ON };

// Permiso de luz de este arranque. Sólo el latido real habilita nuevos ON. Sin master, si el último latido trajo el
// horario, el nodo lo cuenta con su uptime: termina la franja que encontró prendida (no prende una que el master tenía
// apagada) y desde el siguiente encendido prende y apaga solo. Un reinicio pierde la cuenta: sin latido real no prende.
// Sin horario (master viejo), sólo se conservan los canales ya ON hasta el plazo. No aprende ni guarda intención.
class NodeLight {
 public:
  explicit NodeLight(uint32_t silence_ms) : silence_ms_(silence_ms) {}
  void heartbeat(const Latido &latido, uint32_t now_ms);
  NodeLightAction action(uint32_t now_ms);
  bool keep_on(bool currently_on, uint32_t now_ms);

 private:
  void age_(uint32_t now_ms);
  uint32_t silence_ms_;
  uint32_t last_ms_{0}, master_left_ms_{0}, light_left_ms_{0};
  bool started_{false}, real_seen_{false}, deadline_known_{false}, continuation_valid_{false};
  // Horario contado: posición en el día desde el último encendido, y cuánto dura el ON.
  bool cycle_known_{false}, cycle_edge_{false};
  uint32_t cycle_pos_ms_{0}, cycle_on_ms_{0};
};

// En el borde físico: una salida OFF no puede arrancar en CONTINUE, incluso si
// recibe un ON directo al dimmer. Recuerda el nivel aplicado, no la intención REST.
class NodeLightOutput {
 public:
  float apply(NodeLightAction action, float requested);
  bool needs_off(NodeLightAction action) const;

 private:
  bool on_{false};
};

}  // namespace cp
