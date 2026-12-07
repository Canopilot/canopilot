// Hora del día en minutos: la aritmética de horarios y offsets de luz vuelve siempre a [0, 1440).
#pragma once
#include <cstdint>

namespace cp {

constexpr int32_t kMinutesPerDay = 1440;

// Lleva cualquier cantidad de minutos (negativa incluida) a un minuto del día en [0, 1440).
int32_t tod_wrap(int32_t minutes);

// Minutos que faltan para llegar de `from` a `to` avanzando en el reloj, en [0, 1440).
int32_t tod_until(int32_t from, int32_t to);

}  // namespace cp
