// Lo que cp_core le pide al mundo: mandar órdenes, avisar y registrar. cp_master implementa esto
// con los drivers, Telegram y la SD; los tests, con fakes que anotan todo.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace cp {

enum class CommandKind : uint8_t { SWITCH, DIM, IR };

// Una activación por objeto, incluso al volver a arrancar el mismo ID.
// Los transportes comparten la vigencia sin consultar el estado mutable de Room.
class ShortcutRun {
 public:
  explicit ShortcutRun(const std::string &id) : id(id) {}
  const std::string id;
  void cancel() { active_ = false; }
  void deadline(uint32_t end_ms) { end_ms_ = end_ms; timed_ = true; }
  bool current(uint32_t now_ms) const {
    return active_ && (!timed_ || static_cast<int32_t>(end_ms_ - now_ms) > 0);
  }
 private:
  std::atomic<bool> active_{true}, timed_{false};
  std::atomic<uint32_t> end_ms_{0};
};

struct Command {
  std::string output;  // id de la salida
  CommandKind kind{CommandKind::SWITCH};
  bool on{false};           // SWITCH
  float level_pct{0.0f};    // DIM, 0-100
  uint32_t ramp_ms{0};      // rampa de una light (DIM, o SWITCH a una light); 0 = la rampa del equipo
  std::string ir_mode;      // IR: "cool", "heat", "dry", "fan", "auto", "off"
  float ir_temp_c{NAN};     // IR
  // SWITCH a un aire por IR (entidad climate): el termostato pone "cool" (baja) o "heat" (sube) en
  // ir_mode y su objetivo en ir_temp_c. Prender sin modo no se puede mandar.
  // SWITCH ON a una bomba, válvula de zona o válvula de CO2: segundos tras los que el propio equipo vuelve a OFF
  // aunque el master falte (Shelly Gen2+ `toggle_after`). 0 = sin tope.
  uint32_t hw_max_s{0};
  std::string cause;        // "regla:<id>", "controlador:<id>", "riego:zona2 regla:<id>", "manual"
  // Por qué no sale lo pedido, como código (la causa es texto): pending_off, co2_guard, co2_reading, co2_interlock,
  // pump_first o pump_no_valve. nullptr = no se bloqueó.
  const char *block{nullptr};
  // Sello de origen: sólo lo ponen las órdenes que decide el atajo. La causa es texto para el CSV y la vista; nadie
  // decide por ella si una orden es del atajo ni si sigue vigente.
  std::shared_ptr<const ShortcutRun> shortcut;
  bool current(uint32_t now_ms) const { return !shortcut || shortcut->current(now_ms); }
  // != 0: pide la respuesta del equipo (Room::note_command_answer); el número identifica el intento.
  uint32_t confirm{0};
};

// Campos efectivamente enviados o reportados. Presencia independiente: un campo ausente no renueva otro.
struct OutputReport {
  bool has_on{false}; bool on{false};
  bool has_mode{false}; std::string mode;
  bool has_temp{false}; float temp{NAN};
  bool has_level{false}; float level{NAN};
  uint32_t on_ms{0}, mode_ms{0}, temp_ms{0}, level_ms{0};
  // Sólo en lo esperado de una orden: el equipo apaga solo a los hw_max_s (Shelly toggle_after, Tasmota PulseTime).
  // ESPHome o Zigbee no tienen ese tope y nadie debe esperarlo.
  bool hw_timer{false};
};
enum class IrrigationAdmission : uint8_t { ALLOW, ALREADY_STARTED, STORE_FAILED };

