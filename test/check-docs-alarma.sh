#!/usr/bin/env bash
# Chequeo de los docs de la alarma de CO2 independiente. Es recomendada, no obligatoria: sin alarma, la válvula va
# directo a su salida (CH7 de fábrica); con alarma, su contacto va en serie con el relé de la válvula y es fail-safe, y su prueba va antes de
# conectar la garrafa. Falla si un doc vivo la vuelve a llamar obligatoria. Uso: bash test/check-docs-alarma.sh
set -uo pipefail
cd "$(dirname "$0")/.."

H=docs/HARDWARE.md
P=docs/PUESTA-EN-MARCHA.md
HE=docs/HARDWARE.en.md
PE=docs/PUESTA-EN-MARCHA.en.md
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

# cerca archivo A B N: B aparece a menos de N caracteres después de A, con el texto unido en una línea (los párrafos
# van cortados a 120 columnas). A y B, texto literal sin metacaracteres de regex.
cerca() {
  tr '\n' ' ' < "$1" | tr -s ' ' | grep -qE "$2.{0,$4}$3"
}

check "HARDWARE: la alarma figura como recomendada" grep -q "Alarma de CO₂ independiente, recomendada" "$H"
check "PUESTA: la alarma figura como recomendada" grep -q "Alarma de CO₂ independiente, recomendada" "$P"
check "HARDWARE: sin alarma, la válvula va directo a su salida" grep -q "Sin alarma, la válvula va directo a su salida" "$H"
check "PUESTA: sin alarma, la válvula va directo a su salida" grep -q "Sin alarma, la válvula va directo a su salida" "$P"
check "HARDWARE: con alarma, en serie con el relé de la válvula" cerca "$H" "Con alarma," "en serie con el relé de la válvula" 80
check "PUESTA: con alarma, en serie con el relé de la válvula" cerca "$P" "Con alarma," "en serie con el relé de la válvula" 80
check "HARDWARE: con alarma, fail-safe (contacto cierra sólo alimentada y sin disparo)" cerca "$H" "Con alarma," "alimentada y sin disparo" 250
check "PUESTA: con alarma, fail-safe (contacto cierra sólo alimentada y sin disparo)" cerca "$P" "Con alarma," "alimentada y sin disparo" 250
check "HARDWARE: la alarma figura como armada por quien lo instala" grep -q "armada por quien lo instala" "$H"
check "PUESTA: la alarma figura como armada por quien lo instala" grep -q "armada por quien lo instala" "$P"
check "PUESTA: las pruebas de la alarma van con «si tenés alarma»" cerca "$P" "Si tenés alarma" "Alarma alimentada y sin disparo" 400
check "PUESTA: prueba con alarma disparada, válvula no abre" grep -qi "alarma disparada" "$P"
check "PUESTA: prueba con alarma desenchufada, válvula no abre" grep -qi "alarma desenchufada" "$P"
check "PUESTA: el control positivo (alarma ok, ON, la válvula abre)" grep -qi "alarma alimentada y sin disparo" "$P"
check "HARDWARE en: recommended, straight without, in series with" bash -c "grep -q 'Independent CO₂ alarm, recommended' '$HE' &&
  grep -q 'Without an alarm, the valve goes straight to its output' '$HE' && tr '\n' ' ' < '$HE' | grep -qE 'With an alarm,.{0,80}in series with the valve relay'"
check "PUESTA en: recommended, straight without, in series with, «if you have an alarm»" bash -c "grep -q 'Independent CO₂ alarm, recommended' '$PE' &&
  grep -q 'Without an alarm, the valve goes straight to its output' '$PE' && tr '\n' ' ' < '$PE' | tr -s ' ' | grep -qE 'With an alarm,.{0,80}in series with the valve relay' &&
  tr '\n' ' ' < '$PE' | tr -s ' ' | grep -qE 'If you have an alarm.{0,400}Alarm powered and not tripped'"
check "HARDWARE: ya no dice que la alarma no existe" bash -c "! grep -q 'R9): no existe todavía' '$H'"
check "PUESTA: ya no dice que la alarma no existe" bash -c "! grep -q 'No existe todavía (HARDWARE §6, R9)' '$P'"

# Ningún doc vivo la vuelve a llamar obligatoria: es recomendada. Muestra las líneas que fallan.
# El «.md» de un enlace no corta la frase: la fila del índice «[alarma](alarma-co2.md) | por qué es obligatoria» cuenta.
VIVOS=(README.md README.en.md FAQ.md FAQ.en.md SECURITY.md SECURITY.en.md guias/*.md aprender/*.md docs/*.md
  Nodos/*/README*.md Nodos/*/PINOUT*.md Nodos/*/comun/docs/*.md sitio/objetivos.json sitio/inicio.html artifacts/*/fuente.html artifacts/presentacion/index.html)
OBLIGATORIA='(alarma|CO₂|CO2)([^.]|\.(en\.)?md)*obligatori|alarma[^.]*no es opcional|hace falta una (\*\*)?alarma|requiriendo alarma'
OBLIGATORIA+='|sin ella armada|Pide una alarma aparte|No se puede sacar: corta el gas'
OBLIGATORIA+='|(alarm|CO₂|CO2)([^.]|\.(en\.)?md)*mandatory|alarm[^.]*not optional|needs an independent CO₂ alarm'
OBLIGATORIA+='|independent CO₂ alarm\*{0,2} is needed|requires an independent alarm|without it armed|Needs a separate alarm'
OBLIGATORIA+="|can't be removed: it cuts"
# «recomendada, no obligatoria» / «recommended, not mandatory» lo dicen bien: esas líneas no cuentan.
obligatoria=$(grep -nHiE "$OBLIGATORIA" "${VIVOS[@]}" 2>/dev/null | grep -viE 'no (es )?obligatori|not mandatory')
if [[ -z "$obligatoria" ]]; then
  echo "ok    docs vivos: ninguno llama obligatoria a la alarma de CO₂"
else
  echo "FALLA docs vivos: la alarma de CO₂ es recomendada, no obligatoria:"
  echo "$obligatoria" | cut -c1-200 | sed 's/^/        /'
  fallos=$((fallos + 1))
fi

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
