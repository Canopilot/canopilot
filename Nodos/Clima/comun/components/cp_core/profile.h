// Respaldo aprendido del nodo.
// Mientras el master está vivo, el nodo graba cuánto estuvo prendida cada salida por franja de
// 15 min. Si el master falta 180 s, repite en cada franja la fracción que tuvo esa misma franja
// ayer y anteayer; desde el tercer día, la del último día grabado, sin límite. Sin hora válida, ver Tipo.
#pragma once
#include "node_light.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "clock.h"

namespace cp {

constexpr int32_t kSlotSeconds = 15 * 60;                     // por defecto
constexpr int32_t kSlotsPerDay = kSecondsPerDay / kSlotSeconds;  // 96
// Desde acá una franja vale (95 %): exigir los 900 s justos la perdía entera por un solo segundo sin mirar.
constexpr int32_t kSlotMinCoveredS = kSlotSeconds * 95 / 100;
constexpr int32_t kProfileDays = 3;  // hoy + los 2 días que se repiten
constexpr int32_t kProfileSlots = kSlotsPerDay * kProfileDays;
constexpr uint32_t kDefaultBackupAfterMs = 180000;  // por defecto
constexpr uint8_t kProfileFormatVersion = 1;

// Número absoluto de franja: día local * 96 + franja del día.
int32_t absolute_slot(const WallTime &wall);

// Días desde 1970-01-01 para una fecha civil (Howard Hinnant), para armar WallTime::day.
int32_t days_from_civil(int32_t year, uint32_t month, uint32_t day);

class Profile {
 public:
  explicit Profile(std::vector<std::string> outputs);

  const std::vector<std::string> &outputs() const { return this->outputs_; }

  // Suma `seconds` de observación a la franja de `wall`; states[i] = salida i prendida.
  void record(const WallTime &wall, const std::vector<bool> &states, uint32_t seconds = 1);

  // Fracción [0, 1] de la franja `slot` que la salida estuvo prendida en los 2 días anteriores
  // (mismo horario, 24 h y 48 h antes) o, sin ninguno de los dos, en el último día grabado antes de `slot`. Cada
  // día usado tiene que tener kSlotMinCoveredS observados; la fracción es sobre lo observado. -1 si no hay ninguno.
  float fraction(size_t output, int32_t slot) const;

  // Duty promedio [0, 1] de la salida en las últimas 48 h del perfil, contadas desde la franja más reciente grabada:
  // lo que fraction() daría en las 24 h siguientes a ella. No usa el reloj. -1 si no hay ninguna con esa cobertura.
  float average_duty(size_t output) const;

  // Formato versionado para NVS. deserialize ignora salidas que ya no existen y deja en cero
  // las nuevas; false si el blob no es de este formato.
  std::vector<uint8_t> serialize() const;
  bool deserialize(const uint8_t *data, size_t len);

  bool operator==(const Profile &other) const;

 private:
  // Suma lo que se repite en `slot`: los dos días anteriores o, sin ellos, el último grabado.
  void add_history_(size_t output, int32_t slot, uint32_t &on, uint32_t &covered) const;
  // El lugar de `slot`: el que ya tiene o, de los kProfileDays de su horario, el que menos sirve. Así una vuelta corta del
  // master no pisa la última franja completa.
  size_t place_(int32_t slot) const;
  std::vector<std::string> outputs_;
  std::vector<int32_t> slot_id_;             // kProfileSlots: franja absoluta guardada en cada lugar
  std::vector<uint16_t> covered_s_;          // kProfileSlots: segundos observados
  std::vector<std::vector<uint16_t>> on_s_;  // por salida, kProfileSlots: segundos prendida
};

// Cuándo guardar el perfil y la hora: al entrar en cada franja nueva con hora válida. Sin hora no
// guarda, porque la franja no tiene dónde ubicarse.
class SaveTrigger {
 public:
  bool due(const WallTime &wall);

