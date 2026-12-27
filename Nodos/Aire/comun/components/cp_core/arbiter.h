// Una salida, un dueño a la vez.
// Precedencia (por defecto): manual > regla con duración > controlador > respaldo.
// Por debajo de todos queda la "base": el último estado que mandó una orden puntual.
// Dentro de un nivel puede haber varios reclamantes: dos controladores sobre el mismo deshumidificador, dos
// reglas con duración, el riego. En controlador y respaldo gana "prendido" si alguno lo pide; en
// regla y manual gana el reclamo más reciente, y al vencer vuelve el anterior.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace cp {

enum class Owner : uint8_t { BASE = 0, BACKUP = 1, CONTROLLER = 2, RULE = 3, MANUAL = 4 };

const char *to_string(Owner owner);

struct Resolution {
  bool known{false};  // false: nadie dijo nada todavía de esta salida
  bool on{false};
  Owner owner{Owner::BASE};
  std::string claimant;
  std::string cause;
  uint32_t duration_ms{0};  // 0 = indefinite
  uint32_t since_ms{0};  // desde cuándo rige este estado con este dueño
};

class Arbiter {
 public:
  // Reclama la salida para `claimant` dentro del nivel `owner`. duration_ms > 0: vence solo.
  // Volver a reclamar lo mismo no cambia "desde cuándo".
  void claim(const std::string &output, Owner owner, const std::string &claimant, bool on, const std::string &cause,
             uint32_t now_ms, uint32_t duration_ms = 0);
  void release(const std::string &output, Owner owner, const std::string &claimant);
  // Suma al plazo vigente sin cambiar la orden, la precedencia ni su edad. No revive vencidos.
  bool extend(const std::string &output, Owner owner, const std::string &claimant,
              uint32_t now_ms, uint32_t extra_ms);
  // Suelta todos los reclamos de un nivel (config nueva de controladores).
  void release_owner(Owner owner);
  void release_rules(const std::set<std::string> &causes, uint32_t now_ms);
  void forget(const std::string &output) { this->entries_.erase(output); }
  // Orden puntual: pasa a ser el estado de base.
  void set_base(const std::string &output, bool on, const std::string &cause, uint32_t now_ms);
  // Vence los reclamos con duración cumplida.
  void expire(uint32_t now_ms);

  Resolution resolve(const std::string &output) const;
  bool has_claim(const std::string &output, Owner owner) const;
  bool has_claim(const std::string &output, Owner owner, const std::string &claimant) const;
  // Como has_claim, pero sólo si ese reclamo no tiene plazo.
  bool has_untimed_claim(const std::string &output, Owner owner, const std::string &claimant) const;
  std::vector<std::string> outputs() const;

 private:
  struct Claim {
    Owner owner;
    std::string claimant;
    bool on;
    std::string cause;
    uint32_t since_ms;
    uint32_t duration_ms;
    uint64_t seq;  // orden de llegada: en regla y manual gana el más reciente
  };
  struct Entry {
    std::vector<Claim> claims;
    bool has_base{false};
    bool base_on{false};
    std::string base_cause;
    uint32_t base_since_ms{0};
  };
  std::map<std::string, Entry> entries_;
  uint64_t seq_{0};
};

}  // namespace cp
