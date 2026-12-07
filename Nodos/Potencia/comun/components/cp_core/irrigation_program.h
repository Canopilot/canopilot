// Programa de riego por zona: bloques de riegos relativos al prendido de luces, en segundos o en ml.
// Lógica pura (sin Room ni reloj): Room la usa en su tick y la API la lee y guarda dentro de RoomSettings.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cp {

constexpr int kProgramZones = 8;
constexpr size_t kMaxProgramBlocks = 8;
constexpr int kMaxShotsPerBlock = 48;
constexpr uint32_t kProgramGraceS = 120;  // un riego vencido hace más que esto no se recupera

enum class ShotUnit : uint8_t { SECONDS, ML };

// Un bloque: `count` riegos de `amount` (s o ml por gotero), el primero `start_min` después de prender
// las luces y los siguientes cada `every_min`. La versión simple de la web edita sólo blocks[0].
struct ProgramBlock {
  int count{4};
  float amount{120.0f};
  int start_min{120};
  int every_min{120};
};

struct ZoneProgram {
  bool enabled{false};            // de fábrica apagado: con valores cargados, nunca riega sin que lo prendan
  ShotUnit unit{ShotUnit::SECONDS};
  float flow_ml_min{0.0f};        // caudal por gotero; 0 = sin calibrar (no se puede usar ML)
  std::vector<ProgramBlock> blocks{ProgramBlock{}};
  // La zona se guardó alguna vez como programa (aunque sea apagada con el bloque de fábrica). Una zona que nunca se
  // programó lo tiene en false y la web la muestra en blanco. JSON «programmed», aditivo: sin él, se deduce del contenido.
  bool programmed{false};
};

using PhasePrograms = std::map<std::string, std::vector<ZoneProgram>>;

struct Shot {
  uint32_t minute;   // minuto del día (0-1439)
  uint32_t ms;       // duración pedida sin cebado
};

// Riegos del día de una zona. Sólo los que caen dentro de la luz [on_minute, on_minute + minutes_on)
// (la luz puede cruzar medianoche); los de afuera se descartan. Ordenados por minuto, sin repetir minuto
// (si dos bloques caen en el mismo, gana el primero). Vacío si !enabled, minutes_on == 0, o ML sin caudal.
std::vector<Shot> shots_of_day(const ZoneProgram &p, uint32_t on_minute, uint32_t minutes_on);
// Los que quedan afuera de la luz, para que la web avise (mismo cálculo, la otra mitad).
std::vector<uint32_t> shots_outside_light(const ZoneProgram &p, uint32_t on_minute, uint32_t minutes_on);
// s -> amount*1000; ml -> amount / flow_ml_min * 60000. 0 si no se puede (ML sin caudal, amount <= 0).
uint32_t shot_ms(const ZoneProgram &p, float amount);
// Índice del riego que toca ahora: minuto*60 <= ahora < minuto*60 + gracia (mod día). -1 si ninguno. No sabe si ya
// corrió: eso lo dicen el registro en RAM de Room y, tras un reinicio, admit_irrigation con program_slot.
int due_shot(const std::vector<Shot> &shots, uint32_t sec_of_day, uint32_t grace_s = kProgramGraceS);
// Identidad persistente del turno para admit_irrigation: "prog:z<zona>:<minuto>".
std::string program_slot(int zone, uint32_t minute);

// JSON de la API: {"zones":[{zone, enabled, unit:"s"|"ml", flow_ml_min, prime_s, programmed, blocks:[{count,amount,start_min,every_min}]}]}.
// programmed es opcional al leer: sin él, una zona apagada en s con sólo el bloque de fábrica cuenta como nunca programada.
// prime_s viaja acá pero vive en RoomSettings::prime_s: es entrada y salida, y una zona sin prime_s conserva la de
// entrada. Validación: count 1-48, amount > 0, start_min 0-1439,
// every_min 1-1440, 1-8 bloques, flow_ml_min 0-100000, unit ML con flow 0 y enabled -> error. Devuelve "" si ok o el error.
std::string read_programs(const std::string &json, std::vector<ZoneProgram> &out, std::vector<uint32_t> &prime_s);
std::string write_programs(const std::vector<ZoneProgram> &programs, const std::vector<uint32_t> &prime_s);
// Config completa/parcial: campos omitidos conservan su valor. Los programas de fase no cambian el cebado.
std::string read_program_configuration(const std::string &json, std::vector<ZoneProgram> &programs,
                                       std::vector<uint32_t> &prime_s, bool &by_phase, PhasePrograms &phases);
std::string write_program_configuration(const std::vector<ZoneProgram> &programs,
                                        const std::vector<uint32_t> &prime_s, bool by_phase,
                                        const PhasePrograms &phases);

}  // namespace cp
