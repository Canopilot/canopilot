// Riego: una válvula por zona (1-8) y, si hay, una bomba mandada.
// "Regar zona N por M min" = abrir válvula -> prender bomba -> M min -> apagar bomba -> cerrar válvula.
// Sin bomba mandada (bomba de demanda con presostato, o gravedad) = abrir la válvula M min.
// Sin válvulas (lo mínimo: sólo la bomba) hay una sola zona, la 1 = prender la bomba M min.
// Una zona por vez: lo que se pide mientras otra riega espera en cola (FIFO, sin duplicados), así el
// flujo sí/no a la salida de la bomba sigue diciendo de qué zona es.
#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <functional>
#include <vector>

#include "alerts.h"
#include "arbiter.h"
#include "signal_table.h"

namespace cp {

// Id de una corrida que no se repite entre reinicios, sin guardar nada: (día local * 1440 + minuto) * 16 + etiqueta.
// Un turno de programa usa el minuto del turno y su zona (1-8) como etiqueta, así la corrida restaurada tras un reinicio
// recalcula el mismo. Una corrida sin turno usa el minuto de arranque y las etiquetas 9-15.
inline uint32_t run_uid(int32_t day, uint32_t minute, uint32_t tag) {
  return (static_cast<uint32_t>(day) * 1440U + minute) * 16U + tag;
}

// Por defecto: sin flujo a los 15 s de prender la bomba, aviso.
constexpr uint32_t kDefaultFlowCheckMs = 15000;
// La bomba prende un tick después de abrir la válvula y apaga un tick antes de cerrarla.
constexpr uint32_t kValveLeadMs = 1000;
// El plazo de la bomba (toggle_after) lo arma el equipo al recibir la orden; el master lo cuenta desde que la manda.
// Este margen evita dar por vencido el plazo, y cerrar la válvula, antes de que el equipo apague la bomba.
constexpr uint32_t kPumpTimerGraceMs = 5000;
// Nombre con el que el riego reclama válvula y bomba en el árbitro.
constexpr const char *kIrrigationClaimant = "riego";
// Tope de la cola de riego (un lugar por zona): con la cola llena, un pedido de zona nueva se rechaza.
constexpr size_t kMaxQueuedZones = 16;
// Pausa de riego larga: a la hora de pausa avisa una sola vez por pausa.
constexpr uint32_t kPausaAvisoMs = 60U * 60U * 1000U;
// Plazo de las esperas de confirmación (válvula abierta antes de la bomba, bomba apagada antes de cerrar): más que
// un POLL de reintento (kPollRetryMs, 60 s), así un POLL fallido no corta un riego. No medido en placa.
constexpr uint32_t kDefaultConfirmTimeoutMs = 120000;

struct IrrigationConfig {
  std::string pump;                      // id de la salida de la bomba; vacía = bomba de demanda o gravedad
  std::vector<std::string> zone_valves;  // zona 1..N -> id de la salida de su válvula
  std::string flow_key;                  // señal de flujo sí/no; vacía = sin sensor
  uint32_t flow_check_ms{kDefaultFlowCheckMs};
  float flow_min{0.5f};  // umbral de la señal de flujo sí/no: >= flow_min = hay flujo (RoomSettings::flow_min)
  uint32_t signal_max_age_ms{kDefaultSignalMaxAgeMs};  // edad máxima de la señal de válvula (Ajustes, Avisos)
  std::vector<uint32_t> prime_s;         // cebado por zona (1..N), segundos que se suman a cada riego pedido
  // Presostato: la bomba la tiene el cuarto tomada ON; cada riego sólo abre y cierra su válvula.
  bool pressure_switch{false};
  // Vencido sin confirmación, la corrida se corta: suelta sus reclamos y vuelve a idle.
  uint32_t confirm_timeout_ms{kDefaultConfirmTimeoutMs};
};

class Irrigation {
 public:
  explicit Irrigation(IrrigationConfig config) : config_(std::move(config)) {}

  const IrrigationConfig &config() const { return this->config_; }
  // Config nueva en caliente: el riego en curso termina su secuencia con sus válvula y bomba; de la
  // cola se descartan las zonas que ya no existen.
  void reconfigure(IrrigationConfig config);

