id(zona1_pedida) = true;
if (!id(zona1_abierta)) {
  id(zona1_rele).turn_on();
  id(zona1_abierta) = true;
  id(zona1_desde_ms) = millis();
}
