// Reinicios de nodos: el gateway los anota en el Device cuando el uptime (sensor Prendido) vuelve para atrás; acá
// pasan al historial con su motivo (o «sin motivo» si no llega en un minuto) y, si un nodo se reinicia más de
// node_restarts_hour veces en una hora, sale un aviso. Un reinicio solo no avisa: queda en el historial y en la ficha.

#include "master.h"
#include "master_internal.h"

namespace cp {

void Master::step_restarts_(const WallTime &wall, uint32_t now_ms) {
  Alerts &alerts = this->room_.alerts();
  for (auto &d : this->registry_.devices_mut()) {
    uint32_t last_hour = 0;
    const NodeRestart *last = nullptr;
    for (auto &r : d.restarts) {
      if (!r.logged && (!r.reason.empty() || ms_since(r.seen_ms, now_ms) >= kRestartReasonWaitMs)) {
        r.logged = true;
        this->event_(d.id, "reinicio", r.reason.empty() ? "sin motivo" : r.reason, wall, now_ms);
      }
      if (ms_since(r.boot_ms, now_ms) < 3600000U) last_hour++;
      last = &r;
    }
    const std::string key = "reinicios:" + d.id;
    const uint32_t limit = this->settings_.node_restarts_hour;
    if (d.status == DeviceStatus::CONFIRMED && limit > 0 && last_hour > limit) {
      alerts.raise(key,
                   display_name(d) + " se reinició " + std::to_string(last_hour) + " veces en la última hora" +
                       (last != nullptr && !last->reason.empty() ? " (último motivo: " + last->reason + ")" : "") +
                       ". Revisar la alimentación y el cable del nodo; cada reinicio está en su ficha, en Equipos.",
                   now_ms, "dispositivos\n" + d.id, d.id);
    } else if (alerts.active().count(key) != 0) {
      alerts.clear(key, now_ms);
    }
  }
}

}  // namespace cp
