// no-undef y no-unused-vars sobre el JavaScript efectivo de la web: lo que tools/build_web.mjs
// concatena en el orden de ORDEN.txt, con los <script> inline. Los .js que quedan entre un
// <script> y su </script> son un solo programa (las pantallas se ven entre sí). Cada <script>
// clásico aparte comparte los nombres de primer nivel con los otros: una referencia desde otro
// script cuenta como uso. Los globals externos salen de eslint.config.mjs y tienen que existir
// en el navegador (globals.browser).
// Uso: node tools/nombres_js.mjs              revisa web/src y exige que cada global se use
//      node tools/nombres_js.mjs <directorio> revisa ese ORDEN.txt (un fixture no exige uso)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { dirname, isAbsolute, join, relative, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Linter } from 'eslint';
import globals from 'globals';
import { configProgramaWeb, NOMBRES_EXTERNOS_WEB } from '../eslint.config.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const linter = new Linter({ configType: 'flat' });

function barras(ruta) {
  return ruta.split(sep).join('/');
}

function mostrar(dir, file) {
  const rel = relative(root, join(dir, file));
  if (!rel || rel.startsWith('..') || isAbsolute(rel)) return barras(file);
  return barras(rel);
}

function locate(pieces, index) {
  let lo = 0;
  let hi = pieces.length - 1;
  while (lo < hi) {
    const mid = Math.ceil((lo + hi) / 2);
    if (pieces[mid].offset <= index) lo = mid;
    else hi = mid - 1;
  }
  const p = pieces[lo];
  const rel = Math.max(0, Math.min(index - p.offset, p.content.length));
  const antes = p.content.slice(0, rel);
  let linea = 1;
  let columna = 1;
  for (const ch of antes) {
    if (ch === '\n') { linea += 1; columna = 1; }
    else columna += 1;
  }
  return { archivo: p.file, linea, columna };
}

// Scripts clásicos, en orden. Un <script> puede abrirse en un archivo y cerrarse en otro:
// el cuerpo es el texto concatenado que queda en el medio (los .js de las pantallas).
function scriptsDe(text) {
  const scripts = [];
  const lower = text.toLowerCase();
  let i = 0;
  while (i < text.length) {
    const open = lower.indexOf('<script', i);
    if (open < 0) break;
    const next = text[open + 7];
    if (next && !/[\s>/]/.test(next)) { i = open + 7; continue; }
    const tagEnd = text.indexOf('>', open);
    if (tagEnd < 0) break;
    const attrs = text.slice(open + 7, tagEnd);
    const typeMatch = /\btype\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'>]+))/i.exec(attrs);
    const type = (typeMatch ? (typeMatch[1] ?? typeMatch[2] ?? typeMatch[3] ?? '') : '').trim();
    const clasico = type === '' || /^(?:text|application)\/(?:javascript|ecmascript)$/i.test(type);
    const externo = /\bsrc\s*=/i.test(attrs);
    const close = lower.indexOf('</script', tagEnd + 1);
    if (close < 0) break;
    const closeEnd = text.indexOf('>', close);
    if (clasico && !externo) scripts.push({ start: tagEnd + 1, end: close });
    i = (closeEnd < 0 ? close : closeEnd) + 1;
  }
  return scripts;
}

function nombreDe(message) {
  return /^'([^']*)' is not defined\.$/.exec(message)?.[1]
    ?? /^'([^']*)' is (?:defined|assigned a value) but never used\./.exec(message)?.[1]
    ?? '';
}

// Nombres que el script lee y no declara: pueden ser de otro script del programa.
function nombresLibres(code, sourceType = 'script') {
  const messages = linter.verify(code, [{
    languageOptions: { ecmaVersion: 2022, sourceType },
    rules: { 'no-undef': 'error' },
  }], { filename: 'programa.js' });
  if (messages.some((m) => m.fatal)) return new Set();
  const nombres = new Set();
  for (const m of messages) {
    if (m.ruleId !== 'no-undef') continue;
    const nombre = nombreDe(m.message);
    if (nombre) nombres.add(nombre);
  }
  return nombres;
}

