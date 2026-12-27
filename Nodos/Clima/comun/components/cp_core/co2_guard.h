// Guardián del CO2: bloquea el gas ante cinco casos que el controlador solo no ve, y se suelta solo cuando la
// causa desaparece (sin botón). Ninguno se guarda: al reiniciar se vuelve a evaluar.
// - Alto: la lectura pasó el tope; se suelta al bajar del tope menos la histéresis.
// - Sube con la válvula cerrada: de día, con el gas cerrado y pasada la mezcla, el CO2 sigue subiendo (válvula pegada, relé
//   soldado, pérdida o una fuente de afuera). El software no la cierra: hay que cerrar la llave de la garrafa. Se
//   suelta cuando deja de subir o se apagan las luces. Si sube tan rápido que no lo explica un pulso, bloquea antes,
//   sin esperar el settle (disparo rápido).
// - Congelado: el sensor repite exactamente el mismo número mucho tiempo. Un sensor trabado bajo haría pulsar para
//   siempre. Se suelta cuando la lectura vuelve a moverse de verdad.
// - Errático: lecturas imposibles o saltos que ninguna sala da (un sensor mojado). Se suelta tras un rato limpio.
// - Puerta: la puerta de una sala lleva co2_door_min minutos abierta (Ajustes; 0 = apagado). No depende de la
//   lectura de CO2. Se suelta al cerrarla.
// - Puerta sin lectura: con el corte por puerta prendido, una puerta que no informa (su equipo callado, el sensor en
//   unknown o sin ninguna lectura desde el arranque) cuenta como abierta: no se sabe si alguien entró. Se suelta
//   cuando la puerta vuelve a informar.
// Que los pulsos no suban el CO2 (garrafa vacía, llave cerrada, regulador chico, sala que pierde) no bloquea:
// es dirección segura y sólo se avisa (weak). Bajo empty_ppm con la válvula pulsando y sin subir avisa sin esperar la hora.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace cp {

// Tope duro de inyección: desde acá no entra gas, ni en automático ni en manual. Ajustes lo puede bajar, nunca subir.
constexpr float kCo2HardMaxPpm = 2000.0f;

enum class Co2Block : uint8_t { HIGH = 1, RISES_CLOSED = 2, FROZEN = 4, ERRATIC = 8, DOOR = 16, DOOR_UNKNOWN = 32 };
constexpr Co2Block kCo2Blocks[] = {Co2Block::HIGH, Co2Block::RISES_CLOSED, Co2Block::FROZEN, Co2Block::ERRATIC,
                                   Co2Block::DOOR, Co2Block::DOOR_UNKNOWN};

// "alto", "sube_cerrada", "congelado", "erratico", "puerta".
const char *to_string(Co2Block block);