 private:
  int32_t last_slot_{INT32_MIN};
};

enum class NodeMode : uint8_t { NORMAL, BACKUP, BACKUP_NO_TIME };

const char *to_string(NodeMode mode);

// Tipo de cada salida (en la plantilla del nodo). Sin hora válida decide qué hace el respaldo:
// luz sólo continúa con plazo del latido; riego sigue la hora estimada,
// co2 queda cerrada y otra repite su duty promedio.
enum class Tipo : uint8_t { OTRA, LUZ, RIEGO, CO2 };

// "luz", "riego", "co2" o "otra". Cualquier otro texto es OTRA.
Tipo tipo_desde_texto(const std::string &texto);

struct BackupCommand {
  size_t output;
  bool on;
};

// Máquina de estados del nodo: decide cuándo grabar, cuándo repetir y qué mandar.
class NodeBackup {
 public:
  explicit NodeBackup(Profile *profile, uint32_t backup_after_ms = kDefaultBackupAfterMs)
      : profile_(profile), backup_after_ms_(backup_after_ms), light_(backup_after_ms) {}

  void heartbeat(uint32_t now_ms, const Latido &latido = {});
  NodeLightAction light_action(uint32_t now_ms) { return this->light_.action(now_ms); }
  bool light_keep_on(bool currently_on, uint32_t now_ms) { return this->light_.keep_on(currently_on, now_ms); }
  NodeLight &light() { return this->light_; }  // Lámparas y su mano

  // Un tick (una vez por segundo). `states` = estado actual de cada salida. Devuelve las órdenes
  // que hay que aplicar; las del respaldo no se graban (el perfil sólo aprende del master). Con `confirmed` falso
  // algún estado es una duda (figura prendido porque no se pudo apagar): tampoco se graba.
  std::vector<BackupCommand> tick(const WallTime &wall, uint32_t now_ms, const std::vector<bool> &states,
                                  bool confirmed = true);

  NodeMode mode() const { return this->mode_; }

  // Tipo de cada salida, en el mismo orden que el perfil. Sin declarar, OTRA.
  void set_tipos(std::vector<Tipo> tipos) { this->tipos_ = std::move(tipos); }

  // Clave de cada salida (clave_salida), en el mismo orden: con ellas reconoce los calefactores que nombra el latido.
  // El respaldo nunca prende un calefactor.
  void set_claves(std::vector<uint32_t> claves) { this->claves_ = std::move(claves); }
  // Los que quedaron guardados antes del reinicio.
  void cargar_calefactores(const Calefactores &guardados) { this->calefactores_ = this->guardados_ = guardados; }
  const Calefactores &calefactores() const { return this->calefactores_; }
  // Se escribe sólo si la lista cambió.
  bool calefactores_sin_guardar() const { return !(this->calefactores_ == this->guardados_); }
  void calefactores_guardados() { this->guardados_ = this->calefactores_; }

 private:
  Tipo tipo_de(size_t output) const { return output < this->tipos_.size() ? this->tipos_[output] : Tipo::OTRA; }

  Profile *profile_;
  std::vector<Tipo> tipos_;
  std::vector<uint32_t> claves_;
  Calefactores calefactores_, guardados_;
  uint32_t backup_after_ms_;
  NodeLight light_;
  bool heartbeat_seen_{false};
  uint32_t last_heartbeat_ms_{0};
  bool boot_known_{false};
  uint32_t boot_ms_{0};
  NodeMode mode_{NodeMode::NORMAL};
  bool grace_until_active_{false};  // recién salió del respaldo: todavía no graba
  uint32_t grace_since_ms_{0};
  bool tick_known_{false};
  uint32_t tick_ms_{0};  // hasta dónde se contó el tiempo observado
  int32_t last_slot_{-1};
  std::vector<int8_t> last_sent_;  // -1 sin mandar, 0 apagada, 1 prendida
  std::vector<bool> reached_;      // la salida llegó a estar como el último comando
  std::vector<bool> touched_;      // cambio observado ajeno al respaldo, hasta la próxima franja
};

}  // namespace cp
