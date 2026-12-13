[Español](CONTRIBUTING.md) · **English**

# How to contribute

Thanks for joining in. Canopilot drives 220 V and CO₂ loads, so the bar is simple: a change is accepted
when it has been tested and when it is understood what happens if it fails.

## Reporting a bug

Open an issue with:

- which node or part of the master, and on which board;
- the version: the one shown in the web UI under Settings, or the commit;
- what you expected to see and what you saw;
- the node's log (`esphome logs`) or the master's log, if you have it.

If the failure could open the CO₂ valve or leave a load on when it should not be, **do not open a public issue**:
follow [SECURITY.md](SECURITY.en.md).

## Sending bench results

If you built a node and tested it with its bench web page (`Nodos/<Nodo>/web.html`), press **Copy results** and open
a **Bench report** issue with what you copied, the board and the brand of each sensor and module. Those reports build
the list of tested boards and sensors, and they help just as much when something did not work.

## Proposing a change

1. For anything large, open an issue first and describe the idea.
2. One pull request per change, with a description of what changes and why.
3. Run whatever applies before submitting it ([docs/DESARROLLO.md](docs/DESARROLLO.en.md)):
   - `bash tools/test.sh` if you touch `components/` or `test/`;
   - `bash sim/web_test.sh` if you touch the web UI;
   - `bash sim/recipes/run.sh` and `bash tools/validar_recetas.sh` if you touch recipes or nodes.
   CI runs all of that on every pull request.
4. If the change touches the CO₂ valve, relays, irrigation interlocks, or the nodes' backup, explain in the pull
   request what happens if it fails and how you tested it. A change like that without a test is not accepted.

## Repo rules

- **The web UI is edited in `web/src/`**, never in `web/index.html`. Then:
  `node tools/build_web.mjs` and `node tools/embed_web.mjs`.
- **Shared code is edited at the root** (`components/`, `recipes/packages/`, `docs/`), never in `Nodos/*/comun/`. Then:
  `python tools/sincronizar_nodos.py`. CI fails if the copies are out of date.
- **Pins come from the recipe.** If a pin changes, update the recipe, the node's `PINOUT.md`, and
  `tools/diagramas/<node>-esquema*.mjs`, and regenerate the schematics with `node tools/diagramas/todos.mjs esquema`
  (the PNG and the rest, in [The diagrams](docs/DESARROLLO.en.md#the-diagrams)).
- **Each fact is written in one place** and the others link to it. A node's facts (what it does, wiring, materials,
  heights) go in its `README.md` or `PINOUT.md`, because the folder is published on its own; the `armar-el-*` guides
  give the order and the test for each stage; `docs/HARDWARE.md`, the reasons behind the design. Only short, key
  facts are repeated.
- **Never upload `secrets.yaml` or compiled binaries:** the binaries carry the WiFi credentials and keys.
- **Style:** `.clang-format` for C++ and `.editorconfig` for everything else. Docs are in Spanish and English (`X.md` and `X.en.md`, with the same structure and the terms in `tools/glosario.tsv`; `python tools/docs_en.py check` reviews them); code comments are in Spanish.
- **ESPHome is pinned** in `requirements.txt`. Upgrading its version requires re-verifying the pitfalls in
  [ARQUITECTURA.md §9](docs/ARQUITECTURA.en.md).

## License

By contributing, you agree that your contribution is published under the [GPL-3.0](LICENSE), the same license as the project.
