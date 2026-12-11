**Español** · [English](README.en.md)

# PCA9554 con arranque en caliente

Copia de los tres archivos del componente instalado en
`esphome/components/pca9554` de ESPHome 2026.8.2, con el arranque en caliente agregado. Se conserva el dominio y namespace
`pca9554`; la fuente local apunta a esta carpeta, que contiene `pca9554/`.

En 8 bits, CONFIG distinto de 0xFF significa caliente: adopta CONFIG y OUTPUT,
sin escribir registros durante setup. En frío precarga OUTPUT=0 mientras los
pines siguen siendo entradas. Un error de lectura aborta sin inferir frío.
Las escrituras por máscara conservan el resto de canales. Un error de lectura en
setup se reintenta 3 veces antes de marcar fallado. Un error de escritura deja
warning y conserva el cache anterior: la próxima escritura reintenta el registro
entero (la receta reconcilia la válvula de CO2 cada segundo). Un `pin_mode` que
falla en setup deja ese pin como entrada hasta reiniciar: el relé no prende
(falla hacia apagado). Esto no prueba el estado físico tras un error I2C.

La receta evita `gpio output`/`gpio switch` para las lámparas: sus setups escriben
OFF aunque el expansor adopte el estado. El switch template usa DISABLED y
adopta los bits y direcciones en on_boot; configura CH1-CH4 sólo al pedir ON
(automático en frío). Precarga LOW en los pines que eran entradas antes de
habilitarlos, para evitar encender todos por un OUTPUT latente alto. El resto de
salidas sí arranca apagado, conservando los bits de las lámparas.

El criterio no distingue un expansor previamente configurado por otro firmware
de un reinicio real. Tampoco conserva estado si el TCA pierde alimentación.
Pendiente: compilar ESPHome y medir transitorios en arranque frío, RST y OTA.
