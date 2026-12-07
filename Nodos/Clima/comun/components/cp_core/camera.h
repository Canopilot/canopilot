// components/cp_core/camera.h — lógica pura de cámaras (sin red ni disco). La usa el master de la PC
// (sim/master_host) y a futuro el del ESP32. Contrato fijo: no cambiar firmas sin avisar a quien lo usa.
#pragma once
#include <cstdint>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <string>
#include <vector>

namespace cp::camera {

struct Config {
  std::string id;              // [a-z0-9-]{1,32}
  std::string name;
  std::string host;            // IP o nombre; vacío = cámara sin configurar
  int port = 8080;             // puerto del snapshot de esp32_camera_web_server
  int photos_per_day = 4;      // 0..48; 0 = sin fotos programadas
  int live_interval_s = 1;     // 1..60; intervalo mínimo entre capturas del live
};

bool valid_id(const std::string &id);
bool valid_date(const std::string &d);            // AAAA-MM-DD
bool valid_photo_name(const std::string &f);      // HHMMSS-mmm.jpg
std::string photo_name(uint32_t sec_of_day, uint32_t ms);

// Segundos del día de cada toma: n repartidas dentro de la luz, centradas en n tramos iguales
// (t_k = on_s + (k + 0.5) * light_s / n, módulo 86400). Vacío si n <= 0 o light_s == 0.
std::vector<uint32_t> photo_times(uint32_t on_s, uint32_t light_s, int n);

// Índice de la toma a disparar ahora, o -1. Dispara si sec_of_day cae en [t, t + grace_s) y el bit k de
// done_mask está apagado (el llamador lo prende al tomarla y lo limpia al cambiar el día). Las vencidas no se recuperan.
int due_photo(const std::vector<uint32_t> &times, uint32_t sec_of_day, uint64_t done_mask, uint32_t grace_s = 120);

// JSON <-> lista de cámaras. read_config descarta entradas con id inválido o repetido y acota los rangos.
std::vector<Config> read_config(const std::string &json);
std::string write_config(const std::vector<Config> &cams);

// Cuadro compartido de una cámara; thread-safe. Una sola captura en curso: los que llegan mientras tanto esperan esa.
class Shared {
 public:
  using Capture = std::function<bool(std::string &jpeg)>;
  // Reusa el último cuadro si tiene menos de interval_ms. Si la última captura exitosa fue hace más de idle_ms (o
  // nunca), captura dos veces y descarta la primera (ESPHome puede entregar un cuadro viejo de su cola).
  // false si la captura falla; out queda sin tocar.
  bool frame(uint64_t now_ms, uint32_t interval_ms, const Capture &capture, std::string &out, uint32_t idle_ms = 10000);
 private:
  std::mutex mu_;
  std::condition_variable cv_;
  bool busy_ = false;
  bool have_ = false;
  uint64_t at_ms_ = 0;
  std::string last_;
};

}  // namespace cp::camera
