// Cuenta del gas de CO2: segundos de válvula por día y desde que se puso un tubo nuevo. Los litros y los kg salen del
// caudal que carga el usuario (Ajustes); sin caudal sólo hay segundos. Sólo registro: ninguna orden depende de esto.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include <ArduinoJson.h>

namespace cp {

// 1 L de CO2 a 20 °C y 1 atm pesa ~1,84 g.
constexpr double kCo2KgPerLiter = 0.00184;
// Días enteros con datos que hacen falta para decir cuántos quedan, y desde qué parte del día mirada cuenta uno.
constexpr int kTubeMinDays = 3;
constexpr double kDayMinSeenS = 86400.0 * 0.9;

struct Co2Tube {
  bool active{false};
  int64_t since_epoch{0};  // «puse tubo nuevo»
  int32_t since_day{0};
  float weight_kg{0.0f};   // 0 = no dicho
  float content_kg{0.0f};  // 0 = no dicho: con él se calculan los días que quedan
  double valve_s{0.0};     // segundos de válvula desde entonces
};

class Co2Usage {
 public:
  // Un tick de la sala: si la válvula estaba abierta desde el tick anterior, ese rato suma al tubo y, con hora real
  // (day_valid), al día.
  void step(uint32_t now_ms, bool valve_open, int32_t day, bool day_valid);
  void new_tube(int64_t epoch_s, int32_t day, float weight_kg, float content_kg);
  double day_valve_s(int32_t day) const;
  const Co2Tube &tube() const { return this->tube_; }
  // Días que quedan; NaN sin contenido, sin caudal o con menos de kTubeMinDays días enteros de datos. Un día que el
  // master estuvo apagado no entra al promedio: contarlo como sin gasto daría más días de los que quedan.
  double tube_days_left(int32_t today, float flow_l_min) const;

  bool dirty() const { return this->dirty_; }
  void clear_dirty() { this->dirty_ = false; this->seen_saved_s_ = 0.0; }
  void write(JsonObject root) const;
  bool read(JsonObjectConst root);

 private:
  struct Day {
    double valve_s{0.0};
    double seen_s{0.0};  // segundos mirados: con el master apagado no se sabe si gastó
  };
  std::map<int32_t, Day> days_;
  double seen_saved_s_{0.0};  // mirados desde el último guardado
  Co2Tube tube_;
  bool have_last_{false};
  bool last_open_{false};
  uint32_t last_ms_{0};
  bool dirty_{false};
};

}  // namespace cp
