#include "irrigation_program.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace cp {

namespace {

constexpr uint32_t kMinPerDay = 1440;
constexpr uint64_t kSecPerDay = 86400;

// Riego candidato: minuto del día, duración y si cae dentro de la luz.
struct Candidato {
  Shot shot;
  bool dentro;
};

// Todos los riegos de la zona, en orden de bloque y de k, sin repetir minuto (gana el primero).
// Dentro y afuera salen de este mismo conjunto: son particiones, no dos cálculos.
std::vector<Candidato> candidatos(const ZoneProgram &p, uint32_t on_minute, uint32_t minutes_on) {
  std::vector<Candidato> out;
  if (!p.enabled) return out;
  if (p.unit == ShotUnit::ML && !(p.flow_ml_min > 0)) return out;
  std::vector<bool> minuto_usado(kMinPerDay, false);
  const int64_t dia = kMinPerDay;
  for (const ProgramBlock &b : p.blocks) {
    const uint32_t ms = shot_ms(p, b.amount);
    if (ms == 0) continue;  // un riego nulo no tapa uno real del mismo minuto
    for (int k = 0; k < b.count; ++k) {
      const int64_t r = static_cast<int64_t>(b.start_min) + static_cast<int64_t>(k) * b.every_min;
      int64_t minuto = (static_cast<int64_t>(on_minute) + r) % dia;
      if (minuto < 0) minuto += dia;
      if (minuto_usado[static_cast<size_t>(minuto)]) continue;
      minuto_usado[static_cast<size_t>(minuto)] = true;
      // Dentro de la luz por minuto del día: a menos de minutes_on del prendido (mod día), cruce de medianoche incluido.
      const int64_t desde_prendido = (((minuto - static_cast<int64_t>(on_minute)) % dia) + dia) % dia;
      const bool dentro = desde_prendido < static_cast<int64_t>(minutes_on);
      out.push_back({Shot{static_cast<uint32_t>(minuto), ms}, dentro});
    }
  }
  return out;
}

// Entero obligatorio dentro de [lo, hi]. Decimales, texto o ausencia dan false.
bool read_int(JsonVariantConst v, int lo, int hi, int &out) {
  if (!v.is<int>()) return false;
  const int x = v.as<int>();
  if (x < lo || x > hi) return false;
  out = x;
  return true;
}

// Número (entero o decimal) dentro de [lo, hi].
bool read_float(JsonVariantConst v, float lo, float hi, float &out) {
  if (!v.is<float>()) return false;
  const float x = v.as<float>();
  if (!(x >= lo && x <= hi)) return false;
  out = x;
  return true;
}

bool read_block(JsonVariantConst v, ProgramBlock &b) {
  if (!v.is<JsonObjectConst>()) return false;
  JsonObjectConst o = v.as<JsonObjectConst>();
  float amount = 0.0f;
  if (!read_int(o["count"], 1, kMaxShotsPerBlock, b.count)) return false;
  if (!read_float(o["amount"], 0.0f, std::numeric_limits<float>::max(), amount) || !(amount > 0)) return false;
  b.amount = amount;
  return read_int(o["start_min"], 0, 1439, b.start_min) && read_int(o["every_min"], 1, 1440, b.every_min);
}

// Una zona del JSON. Campos obligatorios: zone, enabled, unit, blocks. Opcional flow_ml_min (default 0). prime_s es
// opcional: sin él, con_prime queda en false y la zona conserva su cebado.
bool read_zone(JsonObjectConst z, int &zone, ZoneProgram &p, bool &con_prime, uint32_t &prime) {
  if (!read_int(z["zone"], 1, kProgramZones, zone)) return false;
  if (!z["enabled"].is<bool>()) return false;
  p.enabled = z["enabled"].as<bool>();
  if (!z["unit"].is<const char *>()) return false;
  const std::string unit = z["unit"].as<const char *>();
  if (unit == "s") {
    p.unit = ShotUnit::SECONDS;
  } else if (unit == "ml") {
    p.unit = ShotUnit::ML;
  } else {
    return false;
  }
  p.flow_ml_min = 0.0f;
  if (!z["flow_ml_min"].isNull() && !read_float(z["flow_ml_min"], 0.0f, 100000.0f, p.flow_ml_min)) return false;
  con_prime = !z["prime_s"].isNull();
  int prime_v = 0;
  if (con_prime && !read_int(z["prime_s"], 0, std::numeric_limits<int>::max(), prime_v)) return false;
  prime = static_cast<uint32_t>(prime_v);
  if (!z["blocks"].is<JsonArrayConst>()) return false;
  JsonArrayConst arr = z["blocks"].as<JsonArrayConst>();
  if (arr.size() < 1 || arr.size() > kMaxProgramBlocks) return false;
  p.blocks.clear();
  for (JsonVariantConst item : arr) {
    ProgramBlock b;
    if (!read_block(item, b)) return false;
    p.blocks.push_back(b);
  }
  if (p.enabled && p.unit == ShotUnit::ML && !(p.flow_ml_min > 0)) return false;
  if (!z["programmed"].isNull()) {
    if (!z["programmed"].is<bool>()) return false;
    p.programmed = z["programmed"].as<bool>();
  } else {
    const ProgramBlock fabrica{};
    const bool de_fabrica = p.unit == ShotUnit::SECONDS && p.blocks.size() == 1 && p.blocks[0].count == fabrica.count &&
                            p.blocks[0].amount == fabrica.amount && p.blocks[0].start_min == fabrica.start_min &&
                            p.blocks[0].every_min == fabrica.every_min;
    p.programmed = p.enabled || !de_fabrica;
  }
  return true;
}

}  // namespace