  // Pide regar una zona (1-based). false si la zona no existe o no hay duración.
  // Si la zona riega sin parada pendiente, no se duplica (devuelve true). Si ya está en cola, el pedido nuevo
  // la reemplaza (un lugar por zona). Con una parada pendiente, el pedido queda detrás de ella.
  bool request(int zone, uint32_t duration_ms, Owner owner, const std::string &cause,
               const std::string &slot = "", int32_t day = INT32_MIN);
  // Corta el riego en curso (con el orden de apagado) y vacía la cola.
  void stop_all();
  // OFF de la válvula de la corrida que bombea, de quien sea (a mano, regla, atajo): pide su parada (la bomba sale primero
  // y la válvula espera, como en pump_stopped) y guarda la causa; la cola sigue. false si esa válvula no es la que bombea
  // o la corrida ya se está parando o pausando.
  bool valve_off_requested(const std::string &valve, const std::string &cause);
  // Cancela la reanudación pendiente de una pausa (la corrida sigue pausada). false si no había una.
  bool cancel_resume();
  // Pausa la corrida actual después de apagar y confirmar bomba/válvula; conserva el restante y la cola.
  bool pause(uint32_t now_ms);
  bool resume();
  // Pausada (la corrida quedó detenida) o pidiendo la pausa: los turnos del programa que vencen así se saltean.
  bool paused() const { return this->stage_ == Stage::PAUSED; }
  bool pausing_or_paused() const { return this->paused() || this->pause_requested_; }
  // Ms desde que la corrida quedó pausada; 0 si no está pausada.
  uint32_t paused_for_ms(uint32_t now_ms) const { return this->paused() ? now_ms - this->paused_since_ms_ : 0; }
  // true una sola vez por pausa, al cumplirse kPausaAvisoMs pausada.
  bool pause_warning_due(uint32_t now_ms);
  bool controls_output(const std::string &output) const;
  const std::string &running_pump() const { return this->current_.pump; }
  const std::string &running_valve() const { return this->current_.valve; }
  bool waiting_for_pump() const { return this->stage_ == Stage::PUMP_STOPPED; }
  bool pump_stop_timed_out() const { return this->pump_stop_timed_out_; }

  // El enclavamiento apagó la bomba `output` mientras la corrida en curso la tiene prendida (su válvula no
  // confirma abierta): la corrida se corta con esa causa, no se completa, y avisa.
  void interlock_cut(const std::string &output, const std::string &cause, uint32_t now_ms, Alerts &alerts);
  // Zona cuya válvula, sin bomba mandada, no confirmó abierta en la edad máxima de señal; 0 si no.
  int valve_unconfirmed_zone() const { return this->valve_unconfirmed_zone_; }
  // Zona cuya corrida cortó este tick un plazo de confirmación vencido, y la causa; 0 y vacía si no.
  int confirm_timeout_zone() const { return this->confirm_timeout_zone_; }
  // Zonas de la cola que este tick se descartaron porque no se vio cerrada la zona anterior; 0 si no.
  size_t queue_aborted() const { return this->queue_aborted_; }
  // Descarta la cola (no toca la corrida en curso) y devuelve cuántas zonas tenía.
  size_t abort_queue() {
    const size_t dropped = this->queue_.size();
    this->queue_.clear();
    return dropped;
  }
  // Cambio de programa: sólo descarta turnos horarios pendientes, sin tocar manuales ni corrida actual.
  std::vector<std::string> cancel_program_queue();
  // Mientras esté activo no arranca ninguna corrida de la cola (Room: una válvula sin cerrar espera el apagado de la bomba).
  void block_starts(bool blocked) { this->starts_blocked_ = blocked; }
  const std::string &confirm_timeout_cause() const { return this->confirm_timeout_cause_; }

  // Avanza la secuencia y reclama válvula y bomba en el árbitro.
  using StartGuard = std::function<bool(const std::string &, int32_t)>;
  void tick(uint32_t now_ms, Arbiter &arbiter, const std::map<std::string, bool> *observed = nullptr,
            const std::map<std::string, uint32_t> *observed_at = nullptr, const StartGuard &guard = {},
            std::optional<uint32_t> pump_timer_left_ms = std::nullopt);
  uint32_t pump_stop_wait_ms(uint32_t now_ms, std::optional<uint32_t> pump_timer_left_ms) const;

  // Válvulas que habilitan la bomba: las de la config y la del riego en curso (que puede ser de una
  // config anterior). La bomba sólo prende si alguna ya se mandó abrir.
  std::vector<std::string> interlock_valves() const;

  // Chequeo de flujo sobre el estado real mandado a `source`: la bomba (vale también para una bomba
  // prendida por una regla genérica) o, sin bomba mandada, la válvula del riego en curso. Sólo cuentan
  // muestras que llegaron después de que `source` prendió.
  void observe_flow(bool active, const std::string &source, uint32_t now_ms, const SignalTable &signals,
                    Alerts &alerts);

  // Válvula de la zona que está regando (en la etapa en que debería correr agua); vacía si no.
  std::string watering_valve() const {
    return this->stage_ == Stage::PUMPING ? this->current_.valve : std::string();
  }

