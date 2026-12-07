// Hora del nodo (el master es la única fuente de hora). El latido POST /cp/hb trae su hora en
// {"epoch": uint32 segundos UTC, "epoch_est": bool, "light_off_in_s": segundos o null,
//  "light_on_in_s": segundos hasta el próximo encendido [0, 86400), "light_on_s": duración del ON [1, 86400]}.
// light_on_in_s y light_on_s van juntos (el horario de 24 h para contarlo sin master) o no van.
// Sin latido con hora, el SNTP propio del nodo; sin
// SNTP, la última hora guardada en NVS. Cada hora ajena se envejece con el uptime desde que llegó.
#pragma once
#include <cstddef>
#include <cstdint>

#include "clock.h"

namespace cp {

constexpr int32_t kMaxLightOffInS = 86400;
constexpr int32_t kDaySeconds = 86400;

// Lo que trae un latido. Sin "epoch_est" se asume estimada: ante la duda, la hora no es válida.
struct Latido {
  bool hay_epoch{false};
  int64_t epoch_s{0};
  bool est{true};
  int32_t light_off_in_s{-1};  // -1 = null, ausente o inválido; nunca se persiste
  int32_t light_on_in_s{-1};   // horario: -1 los dos si falta o es inválido alguno; nunca se persiste
  int32_t light_on_s{-1};
};

// false si el body no es JSON. Un JSON sin "epoch" es un latido válido sin hora.
bool parse_latido(const char *body, size_t len, Latido &out);

class HoraNodo {
 public:
  enum class Source : uint8_t { NONE, MASTER, SNTP, SAVED };
  // Latido con hora. est: el master la marca como estimada. Fuera de [kEpochMinimo, UINT32_MAX] no hace nada.
  void latido(int64_t epoch_s, bool est, uint32_t now_ms);

  // Al arrancar: la última hora guardada (<= 0: nada guardado).
  void cargar_guardada(int64_t epoch_s, uint32_t now_ms);

  struct Hora {
    bool hay{false};
    bool valid{false};
    int64_t epoch_s{0};
    Source source{Source::NONE};
  };

  // Prioridad: latido con hora válida > SNTP propio válido > latido con hora estimada > guardada.
  // Sólo la hora válida graba el perfil; las demás son estimadas.
  Hora ahora(uint32_t now_ms, bool rtc_valid, int64_t rtc_epoch_s) const;

 private:
  struct Base {
    bool hay{false};
    bool est{true};
    int64_t epoch_s{0};
    uint32_t ms{0};  // uptime en el que se recibió
  };
  Base latido_;
  Base guardada_;
};

}  // namespace cp