struct Co2GuardConfig {
  float max_ppm{kCo2HardMaxPpm};  // tope (Ajustes lo baja, nunca lo sube de kCo2HardMaxPpm)
  float max_hysteresis_ppm{100.0f};  // se suelta al bajar de max_ppm - esto
  float rise_ppm_min{30.0f};  // con la válvula cerrada, subir más rápido ya no se explica (Ajustes)
  float rise_night_factor{2.0f};  // de noche, el umbral de subida es este múltiplo del de día (respiración)
  uint32_t rise_window_ms{60000};
  uint8_t rise_confirms{3};  // ventanas seguidas sobre el umbral para bloquear
  uint8_t rise_release_windows{5};  // ventanas seguidas sin subir (bajo un tercio del umbral) para soltar
  uint32_t settle_ms{120000};  // margen después de la espera de mezcla
  // Disparo rápido: con la válvula cerrada y pasada la mezcla (sin esperar el settle), subir fast_rise_factor veces
  // rise_ppm_min en fast_windows ventanas seguidas ya no lo explica un pulso: bloquea.
  float fast_rise_factor{3.0f};
  uint8_t fast_windows{2};
  uint32_t frozen_ms{300000};  // el mismo número exacto 5 min...
  uint16_t frozen_min_readings{12};  // ...en al menos tantas lecturas
  uint16_t frozen_release_changes{8};  // para soltar: cambios de lectura...
  float frozen_release_span_ppm{3.0f};  // ...que abran al menos este rango (un sensor roto que alterna dos números no)
  float jump_ppm{300.0f};  // salto imposible: más que esto entre dos lecturas...
  float jump_ppm_s{30.0f};  // ...y más rápido que esto
  uint8_t erratic_events{3};  // tantos saltos o lecturas imposibles...
  uint32_t erratic_window_ms{300000};  // ...en esta ventana
  uint32_t erratic_release_ms{600000};  // limpio este tiempo para soltar
  uint32_t weak_window_ms{3600000};  // pidiendo CO2 1 h con pulsos...
  uint8_t weak_min_pulses{3};
  float weak_min_rise_ppm{20.0f};  // ...y no subió esto: aviso
  // El ruido de un sensor alcanza para subir weak_min_rise_ppm con la garrafa vacía. Lejos del objetivo se pide una
  // subida que el ruido no da: pidiendo el mismo tiempo, a más de low_deficit_ppm, sin haber subido low_min_rise_ppm.
  float low_deficit_ppm{150.0f};
  float low_min_rise_ppm{100.0f};
  // Con luz y la puerta cerrada, menos CO2 que afuera, un pulso en los últimos empty_pulse_ms y sin subir al ritmo que
  // pide low_min_rise_ppm: no está entrando gas.
  float empty_ppm{400.0f};  // se suelta weak_min_rise_ppm más arriba
  uint32_t empty_pulse_ms{1200000};
  uint32_t empty_window_ms{300000};  // la subida se mide entre los promedios de dos ventanas seguidas
  uint32_t door_min_ms{0};  // puerta abierta este tiempo corta el gas; 0 = nunca (Ajustes: co2_door_min)
};

// Lo que la sala le pasa en cada tick.
struct Co2GuardInput {
  uint32_t now_ms{0};
  bool have_ppm{false};  // lectura vigente del controlador de CO2
  float ppm{0.0f};
  bool valve_open{false};  // alguna salida de gas mandada u observada prendida
  bool lights_on{false};  // sólo de día se distingue una pérdida de la respiración nocturna
  uint32_t mix_wait_ms{0};  // espera de mezcla del controlador de CO2
  bool demand{false};  // el controlador está pidiendo CO2
  float target_ppm{0.0f};  // su objetivo; 0 = sin objetivo
  bool exhaust_on{false};  // con el extractor andando, que el CO2 no suba no acusa a nadie
  uint32_t door_open_ms{0};  // cuánto lleva abierta la puerta más tiempo; 0 = cerrada o sin puerta
  bool door_unknown{false};  // alguna puerta sin lectura vigente (equipo callado, unknown o nunca informó)
};

class Co2Guard {
 public:
  void set_config(const Co2GuardConfig &config) {
    this->config_ = config;
  }
  const Co2GuardConfig &config() const {
    return this->config_;
  }

  // Cada lectura cruda de un sensor de la fuente de CO2, antes de descartar las imposibles. NaN = sin lectura.
  void on_reading(const std::string &key, float ppm, uint32_t now_ms);
  void step(const Co2GuardInput &in);
  // La fuente cambió: olvida los sensores que ya no son fuente (keep false) y vuelve a evaluar el congelado, que no
  // puede quedar trabado por un sensor que ya no se lee.
  void retain(const std::function<bool(const std::string &)> &keep);

