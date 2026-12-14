// Markdown a HTML, chico y sin dependencias: lo que usan aprender/, guias/ y FAQ.md. Títulos con el ancla de GitHub (la
// misma que tools/docs_en.py), párrafos, listas anidadas, tablas, citas, bloques de código, negrita, cursiva, código,
// enlaces e imágenes. El HTML suelto del .md no pasa: se escapa. Cada enlace pasa por opciones.enlace(destino), que lo
// reescribe (sitio.mjs lo usa para llevar los .md a .html o al repo).
// Uso: import { mdAHtml, ancla, anclas } from './md_html.mjs'

const escapar = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** El texto plano de un título, como lo lee GitHub para armar el ancla. */
function textoPlano(md) {
  return md.replace(/`([^`]*)`/g, '$1').replace(/!?\[([^\]]*)\]\([^)]*\)/g, '$1').replace(/<[^>]+>/g, '')
    .replace(/\\([\\`*_{}[\]()#+\-.!|])/g, '$1').replace(/(\*\*|__)(.+?)\1/g, '$2').replace(/([*_])(.+?)\1/g, '$2');
}

/** Ancla de un título como la arma GitHub: minúsculas, fuera todo lo que no es letra, número, espacio, - o _. */
export function ancla(titulo) {
  return textoPlano(titulo).trim().toLowerCase().replace(/[^\p{L}\p{N} _-]/gu, '').replace(/ /g, '-');
}

const TITULO = /^(#{1,6})\s+(.*?)\s*#*\s*$/;
const FENCE = /^\s*(```|~~~)/;
const ITEM = /^( *)([-*+]|\d{1,9}[.)])( +|$)/;
const SEPARADOR = /^\s*\|?\s*:?-+:?\s*(\|\s*:?-+:?\s*)*\|?\s*$/;

/** Las anclas de los títulos de un .md, en orden, con -1, -2... para las repetidas (como GitHub); y los <a id> o <a name>
 *  a mano, fuera de bloques y de código en línea, que GitHub también resuelve (los de la lista de PUESTA-EN-MARCHA). */
export function anclas(md) {
  const vistas = new Map(), salida = [];
  let codigo = false;
  for (const linea of md.replace(/\r\n/g, '\n').split('\n')) {
    if (FENCE.test(linea)) { codigo = !codigo; continue; }
    if (codigo) continue;
    for (const [, id] of linea.replace(/`[^`]*`/g, '').matchAll(/<a\s[^>]*?\b(?:id|name)\s*=\s*["']([^"']+)["']/gi)) salida.push(id);
    const m = linea.match(TITULO);
    if (!m) continue;
    const s = ancla(m[2]), n = vistas.get(s) || 0;
    vistas.set(s, n + 1);
    salida.push(n ? `${s}-${n}` : s);
  }
  return salida;
}

// Una corrida de _ o * más larga (la raya para completar a mano de la checklist) queda tal cual, como en GitHub.
const enfasis = (t) => t
  .replace(/(?<![*_])(\*\*|__)(?![\s*_])([\s\S]+?)(?<![\s*_])\1(?![*_])/g, '<strong>$2</strong>')
  .replace(/(^|[^\p{L}\p{N}*])\*(?![\s*])([\s\S]+?)(?<![\s*])\*(?![\p{L}\p{N}*])/gu, '$1<em>$2</em>')
  .replace(/(^|[^\p{L}\p{N}_])_(?![\s_])([\s\S]+?)(?<![\s_])_(?![\p{L}\p{N}_])/gu, '$1<em>$2</em>');

