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

TEST_CASE("hora: pasados los 49,7 días sin latido la hora sigue, y no retrocede") {
  constexpr uint32_t kArranque = 123456u;
  constexpr int64_t kDias = 160;  // más de tres vueltas de millis()
  HoraNodo latido, guardada;
  latido.latido(kEpoch, false, kArranque);
  guardada.cargar_guardada(kEpoch, kArranque);
  for (int64_t s = 0; s <= kDias * 86400; s += 600) {
    const uint32_t now = kArranque + static_cast<uint32_t>(s * 1000 + 7);
    const HoraNodo::Hora h = latido.ahora(now, true, kEpoch + 5);
    const HoraNodo::Hora g = guardada.ahora(now, false, 0);
    if (h.epoch_s == kEpoch + s && h.valid && g.epoch_s == kEpoch + s && !g.valid) continue;
    CHECK_EQ(h.epoch_s, kEpoch + s);
    CHECK_EQ(g.epoch_s, kEpoch + s);
    break;
  }
}

TEST_CASE("hora: lo que el SNTP tapó más de 49,7 días sigue en hora si el SNTP deja de valer") {
  HoraNodo latido, guardada;
  latido.latido(kEpoch, true, 0);
  guardada.cargar_guardada(kEpoch, 0);
  for (int64_t s = 0; s < 60 * 86400; s += 600) {
    const uint32_t now = static_cast<uint32_t>(s * 1000);
    CHECK_EQ(latido.ahora(now, true, kEpoch + 5).epoch_s, kEpoch + 5);
    CHECK_EQ(guardada.ahora(now, true, kEpoch + 5).epoch_s, kEpoch + 5);
  }
  const uint32_t fin = static_cast<uint32_t>(60LL * 86400 * 1000);
  CHECK_EQ(latido.ahora(fin, false, 0).epoch_s, kEpoch + 60 * 86400);
  CHECK_EQ(guardada.ahora(fin, false, 0).epoch_s, kEpoch + 60 * 86400);
}

TEST_CASE("hora: leerla con un millis() anterior al de la lectura previa no la mueve") {
  HoraNodo hora;
  hora.latido(kEpoch, false, 0);
  for (int64_t s = 0; s <= 60 * 86400; s += 60) {
    const uint32_t now = static_cast<uint32_t>(s * 1000);
    const int64_t despues = hora.ahora(now + 900, false, 0).epoch_s;
    const int64_t antes = hora.ahora(now, false, 0).epoch_s;
    const int64_t atras = s > 60 ? hora.ahora(now - 5000, false, 0).epoch_s : kEpoch + s - 5;
    if (antes == kEpoch + s && despues == kEpoch + s && atras == kEpoch + s - 5) continue;
    CHECK_EQ(antes, kEpoch + s);
    CHECK_EQ(despues, kEpoch + s);
    CHECK_EQ(atras, kEpoch + s - 5);
    break;
  }
}