  bool blocked() const {
    return this->blocks_ != 0;
  }
  bool has(Co2Block block) const {
    return (this->blocks_ & static_cast<uint8_t>(block)) != 0;
  }
  uint8_t blocks() const {
    return this->blocks_;
  }
  // Pide hace weak_window_ms y el CO2 no sube, o está bajo empty_ppm con la válvula pulsando.
  bool weak() const {
    return this->weak_.stalled || this->low_.stalled || this->empty_;
  }
  bool empty() const {
    return this->empty_;
  }
  // Cuánto le falta para el objetivo, si además está lejos; 0 si no.
  float low_by_ppm() const {
    return this->low_.stalled ? this->low_by_ppm_ : 0.0f;
  }
  // El texto del aviso de un bloqueo, y el de cuando se suelta.
  std::string text(Co2Block block) const;
  std::string release_text(Co2Block block) const;
  // Sensor que sostiene un congelado o un errático. Vacío si el bloqueo no es de un sensor, o si ya no queda rastro.
  std::string cause_key(Co2Block block) const;

 private:
  struct Track {
    bool have{false};
    float last{0.0f};
    uint32_t last_ms{0};
    float same{0.0f};  // número que se repite
    uint32_t same_since_ms{0};
    uint16_t same_count{0};
    std::vector<uint32_t> events;  // saltos y lecturas imposibles, para la ventana de errático
    uint32_t last_event_ms{0};
    bool any_event{false};
    // Congelado ya bloqueado: evidencia de vida desde que bloqueó.
    bool frozen{false};
    uint16_t changes{0};
    float lo{0.0f};
    float hi{0.0f};
  };
  void set_(Co2Block block, bool on);
  void update_frozen_();  // congelado = algún sensor de la fuente congelado
  bool quiet_(uint32_t now_ms) const;  // válvula cerrada y pasada la mezcla y el settle
  bool closed_past_mix_(uint32_t now_ms) const;  // válvula cerrada y pasada la mezcla (sin el settle)

  Co2GuardConfig config_;
  uint8_t blocks_{0};
  std::map<std::string, Track> tracks_;

  bool started_{false};
  bool was_open_{false};
  uint32_t closed_at_ms_{0};
  uint32_t mix_wait_ms_{0};
  bool open_now_{false};
  // Subida con la válvula cerrada.
  bool have_rate_ref_{false};
  bool rate_lights_on_{true};
  uint32_t rate_ref_ms_{0};
  float rate_ref_ppm_{0.0f};
  uint8_t rise_count_{0};
  uint8_t calm_count_{0};
  // Disparo rápido: ventana propia, arranca al cumplirse la mezcla (no al settle).
  bool have_fast_ref_{false};
  uint32_t fast_ref_ms_{0};
  float fast_ref_ppm_{0.0f};
  uint8_t fast_count_{0};
  // Ventana de «pide y no sube»: desde cuándo, su mínimo y los pulsos que lleva.
  struct Stall {
    bool on{false};
    bool stalled{false};
    uint32_t since_ms{0};
    float min_ppm{0.0f};
    uint8_t pulses{0};
    void step(bool asking, bool opened, float ppm, float min_rise_ppm, uint32_t now_ms, const Co2GuardConfig &c);
  };
  Stall weak_, low_;  // low_: además, lejos del objetivo
  float low_by_ppm_{0.0f};
  // Pulsos con la puerta cerrada y sin extractor: los demás se van afuera y no dicen nada de la garrafa.
  bool empty_{false};
  bool pulsed_{false};
  uint32_t last_pulse_ms_{0};
  // Promedio del CO2 por ventana desde el primer pulso: el ruido del sensor no cuenta como subida, y una garrafa que se
  // vacía después deja de subir en la ventana que sigue.
  struct Trend {
    uint32_t since_ms{0};
    double sum{0.0};
    uint32_t n{0};
    std::optional<float> last;  // promedio de la ventana anterior
    std::optional<bool> rising;  // sin dos ventanas todavía no se sabe
    void step(float ppm, uint32_t now_ms, uint32_t window_ms, float min_rise_ppm);
  };
  Trend trend_;
};

}  // namespace cp
