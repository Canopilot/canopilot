#include "room.h"
#include "room_internal.h"

#include <set>
#include <string>
#include <utility>

namespace cp {

using namespace room_detail;

void Room::set_protection_blocks(std::set<std::string> outputs) {
  this->protection_blocks_ = std::move(outputs);
  this->forget_finished_protection_notes_();
}

void Room::set_valve_port_blocks(std::set<std::string> outputs) {
  this->valve_port_blocks_ = std::move(outputs);
  this->forget_finished_protection_notes_();
}

// Una retención que terminó vuelve a anotarse si la salida se frena otra vez.
void Room::forget_finished_protection_notes_() {
  for (auto it = this->protection_noted_.begin(); it != this->protection_noted_.end();)
    it = this->output_waiting_protection(*it) ? std::next(it) : this->protection_noted_.erase(it);
}

const char *Room::protection_wait_reason(const std::string &output) const {
  if (this->valve_port_blocks_.count(output) != 0) return "falta que el nodo confirme el borne de la válvula";
  if (this->protection_blocks_.count(output) != 0) return "falta confirmar la protección en el nodo";
  if (this->master_holds_.count(output) != 0) return "protección del master: compresor apagado hace menos de 3 min";
  return nullptr;
}

void Room::set_master_guard(std::set<std::string> outputs, uint32_t hold_ms, uint32_t now_ms) {
  this->master_guard_ = std::move(outputs);
  this->master_hold_ms_ = hold_ms;
  this->refresh_master_holds_(now_ms);
}

// Qué ON retiene el master: el de un compresor sin guarda en el nodo, mientras no pasaron master_hold_ms_ desde su último
// OFF. Sin ese dato, el arranque cuenta como un OFF, salvo que la salida se vea prendida. Los OFF vencidos se sueltan acá:
// así el reloj de millis() que da la vuelta no los revive.
void Room::refresh_master_holds_(uint32_t now_ms) {
  if (this->master_hold_ms_ == 0) {  // sin guarda configurada
    this->master_holds_.clear();
    return;
  }
  if (this->boot_seen_ && this->boot_hold_ &&
      static_cast<int32_t>(now_ms - this->boot_ms_) >= static_cast<int32_t>(this->master_hold_ms_)) this->boot_hold_ = false;
  for (auto it = this->off_since_.begin(); it != this->off_since_.end();)
    it = static_cast<int32_t>(now_ms - it->second) >= static_cast<int32_t>(this->master_hold_ms_) ?
        this->off_since_.erase(it) : std::next(it);
  std::set<std::string> holds;
  for (const auto &output : this->master_guard_) {
    bool on = false;
    if (this->observed(output, on) && on) continue;  // prendida: no hay ON que retener
    if (this->boot_hold_ || this->off_since_.count(output) != 0) holds.insert(output);
  }
  this->master_holds_ = std::move(holds);
  this->forget_finished_protection_notes_();
}

// El último OFF de una salida sale de lo que se manda: un OFF a una salida que no se ve apagada. Lo que se observa lo
// corrige en on_device_state.
void Room::note_sent_(const Command &command, uint32_t now_ms) {
  if (this->master_hold_ms_ == 0) return;
  if (command_turns_on(command)) {
    this->off_since_.erase(command.output);
  } else {
    bool on = false;
    if (!this->observed(command.output, on) || on) this->off_since_.emplace(command.output, now_ms);
  }
  this->refresh_master_holds_(now_ms);
}

}  // namespace cp
