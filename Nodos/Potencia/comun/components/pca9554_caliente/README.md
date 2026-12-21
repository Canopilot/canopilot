**Español** · [English](README.en.md)

# PCA9554 con arranque en caliente

Copia de los tres archivos del componente instalado en
`esphome/components/pca9554` de ESPHome 2026.8.2, con el arranque en caliente agregado; comparada con la 2026.11.3, compila y sigue haciendo falta. Se conserva el dominio y namespace
`pca9554`; la fuente local apunta a esta carpeta, que contiene `pca9554/`.

En 8 bits, CONFIG distinto de 0xFF significa caliente: adopta CONFIG y OUTPUT,
sin escribir registros durante setup. En frío precarga OUTPUT=0 mientras los
pines siguen siendo entradas. Un error de lectura nunca infiere frío. Las
escrituras por máscara conservan el resto de canales. Si en setup CONFIG u OUTPUT
no se leen en 3 intentos, no se escribe nada y toda escritura devuelve que no se
confirmó; se reintenta una vez por segundo y, cuando el chip contesta, se adopta
su estado y el OFF pendiente sale. INPUT no decide nada: no habla de los relés.
Un error de escritura deja
warning y conserva el cache anterior, pero el relé puede haber cambiado igual:
la próxima escritura, de cualquier canal, manda el registro entero con lo último
pedido de cada uno, aunque coincida con el cache, y `cp_relay` reescribe cada
segundo la salida que quedó sin confirmar. Un `pin_mode` que falla deja ese pin
como entrada hasta la próxima escritura de la receta, que lo repite. Esto no
prueba el estado físico tras un error I²C.

La receta no usa el estado adoptado para conservar las lámparas: `cp_relay`
precarga OFF en su setup y el arranque corre `lamparas.turn_off()`, en frío y en
caliente. Tras un OTA o un reinicio quedan apagadas y vuelven escalonadas cuando
el master las pide; `lamparas_guardada` nunca habilita un ON.

El criterio no distingue un expansor previamente configurado por otro firmware
de un reinicio real. Tampoco conserva estado si el TCA pierde alimentación.
Pendiente: compilar ESPHome y medir transitorios en arranque frío, RST y OTA.
