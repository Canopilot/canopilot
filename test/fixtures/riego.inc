// Riego: tope de ráfaga y descanso de la bomba, y mínimo abierta de las Imperium.
// Restas sin signo: soportan la vuelta de millis().
static_assert(600 >= 1 && 1440 >= 0 && 30 >= 0,
              "bomba_max >= 1 s; bomba_descanso y zona_min_abierta >= 0 s");
const uint32_t ahora = millis();
if (id(bomba_prendida) && ahora - id(bomba_desde_ms) >= 600 * 1000u) {
  id(bomba_rele).turn_off();
  id(bomba_prendida) = false;
  id(bomba_en_tope) = true;
  id(bomba_tope_ms) = ahora;
  ESP_LOGW("riego", "bomba: tope de %d s, descansa %d s", 600, 1440);
}
if (id(bomba_en_tope) && ahora - id(bomba_tope_ms) >= 1440 * 1000u)
  id(bomba_en_tope) = false;
if (id(zona1_abierta) && !id(zona1_pedida) && ahora - id(zona1_desde_ms) >= 30 * 1000u) {
  id(zona1_rele).turn_off();
  id(zona1_abierta) = false;
}
if (id(zona2_abierta) && !id(zona2_pedida) && ahora - id(zona2_desde_ms) >= 30 * 1000u) {
  id(zona2_rele).turn_off();
  id(zona2_abierta) = false;
}

