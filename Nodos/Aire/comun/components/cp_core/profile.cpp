#include "profile.h"

#include "irrigation_program.h"

#include <climits>
#include <algorithm>
#include <cmath>
#include <utility>

namespace cp {

namespace {

// Después de salir del respaldo no se graba un rato: el master tarda unos segundos en reafirmar lo
// suyo y mientras tanto las salidas siguen como las dejó el respaldo.
constexpr uint32_t kRecordGraceMs = 60000;
constexpr uint32_t kMaxTickGapS = 5;  // más que esto entre dos ticks no se observó
constexpr char kMagic[3] = {'G', 'M', 'P'};

int32_t wrap_index(int32_t slot) {
  const int32_t m = slot % kProfileSlots;
  return m < 0 ? m + kProfileSlots : m;
}

// Segundos prendida dentro de la franja que da una fracción; sin datos (-1) no hay nada prendido.
int32_t segundos_de_fraccion(float fraccion) {
  return fraccion < 0.0f ? 0 : static_cast<int32_t>(std::lround(fraccion * static_cast<float>(kSlotSeconds)));
}

uint32_t fnv1a(const std::string &s) {
  uint32_t h = 2166136261UL;
  for (unsigned char c : s) {
    h ^= c;
    h *= 16777619UL;
  }
  return h;
}

void put_u16(std::vector<uint8_t> &out, uint16_t v) {
  out.push_back(static_cast<uint8_t>(v));
  out.push_back(static_cast<uint8_t>(v >> 8));
}

void put_u32(std::vector<uint8_t> &out, uint32_t v) {
  for (int i = 0; i < 4; i++)
    out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

struct Reader {
  const uint8_t *p;
  const uint8_t *end;
  bool ok{true};
  uint8_t u8() {
    if (this->end - this->p < 1) {
      this->ok = false;
      return 0;
    }
    return *this->p++;
  }
  uint16_t u16() {
    const uint16_t lo = this->u8();
    return static_cast<uint16_t>(lo | (this->u8() << 8));
  }
  uint32_t u32() {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++)
      v |= static_cast<uint32_t>(this->u8()) << (8 * i);
    return v;
  }
};

}  // namespace

int32_t absolute_slot(const WallTime &wall) { return wall.day * kSlotsPerDay + wall.sec_of_day / kSlotSeconds; }

int32_t days_from_civil(int32_t year, uint32_t month, uint32_t day) {
  year -= month <= 2 ? 1 : 0;
  const int32_t era = (year >= 0 ? year : year - 399) / 400;
  const uint32_t yoe = static_cast<uint32_t>(year - era * 400);
  const uint32_t doy = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
  const uint32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<int32_t>(doe) - 719468;
}

Profile::Profile(std::vector<std::string> outputs)
    : outputs_(std::move(outputs)),
      slot_id_(kProfileSlots, INT32_MIN),
      covered_s_(kProfileSlots, 0),
      on_s_(outputs_.size(), std::vector<uint16_t>(kProfileSlots, 0)) {}

size_t Profile::place_(int32_t slot) const {
  size_t place = 0;
  int32_t least = INT32_MAX;
  for (int32_t day = 0; day < kProfileDays; day++) {
    const size_t idx = static_cast<size_t>(wrap_index(wrap_index(slot) + day * kSlotsPerDay));
    const int32_t past = this->slot_id_[idx];
    if (past == slot)
      return idx;
    // Vacía, a medias o de una hora futura (el reloj retrocedió) no sirve; entre las completas, la más vieja.
    const int32_t worth = past < slot && this->covered_s_[idx] >= kSlotMinCoveredS ? past : INT32_MIN;
    if (worth < least) {
      least = worth;
      place = idx;
    }
  }
  return place;
}

void Profile::record(const WallTime &wall, const std::vector<bool> &states, uint32_t seconds) {
  // Con hora estimada no se graba: la hora no es confiable (como en el master).
  if (!wall.valid || wall.est || seconds == 0)
    return;
  const int32_t slot = absolute_slot(wall);
  const size_t idx = this->place_(slot);
  if (this->slot_id_[idx] != slot) {
    this->slot_id_[idx] = slot;
    this->covered_s_[idx] = 0;
    for (auto &on : this->on_s_)
      on[idx] = 0;
  }
  const uint32_t room = static_cast<uint32_t>(kSlotSeconds) - this->covered_s_[idx];
  const uint16_t add = static_cast<uint16_t>(seconds < room ? seconds : room);
  this->covered_s_[idx] = static_cast<uint16_t>(this->covered_s_[idx] + add);
  for (size_t i = 0; i < this->on_s_.size() && i < states.size(); i++) {
    if (states[i])
      this->on_s_[i][idx] = static_cast<uint16_t>(this->on_s_[i][idx] + add);
  }
}

void Profile::add_history_(size_t output, int32_t slot, uint32_t &on, uint32_t &covered) const {
  // Los lugares del mismo horario: uno por cada día guardado. Sin master no se graba, así que siguen ahí.
  int32_t last = INT32_MIN;
  size_t last_idx = 0;
  bool recent = false;
  for (int32_t day = 0; day < kProfileDays; day++) {
    const size_t idx = static_cast<size_t>(wrap_index(wrap_index(slot) + day * kSlotsPerDay));
    const int32_t past = this->slot_id_[idx];
    // Una franja observada a medias no se extrapola a la franja entera.
    if (past == INT32_MIN || past >= slot || this->covered_s_[idx] < kSlotMinCoveredS)
      continue;
    if (past >= slot - 2 * kSlotsPerDay) {
      on += this->on_s_[output][idx];
      covered += this->covered_s_[idx];
      recent = true;
    } else if (past > last) {
      last = past;
      last_idx = idx;
    }
  }
  if (!recent && last != INT32_MIN) {
    on += this->on_s_[output][last_idx];
    covered += this->covered_s_[last_idx];
  }
}

float Profile::fraction(size_t output, int32_t slot) const {
  if (output >= this->on_s_.size())
    return -1.0f;
  uint32_t on = 0;
  uint32_t covered = 0;
  this->add_history_(output, slot, on, covered);
  return covered == 0 ? -1.0f : static_cast<float>(on) / static_cast<float>(covered);
}

std::vector<uint8_t> Profile::serialize() const {
  std::vector<uint8_t> out;
  out.reserve(16 + kProfileSlots * 6 + this->outputs_.size() * (4 + kProfileSlots * 2));
  out.insert(out.end(), kMagic, kMagic + 3);
  out.push_back(kProfileFormatVersion);
  put_u16(out, static_cast<uint16_t>(kSlotSeconds));
  put_u16(out, static_cast<uint16_t>(kProfileSlots));
  out.push_back(static_cast<uint8_t>(this->outputs_.size()));
  for (int32_t id : this->slot_id_)
    put_u32(out, static_cast<uint32_t>(id));
  for (uint16_t c : this->covered_s_)
    put_u16(out, c);
  for (size_t i = 0; i < this->outputs_.size(); i++) {
    put_u32(out, fnv1a(this->outputs_[i]));
    for (uint16_t s : this->on_s_[i])
      put_u16(out, s);
  }
  return out;
}

bool Profile::deserialize(const uint8_t *data, size_t len) {
  if (data == nullptr || len < 9)
    return false;
  Reader r{data, data + len};
  if (r.u8() != kMagic[0] || r.u8() != kMagic[1] || r.u8() != kMagic[2])
    return false;
  if (r.u8() != kProfileFormatVersion || r.u16() != kSlotSeconds || r.u16() != kProfileSlots)
    return false;
  const uint8_t stored_outputs = r.u8();

  std::vector<int32_t> ids(kProfileSlots);
  std::vector<uint16_t> covered(kProfileSlots);
  for (auto &id : ids)
    id = static_cast<int32_t>(r.u32());
  for (auto &c : covered) {
    c = r.u16();
    if (c > kSlotSeconds)
      return false;
  }
  std::vector<std::vector<uint16_t>> on(this->outputs_.size(), std::vector<uint16_t>(kProfileSlots, 0));
  for (uint8_t k = 0; k < stored_outputs; k++) {
    const uint32_t hash = r.u32();
    std::vector<uint16_t> values(kProfileSlots);
    for (size_t slot = 0; slot < values.size(); slot++) {
      values[slot] = r.u16();
      if (values[slot] > covered[slot])
        return false;
    }
    for (size_t i = 0; i < this->outputs_.size(); i++) {
      if (fnv1a(this->outputs_[i]) == hash)
        on[i] = values;
    }
  }
  if (!r.ok)
    return false;
  this->slot_id_ = std::move(ids);
  this->covered_s_ = std::move(covered);
  this->on_s_ = std::move(on);
  return true;
}

bool Profile::operator==(const Profile &other) const {
  return this->outputs_ == other.outputs_ && this->slot_id_ == other.slot_id_ && this->covered_s_ == other.covered_s_ &&
         this->on_s_ == other.on_s_;
}

bool SaveTrigger::due(const WallTime &wall) {
  // Con hora estimada no se guarda: el master tampoco guarda la estimada (no encadena estimaciones).
  if (!wall.valid || wall.est)
    return false;
  const int32_t slot = absolute_slot(wall);
  if (slot == this->last_slot_)
    return false;
  this->last_slot_ = slot;
  return true;
}

Tipo tipo_desde_texto(const std::string &texto) {
  if (texto == "luz")
    return Tipo::LUZ;
  if (texto == "riego")
    return Tipo::RIEGO;
  if (texto == "co2")
    return Tipo::CO2;
  return Tipo::OTRA;
}

float Profile::average_duty(size_t output) const {
  if (output >= this->on_s_.size())
    return -1.0f;
  // La franja más reciente con datos cierra la ventana: el perfil se alcanza solo, sin reloj.
  bool hay = false;
  int32_t ultima = 0;
  for (size_t idx = 0; idx < static_cast<size_t>(kProfileSlots); idx++) {
    if (this->covered_s_[idx] == 0 || this->slot_id_[idx] == INT32_MIN)
      continue;
    if (!hay || this->slot_id_[idx] > ultima) {
      ultima = this->slot_id_[idx];
      hay = true;
    }
  }
  if (!hay)
    return -1.0f;
  uint32_t on = 0;
  uint32_t covered = 0;
  // Lo que fraction() repetiría en el día siguiente: las últimas 48 h y, donde falten, el último día grabado.
  for (int32_t slot = ultima + 1; slot <= ultima + kSlotsPerDay; slot++)
    this->add_history_(output, slot, on, covered);
  return covered == 0 ? -1.0f : static_cast<float>(on) / static_cast<float>(covered);
}

const char *to_string(NodeMode mode) {
  switch (mode) {
    case NodeMode::NORMAL:
      return "normal";
    case NodeMode::BACKUP:
      return "respaldo";
    case NodeMode::BACKUP_NO_TIME:
      return "respaldo_sin_hora";
  }
  return "?";
}

void NodeBackup::heartbeat(uint32_t now_ms, const Latido &latido) {
  this->light_.heartbeat(latido, now_ms);
  if (latido.hay_calefactores) this->calefactores_ = latido.calefactores;
  this->heartbeat_seen_ = true;
  this->last_heartbeat_ms_ = now_ms;
  if (this->mode_ != NodeMode::NORMAL) {
    this->mode_ = NodeMode::NORMAL;
    this->grace_until_active_ = true;
    this->grace_since_ms_ = now_ms;
  }
}

// Silencio desde el último latido. Un latido guardado un poco DESPUÉS de now (carrera entre hilos, ver
// cp_node.cpp) daría ms_since ~49,7 días y mandaría el nodo a respaldo sin que nadie se callara; ese
// adelanto cuenta como silencio 0. La ventana es chica a propósito: con la mitad alta del rango de 32 bits
// un silencio real de más de 24,8 días pasaría por "adelantado" y nunca dispararía el respaldo.
static uint32_t silence_ms(uint32_t last_ms, uint32_t now_ms) {
  constexpr uint32_t kMaxLeadMs = 1000;
  const uint32_t lead = ms_since(now_ms, last_ms);  // last - now, mod 2^32: > 0 solo si last va adelante
  if (lead != 0 && lead <= kMaxLeadMs)
    return 0;
  return ms_since(last_ms, now_ms);
}

std::vector<BackupCommand> NodeBackup::tick(const WallTime &wall, uint32_t now_ms, const std::vector<bool> &states,
                                            bool confirmed) {
  std::vector<BackupCommand> commands;
  const size_t n = this->profile_->outputs().size();
  const NodeLightAction light_action = this->light_.action(now_ms);
  // También en la gracia inicial: ningún perfil ni hora guardada habilita luces.
  for (size_t i = 0; i < n; ++i)
    if (this->tipo_de(i) == Tipo::LUZ && light_action == NodeLightAction::OFF && i < states.size() && states[i])
      commands.push_back(BackupCommand{i, false});
  if (!this->boot_known_) {
    this->boot_known_ = true;
    this->boot_ms_ = now_ms;
  }
  if (this->last_sent_.size() != n)
    this->last_sent_.assign(n, -1);
  // El loop llama cada poco más de un segundo: contar uno por tick dejaba todas las franjas cortas. Se suman los
  // segundos enteros que pasaron y el resto queda para el próximo tick.
  uint32_t observed_s = this->tick_known_ ? ms_since(this->tick_ms_, now_ms) / 1000 : 1;
  if (this->tick_known_ && observed_s <= kMaxTickGapS) {
    this->tick_ms_ += observed_s * 1000;
  } else {
    this->tick_known_ = true;
    this->tick_ms_ = now_ms;
    observed_s = 1;
  }

  if (this->mode_ == NodeMode::NORMAL) {
    const uint32_t silent = silence_ms(this->heartbeat_seen_ ? this->last_heartbeat_ms_ : this->boot_ms_, now_ms);
    if (silent < this->backup_after_ms_) {
      if (this->grace_until_active_ && silence_ms(this->grace_since_ms_, now_ms) >= kRecordGraceMs)
        this->grace_until_active_ = false;
      // Tras un reinicio sin master las salidas están apagadas porque nadie las maneja: eso no es historia, y pisaría
      // el último día grabado.
      if (this->heartbeat_seen_ && !this->grace_until_active_ && confirmed)
        this->profile_->record(wall, states, observed_s);
      return commands;
    }
    // Sin latido: entra en respaldo y se queda hasta que vuelva un latido (no depende de millis,
    // así la vuelta a los 49,7 días no lo saca solo).
    this->mode_ = (wall.valid && !wall.est) ? NodeMode::BACKUP : NodeMode::BACKUP_NO_TIME;
    this->last_slot_ = -1;
    this->last_sent_.assign(n, -1);
  }

  // Sin hora válida cada salida decide por su tipo: riego sigue la hora estimada, co2 queda
  // cerrada y el resto repite su duty promedio. Sin ninguna hora, la franja la marca el uptime.
  const bool hora_real = wall.valid && !wall.est;
  const bool hora_estimada = wall.valid && wall.est;
  this->mode_ = hora_real ? NodeMode::BACKUP : NodeMode::BACKUP_NO_TIME;
  const bool con_reloj = wall.valid;
  const uint32_t segundos = now_ms / 1000;
  const int32_t slot = con_reloj ? absolute_slot(wall) : static_cast<int32_t>(segundos / kSlotSeconds);
  const int32_t into = con_reloj ? wall.sec_of_day % kSlotSeconds : static_cast<int32_t>(segundos % kSlotSeconds);
  const bool new_slot = slot != this->last_slot_;
  this->last_slot_ = slot;
  if (new_slot || this->touched_.size() != n) {
    this->touched_.assign(n, false);
    this->reached_.assign(n, false);
  }
  // Segundos prendida en la franja. Las luces quedan fuera del perfil de respaldo.
  std::vector<int32_t> on_for(n, 0);
  for (size_t i = 0; i < n; i++) {
    const Tipo tipo = this->tipo_de(i);
    if (tipo == Tipo::LUZ) continue;  // La luz nunca se reconstruye del perfil.
    if (i < this->claves_.size() && this->calefactores_.tiene(this->claves_[i])) continue;  // Un calefactor, tampoco.
    if (hora_real || (hora_estimada && tipo == Tipo::RIEGO))
      on_for[i] = segundos_de_fraccion(this->profile_->fraction(i, slot));
    else if (tipo == Tipo::OTRA)
      on_for[i] = segundos_de_fraccion(this->profile_->average_duty(i));
  }
  std::vector<int8_t> desired(n, 0);
  for (size_t i = 0; i < n; i++)
    desired[i] = into < on_for[i] ? 1 : 0;
  // IDs de las recetas de riego; el simulador usa los nombres de entidad visibles.
  size_t pump = n;
  std::vector<size_t> zones;
  for (size_t i = 0; i < n; ++i) {
    const auto &key = this->profile_->outputs()[i];
    if (key == "bomba" || key == "switch/Bomba")
      pump = i;
    for (int zone = 1; zone <= kProgramZones; ++zone) {
      if (key == "zona" + std::to_string(zone) || key == "switch/Zona " + std::to_string(zone))
        zones.push_back(i);
    }
  }
  if (!zones.empty()) {
    std::sort(zones.begin(), zones.end(), [&](size_t a, size_t b) {
      return this->profile_->outputs()[a] < this->profile_->outputs()[b];
    });
    int32_t start = 0;
    size_t active = n;
    for (const size_t i : zones) {
      const int32_t duration = on_for[i];
      desired[i] = into >= start && into < start + duration;
      start += duration;
      if (desired[i])
        active = i;
    }
    bool other_open = false;
    for (const size_t i : zones)
      other_open = other_open || (i != active && i < states.size() && states[i]);
    if (active != n && other_open)
      desired[active] = 0;
    if (pump != n)
      desired[pump] = desired[pump] && active != n && !other_open && active < states.size() && states[active];
  }
  // Primero cortes; luego válvulas; bomba ON última y sólo con válvula observada abierta.
  std::vector<size_t> order;
  for (size_t i = 0; i < n; ++i)
    if (!desired[i]) order.push_back(i);
  if (pump != n && !desired[pump]) {
    order.erase(std::remove(order.begin(), order.end(), pump), order.end());
    order.insert(order.begin(), pump);
  }
  for (size_t i = 0; i < n; ++i)
    if (desired[i] && i != pump) order.push_back(i);
  if (pump != n && desired[pump]) order.push_back(pump);
  for (const size_t i : order) {
    if (this->tipo_de(i) == Tipo::LUZ) continue;  // Sólo OFF por plazo, arriba; jamás ON.
    // Al empezar cada franja se reafirma; adentro de la franja sólo se manda el cambio, así un
    // toque a mano en el nodo dura hasta la franja siguiente.
    const bool irrigation = i == pump || std::find(zones.begin(), zones.end(), i) != zones.end();
    // Si llegó a estar como el último comando y después cambió, la tocaron en el nodo. Sin haber llegado no: un
    // compresor espera su mínimo apagado y prende minutos más tarde.
    // Riego conserva sus cortes/interlocks; el permiso manual no puede puentear seguridad.
    if (!irrigation && !new_slot && i < states.size() && this->last_sent_[i] >= 0) {
      if (states[i] == (this->last_sent_[i] == 1)) this->reached_[i] = true;
      else if (this->reached_[i]) this->touched_[i] = true;
    }
    // Un toque frena lo que lo desharía: un ON, o el OFF mientras está prendida. Apagada, el OFF sale: si la cortó una
    // protección propia y no una mano, el pedido sigue puesto y volvería a prender sola.
    if (!irrigation && this->touched_[i] && (desired[i] || (i < states.size() && states[i]))) continue;
    if (new_slot || this->last_sent_[i] != desired[i] ||
        (irrigation && i < states.size() && states[i] != (desired[i] == 1))) {
      commands.push_back(BackupCommand{i, desired[i] == 1});
      this->last_sent_[i] = desired[i];
      this->reached_[i] = false;
    }
  }
  return commands;
}

}  // namespace cp