class DeviceIo {
 public:
  virtual ~DeviceIo() = default;
  // false si la orden no se puede mandar (salida sin equipo o entidad que no la acepta), con el motivo.
  virtual bool send(const Command &command, std::string &reason) = 0;
  // El driver real devuelve los valores de la petición construida; fakes conservan el pedido.
  virtual OutputReport expected_report(const Command &command) const {
    OutputReport r;
    r.has_on = true;
    r.on = command.kind == CommandKind::SWITCH ? command.on :
           (command.kind == CommandKind::DIM ? command.level_pct > 0 : command.ir_mode != "off");
    if (!command.ir_mode.empty()) { r.has_mode = true; r.mode = command.ir_mode; }
    if (r.on && std::isfinite(command.ir_temp_c)) { r.has_temp = true; r.temp = command.ir_temp_c; }
    if (command.kind == CommandKind::DIM) { r.has_level = true; r.level = command.level_pct; }
    return r;
  }
  // El master persiste antes de iniciar un turno horario; fakes/Room aislado no tienen almacén.
  virtual IrrigationAdmission admit_irrigation(const std::string &, int32_t) { return IrrigationAdmission::ALLOW; }
  // Una regla de hora acaba de disparar: el master guarda las marcas de día antes de correr sus acciones.
  virtual void rule_time_fired() {}
  // Una regla pide un ajuste del equipo de esa salida. El master valida, manda y repite hasta que el nodo lo confirma.
  virtual void set_setting(const std::string & /*output*/, const std::string & /*entity*/,
                           const std::string & /*value*/, const std::string & /*cause*/) {}
};

class Notifier {
 public:
  virtual ~Notifier() = default;
  virtual void notify(const std::string &text) = 0;
  // Un aviso de la lista (su clave y cuál vez, Alerts::Event::at_ms): quien lleva la entrega puede decir si llegó.
  virtual void notify_alert(const std::string &text, const std::string &, uint32_t) { this->notify(text); }
  // false si notify descarta los avisos (Telegram sin token o sin chat); el aviso se marca, no se reintenta.
  virtual bool configured() const { return true; }
};

enum class LogKind : uint8_t { SENSOR, STATE, EVENT, ACTION };

struct LogRecord {
  bool time_valid{false};
  int64_t epoch_s{0};      // 0 si todavía no hay hora válida
  int32_t day{0};          // día local (WallTime::day)
  int32_t sec_of_day{0};   // segundo local del día
  uint32_t ms{0};
  LogKind kind{LogKind::EVENT};
  std::string id;
  std::string value;
  std::string cause;
  // Estadística de un minuto de recepciones. value conserva la media para lectores/gráficos anteriores.
  bool aggregate{false};
  float min{NAN};
  float max{NAN};
  uint32_t n{0};  // finitos recibidos; 0 para snapshots derivados (cause=derived)
};

class DataLog {
 public:
  using ReadCallback = std::function<void(const std::string &)>;
  virtual ~DataLog() = default;
  virtual void set_room(const std::string &) {}
  virtual void append(const LogRecord &record) = 0;
  // CSV completo por registro, en orden de archivo; callback síncrono, sin retenerlo.
  // false = día ausente o lectura no disponible. No incluye la cola sin newline.
  virtual bool read_day(int32_t, const ReadCallback &) { return false; }
  // false si no hay dónde guardar (sin SD): la web avisa que sólo queda el gráfico corto.
  virtual bool ready() const { return true; }
  // false si lo último anotado se perdió. Esperando en memoria a que el disco lo acepte cuenta como guardado: entra
  // después, y contestar error haría que lo anoten dos veces.
  virtual bool saved() { return this->ready(); }
  // Default target: SdLog reports mount/write failure through ready(). PC overrides kind/error.
  virtual const char *storage_kind() const { return "sd"; }
  virtual std::string last_error() const { return this->ready() ? "" : "SD no disponible"; }
  // Filas que el disco no aceptó: las que esperan en memoria y las que ya no entraron, desde el arranque. No toca el
  // disco: lo mira el tick.
  struct Unsaved {
    size_t pending{0};
    size_t lost{0};
  };
  virtual Unsaved unsaved() const { return {}; }
  // true si los datos van a la misma microSD donde arranca el sistema (master Linux en una Pi): un corte de luz
  // puede dañarla y dejar el master sin arrancar. El ESP32 no tiene sistema en la SD: siempre false.
  virtual bool on_system_card() const { return false; }
};

}  // namespace cp
