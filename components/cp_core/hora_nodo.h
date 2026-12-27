// Hora del nodo (el master es la única fuente de hora). El latido POST /cp/hb trae su hora en
// {"epoch": uint32 segundos UTC, "epoch_est": bool, "light_off_in_s": segundos o null,
//  "light_on_in_s": segundos hasta el próximo encendido [0, 86400), "light_on_s": duración del ON [1, 86400]}.
// light_on_in_s y light_on_s van juntos (el horario de 24 h para contarlo sin master) o no van.
// "calef": las salidas con función Calefactor, seis letras hexadecimales por cada una (clave_salida); "" si no hay
// ninguna. Un latido sin "calef" (un master anterior) o con uno ilegible no dice nada: el nodo sigue con la que tenía.
// Sin latido con hora, el SNTP propio del nodo; sin
// SNTP, la última hora guardada en NVS. Cada hora ajena se envejece con el uptime desde que llegó.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "clock.h"

namespace cp {

constexpr int32_t kMaxLightOffInS = 86400;
constexpr int32_t kDaySeconds = 86400;

struct Device;

// Clave de una salida: 24 bits del hash de su nombre visible, igual en el master y en el nodo.
uint32_t clave_salida(const std::string &nombre);

// Las salidas con función Calefactor de un nodo.
struct Calefactores {
  // Con el latido más largo (102 B) entran en los 192 B que lee un nodo viejo: si no entraran, perdería también la hora.
  static constexpr size_t kMax = 13;
  std::array<uint32_t, kMax> claves{};
  size_t n{0};
  // Acá y no en el .cpp: lo usa profile.cpp, que el simulador enlaza sin hora_nodo.cpp.
  bool tiene(uint32_t clave) const {
    for (size_t i = 0; i < this->n; ++i)
      if (this->claves[i] == clave) return true;
    return false;
  }
  bool operator==(const Calefactores &otros) const;
};
std::string texto_calefactores(const Calefactores &lista);
// Todo o nada: con una sola letra mal, o de más, devuelve false y no toca `out`.
bool parse_calefactores(const char *texto, size_t len, Calefactores &out);

// Lado del master (master_reloj.cpp): el cuerpo del latido con "calef", también vacío.
std::string con_calefactores(std::string body, const Device &device);
// Lo que el respaldo de este nodo no va a hacer bien (calefactores que no entran, claves repetidas); "" si nada.
std::string aviso_calefactores(const Device &device);

// Lo que trae un latido. Sin "epoch_est" se asume estimada: ante la duda, la hora no es válida.
struct Latido {
  bool hay_epoch{false};
  int64_t epoch_s{0};
  bool est{true};
  int32_t light_off_in_s{-1};  // -1 = null, ausente o inválido; nunca se persiste
  int32_t light_on_in_s{-1};   // horario: -1 los dos si falta o es inválido alguno; nunca se persiste
  int32_t light_on_s{-1};
  bool hay_calefactores{false};  // el latido dice cuáles son: `calefactores`, que puede estar vacía
  Calefactores calefactores{};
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
  // Sólo la hora válida graba el perfil; las demás son estimadas. Hay que leerla al menos una vez cada 49 días (el loop
  // lo hace cada segundo): cada lectura corre las bases para que la cuenta no dé la vuelta con millis().
  Hora ahora(uint32_t now_ms, bool rtc_valid, int64_t rtc_epoch_s);

 private:
  struct Base {
    bool hay{false};
    bool est{true};
    int64_t epoch_s{0};
    uint32_t ms{0};  // uptime que le corresponde a epoch_s
  };
  static int64_t envejecer_(Base &base, uint32_t now_ms);
  Base latido_;
  Base guardada_;
};

}  // namespace cp
