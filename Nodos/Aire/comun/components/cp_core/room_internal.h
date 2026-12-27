#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "controller.h"
#include "profile.h"
#include "room.h"
#include "signal_table.h"

namespace cp {
namespace room_detail {
inline std::string device_of(const std::string &key) {
  const size_t slash = key.find('/');
  return slash == std::string::npos ? key : key.substr(0, slash);
}

// Mismo rótulo salvo mayúsculas y subíndices: «CO₂» y «co2» son el mismo nombre.
inline bool same_label(const std::string &a, const std::string &b) {
  const auto norm = [](const std::string &s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
      const auto c = [&](size_t j) { return static_cast<unsigned char>(s[j]); };
      // ₀..₉ en UTF-8: E2 82 80..89.
      if (i + 2 < s.size() && c(i) == 0xE2 && c(i + 1) == 0x82 && c(i + 2) >= 0x80 && c(i + 2) <= 0x89) {
        out += static_cast<char>('0' + (c(i + 2) - 0x80));
        i += 2;
      } else {
        out += static_cast<char>(s[i] >= 'A' && s[i] <= 'Z' ? s[i] - 'A' + 'a' : s[i]);
      }
    }
    return out;
  };
  return norm(a) == norm(b);
}

// La salida que alimenta las lámparas. Con la regla «Lámparas antes del día» puede no haber clave de alimentación:
// alimenta la salida de la regla.
inline const std::string &light_feed(const RoomConfig &config) {
  return config.light_power_key.empty() ? config.light_lamps_key : config.light_power_key;
}

// Rol de aviso ("puerta" o "falla") de una clave de binary_sensor; vacío si no tiene ninguno.
inline std::string binary_role_of(const RoomConfig &config, const std::string &key) {
  for (const char *role : {"puerta", "falla"}) {
    const auto it = config.roles.find(role);
    if (it != config.roles.end() && std::find(it->second.begin(), it->second.end(), key) != it->second.end())
      return role;
  }
  return "";
}

constexpr const char *kLightRole = "luz";
constexpr const char *kLightClaimant = "luz:horario";
constexpr const char *kManualClaimant = "manual";  // el manual de la web (el riego manual reclama como "riego")
constexpr const char *kTestClaimant = "prueba";  // la prueba de riego: Owner::MANUAL, aparte del manual
constexpr const char *kPressureClaimant = "presostato";  // la bomba de riego con presostato: la tiene la sala tomada ON
// A mano (manual o atajo) una luz regulable tarda esto de cualquier nivel a cualquier otro; el horario usa la
// rampa del equipo.
constexpr uint32_t kHandRampMs = 5000;
constexpr uint32_t kResendAfterMs = 5000;
constexpr uint32_t kResendEveryMs = 30000;
// Tras un reinicio del nodo de las lámparas: el ON sale este margen después del latido. El nodo lo cuenta en su loop, y
// un loop trabado más de 5 s lo reinicia el watchdog del ESP32 (CONFIG_ESP_TASK_WDT_TIMEOUT_S=5): pasado el margen, el
// latido ya cuenta o el nodo arrancó de nuevo. Sin respuesta en kLampsAnswerMs (orden cancelada o perdida) se vuelve a
// intentar; con fallas seguidas, la espera se duplica desde kResendEveryMs hasta kLampsRetryMaxMs.
constexpr uint32_t kLampsAfterHeartbeatMs = 10000;
constexpr uint32_t kLampsAnswerMs = 60000;
constexpr uint32_t kLampsRetryMaxMs = 600000;
// Contestado el ON, las lámparas prenden de a una (de fábrica 3 esperas de 60 s): pasado esto sin verlas, avisa.
constexpr uint32_t kLampsSeenMs = 600000;
// Un nodo sin un latido contestado en kNodeAloneS pudo entrar en respaldo (backup_after, de fábrica) y apagar solo sus
// luces; antes de eso, un OFF es de alguien en el equipo. El del nodo puede leerse hasta kNodeAloneSettleS después de que
// el latido volvió, salvo que ya se las haya visto prendidas.
constexpr int64_t kNodeAloneS = kDefaultBackupAfterMs / 1000U;
constexpr int64_t kNodeAloneSettleS = 180;
// Tope de hardware de un ON a bomba, válvula o CO2: margen sobre lo que falta, y el pulso máximo de CO2 si no hay duración.
constexpr uint32_t kHwMarginRiegoS = 30;
constexpr uint32_t kHwMarginCo2S = 5;
constexpr uint32_t kCo2PulseCapMs = 30000;

// Clave de un turno en program_state_. El de ayer que cae en la gracia de hoy va aparte: si no, taparía el de esta noche.
inline std::string program_state_key(int zone, uint32_t minute, uint32_t sec) {
  return program_slot(zone, minute) + (minute * 60U > sec ? ":ayer" : "");
}

inline std::string number(float v) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%.2f", static_cast<double>(v));
  return buf;
}

