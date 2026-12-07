// Diario de estados publicados por las salidas de riego. No mide agua ni identifica reglas del master.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "clock.h"
#include "hora_nodo.h"
#include "profile.h"

namespace cp {

class NodeJournal {
 public:
  static constexpr size_t kCapacity = 128;
  enum class TimeQuality : uint8_t { UNKNOWN, ESTIMATED, REAL };
  struct Interval {
    uint32_t session;
    int64_t start_epoch, end_epoch;
    uint32_t start_ms, end_ms, on_mask;
    TimeQuality time;
    NodeMode mode;
    HoraNodo::Source source;
  };
  explicit NodeJournal(std::vector<std::string> keys);
  // Un flanco publicado, o un punto de cobertura periódico. true: nuevo intervalo, guardar pronto.
  bool observe(const WallTime &wall, uint32_t now_ms, uint32_t on_mask, NodeMode mode,
               HoraNodo::Source source = HoraNodo::Source::NONE);
  // Eventos perdidos: la próxima observación no puede continuar la cobertura anterior.
  void gap() { this->live_ = false; }
  const std::vector<Interval> &intervals() const { return this->intervals_; }
  const std::vector<std::string> &keys() const { return this->keys_; }
  bool enabled() const { return !this->keys_.empty() && this->keys_.size() <= 32; }
  uint32_t revision() const { return this->revision_; }
  std::string serialize() const;
  // Restaura sólo el mismo conjunto ordenado de IDs. Nunca une cobertura entre arranques.
  bool deserialize(const std::string &json);

 private:
  std::vector<std::string> keys_;
  std::vector<Interval> intervals_;
  uint32_t session_{1}, revision_{0};
  bool live_{false};
};

}  // namespace cp