// Un parámetro que la función no lee. El binding de un catch es una declaración, no un parámetro.
function esParametro(node) {
  let actual = node;
  while (actual && actual.parent) {
    const padre = actual.parent;
    if (padre.type === 'CatchClause') return false;
    if (padre.type === 'FunctionDeclaration' || padre.type === 'FunctionExpression' || padre.type === 'ArrowFunctionExpression') {
      return padre.params.includes(actual);
    }
    actual = padre;
  }
  return false;
}

function bindingsDe(code) {
  const messages = linter.verify(code, [configProgramaWeb()], { filename: 'programa.js' });
  if (messages.some((m) => m.fatal)) return {};
  const scope = linter.getSourceCode()?.scopeManager?.scopes.find((s) => s.type === 'global');
  const nombres = {};
  for (const v of scope?.variables ?? []) {
    if (v.defs.some((d) => d.type !== 'ImplicitGlobal')) nombres[v.name] = 'writable';
  }
  return nombres;
}

function lugarEnConfig(nombre) {
  const lineas = readFileSync(join(root, 'eslint.config.mjs'), 'utf8').split('\n');
  for (let i = 0; i < lineas.length; i++) {
    const col = lineas[i].indexOf(`'${nombre}'`);
    if (col >= 0) return { linea: i + 1, columna: col + 2 };
  }
  return { linea: 1, columna: 1 };
}

function problema(archivo, linea, columna, nombre, texto) {
  return { archivo, linea, columna, nombre, texto };
}