std::vector<Shot> shots_of_day(const ZoneProgram &p, uint32_t on_minute, uint32_t minutes_on) {
  std::vector<Shot> out;
  for (const Candidato &c : candidatos(p, on_minute, minutes_on)) {
    if (c.dentro) out.push_back(c.shot);
  }
  std::sort(out.begin(), out.end(), [](const Shot &a, const Shot &b) { return a.minute < b.minute; });
  return out;
}

std::vector<uint32_t> shots_outside_light(const ZoneProgram &p, uint32_t on_minute, uint32_t minutes_on) {
  std::vector<uint32_t> out;
  for (const Candidato &c : candidatos(p, on_minute, minutes_on)) {
    if (!c.dentro) out.push_back(c.shot.minute);
  }
  std::sort(out.begin(), out.end());
  return out;
}

uint32_t shot_ms(const ZoneProgram &p, float amount) {
  if (!(amount > 0)) return 0;  // cubre NaN
  double ms = static_cast<double>(amount) * 1000.0;
  if (p.unit == ShotUnit::ML) {
    if (!(p.flow_ml_min > 0)) return 0;
    ms = static_cast<double>(amount) / static_cast<double>(p.flow_ml_min) * 60000.0;
  }
  constexpr double kMaxMs = 4294967295.0;  // UINT32_MAX
  if (!(ms < kMaxMs)) return std::numeric_limits<uint32_t>::max();
  return static_cast<uint32_t>(std::llround(ms));
}

// Room le pasa sólo los riegos que todavía no pidió hoy. De los que siguen en gracia devuelve el que
// venció antes (mayor antigüedad); ante empate, el índice más bajo. No usa el orden de la lista: con
// cruce de medianoche el índice más bajo puede ser el que venció después.
int due_shot(const std::vector<Shot> &shots, uint32_t sec_of_day, uint32_t grace_s) {
  const uint64_t now = sec_of_day % kSecPerDay;
  int best = -1;
  uint64_t best_ago = 0;
  for (size_t i = 0; i < shots.size(); ++i) {
    const uint64_t start = (static_cast<uint64_t>(shots[i].minute) % kMinPerDay) * 60;
    const uint64_t ago = (now + kSecPerDay - start) % kSecPerDay;
    if (ago >= grace_s) continue;
    if (best < 0 || ago > best_ago) {
      best = static_cast<int>(i);
      best_ago = ago;
    }
  }
  return best;
}

std::string program_slot(int zone, uint32_t minute) {
  return "prog:z" + std::to_string(zone) + ":" + std::to_string(minute);
}

std::string read_programs(const std::string &json, std::vector<ZoneProgram> &out, std::vector<uint32_t> &prime_s) {
  JsonDocument doc;
  // Antes que is<>: tras un error de parseo el documento queda como objeto vacío.
  if (deserializeJson(doc, json)) return "JSON invalido";
  JsonObjectConst root = doc.as<JsonObjectConst>();
  if (!root["zones"].is<JsonArrayConst>()) return "falta el arreglo zones";
  std::vector<ZoneProgram> progs(static_cast<size_t>(kProgramZones));
  // prime_s de entrada es la base: una zona que el JSON no trae con prime_s conserva el suyo.
  std::vector<uint32_t> primes(static_cast<size_t>(kProgramZones), 0u);
  for (size_t i = 0; i < primes.size() && i < prime_s.size(); ++i) primes[i] = prime_s[i];
  std::vector<bool> visto(static_cast<size_t>(kProgramZones), false);
  for (JsonVariantConst item : root["zones"].as<JsonArrayConst>()) {
    if (!item.is<JsonObjectConst>()) return "zones: cada zona debe ser un objeto";
    int zone = 0;
    ZoneProgram p;
    uint32_t prime = 0;
    bool con_prime = false;
    if (!read_zone(item.as<JsonObjectConst>(), zone, p, con_prime, prime)) {
      return "zona invalida: zone 1-" + std::to_string(kProgramZones) +
             ", enabled, unit s|ml, blocks 1-8 con count 1-48, amount > 0, "
             "start_min 0-1439, every_min 1-1440, flow_ml_min 0-100000 (ml con flow 0 y enabled no va)";
    }
    const size_t idx = static_cast<size_t>(zone - 1);
    if (visto[idx]) return "zona " + std::to_string(zone) + " repetida";
    visto[idx] = true;
    progs[idx] = p;
    if (con_prime) primes[idx] = prime;
  }
  out = progs;
  prime_s = primes;
  return "";
}