/** Negrita, cursiva, código, enlaces e imágenes de un párrafo (los saltos de línea quedan: el navegador los junta). */
function enLinea(md, enlace) {
  const guardados = [];
  const guardar = (html) => `\u0000${guardados.push(html) - 1}\u0000`;
  let t = md
    .replace(/`([^`]+)`/g, (_, c) => guardar(`<code>${escapar(c.replace(/\n/g, ' ').replace(/^ (.*) $/, '$1'))}</code>`))
    .replace(/\\([\\`*_{}[\]()#+\-.!|])/g, (_, c) => guardar(escapar(c)));
  // las anclas a mano (<a id="paso-1-4"></a>, las de la lista de PUESTA-EN-MARCHA) quedan como anclas, como en GitHub
  t = t.replace(/<a\s+(?:id|name)\s*=\s*["']([^"']+)["']\s*><\/a>/gi, (_, id) => guardar(`<a id="${escapar(id)}"></a>`));
  const destino = (d) => escapar(enlace(d.replace(/&amp;/g, '&')));
  t = escapar(t)
    .replace(/!\[([^\]]*)\]\(([^)\s]+)\)/g, (_, alt, src) => guardar(`<img src="${destino(src)}" alt="${alt}" loading="lazy">`))
    .replace(/\[([^\]]+)\]\(([^)\s]+)\)/g, (_, texto, href) => guardar(`<a href="${destino(href)}">${enfasis(texto)}</a>`));
  t = enfasis(t);
  // Los guardados pueden tener otros adentro (un enlace con código en el texto): se restituyen hasta que no quede ninguno.
  while (t.includes('\u0000')) t = t.replace(/\u0000(\d+)\u0000/g, (_, i) => guardados[i]);
  return t;
}

function celdas(linea) {
  const s = linea.trim().replace(/^\|/, '').replace(/\|$/, '');
  const salida = [];
  let actual = '', codigo = false;
  for (let i = 0; i < s.length; i++) {
    const c = s[i];
    if (c === '\\' && s[i + 1] === '|') { actual += '|'; i++; continue; }
    if (c === '`') codigo = !codigo;
    if (c === '|' && !codigo) { salida.push(actual.trim()); actual = ''; continue; }
    actual += c;
  }
  salida.push(actual.trim());
  return salida;
}

const sangria = (l) => l.match(/^ */)[0].length;
// Lo que corta un párrafo: como en GitHub, una lista numerada lo corta sólo si empieza en 1 (un «2026. » suelto no).
const empiezaBloque = (l) => TITULO.test(l) || FENCE.test(l) || /^\s*>/.test(l) || /^\s*\|/.test(l) ||
  /^ {0,3}(-{3,}|\*{3,}|_{3,})\s*$/.test(l) || /^ *([-*+]|1[.)]) +\S/.test(l);

