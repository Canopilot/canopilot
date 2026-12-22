// Latido del tick para /cp/api/ping. El ping no toma el mutex del Master: contesta que el proceso está vivo y cuánto
// hace que terminó el último tick (tick_age_ms). Así un tick largo (disco lento, una compilación en la PC) no hace
// fallar el ping, y el supervisor (tools/pc-master/correr.ps1) mata sólo cuando el tick deja de avanzar.
// Con ticks lentos tick_age_ms vuelve a cero en cada uno: atraso_ms dice cuánto va detrás de la hora el master.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

namespace pc {

inline int64_t steady_ms() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

struct Latido {
  // Arranca en «ahora»: antes del primer tick la edad cuenta desde que arrancó el proceso.
  std::atomic<int64_t> tick_ms{steady_ms()};
  // Lo que faltaba para llegar a la hora al terminar ese tick.
  std::atomic<int64_t> pendiente_ms{0};
  void marcar(int64_t pendiente = 0, int64_t now = steady_ms()) {
    this->pendiente_ms.store(pendiente);
    this->tick_ms.store(now);
  }
  int64_t edad_ms(int64_t now = steady_ms()) const {
    const int64_t t = this->tick_ms.load();
    return now > t ? now - t : 0;
  }
  // Normal: menos de ~2 s (el tick es de 1 s). Sigue creciendo mientras un tick no termina.
  int64_t atraso_ms(int64_t now = steady_ms()) const { return this->pendiente_ms.load() + this->edad_ms(now); }
};

inline std::string ping_json(const Latido &latido, int64_t now = steady_ms()) {
  return "{\"ok\":true,\"tick_age_ms\":" + std::to_string(latido.edad_ms(now)) +
         ",\"atraso_ms\":" + std::to_string(latido.atraso_ms(now)) + "}";
}

}  // namespace pc
