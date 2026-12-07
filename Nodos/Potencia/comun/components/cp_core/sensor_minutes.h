// Telemetría de recepciones, independiente de la tabla que gobierna el control.
#pragma once
#include <functional>
#include <map>
#include <set>
#include "datalog.h"
#include "signal_table.h"

namespace cp {
class SensorMinutes {
 public:
  using Append = std::function<void(const LogRecord &)>;
  void receive(const std::string &key, float value, const WallTime &wall, uint32_t now_ms, const Append &append,
               const std::string &invalid_cause = "nan");
  void tick(const WallTime &wall, uint32_t now_ms, const Append &append);
  bool contains(const std::string &key) const { return this->sensors_.count(key) != 0; }
  bool last_valid(const std::string &key, float &value, uint32_t &at_ms) const;
  void erase(const std::string &key) { this->sensors_.erase(key); }
  // Edad máxima de una recepción para contar el minuto (Ajustes, Avisos): la fija Room.
  void set_max_age(uint32_t max_age_ms) { this->max_age_ms_ = max_age_ms; }
  // Binario (binary_sensor): sólo publica al cambiar, así que su silencio no es hueco. No crea entradas en sensors_.
  void set_binary(const std::string &key, bool binary);

 private:
  struct Sensor {
    bool received{false};
    bool gap{false};
    std::string cause;
    uint32_t last_ms{0};
    float last_valid_value{NAN};
    uint32_t last_valid_ms{0};
    uint32_t start_ms{0};
    LogRecord minute;
    double sum{0};
  };
  void flush_(const std::string &key, Sensor &s, const WallTime &wall, uint32_t now_ms, const Append &append);
  void expire_(const std::string &key, Sensor &s, const WallTime &wall, uint32_t now_ms, const Append &append);
  uint32_t max_age_ms_{kDefaultSignalMaxAgeMs};
  std::set<std::string> binary_;
  std::map<std::string, Sensor> sensors_;
};
}  // namespace cp