  bool running() const { return this->stage_ != Stage::IDLE; }
  bool stopping() const {
    return this->stop_requested_ || (!this->pause_requested_ &&
           (this->stage_ == Stage::PUMP_STOPPED || this->stage_ == Stage::VALVE_CLOSED));
  }
  bool pumping() const { return this->stage_ == Stage::PUMPING && !this->stop_requested_ && !this->pause_requested_; }
  const std::string &active_pump() const { return this->current_.pump; }
  const std::string &active_valve() const { return this->current_.valve; }
  uint32_t stage_age_ms(uint32_t now_ms) const { return now_ms - this->stage_since_ms_; }
  bool waiting_for_off_report(const std::string &key) const {
    return this->cutoff_unconfirmed_ && (key == this->current_.pump || key == this->current_.valve);
  }
  int current_zone() const { return this->running() ? this->current_.zone : 0; }
  uint32_t current_run_id() const { return this->running() ? this->current_.run_id : 0; }
  // Minutos pedidos (sin cebado) de la corrida en curso; 0 si no hay.
  uint32_t current_requested_ms() const { return this->running() ? this->current_.requested_ms : 0; }
  size_t queued() const { return this->queue_.size(); }
  bool queue_full() const { return this->queue_.size() >= kMaxQueuedZones; }
  struct QueueView { int zone; uint32_t duration_ms; };
  std::vector<QueueView> queue_views() const;
  // Journal de corridas de hoy (RAM): una por job que arrancó, programa o manual, en orden. `completed` = su
  // tiempo se cumplió sin parada ni pausa. Room la vacía al cambiar de día y le pone la hora de arranque.
  struct Run {
    uint32_t id;
    int zone;
    Owner owner;
    uint32_t requested_ms;  // sin cebado: lo que pidió el turno o el manual
    std::string slot;       // turno del programa; vacío si no es horario
    std::string at;         // "HH:MM" de arranque; vacío hasta stamp_runs
    bool completed;
    std::string cut;  // causa del corte por enclavamiento; vacía = la corrida no se cortó
    uint32_t effective_ms{0};  // tiempo de actuación estimado, incluidas las etapas de cebado
    bool interrupted{false};
    bool end_confirmed{false};  // el nodo confirmó el cierre (válvula y bomba observadas apagadas)
    bool lost_contact{false};   // el cierre no se confirmó en el plazo: lo regado es incierto
    uint32_t contact_ms{0};     // actuación hasta el último contacto con el nodo: cota de lo incierto
    bool stopped{false};        // la cortó un «Parar» (API o atajo), no una falla ni un enclavamiento
    // Id que no se repite entre reinicios (run_uid): sale de la hora de arranque. 0 = arrancó sin hora; se publica id.
    uint32_t uid{0};
  };
  const std::vector<Run> &runs() const { return this->runs_; }
  uint32_t run_effective_ms(const Run &run, uint32_t now_ms) const;
  // Sin confirmación de fin del nodo (corte por plazo, o cerrando más allá del plazo): no cuenta como agua dada.
  bool run_uncertain(const Run &run, uint32_t now_ms) const;
  // Pone la hora y el uid a las corridas que todavía no la tienen. local_minute: día local * 1440 + minuto; con 0 (sin
  // hora) no hay uid.
  void stamp_runs(const std::string &at, uint32_t local_minute = 0);
  void clear_runs() { this->runs_.clear(); }
  // Tras un reinicio: anota una corrida de hoy que la marca persistida dice que arrancó (se ignora si ya está).
  void restore_run(int zone, uint32_t requested_ms, const std::string &slot, const std::string &at, uint32_t uid = 0) {
    for (const Run &run : this->runs_) if (run.slot == slot) return;
    Run run{0, zone, Owner::RULE, requested_ms, slot, at, false, std::string()};
    run.uid = uid;
    this->runs_.push_back(run);
  }
  // Tras un reinicio: las corridas sin turno no se restauran, así que su último uid sale del último registro anterior al
  // arranque (su minuto, con todas las etiquetas usadas). Una manual en ese mismo minuto toma el siguiente.
  void restore_manual_floor(uint32_t uid) { this->last_manual_uid_ = std::max(this->last_manual_uid_, uid); }
  // Algún turno con ese slot terminó su tiempo hoy.
  bool slot_completed(const std::string &slot) const;
  const char *stage() const;
  const char *sequence_stage() const;  // etapa mecánica, sin los rótulos de pedido de pausa/reanudación
  // -1 = waiting for an observation, so no bounded stage deadline exists.
  int64_t remaining_ms(uint32_t now_ms) const;
  // Planned watering budget (current job + FIFO), excluding unbounded confirmation waits.
  uint64_t total_remaining_ms(uint32_t now_ms) const;
  // Presupuesto para un ON a la válvula o bomba: espera restante de confirmación + duración del agua;
  // bombeando, sólo lo que falta. Sin el margen que agrega Room. 0 si no hay corrida o se está cerrando.
  uint64_t hardware_remaining_ms(uint32_t now_ms) const;
  // La zona riega sin parada pendiente, o está en cola. Con una parada pendiente la zona en curso no cuenta como
  // ocupada: su pedido nuevo queda detrás de la parada.
  bool zone_busy(int zone) const {
    if (zone < 1) return false;
    if (this->running() && !this->stop_requested_ && this->current_.zone == zone) return true;
    for (const Job &job : this->queue_) {
      if (job.zone == zone) return true;
    }
    return false;
  }
  // Duración con la que quedó en cola la zona (cebado incluido); 0 si no está en cola.
  uint32_t queued_duration_ms(int zone) const {
    for (const Job &job : this->queue_) {
      if (job.zone == zone)
        return job.duration_ms;
    }
    return 0;
  }