inline const char *variable_key(Variable v) {
  switch (v) {
    case Variable::TEMP: return "temp";
    case Variable::RH: return "rh";
    case Variable::VPD: return "vpd";
    case Variable::CO2: return "co2";
    case Variable::LUX: return "lux";
  }
  return "";
}

inline const char *variable_label(Variable v) {
  switch (v) {
    case Variable::TEMP: return "Temperatura";
    case Variable::RH: return "Humedad";
    case Variable::VPD: return "VPD";
    case Variable::CO2: return "CO2";
    case Variable::LUX: return "Luz";
  }
  return "";
}

// Como la web: redondeado a la variable y sin ceros de más, con coma decimal.
inline std::string reading_text(const std::string &key, float value) {
  const size_t slash = key.rfind('/');
  const std::string variable = slash == std::string::npos ? key : key.substr(slash + 1);
  int decimals = 1;
  const char *unit = "";
  if (variable == "temp") unit = " °C";
  else if (variable == "rh") unit = " %";
  else if (variable == "vpd") { decimals = 2; unit = " kPa"; }
  else if (variable == "co2") { decimals = 0; unit = " ppm"; }
  else if (variable == "lux") { decimals = 0; unit = " lx"; }
  char buf[32];
  snprintf(buf, sizeof(buf), "%.*f", decimals, static_cast<double>(value));
  std::string out = buf;
  if (out.find('.') != std::string::npos) {
    while (out.back() == '0') out.pop_back();
    if (out.back() == '.') out.pop_back();
  }
  if (out == "-0") out = "0";
  const size_t dot = out.find('.');
  if (dot != std::string::npos) out[dot] = ',';
  return out + unit;
}

// Un controlador toma la salida `out` de `role` si alguna de sus salidas de ese rol no tiene `keys` (todas, como antes)
// o si su lista incluye `out`. Lo que no toma, lo suelta: un aire dado de alta después no entra solo.
inline bool toma_salida(const std::vector<ControllerOutput> &outputs, const std::string &role, const std::string &out) {
  for (const auto &o : outputs) {
    if (o.role != role) continue;
    if (!o.keys || std::find(o.keys->begin(), o.keys->end(), out) != o.keys->end()) return true;
  }
  return false;
}

inline bool co2_key(const std::string &key) {
  return key.size() > 4 && key.compare(key.size() - 4, 4, "/co2") == 0;
}

// Saca de las órdenes directas la retenida de un tick anterior (secuencia 0) para esa salida.
inline void cancel_held_direct(std::vector<std::pair<uint32_t, Command>> &direct, const std::string &output) {
  direct.erase(std::remove_if(direct.begin(), direct.end(), [&](const auto &entry) {
    return entry.first == 0 && entry.second.output == output;
  }), direct.end());
}

}  // namespace room_detail
}  // namespace cp
