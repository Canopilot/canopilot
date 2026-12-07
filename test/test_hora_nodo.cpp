#include <cstdint>

#include "harness.h"
#include "hora_nodo.h"

using namespace cp;

namespace {

// Epoch de referencia: 2026-09 (> 1.7e9, dentro del rango que acepta el nodo).
constexpr int64_t kEpoch = 1790000000;

}  // namespace

TEST_CASE("hora: sin latido ni SNTP, la última hora guardada más el uptime, estimada") {
  HoraNodo hora;
  hora.cargar_guardada(kEpoch, 1000);  // arranque
  const HoraNodo::Hora h = hora.ahora(91000, false, 0);  // 90 s después
  CHECK(h.hay);
  CHECK(!h.valid);
  CHECK(h.epoch_s == kEpoch + 90);
}

TEST_CASE("hora: sin latido, sin SNTP y sin nada guardado, no hay hora") {
  HoraNodo hora;
  CHECK(!hora.ahora(5000, false, 0).hay);
}

TEST_CASE("hora: el latido con hora válida manda y la avanza con el uptime") {
  HoraNodo hora;
  hora.cargar_guardada(kEpoch - 3600, 0);
  hora.latido(kEpoch, false, 5000);
  const HoraNodo::Hora h = hora.ahora(65000, false, 0);
  CHECK(h.hay && h.valid);
  CHECK(h.epoch_s == kEpoch + 60);
}

TEST_CASE("hora: el latido válido sigue valiendo si el master calla después") {
  HoraNodo hora;
  hora.latido(kEpoch, false, 0);
  const HoraNodo::Hora h = hora.ahora(3600000, false, 0);  // una hora sin latido
  CHECK(h.hay && h.valid);
  CHECK(h.epoch_s == kEpoch + 3600);
}

TEST_CASE("hora: un latido con epoch_est es hora estimada, no válida") {
  HoraNodo hora;
  hora.latido(kEpoch, true, 0);
  const HoraNodo::Hora h = hora.ahora(10000, false, 0);
  CHECK(h.hay && !h.valid);
  CHECK(h.epoch_s == kEpoch + 10);
}

TEST_CASE("hora: el SNTP propio gana a una hora estimada del master") {
  HoraNodo hora;
  hora.latido(kEpoch, true, 0);
  const HoraNodo::Hora h = hora.ahora(10000, true, kEpoch + 500);
  CHECK(h.valid);
  CHECK(h.epoch_s == kEpoch + 500);
}

TEST_CASE("hora: el latido con hora válida gana al SNTP propio") {
  HoraNodo hora;
  hora.latido(kEpoch, false, 0);
  const HoraNodo::Hora h = hora.ahora(10000, true, kEpoch + 999);
  CHECK(h.valid);
  CHECK(h.epoch_s == kEpoch + 10);
}

TEST_CASE("hora: sin latido, el SNTP propio da hora válida aunque haya guardada") {
  HoraNodo hora;
  hora.cargar_guardada(kEpoch - 100, 0);
  const HoraNodo::Hora h = hora.ahora(1000, true, kEpoch);
  CHECK(h.valid);
  CHECK(h.epoch_s == kEpoch);
}

TEST_CASE("hora: un latido 1 ms por delante del reloj no la hace retroceder ni dar 49 días") {
  HoraNodo hora;
  hora.latido(kEpoch, false, 5001);  // latido tomado un ms después de `now`
  const HoraNodo::Hora h = hora.ahora(5000, false, 0);
  CHECK(h.hay && h.valid);
  CHECK(h.epoch_s == kEpoch);
}

TEST_CASE("hora: el uptime que da la vuelta a los 49,7 días no rompe la cuenta") {
  HoraNodo hora;
  hora.latido(kEpoch, false, 4294967000u);  // 296 ms antes de la vuelta
  const HoraNodo::Hora h = hora.ahora(1000, false, 0);  // 1,3 s después de la vuelta
  CHECK(h.valid);
  CHECK(h.epoch_s == kEpoch + 1);
}

TEST_CASE("hora: un latido nuevo reemplaza a la hora estimada guardada") {
  HoraNodo hora;
  hora.cargar_guardada(kEpoch - 1000, 0);
  hora.latido(kEpoch, true, 0);
  CHECK(hora.ahora(0, false, 0).epoch_s == kEpoch);
}

TEST_CASE("hora: un epoch fuera de rango no cambia la hora") {
  HoraNodo hora;
  hora.latido(0, false, 0);
  hora.latido(-5, false, 0);
  hora.latido(4294967296LL, false, 0);  // no cabe en uint32
  CHECK(!hora.ahora(0, false, 0).hay);
  hora.latido(kEpoch, false, 0);
  hora.latido(0, true, 1000);  // basura después de un latido bueno: se conserva el bueno
  const HoraNodo::Hora h = hora.ahora(2000, false, 0);
  CHECK(h.valid);
  CHECK(h.epoch_s == kEpoch + 2);
}

TEST_CASE("latido: JSON con epoch y epoch_est") {
  Latido l;
  const char body[] = "{\"epoch\":1790000000,\"epoch_est\":false}";
  CHECK(parse_latido(body, sizeof(body) - 1, l));
  CHECK(l.hay_epoch);
  CHECK(l.epoch_s == kEpoch);
  CHECK(!l.est);
}

TEST_CASE("latido: sin epoch_est se asume estimada") {
  Latido l;
  const char body[] = "{\"epoch\":1790000000}";
  CHECK(parse_latido(body, sizeof(body) - 1, l));
  CHECK(l.hay_epoch && l.est);
}

TEST_CASE("latido: sin epoch no trae hora, y un body que no es JSON falla") {
  Latido l;
  const char sin_hora[] = "{\"x\":1}";
  CHECK(parse_latido(sin_hora, sizeof(sin_hora) - 1, l));
  CHECK(!l.hay_epoch);
  const char roto[] = "epoch=1790000000";
  CHECK(!parse_latido(roto, sizeof(roto) - 1, l));
  CHECK(!parse_latido("", 0, l));
}
