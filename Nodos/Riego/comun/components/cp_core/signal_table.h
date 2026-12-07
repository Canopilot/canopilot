// Lecturas de sensores con vencimiento: un dato viejo no gobierna nada.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace cp {

enum class Variable : uint8_t { TEMP, RH, VPD, CO2, LUX };

// La define controller.h; acá basta la declaración para que VirtualDef la guarde.
enum class SourceOp : uint8_t;

// Cómo se arma un virtual: id, operación y puntos (los de su Source). Room la pasa a la tabla al configurar.
struct VirtualDef {
  std::string id;
  SourceOp op;
  std::vector<std::string> points;
};

// Por defecto: un sensor sin dato por 180 s queda vencido.
constexpr uint32_t kDefaultSignalMaxAgeMs = 180000;

// Clave de una variable de un punto de medición: "clima1/temp", "clima1/rh", "clima1/scd4x_62/co2".
// VPD publicado sale de temp y rh del mismo punto (en un virtual min/máx/diff, de cada miembro); point_value
// conserva el offset del controlador.
std::string signal_key(const std::string &point, Variable variable);

// Lo inverso: "clima1/sobre/temp" -> punto "clima1/sobre", variable TEMP. false si la clave no termina en
// /temp, /rh, /co2 o /lux (o no tiene punto). /vpd no crea otro punto: es una señal derivada.
bool split_signal_key(const std::string &key, std::string &point, Variable &variable);

// Rangos plausibles de una lectura de sensor en un cuarto. Un dato fuera de ellos es imposible (un sensor
// colgado da -40 °C, HR 0 % o CO2 0 ppm). HR va en (0, 100]: el 0 exacto no es lectura válida; el 100 % sí,
// porque el aire saturado es real.
constexpr float kTempMinC = -10.0f;
constexpr float kTempMaxC = 80.0f;
constexpr float kRhMaxPct = 100.0f;
constexpr float kCo2MinPpm = 20.0f;
constexpr float kCo2MaxPpm = 10000.0f;

// La lectura si está en el rango plausible de su variable (según la clave: "clima1/temp", "gas/co2"); NaN si no.
// Claves sin rango (lux, vpd, duty) pasan tal cual. Room::on_sensor la usa antes de guardar la lectura.
float plausible_reading(const std::string &key, float value);

class SignalTable {
 public:
  explicit SignalTable(uint32_t max_age_ms = kDefaultSignalMaxAgeMs) : max_age_ms_(max_age_ms) {}
  void set_max_age(uint32_t max_age_ms) { this->max_age_ms_ = max_age_ms; }
  // Definiciones de los virtuales del cuarto. Un virtual min/máx/diff tiene su VPD por miembro (cada punto con su
  // T y su HR) y la operación sobre esos VPD; el promedio sale de su T y su HR, como antes. Uno sin temperatura
  // (un máximo de lux) no publica VPD.
  void set_virtuals(std::vector<VirtualDef> defs);

  // Guarda una lectura. NaN o infinito = el sensor avisó que no tiene dato: queda vencida.
  void set(const std::string &key, float value, uint32_t now_ms);
  void erase(const std::string &key) { this->entries_.erase(key); }
  // Vence lo que pasó max_age. Se llama en cada tick: así la vuelta de millis no hace
  // parecer fresco un dato de hace 49 días.
  void sweep(uint32_t now_ms);
  // VPD de aire de cada punto con temperatura: conserva la edad de la entrada más vieja y vence con cualquiera
  // de las dos. Un virtual sin temperatura no entra: no se publica una señal vacía.
  void publish_vpd(uint32_t now_ms);
  // Valor vigente; false si no hay o está vencido.
  bool get(const std::string &key, uint32_t now_ms, float &out) const;
  // Igual que get, y además cuándo llegó el dato.
  bool get_at(const std::string &key, uint32_t now_ms, float &out, uint32_t &at_ms) const;

  // Recorre todas las señales conocidas: clave, valor, edad y si está vigente.
  void for_each(uint32_t now_ms,
                const std::function<void(const std::string &, float, uint32_t, bool)> &fn) const;

  // Valor de una variable en un punto. VPD sale de temp y rh del punto (en un virtual min/máx/diff, de cada
  // miembro), con offset de hoja.
  // unclamped: el VPD de hoja sin recorte a 0 (sólo para el conteo de hoja mojada). Default = el valor de control.
  bool point_value(const std::string &point, Variable variable, uint32_t now_ms, float &out,
                   float leaf_offset_c = 0.0f, bool unclamped = false) const;

 private:
  struct Entry {
    float value;
    uint32_t at_ms;
    bool fresh;
  };
  // VPD de un punto; en un virtual min/máx/diff, la operación sobre el VPD de sus miembros. depth corta ciclos.
  bool vpd_of_point_(const std::string &point, uint32_t now_ms, float &out, uint32_t &at_ms, float leaf_offset_c,
                     bool unclamped, int depth) const;
  std::map<std::string, Entry> entries_;
  std::map<std::string, VirtualDef> virtuals_;
  uint32_t max_age_ms_;
};

}  // namespace cp
