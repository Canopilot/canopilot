**Español** · [English](CONTRIBUTING.en.md)

# Cómo contribuir

Gracias por sumarte. Canopilot maneja cargas de 220 V y CO₂, así que el criterio es simple: un cambio se acepta
cuando está probado y cuando se entiende qué pasa si falla.

## Reportar una falla

Abrí un issue con:

- qué nodo o parte del master, y en qué placa;
- la versión: la que muestra la web en Ajustes, o el commit;
- qué esperabas ver y qué viste;
- el log del nodo (`esphome logs`) o del master, si lo tenés.

Si la falla puede abrir la válvula de CO₂ o dejar prendida una carga cuando no debe, **no abras un issue público**:
seguí [SECURITY.md](SECURITY.md).

## Mandar resultados de banco

Si armaste un nodo y lo probaste con su web de banco (`Nodos/<Nodo>/web.html`), tocá **Copiar resultados** y abrí
un issue **Reporte de banco** con lo copiado, la placa y la marca de cada sensor y módulo. Con esos reportes se arma
la lista de placas y sensores probados, y sirven igual si algo no anduvo.

## Proponer un cambio

1. Para algo grande, abrí antes un issue y contá la idea.
2. Un pull request por cambio, con una descripción de qué cambia y por qué.
3. Corré lo que corresponda antes de mandarlo ([docs/DESARROLLO.md](docs/DESARROLLO.md)):
   - `bash tools/test.sh` si tocás `components/` o `test/`;
   - `bash sim/web_test.sh` si tocás la web;
   - `bash sim/recipes/run.sh` y `bash tools/validar_recetas.sh` si tocás recetas o nodos.
   La CI corre todo eso en cada pull request.
4. Si el cambio toca la válvula de CO₂, relés, enclavamientos de riego o el respaldo de los nodos, explicá en el
   pull request qué pasa si falla y cómo lo probaste. Un cambio así sin prueba no entra.

## Reglas del repo

- **La web se edita en `web/src/`**, nunca en `web/index.html`. Después:
  `node tools/build_web.mjs` y `node tools/embed_web.mjs`.
- **Lo común se edita en la raíz** (`components/`, `recipes/packages/`, `docs/`), nunca en `Nodos/*/comun/`. Después:
  `python tools/sincronizar_nodos.py`. La CI falla si las copias quedaron viejas.
- **Los pines salen de la receta.** Si cambia un pin, se corrige la receta, el `PINOUT.md` del nodo y
  `tools/diagramas/<nodo>-esquema*.mjs`, y se regeneran los esquemas con `node tools/diagramas/todos.mjs esquema`
  (el PNG y el resto, en [Los diagramas](docs/DESARROLLO.md#los-diagramas)).
- **Cada dato se escribe en un solo lugar** y los demás enlazan. Lo de un nodo (qué hace, cableado, materiales,
  alturas) va en su `README.md` o `PINOUT.md`, porque la carpeta se publica sola; las guías `armar-el-*` dicen el
  orden y la prueba de cada etapa; `docs/HARDWARE.md`, el porqué del diseño. Se repite sólo lo corto y clave.
- **Nunca subas `secrets.yaml` ni binarios compilados:** los binarios llevan la WiFi y las claves.
- **Estilo:** `.clang-format` para C++ y `.editorconfig` para lo demás. Los docs van en castellano y en inglés (`X.md` y `X.en.md`, con la misma estructura y los términos de `tools/glosario.tsv`; lo revisa `python tools/docs_en.py check`); los comentarios del código, en castellano.
- **ESPHome está fijado** en `requirements.txt`. Subir de versión obliga a re-verificar las trampas de
  [ARQUITECTURA.md §9](docs/ARQUITECTURA.md).

## Licencia

Al contribuir, aceptás que tu aporte se publique bajo la [GPL-3.0](LICENSE), la misma licencia del proyecto.
