#!/usr/bin/env bash
# Términos de piezas que Canopilot ya no tiene (2026-11-11: el nodo CO2 y su permiso pasaron al Clima). Si vuelve a
# aparecer uno en un archivo versionado o nuevo (--untracked: una guía se revisa antes de su primer commit), falla. La historia vive en el CHANGELOG, que queda afuera.
# Uso: bash test/check-retirados.sh
set -uo pipefail
cd "$(dirname "$0")/.."

RETIRADOS='permiso (de |del )?co[2₂]|co2_permit|permiso_co2|exigir permiso|co[2₂] permit|4n35|nodo (de )?co[2₂]|co[2₂] node|nodos/co2|armar-el-nodo-co2|09-opto|esquema-dim-permiso'

hits=$(git grep --untracked -n -i -E "$RETIRADOS" -- . ':!CHANGELOG*' ':!test/check-retirados.sh' \
  ':!*.log' ':!artifacts/tarea27')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de piezas que ya no existen"
  exit 1
fi
echo "retirados: ninguna mención de piezas que ya no existen"

# Rótulos retirados de la interfaz (2026-12-05, configuración de Equipos): se buscan sólo en lo que lee el usuario (web del master,
# docs, sitio, guías y README). El C++ conserva «alimentación de las lámparas» como concepto en comentarios.
ROTULOS='alimentación de las lámparas|lamps'"'"' power supply|no la uso \(apagar sin control\)|not used \(turn off, no control\)|NA \(NO\) · carga|NO · load disconnected|Avanzado → Lámparas'
hits=$(git grep --untracked -n -i -E "$ROTULOS" -- web/src docs sitio guias '*README*' '*LEEME*' ':!CHANGELOG*')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) rótulos de la interfaz que ya no se usan"
  exit 1
fi
echo "retirados: ningún rótulo retirado en la interfaz"

# Afirmaciones que el código desmiente: con el borne de la válvula de CO₂
# sin confirmar, el gateway falla cualquier ON y POST /manual da 409; la Salida N común no la maneja.
# Una salida sin rol ni Nombre se oculta apagada (estado.js, noLaUso): no se listan «las diez».
AFIRMACIONES='la maneja por la Salida N común|drives the ordinary Salida N|lista las diez salidas|lists (all )?the ten outputs|lists all ten outputs'
hits=$(git grep --untracked -n -i -E "$AFIRMACIONES" -- docs guias sitio Nodos '*README*' ':!CHANGELOG*')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) afirmaciones que el código desmiente"
  exit 1
fi
echo "retirados: ninguna afirmación que el código desmienta"

# Un .ps1 corrido directo (& '.\x.ps1' o .\x.ps1) no corre con la política de fábrica de Windows (Restricted): en lo que
# lee el usuario va con powershell -NoProfile -ExecutionPolicy Bypass -File.
PS1_DIRECTO='^[[:space:]]*&[[:space:]]*['"'"'"]?[^'"'"'" ]*\.ps1|^[[:space:]]*\.\\[^ ]*\.ps1'
hits=$(git grep --untracked -n -E "$PS1_DIRECTO" -- '*.md' 'sitio/*.html' ':!CHANGELOG*')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) comandos .ps1 que Windows de fábrica no corre (usar -ExecutionPolicy Bypass -File)"
  exit 1
fi
echo "retirados: ningún .ps1 corrido directo"

# El UUID de un pendrive se anota después de formatearlo, no antes: mkfs crea uno nuevo y el fstab no montaría nada
# (los datos irían a la microSD). La guía monta por LABEL, que el mismo mkfs pone.
hits=$(git grep --untracked -n -i -E 'anotá su UUID|note its UUID|UUID=<el-uuid>' -- '*.md' ':!CHANGELOG*')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: el pendrive se monta por LABEL=canopilot (el UUID anotado antes de mkfs ya no existe)"
  exit 1
fi
echo "retirados: el pendrive no se monta por un UUID anotado antes de formatear"

# Los avisos de temperatura alta y baja vienen en 32 y 15 °C en una instalación nueva (kFactoryTempHighC/LowC): un texto
# que dice «de fábrica» junto a ellos tiene que decir esos valores, no «0 = no avisa».
hits=$(git grep --untracked -n -i -E 'temperatura (alta|baja)|(high|low)( and low)? temperature' -- '*.md' 'web/src/*.js' ':!CHANGELOG*' |
  grep -i -E 'de fábrica|factory default|by default' | grep -v -E '32|15')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: los avisos de temperatura vienen en 32 y 15 °C de fábrica, no apagados"
  exit 1
fi
echo "retirados: los avisos de temperatura de fábrica dicen 32 y 15 °C"

