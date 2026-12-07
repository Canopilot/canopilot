// Shelly Gen2/Gen3 (RPC HTTP) y Tasmota (/cm): armado de URLs y lectura de respuestas.
#pragma once
#include <cmath>
#include <string>
#include <cstdint>
#include <optional>
#include <vector>

namespace cp {

// ---- Shelly ---------------------------------------------------------------------------------
struct ShellySwitchStatus {
  bool ok{false};
  int id{0};
  bool output{false};
  float apower_w{NAN};  // sólo modelos con medición
  float voltage_v{NAN};
  float current_a{NAN};
  float energy_wh{NAN};  // aenergy.total: no depende del reloj
  std::optional<uint32_t> toggle_after_left_ms;
};

ShellySwitchStatus parse_shelly_switch_status(const std::string &json);
// Parses the numeric suffix from a Shelly entity (for example "0" from "switch:0").
bool parse_shelly_switch_id(const std::string &suffix, int &id);
// Respuesta de Shelly.GetStatus: todos los "switch:N" del equipo (también los que no tienen link).
std::vector<ShellySwitchStatus> parse_shelly_status(const std::string &json);
std::string shelly_get_status_url(int id);
std::string shelly_status_url();
// Con `toggle_after_s` > 0 y on=true, el equipo se apaga solo a esos segundos (Gen2+).
std::string shelly_set_url(int id, bool on, uint32_t toggle_after_s = 0);

// ---- Tasmota --------------------------------------------------------------------------------
struct TasmotaReading {
  std::string key;  // "SHT3X.Temperature", "ENERGY.Power": depende del driver, se elige en el alta
  float value{NAN};
};

struct TasmotaSensors {
  bool ok{false};
  std::vector<TasmotaReading> readings;  // todas las hojas numéricas de StatusSNS
  std::string temp_unit;                 // "C" o "F", si viene
};

// Respuesta de "Status 10" (o "Status 8"): {"StatusSNS":{...}}.
TasmotaSensors parse_tasmota_status_sns(const std::string &json);

// Relés: de "Status 11" ({"StatusSTS":{"POWER":"OFF"}}) o de la respuesta de "Power" ({"POWER1":"ON"}).
// Índice 0 = POWER o POWER1. false si no hay ningún relé en la respuesta.
bool parse_tasmota_power(const std::string &json, std::vector<bool> &relays);
struct TasmotaPowerStatus {
  int relay{1};
  bool known{false};
  bool on{false};
};
// Incluye hojas ilegibles para invalidar sólo su canal, sin tratarlas como OFF.
std::vector<TasmotaPowerStatus> parse_tasmota_outputs(const std::string &json);

// "/cm?cmnd=Status%2010". El comando va URL-encoded completo.
std::string tasmota_command_url(const std::string &command);
// relay 1-based; con un solo relé Tasmota acepta "Power" o "Power1".
std::string tasmota_power_url(int relay, bool on);

}  // namespace cp