/** Bloques de una lista de líneas. apretado: los párrafos van sin <p> (los ítems de una lista sin líneas en blanco). */
function bloques(lineas, ctx, apretado = false) {
  const html = [];
  let i = 0;
  while (i < lineas.length) {
    const l = lineas[i];
    if (!l.trim()) { i++; continue; }
    let m;
    if ((m = l.match(FENCE))) {
      const marca = m[1], cuerpo = [];
      for (i++; i < lineas.length && !lineas[i].trim().startsWith(marca); i++) cuerpo.push(lineas[i]);
      i++;
      html.push(`<pre><code>${escapar(cuerpo.join('\n'))}</code></pre>`);
    } else if ((m = l.match(TITULO))) {
      const n = m[1].length, s = ancla(m[2]), k = ctx.vistas.get(s) || 0;
      ctx.vistas.set(s, k + 1);
      const id = k ? `${s}-${k}` : s;
      if (n === 1 && !ctx.titulo) ctx.titulo = textoPlano(m[2]).trim();
      html.push(`<h${n} id="${escapar(id)}">${enLinea(m[2], ctx.enlace)}</h${n}>`);
      i++;
    } else if (/^ {0,3}(-{3,}|\*{3,}|_{3,})\s*$/.test(l)) {
      html.push('<hr>');
      i++;
    } else if (/^\s*\|/.test(l) && i + 1 < lineas.length && SEPARADOR.test(lineas[i + 1]) && lineas[i + 1].includes('-')) {
      const cab = celdas(l), alin = celdas(lineas[i + 1]).map((c) =>
        c.startsWith(':') && c.endsWith(':') ? 'center' : c.endsWith(':') ? 'right' : '');
      const td = (tag, c, j) => `<${tag}${alin[j] ? ` style="text-align:${alin[j]}"` : ''}>${enLinea(c, ctx.enlace)}</${tag}>`;
      const filas = [];
      for (i += 2; i < lineas.length && /^\s*\|/.test(lineas[i]); i++) {
        const c = celdas(lineas[i]);
        filas.push(`<tr>${cab.map((_, j) => td('td', c[j] ?? '', j)).join('')}</tr>`);
      }
      html.push(`<div class="marco-tabla"><table class="tabla"><thead><tr>${cab.map((c, j) => td('th', c, j)).join('')}</tr></thead>` +
        `<tbody>${filas.join('\n')}</tbody></table></div>`);
    } else if (/^\s*>/.test(l)) {
      const cita = [];
      for (; i < lineas.length && lineas[i].trim() && (/^\s*>/.test(lineas[i]) || !empiezaBloque(lineas[i])); i++) {
        cita.push(lineas[i].replace(/^\s*> ?/, ''));
      }
      html.push(`<blockquote>${bloques(cita, ctx)}</blockquote>`);
    } else if ((m = l.match(ITEM))) {
      // Una lista: ítems del mismo tipo con la misma sangría. Cada ítem toma las líneas sangradas hasta su contenido (y
      // las de continuación sin sangrar de su párrafo); una línea en blanco la corta, salvo que siga algo sangrado.
      const base = m[1].length, ordenada = /\d/.test(m[2]), items = [];
      let suelta = false;
      while (i < lineas.length) {
        const mi = lineas[i].match(ITEM);
        if (!mi || mi[1].length !== base || /\d/.test(mi[2]) !== ordenada) break;
        const columna = base + mi[2].length + Math.min(mi[3].length || 1, 4);
        const item = [lineas[i].slice(columna)];
        let numero = parseInt(mi[2], 10);
        for (i++; i < lineas.length; i++) {
          const x = lineas[i];
          if (!x.trim()) {
            let j = i;
            while (j < lineas.length && !lineas[j].trim()) j++;
            if (j < lineas.length && sangria(lineas[j]) >= columna) { item.push(''); suelta = true; continue; }
            break;
          }
          if (sangria(x) >= columna) item.push(x.slice(columna));
          else if (!ITEM.test(x) && !empiezaBloque(x) && item.at(-1)?.trim()) item.push(x.trim());
          else break;
        }
        items.push({ item, numero });
        // Entre ítems, una línea en blanco hace la lista suelta (con <p>), como en GitHub.
        let j = i;
        while (j < lineas.length && !lineas[j].trim()) j++;
        const sigue = lineas[j]?.match(ITEM);
        if (j > i && sigue && sigue[1].length === base && /\d/.test(sigue[2]) === ordenada) suelta = true;
        if (!sigue || sigue[1].length !== base) break;
        i = j;
      }
      const inicio = ordenada && items[0].numero !== 1 ? ` start="${items[0].numero}"` : '';
      const tag = ordenada ? 'ol' : 'ul';
      html.push(`<${tag}${inicio}>${items.map(({ item }) => `<li>${bloques(item, ctx, !suelta)}</li>`).join('\n')}</${tag}>`);
    } else {
      const parrafo = [l.trim()];
      for (i++; i < lineas.length && lineas[i].trim() && !empiezaBloque(lineas[i]); i++) parrafo.push(lineas[i].trim());
      const texto = enLinea(parrafo.join('\n'), ctx.enlace);
      html.push(apretado ? texto : `<p>${texto}</p>`);
    }
  }
  return html.join('\n');
}

/**
 * Convierte un .md a HTML. opciones.enlace(destino) devuelve el destino de cada enlace o imagen (por defecto, el mismo).
 * Devuelve { html, titulo }: el primer título de nivel 1, en texto plano.
 */
export function mdAHtml(md, opciones = {}) {
  const ctx = { enlace: opciones.enlace || ((d) => d), vistas: new Map(), titulo: '' };
  const html = bloques(md.replace(/\r\n/g, '\n').replace(/\t/g, '    ').split('\n'), ctx);
  return { html, titulo: ctx.titulo };
}
