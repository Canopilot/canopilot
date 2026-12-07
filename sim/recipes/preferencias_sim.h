// Flash de las preferencias de ESPHome para las sims del tope de CO2 (g2_sim.cpp).
// Como ESP32Preferences: save() deja el valor pendiente y sync() lo escribe; un reinicio pierde lo pendiente y
// conserva lo escrito. Una sola preferencia, la de «lo abierto en la última hora».
#pragma once
#include <cstdint>

static bool flash_hay = false;   // hay algo escrito
static uint32_t flash_ms = 0;    // lo escrito
static bool pendiente_hay = false;
static uint32_t pendiente_ms = 0;
static int flash_escrituras = 0;  // sync() que cambiaron lo escrito

struct ESPPreferenceObject {
  bool creada = false;
  template<class T> bool save(const T *v) {
    if (!creada) return false;
    pendiente_ms = *v;
    pendiente_hay = true;
    return true;
  }
  template<class T> bool load(T *v) {
    if (!creada || !flash_hay) return false;
    *v = flash_ms;
    return true;
  }
};
struct PreferenciasSim {
  template<class T> ESPPreferenceObject make_preference(uint32_t) {
    ESPPreferenceObject p;
    p.creada = true;
    return p;
  }
  bool sync() {
    if (!pendiente_hay) return true;
    if (!flash_hay || flash_ms != pendiente_ms) flash_escrituras++;
    flash_ms = pendiente_ms;
    flash_hay = true;
    pendiente_hay = false;
    return true;
  }
};
static PreferenciasSim preferencias_sim;
static PreferenciasSim *global_preferences = &preferencias_sim;
static inline uint32_t fnv1_hash(const char *) { return 0; }
// Reinicio del nodo: lo pendiente se pierde; lo escrito queda.
static inline void flash_reinicio() { pendiente_hay = false; }