std::string write_programs(const std::vector<ZoneProgram> &programs, const std::vector<uint32_t> &prime_s) {
  JsonDocument doc;
  JsonArray zones = doc["zones"].to<JsonArray>();
  for (size_t i = 0; i < programs.size(); ++i) {
    const ZoneProgram &p = programs[i];
    JsonObject z = zones.add<JsonObject>();
    z["zone"] = static_cast<int>(i + 1);
    z["enabled"] = p.enabled;
    z["unit"] = p.unit == ShotUnit::ML ? "ml" : "s";
    z["flow_ml_min"] = p.flow_ml_min;
    z["prime_s"] = i < prime_s.size() ? prime_s[i] : 0u;
    z["programmed"] = p.programmed;
    JsonArray blocks = z["blocks"].to<JsonArray>();
    for (const ProgramBlock &b : p.blocks) {
      JsonObject bo = blocks.add<JsonObject>();
      bo["count"] = b.count;
      bo["amount"] = b.amount;
      bo["start_min"] = b.start_min;
      bo["every_min"] = b.every_min;
    }
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

std::string read_program_configuration(const std::string &json, std::vector<ZoneProgram> &programs,
                                       std::vector<uint32_t> &prime_s, bool &by_phase, PhasePrograms &phases) {
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return "JSON invalido";
  const JsonObjectConst root = doc.as<JsonObjectConst>();
  auto next_programs = programs;
  auto next_prime = prime_s;
  bool next_by_phase = by_phase;
  auto next_phases = phases;
  if (!root["zones"].isUnbound()) {
    const auto error = read_programs(json, next_programs, next_prime);
    if (!error.empty()) return error;
  }
  if (!root["programs_by_phase"].isUnbound()) {
    if (!root["programs_by_phase"].is<bool>()) return "programs_by_phase tiene que ser verdadero o falso";
    next_by_phase = root["programs_by_phase"].as<bool>();
  }
  if (!root["phase_programs"].isUnbound()) {
    if (!root["phase_programs"].is<JsonObjectConst>() || root["phase_programs"].size() > 32)
      return "phase_programs: se esperaba un objeto de hasta 32 fases";
    next_phases.clear();
    for (JsonPairConst entry : root["phase_programs"].as<JsonObjectConst>()) {
      const std::string name = entry.key().c_str();
      if (name.empty() || name.size() > 64 || name.find_first_not_of(" \t\r\n") == std::string::npos ||
          !entry.value().is<JsonObjectConst>()) return "programa de fase invalido";
      JsonDocument candidate;
      candidate.set(entry.value());
      for (JsonVariant zone : candidate["zones"].as<JsonArray>()) {
        if (!zone["zone"].is<int>() || zone["zone"].is<bool>()) continue;
        const int number = zone["zone"].as<int>();
        if (number >= 1 && static_cast<size_t>(number) <= next_programs.size())
          zone["flow_ml_min"] = next_programs[static_cast<size_t>(number - 1)].flow_ml_min;
      }
      std::string raw;
      serializeJson(candidate, raw);
      std::vector<ZoneProgram> zone_programs;
      // Cebado pertenece a la instalación: nunca lo cambia una fase.
      std::vector<uint32_t> ignored_prime;
      const auto error = read_programs(raw, zone_programs, ignored_prime);
      if (!error.empty()) return name + ": " + error;
      next_phases.emplace(name, std::move(zone_programs));
    }
  }
  // El caudal, como el cebado, pertenece al gotero físico. Recalibrar el general actualiza todas las fases.
  for (auto &entry : next_phases) {
    for (size_t zone = 0; zone < entry.second.size(); ++zone) {
      auto &program = entry.second[zone];
      program.flow_ml_min = zone < next_programs.size() ? next_programs[zone].flow_ml_min : 0.0f;
      if (program.enabled && program.unit == ShotUnit::ML && !(program.flow_ml_min > 0.0f))
        return entry.first + ": ml necesita caudal general calibrado";
    }
  }
  programs = std::move(next_programs);
  prime_s = std::move(next_prime);
  by_phase = next_by_phase;
  phases = std::move(next_phases);
  return "";
}

std::string write_program_configuration(const std::vector<ZoneProgram> &programs,
                                        const std::vector<uint32_t> &prime_s, bool by_phase,
                                        const PhasePrograms &phases) {
  JsonDocument doc;
  deserializeJson(doc, write_programs(programs, prime_s));
  doc["programs_by_phase"] = by_phase;
  JsonObject phase_programs = doc["phase_programs"].to<JsonObject>();
  for (const auto &entry : phases) {
    JsonDocument phase;
    deserializeJson(phase, write_programs(entry.second, prime_s));
    for (JsonObject zone : phase["zones"].as<JsonArray>()) zone.remove("prime_s");
    phase_programs[entry.first] = phase.as<JsonObjectConst>();
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

}  // namespace cp
