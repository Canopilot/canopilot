id(zona2_pedida) = true;
if (!id(zona2_abierta)) {
  id(zona2_rele).turn_on();
  id(zona2_abierta) = true;
  id(zona2_desde_ms) = millis();
}