 private:
  // VALVE_CLOSED dura un tick: deja que el "cerrar" salga antes de soltar los reclamos.
  enum class Stage : uint8_t { IDLE, VALVE_OPEN, PUMPING, PUMP_STOPPED, VALVE_CLOSED, PAUSED };
  struct Job {
    int zone;
    uint32_t duration_ms;
    Owner owner;
    std::string cause;
    std::string valve;  // fijadas al arrancar: una config nueva no le cambia la secuencia en curso
    std::string pump;
    uint32_t requested_ms;  // minutos pedidos sin cebado: el estado los muestra como minutos de la corrida
    std::string slot;  // turno horario de la regla; vacío para manuales/eventos no horarios
    int32_t day;
    uint32_t run_id;  // corrida del journal que abrió este job; 0 = ninguna
  };

  std::string cause_of_(const Job &job) const;
  // Zonas regables: las válvulas configuradas o, sin ninguna y con bomba, la zona 1 que es la bomba sola.
  size_t zones_() const {
    // Con presostato la bomba no es zona: la tiene el cuarto. Sin válvulas no hay nada que regar.
    if (this->config_.pressure_switch) return this->config_.zone_valves.size();
    return this->config_.zone_valves.empty() && !this->config_.pump.empty() ? 1 : this->config_.zone_valves.size();
  }
  std::string valve_of_(int zone) const {
    return this->config_.zone_valves.empty() ? std::string() : this->config_.zone_valves[static_cast<size_t>(zone - 1)];
  }
  void start_next_(uint32_t now_ms, Arbiter &arbiter, const StartGuard &guard);
  void mark_completed_(uint32_t run_id);
  // Plazo de confirmación vencido: anota el corte en la corrida, suelta sus reclamos y vuelve a idle sin completarla.
  void cut_unconfirmed_(const std::string &what, Arbiter &arbiter, uint32_t now_ms, uint32_t waited_ms);
  bool cutoff_unconfirmed_{false};
  // Tras vencer la espera del apagado de la bomba, la cola espera ver cerradas la válvula y la bomba; vencida
  // la espera sin verlas cerradas, aborta la cola.
  bool cut_hold_{false};
  bool starts_blocked_{false};
  size_t queue_aborted_{0};

  IrrigationConfig config_;
  std::deque<Job> queue_;
  Job current_{0, 0, Owner::RULE, "", "", "", 0, "", INT32_MIN, 0};
  std::vector<Run> runs_;
  uint32_t run_seq_{0};
  uint32_t last_manual_uid_{0};  // último uid de una corrida sin turno: dos en el mismo minuto no se pisan
  Stage stage_{Stage::IDLE};
  uint32_t stage_since_ms_{0};
  bool stop_requested_{false};
  bool pause_requested_{false};
  bool pause_stopping_{false};
  bool resume_requested_{false};
  uint32_t paused_remaining_ms_{0};
  bool release_paused_claims_{false};
  uint32_t paused_since_ms_{0};
  bool pause_warned_{false};
  // Flujo
  bool pump_was_on_{false};
  bool flow_seen_{false};
  bool flow_checked_{false};
  uint32_t last_flow_ms_{0};  // última vez que hubo flujo en esta corrida (para el corte a mitad de riego)
  uint32_t pump_on_since_ms_{0};
  int valve_unconfirmed_zone_{0};  // se fija en cada tick: la zona que espera confirmación de válvula, o 0
  int confirm_timeout_zone_{0};    // se fija en cada tick: ver confirm_timeout_zone()
  std::string confirm_timeout_cause_;
  bool pump_stop_timed_out_{false};
};

}  // namespace cp