# Los pines de los nodos son fijos y están probados en placa (2026-12-07): ningún doc los presenta como provisionales.
PINES='pines provisionales|provisional pins|pins are provisional|pines son provisionales|sin medir en placa|not yet measured on the board|not measured on a board|nunca energizad|never energized'
hits=$(git grep --untracked -n -i -E "$PINES" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de pines provisionales"
  exit 1
fi
echo "retirados: ningún pin presentado como provisional"

# El hardware de los nodos está probado (2026-12-07): ni la portada ni los docs dicen que falta verificarlo.
HW='falta verificar el hardware|hardware still needs verification|hardware of the first installation is still|Falta probarlo en hardware|Not yet tested on hardware'
hits=$(git grep --untracked -n -i -E "$HW" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de hardware sin verificar"
  exit 1
fi
echo "retirados: ningún aviso de hardware sin verificar"

# La marca de Canopilot es la C con el horizonte (web/icono.svg): el brote en círculo era otro dibujo.
hits=$(git grep --untracked -n -F 'M17 27c0-7 0-11 0-15' -- . ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-120
  echo "retirados: el brote en círculo no es la marca de Canopilot (usar la de web/icono.svg)"
  exit 1
fi
echo "retirados: la marca es la de web/icono.svg"

# El menú Más tiene Operar, Cultivo, Equipos y Sistema (web/src/comun-app.js, GRUPOS_MENU): no hay «Configurar», y
# Reglas y Atajos son pestañas de Control, en la barra de abajo.
RUTAS='(Más|More)\**\s*(→|&rarr;)\s*\**(Configurar|Configure)\b|(Más|More)\s*(→|&rarr;)\s*(Control|Operar|Operate)\s*(→|&rarr;)\s*(Reglas|Rules|Atajos|Shortcuts)'
hits=$(git grep --untracked -n -E "$RUTAS" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) rutas de menú que la web del master no tiene"
  exit 1
fi
echo "retirados: ninguna ruta de menú que la web no tenga"

# Las lámparas de la Potencia arrancan en CH1 en todas las placas: cuatro en la WROOM, dos (CH1 y CH2) en las Waveshare,
# que suman CH3 y CH4 desde la configuración. La 8DI-8RO ya no las tiene en CH2-CH5 ni deja CH1 libre.
# Alternancia y no corchetes: byte a byte, [-–] no agarra la raya, que ocupa tres.
LAMP='CH2 ?(-|–|‑) ?CH[35]|CH2 (y|and) CH3|CH4 (y|and) CH5|CH1 (es libre|is generic|is free)'
hits=$(git grep --untracked -n -E "$LAMP" -- . ':!CHANGELOG*' ':!test/check-retirados.sh' ':!test/check-docs-alarma.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de las lámparas viejas de la 8DI-8RO (son CH1 y CH2)"
  exit 1
fi
echo "retirados: lámparas de la Potencia desde CH1 en todas las placas"

# Un Clima descubierto toma el nombre de su tipo (clima1, «Clima 1»): sus señales nunca llevan el nombre que anuncia
# por mDNS, y el alta no pide sala ni nombre corto.
CLIMA='cp-clima-(…|\.\.\.|xxxxxx)/|nombre corto \(`clima1`\)|short name \(`clima1`\)|nombre corto \(<code>clima1'
hits=$(git grep --untracked -n -E "$CLIMA" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) claves o altas con el nombre mDNS del Clima (es clima1, «Clima 1»)"
  exit 1
fi
echo "retirados: el Clima descubierto se llama clima1 en las claves"

# Lo mismo con el Riego de fábrica (cp-riego-<mac6>): el master lo nombra riego1, «Riego 1».
RIEGO='cp-riego-(…|\.\.\.|xxxxxx)/'
hits=$(git grep --untracked -n -E "$RIEGO" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) claves con el nombre mDNS del Riego (es riego1, «Riego 1»)"
  exit 1
fi
echo "retirados: el Riego descubierto se llama riego1 en las claves"

# La válvula de CO₂ (con alarma, en serie con su contacto), sea de 220 V o de baja tensión, no se muda a otro
# canal para dejar uno libre al lado.
VALV='CH12 con CH11 libre|CH12 with CH11 free|canal libre que pide una de baja|free channel that a low-voltage'
hits=$(git grep --untracked -n -E "$VALV" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de mudar la válvula de CO₂ para dejar un canal libre"
  exit 1
fi
# Las lámparas no sobreviven a un reinicio en ninguna Potencia: cp-lamparas.yaml las apaga al arrancar.
LAMP='A diferencia de la Waveshare|Unlike the Waveshare|si había quedado encendida|sólo si quedó encendida|only if it was left on'
hits=$(git grep --untracked -n -E "$LAMP" -- . ':!CHANGELOG*' ':!test/check-retirados.sh')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) menciones de lámparas que vuelven solas tras un reinicio"
  exit 1
fi
# Qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo: los docs y las figuras no fijan
# el canal de la válvula de CO₂ ni ponen un CH en NC (lo de fábrica vive en el firmware).
CANAL='CH7 de fábrica|CH7 by default|CH7 from the factory|CO₂ en CH7|CO₂ on CH7|CO2 en CH7|CO2 on CH7|\(CH6 en la Relay-6CH|\(CH6 on the Relay-6CH|salvo CH8|except CH8|CH8 (va|viene|queda) en (COM.)?NC|CH8 (goes|comes|is wired|stays) (on|to|in) (COM.)?NC|CH1-CH7 abiertos|CH1-CH7 open|de fábrica en NC|NC de fábrica|NC from the factory|NC by default|ships (as|in|on) NC'
hits=$(git grep --untracked -n -E "$CANAL" -- '*.md' '*.html' '*.json' 'tools/diagramas/' ':!CHANGELOG*' ':!**/web.html' ':!web/' ':!test/')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) docs que fijan el canal del CO₂ o un CH en NC (se elige en el master)"
  exit 1
fi
echo "retirados: la válvula de CO₂ no se muda para dejar un canal libre"
# Y el firmware tampoco: de fábrica todas las salidas son NA (cada una se pasa a NC desde el master).
# La tabla «Ajustes de la receta» de la web de la Potencia tampoco manda a poner nc en la receta.
hits=$(git grep --untracked -n -E "nc: *true|\['nc'," -- 'Nodos/*.yaml' 'recipes/*.yaml' 'recipes/**/*.yaml' 'artifacts/potencia/fuente.html')
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-200
  echo "retirados: $(echo "$hits" | wc -l) recetas o webs con una salida en NC de fábrica (todas salen NA)"
  exit 1
fi
echo "retirados: ni el canal del CO₂ ni NA/NC por canal quedan fijos en los docs ni en las recetas"
