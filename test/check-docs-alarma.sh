#!/usr/bin/env bash
# Chequeo de los docs de la alarma de CO2 independiente: va en serie con el relé de la válvula, es fail-safe
# y su prueba va antes de conectar la garrafa. Uso: bash test/check-docs-alarma.sh
set -uo pipefail
cd "$(dirname "$0")/.."

H=docs/HARDWARE.md
P=docs/PUESTA-EN-MARCHA.md
PP=Nodos/Potencia/PINOUT.md
fallos=0

check() { # descripción, comando...
  local desc="$1"; shift
  if "$@" >/dev/null 2>&1; then
    echo "ok    $desc"
  else
    echo "FALLA $desc"
    fallos=$((fallos + 1))
  fi
}

check "HARDWARE: alarma en serie con el relé de la válvula" grep -q "en serie con el relé de la válvula" "$H"
check "PUESTA: alarma en serie con el relé de la válvula" grep -q "en serie con el relé de la válvula" "$P"
check "HARDWARE: fail-safe (contacto cierra sólo alimentada y sin disparo)" grep -q "alimentada y sin disparo" "$H"
check "PUESTA: fail-safe (contacto cierra sólo alimentada y sin disparo)" grep -q "alimentada y sin disparo" "$P"
check "HARDWARE: la alarma figura como armada por quien lo instala" grep -q "armada por quien lo instala" "$H"
check "PUESTA: la alarma figura como armada por quien lo instala" grep -q "armada por quien lo instala" "$P"
check "PUESTA: prueba con alarma disparada, válvula no abre" grep -qi "alarma disparada" "$P"
check "PUESTA: prueba con alarma desenchufada, válvula no abre" grep -qi "alarma desenchufada" "$P"
check "PUESTA: el control positivo (alarma ok, ON, la válvula abre)" grep -qi "alarma alimentada y sin disparo" "$P"
check "HARDWARE: ya no dice que la alarma no existe" bash -c "! grep -q 'R9): no existe todavía' '$H'"
check "PUESTA: ya no dice que la alarma no existe" bash -c "! grep -q 'No existe todavía (HARDWARE §6, R9)' '$P'"
check "docs: ningún rango GPIO17-21 (incluye el 20, que no es lámpara)" bash -c "! grep -rq 'GPIO17-21' docs"
check "docs: ningún GPIO20" bash -c "! grep -rqE 'GPIO ?20([^0-9]|$)' docs"
# HARDWARE enlaza al PINOUT de la Potencia: el dato vive en su diagrama, una lámpara por línea.
check "PINOUT de Potencia: lámparas 1-4 en GPIO16, 17, 18 y 19" bash -c "grep -qE '\(16\) → IN1 +lámpara 1' '$PP' &&
  grep -qE '\(17\) → IN2 +lámpara 2' '$PP' && grep -qE 'D18 +→ IN3 +lámpara 3' '$PP' && grep -qE 'D19 +→ IN4 +lámpara 4' '$PP'"
check "ARQUITECTURA: la numeración de la variante S3 queda declarada" grep -q "Numeración de la variante S3" docs/ARQUITECTURA.md
check "docs vivas: lámparas en CH1-CH4, sin CH2-CH5 en HARDWARE, PUESTA ni Nodos/Potencia" bash -c "! grep -qE 'CH2(-|–)CH5' docs/HARDWARE.md docs/PUESTA-EN-MARCHA.md Nodos/Potencia/README.md Nodos/Potencia/PINOUT.md"

if [[ $fallos -gt 0 ]]; then
  echo "$fallos chequeo(s) de docs de la alarma fallaron"
  exit 1
fi
echo "docs de la alarma: todos los chequeos ok"