export function revisarPrograma(dir, { exigirUsados = true } = {}) {
  const ordenPath = join(dir, 'ORDEN.txt');
  if (!existsSync(ordenPath)) {
    return [problema(mostrar(dir, 'ORDEN.txt'), 1, 1, '', 'falta ORDEN.txt')];
  }
  const orden = readFileSync(ordenPath, 'utf8').split(/\r?\n/).filter(Boolean);
  const enOrden = new Set(orden);
  const errores = [];
  for (const f of readdirSync(dir)) {
    if (f !== 'ORDEN.txt' && !/^LEEME(\.en)?\.md$/.test(f) && !enOrden.has(f)) {
      errores.push(problema(mostrar(dir, f), 1, 1, '', `archivo fuera de ORDEN.txt: ${f}`));
    }
  }

  const pieces = [];
  const modulos = [];
  let text = '';
  for (const file of orden) {
    const ruta = join(dir, file);
    if (!existsSync(ruta)) {
      errores.push(problema(mostrar(dir, file), 1, 1, '', `ORDEN.txt lista ${file} y no está`));
      continue;
    }
    if (file.endsWith('.mjs')) {
      modulos.push(readFileSync(ruta, 'utf8'));
      continue;
    }
    const content = readFileSync(ruta, 'utf8');
    pieces.push({ file, offset: text.length, content });
    text += content;
  }
  if (errores.length) return errores;

  const scripts = scriptsDe(text).map((s) => ({ ...s, body: text.slice(s.start, s.end) }));
  if (!scripts.length) {
    return [problema(mostrar(dir, 'ORDEN.txt'), 1, 1, '', 'el programa no tiene JavaScript')];
  }

  const bindings = scripts.map((s) => bindingsDe(s.body));
  const referencias = scripts.map((s) => nombresLibres(s.body));
  // Los .mjs salen del script clásico (build_web los pone en type=module). Igual leen
  // nombres de ese script y globals del navegador: cuentan como uso.
  const referenciasModulo = nombresLibres(
    modulos.join('\n') + '\niniciarCanopilot(crearReloj, crearPantallaCamara, crearGraficos);\n',
    'module');
  const otros = (i) => Object.assign({}, ...bindings.filter((_, j) => j !== i));

  const enBrowser = (nombre) => Object.hasOwn(globals.browser, nombre);
  for (const nombre of NOMBRES_EXTERNOS_WEB) {
    if (!enBrowser(nombre)) {
      const lugar = lugarEnConfig(nombre);
      errores.push(problema('eslint.config.mjs', lugar.linea, lugar.columna, nombre, `global externo no comprobado: ${nombre}`));
    }
  }

  const libres = exigirUsados ? new Set() : null;
  for (let i = 0; i < scripts.length; i++) {
    const pantallas = otros(i);
    // Lo que otro script lee de este no es una declaración muerta: el comentario exported se lo dice a la regla.
    const afuera = new Set();
    for (let j = 0; j < scripts.length; j++) {
      if (j === i) continue;
      for (const nombre of referencias[j]) if (Object.hasOwn(bindings[i], nombre)) afuera.add(nombre);
    }
    for (const nombre of referenciasModulo) if (Object.hasOwn(bindings[i], nombre)) afuera.add(nombre);
    const prefijo = afuera.size ? `/* exported ${[...afuera].sort().join(', ')} */\n` : '';
    const messages = linter.verify(prefijo + scripts[i].body, [configProgramaWeb(pantallas)], { filename: 'programa.js' });
    const codigo = linter.getSourceCode();
    for (const m of messages) {
      if (!m.fatal && m.ruleId !== 'no-undef' && m.ruleId !== 'no-unused-vars') continue;
      const indexPrefijo = codigo && !m.fatal ? codigo.getIndexFromLoc({ line: m.line, column: m.column - 1 }) : prefijo.length;
      const index = indexPrefijo - prefijo.length;
      if (index < 0) continue;
      const loc = locate(pieces, scripts[i].start + index);
      const nombre = m.fatal ? '' : nombreDe(m.message);
      const texto = m.fatal ? m.message
        : m.ruleId === 'no-unused-vars'
          ? (esParametro(codigo.getNodeByRangeIndex(indexPrefijo)) ? `parámetro sin uso: ${nombre}` : `declaración sin uso: ${nombre}`)
          : enBrowser(nombre) ? `global externo sin declarar: ${nombre}` : `nombre inexistente: ${nombre}`;
      errores.push(problema(mostrar(dir, loc.archivo), loc.linea, loc.columna, nombre, texto));
    }
    if (!libres) continue;
    const sinExternos = linter.verify(scripts[i].body, [{
      languageOptions: { ecmaVersion: 2022, sourceType: 'script', globals: pantallas },
      rules: { 'no-undef': 'error' },
    }], { filename: 'programa.js' });
    for (const m of sinExternos) {
      if (m.ruleId === 'no-undef') libres.add(nombreDe(m.message));
    }
  }
  if (libres) for (const nombre of referenciasModulo) libres.add(nombre);

  if (libres) {
    for (const nombre of NOMBRES_EXTERNOS_WEB) {
      if (enBrowser(nombre) && !libres.has(nombre)) {
        const lugar = lugarEnConfig(nombre);
        errores.push(problema('eslint.config.mjs', lugar.linea, lugar.columna, nombre, `global externo declarado y no usado: ${nombre}`));
      }
    }
  }

  errores.sort((a, b) => a.archivo.localeCompare(b.archivo) || a.linea - b.linea || a.columna - b.columna || a.nombre.localeCompare(b.nombre));
  return errores;
}

function mismoDir(a, b) {
  const x = resolve(a);
  const y = resolve(b);
  return process.platform === 'win32' ? x.toLowerCase() === y.toLowerCase() : x === y;
}

function main() {
  const dir = process.argv[2] ? resolve(process.argv[2]) : join(root, 'web', 'src');
  const errores = revisarPrograma(dir, { exigirUsados: mismoDir(dir, join(root, 'web', 'src')) });
  if (!errores.length) {
    console.log('nombres: ok');
    return 0;
  }
  for (const e of errores) console.error(`${e.archivo}:${e.linea}:${e.columna}: ${e.texto}`);
  return 1;
}

if (process.argv[1] && resolve(process.argv[1]) === resolve(fileURLToPath(import.meta.url))) {
  process.exit(main());
}
