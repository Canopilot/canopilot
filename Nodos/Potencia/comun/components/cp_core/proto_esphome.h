// ESPHome web_server: stream SSE /events, JSON de estado y URLs REST.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cp {

struct SseEvent {
  std::string event;  // "state", "ping", "log"... vacío = "message"
  std::string data;   // líneas data unidas con '\n'
  std::string id;
};

// Parser incremental de Server-Sent Events: se le dan trozos como llegan del socket, cortados en
// cualquier byte, y avisa cada evento completo. Acepta LF, CR y CRLF.
class SseParser {
 public:
  using Handler = std::function<void(const SseEvent &)>;
  explicit SseParser(Handler handler) : handler_(std::move(handler)) {}

  void feed(const char *data, size_t len);
  void feed(const std::string &chunk) { this->feed(chunk.data(), chunk.size()); }
  // Reintento pedido por el servidor ("retry: 30000"), 0 si no llegó.
  unsigned long retry_ms() const { return this->retry_ms_; }

 private:
  void line_(const std::string &line);

  Handler handler_;
  std::string line_buf_;
  bool first_line_{true};
  bool last_was_cr_{false};
  SseEvent current_;
  bool has_data_{false};
  unsigned long retry_ms_{0};
};

// Espera antes de reconectar un stream SSE. Base: el "retry:" del servidor, o 5 s si no mandó.
// Cada fallo seguido la duplica hasta el tope de 60 s; un retry mayor que el tope se respeta tal cual.
inline constexpr unsigned long kSseDefaultRetryMs = 5000;
inline constexpr unsigned long kSseMaxBackoffMs = 60000;
unsigned long sse_reconnect_delay_ms(unsigned long server_retry_ms, uint32_t failures);

// Estado de una entidad, sacado del JSON de un evento "state" o de un GET REST.
struct EsphomeState {
  bool ok{false};
  std::string domain;  // "sensor", "switch", "light"...
  std::string device;  // sub-dispositivo, vacío si no hay
  std::string name;    // nombre de la entidad tal como está en el YAML; vacío con id legado
  std::string legacy_id;  // "sensor-temperature" en firmware viejo
  std::string state;      // texto: "ON", "19.8 °C"
  bool options_present{false};
  std::vector<std::string> options;
  bool has_value{false};
  float value{NAN};  // "value" numérico, o 1/0 si es booleano
  bool brightness_present{false};
  bool has_brightness{false};
  int brightness{0};
  // climate: modo ("OFF", "COOL"...) y, en el volcado inicial (detail all), límites y paso de la consigna.
  std::string mode;
  bool target_present{false};
  float target_temperature{NAN};
  float min_temp{NAN};
  float max_temp{NAN};
  float temp_step{NAN};
  // number: límites y unidad del volcado inicial (detail all); entity_category -1 = el evento no lo trae, 1 = config, 2 = diagnostico (text_sensor).
  float min_value{NAN};
  float max_value{NAN};
  std::string unit;
  int entity_category{-1};
  // "value" cuando llega como texto. En un update es la versión del sitio; current_version, la instalada (volcado inicial).
  std::string value_text;
  std::string current_version;
};

// Lee id nuevo ("domain/Nombre" o "domain/device/Nombre", 2026.8+), name_id (2026.1.3-2026.8) o
// id legado ("domain-object_id").
EsphomeState parse_esphome_state(const std::string &json);

// Codifica un segmento de ruta: todo lo que no es no-reservado (RFC 3986) va como %XX en UTF-8.
std::string url_encode_segment(const std::string &segment);

// "/switch/Living%20Room%20Light/turn_on". device vacío = entidad del dispositivo principal.
std::string esphome_action_url(const std::string &domain, const std::string &name, const std::string &action,
                               const std::string &device = "");
std::string esphome_number_set_url(const std::string &name, float value, const std::string &device = "");
std::string esphome_light_on_url(const std::string &name, int brightness, float transition_s);
// "transition=N" en segundos enteros (lo único que acepta ESPHome), o vacío si no hay rampa.
std::string esphome_transition_param(float transition_s);

}  // namespace cp
