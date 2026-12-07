if (!id(bomba_prendida) && !id(bomba_en_tope)) {
  id(bomba_rele).turn_on();
  id(bomba_prendida) = true;
  id(bomba_desde_ms) = millis();
}
