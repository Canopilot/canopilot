// Arma la portada de Canopilot con su muestra viva en .build/sitio/, lo que publica GitHub Pages:
//   index.html      la portada: sitio/inicio.html con la sala del hero (sitio/cuarto.mjs, dibujado con tools/anatomy) y
//                   sitio/objetivos.json (lo que pide cada objetivo de «¿Qué querés lograr?» y las placas de Grabar)
//   fuentes/, figuras/   las tipografías de la portada (sitio/fuentes, OFL) y los dibujos de los nodos (sitio/figuras)
//   master.html     la web del master (web/index.html) con el master falso adelante: sitio/simu/grabado.json, cuarto.js
//                   y master.js al principio del <head>, así la web le habla a él y no a la red
//   nodos/<n>.html  la guía de cada nodo (Nodos/<Nodo>/web.html), tal cual
//   aprender/, guias/, docs/, FAQ.html   las lecciones, las guías, los docs de DOCS y las preguntas frecuentes: cada .md y
//                   su .en.md como página (x.html, x.en.html), con sitio/pagina.html y tools/md_html.mjs, y con dónde estás,
//                   la anterior y la siguiente y las relacionadas; lo que sale del sitio va marcado. Y indice.html, todo de un
//                   vistazo, con el orden de guias/README.md y aprender/README.md. Los enlaces entre ellas van a .html;
//                   a nodos/<n>.html (README, PINOUT y PRUEBAS de Nodos/<Nodo>, con el ancla de su guía) y a los diagramas
//                   de Nodos/<Nodo>/diagramas, copiados a nodos/<n>/diagramas; los que salen (docs/, recipes/...), al repo
//                   en GitHub (REPO)
//   firmware/      lo que graba el botón «Grabar» de cada nodo de sitio/objetivos.json con grabar.firmware: un manifest de
//                   ESP Web Tools por placa con binario (<nodo>-<placa>.json) y el binario de fábrica (python tools/fabrica.py,
//                   de .build/fabrica/); y, por binario, el programa solo (<binario>.ota.bin) con su manifiesto de
//                   actualización (<binario>.ota.json), el que lee el nodo para actualizarse a pedido
//   ewt/           ESP Web Tools 10.4.0 (third_party/esp-web-tools, con su LICENSE): el grabador va con el sitio, sin CDN
//   icono.svg, icono-180.png
//   canopilot.png  la imagen para compartir el enlace (og:image), la misma de docs/img
// Falla si algo lleva un dato de una instalación (como tools/webs.py), si la web del master cambió y el injerto no entra,
// si un .md enlaza a algo que no está en el repo, si un .md de Nodos/<Nodo>/ enlaza fuera de su carpeta o con una URL
// absoluta (del sitio o del repo) a una página o un ancla que no existe, si objetivos.json nombra una pieza, un nodo o una página que no existe o
// si falta un binario de fábrica; con --sin-firmware arma igual, sin firmware/ (para probar la portada sin compilar).
// Uso: node tools/sitio.mjs [carpeta] [--sin-firmware]   (con web/index.html y las webs de nodo al día)
import { copyFileSync, cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, posix, resolve } from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { mdAHtml, anclas, ancla } from './md_html.mjs';
import * as cuarto from '../sitio/cuarto.mjs';
import { verifyCandidate, verifyManifest, writeManifest, filesIn } from './candidato.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const salida = resolve(args.find((a) => !a.startsWith('--')) || join(root, '.build', 'sitio'));
const sinFirmware = args.includes('--sin-firmware');
const candidato = process.env.CANDIDATE_COMMIT;
if (candidato) verifyCandidate(root, candidato);
const leer = (...p) => readFileSync(join(root, ...p), 'utf8').replace(/\r\n/g, '\n');
const falla = (m) => { console.error('sitio: ' + m); process.exit(2); };
const PROHIBIDO = [/192\.168\./, /\bCOM\d\b/, /[A-Za-z]:\\\\?Users/, /\/c\/Users/, /127\.0\.0\.1/];
const REPO = 'https://github.com/canopilot/canopilot';
// La dirección vive en sitio/URL: tools/fabrica.py la compila en cada nodo de fábrica (de dónde se actualiza).
const SITIO = (process.env.SITIO_URL || leer('sitio', 'URL').trim()).replace(/\/*$/, '/');
const sitioURL = new URL(SITIO);
if (!/^https?:$/.test(sitioURL.protocol) || sitioURL.search || sitioURL.hash) falla('SITIO_URL tiene que ser una URL http(s), sin consulta ni ancla');
const absoluta = (ruta) => new URL(ruta, SITIO).href;
const escapar = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const plano = (s) => s.replace(/!?\[([^\]]*)\]\([^)]*\)/g, '$1').replace(/<[^>]*>/g, '').replace(/[*_`]/g, '').trim();

const css = leer('web', 'sistema.css').trimEnd() + '\n' + leer('artifacts', '_base', 'base.css').trimEnd();
const inicio = leer('sitio', 'inicio.html');
for (const m of ['<!--CUARTO-->', '/*CUARTO_CSS*/', '/*CUARTO_JS*/', '<!--RECORRIDOS-->', '<!--LECCIONES-->', '<!--GUIAS-->']) if (inicio.split(m).length !== 2) falla(`${m} tiene que estar una vez en sitio/inicio.html`);
// los dibujos del estante de nodos: cada figuras/x.svg que nombra la portada tiene que estar en sitio/figuras
const figuras = [...new Set([...inicio.matchAll(/src="figuras\/([^"]+)"/g)].map((m) => m[1]))];
for (const f of figuras) if (!existsSync(join(root, 'sitio', 'figuras', f))) falla(`sitio/inicio.html muestra figuras/${f}, que no está en sitio/figuras`);

// «¿Qué querés controlar?»: que cada pieza, nodo, página y placa que nombra objetivos.json exista.
const O = JSON.parse(leer('sitio', 'objetivos.json'));
const PLACAS = ['38', 'c3', 'cam', 's3', 's3w', 's3w6', 'pc', 'pi'];   // las que sabe mostrar Grabar (PLACAS en inicio.html)
const existe = (ruta) => existsSync(join(root, ruta.split('#')[0].replace(/\.html$/, '.md'))) || existsSync(join(root, ruta.split('#')[0]));
for (const [id, p] of Object.entries(O.piezas)) if (!O.anclas_en[p.comprar]) falla(`objetivos.json: la pieza ${id} va a un ancla sin par en inglés: ${p.comprar}`);
const piezas = (ids, donde) => { for (const id of ids ?? []) if (!O.piezas[id]) falla(`objetivos.json: ${donde} nombra la pieza ${id}, que no está`); };
piezas(O.comunes.necesario, 'comunes');
for (const [id, n] of Object.entries(O.nodos)) {
  piezas(n.necesario, id);
  if (!existe(n.guia)) falla(`objetivos.json: ${id} lleva a ${n.guia}, que no existe`);
  for (const pl of n.grabar.placas) if (!PLACAS.includes(pl)) falla(`objetivos.json: ${id} pide la placa ${pl}, que Grabar no conoce`);
  const g = n.grabar.guia;
  for (const r of typeof g === 'string' ? [g] : Object.values(g).flat()) if (!r.startsWith('nodos/') && !existe(r)) falla(`objetivos.json: ${id} graba con ${r}, que no existe`);
}
for (const o of O.objetivos) {
  if (!existe(o.recorrido)) falla(`objetivos.json: ${o.id} sigue ${o.recorrido}, que no existe`);
  for (const n of [...o.nodos, ...Object.keys(o.piezas)]) if (!O.nodos[n]) falla(`objetivos.json: ${o.id} nombra el nodo ${n}, que no está`);
  for (const [n, p] of Object.entries(o.piezas)) { piezas(p.necesario, o.id); piezas(p.opcional, o.id); }
  piezas(o.ya, o.id); piezas(o.seguridad, o.id);
}
// El estante de nodos de la portada: un <article class="nodo"> por nodo de objetivos.json, y uno más sólo si está en diseño
// (sin Grabar). «Listo» pide algo que grabar o instalar: un binario de fábrica, o el master.
const estante = [...inicio.matchAll(/<article class="nodo" data-nodo="([^"]+)">([\s\S]*?)<\/article>/g)].map(([, id, html]) =>
  ({ id, estado: html.match(/class="estado (\w+)"/)?.[1], graba: /data-grabar="/.test(html) }));
for (const id of Object.keys(O.nodos)) if (!estante.some((e) => e.id === id)) falla(`sitio/inicio.html: falta el nodo ${id} en el estante`);
for (const e of estante) {
  if (!['listo', 'pendiente', 'diseno'].includes(e.estado)) falla(`sitio/inicio.html: el nodo ${e.id} del estante no dice su estado`);
  if (!O.nodos[e.id] && e.estado !== 'diseno') falla(`sitio/inicio.html: el nodo ${e.id} del estante no está en objetivos.json`);
  if (e.estado === 'diseno' && e.graba) falla(`sitio/inicio.html: el nodo ${e.id} está en diseño y tiene Grabar`);
  if (e.estado === 'listo' && !(O.nodos[e.id]?.grabar.firmware || e.id === 'master')) falla(`sitio/inicio.html: el nodo ${e.id} dice listo sin binario`);
}
for (const [, id] of inicio.matchAll(/data-grabar="([^"$]+)"/g)) if (!O.nodos[id]) falla(`sitio/inicio.html: Grabar ${id}, que no está en objetivos.json`);

// Grabar: las placas de 38 y de 30 pines llevan el mismo binario (<nodo>.bin, receta <nodo>-fabrica.yaml), y Grabar las
// muestra como una sola («38»); la C3 y las Waveshare de Potencia, el suyo. Las demás placas no tienen binario: Grabar
// lleva a la guía.
// Se graba entero en 0x0: firmware.factory.bin trae bootloader, particiones y programa.
const PLACA = { '38': ['', 'ESP32'], c3: ['-c3', 'ESP32-C3'], s3w: ['-s3', 'ESP32-S3'], s3w6: ['-s3-6ch', 'ESP32-S3'] };
const version = leer('VERSION').trim();
const binarios = new Map(), manifests = new Map(), actualizaciones = new Map();
for (const [id, n] of Object.entries(O.nodos)) {
  if (!n.grabar.firmware) continue;
  for (const placa of n.grabar.placas.filter((pl) => PLACA[pl])) {
    const [sufijo, chipFamily] = PLACA[placa], bin = `${n.grabar.firmware}${sufijo}.bin`;
    binarios.set(bin, join(root, '.build', 'fabrica', bin));
    manifests.set(`${n.grabar.firmware}-${placa}.json`, { name: `Canopilot ${n.es}`, version, new_install_prompt_erase: true,
      builds: [{ chipFamily, parts: [{ path: bin, offset: 0 }] }] });
    // Lo que lee el nodo de fábrica para actualizarse (tools/fabrica.py le compila esta dirección): el programa solo,
    // firmado, con su md5. version es la de VERSION, que tools/sincronizar_nodos.py copia en cada receta.
    const ota = `${n.grabar.firmware}${sufijo}.ota.bin`;
    binarios.set(ota, join(root, '.build', 'fabrica', ota));
    actualizaciones.set(`${n.grabar.firmware}${sufijo}.ota.json`, { name: `Canopilot ${n.es}`, chipFamily, ota });
  }
}
if (candidato && !sinFirmware) {
  const inventario = verifyManifest(root, join(root, '.build/fabrica'), candidato);
  for (const bin of binarios.keys()) if (!inventario.artifacts.some(a => a.path === bin)) falla('binario fuera del inventario del candidato: ' + bin);
}
if (!manifests.size) falla('ningún nodo de sitio/objetivos.json se graba desde el sitio');
if (inicio.split('/*DATOS*/null').length !== 2) falla('/*DATOS*/null tiene que estar una vez en sitio/inicio.html');
// «Un nodo de cada uno, con fuente y master»: la suma de los rangos de cada nodo, las dos fuentes y el master S3, así
// no se desfasa cuando cambia un nodo. El FAQ lo escribe a mano: tiene que decir lo mismo.
// Los precios se muestran aproximados: para arriba, a múltiplos de 5, con «~» (salvo el cero).
const cinco = (r) => [...new Set([].concat(r).map((n) => Math.ceil(n / 5) * 5))];
if (O.costos.conjunto) falla('sitio/objetivos.json: costos.conjunto se calcula, no se escribe');
O.costos.conjunto = [...Object.values(O.costos.nodos), O.costos.fuente5, O.costos.fuente12, O.costos.master]
  .reduce(([a, b], [x, y]) => [a + x, b + y], [0, 0]);
for (const faq of ['FAQ.md', 'FAQ.en.md'])
  if (!leer(faq).includes(`~US$ ${cinco(O.costos.conjunto).join('-')}.`)) falla(`${faq}: el conjunto no dice ~US$ ${cinco(O.costos.conjunto).join('-')}`);
// El índice sale de guias/README.md y aprender/README.md (y sus .en.md): qué hay y en qué orden. De ahí se arman los
// recorridos y la sección «Guías» de la portada, el índice general (indice.html) y, en cada página, dónde estás, la anterior
// y la siguiente.
// La documentación con página (sin .md; cada una con su .en.md). docs/ZIGBEE no: lleva 127.0.0.1 (la configuración de
// MQTT), que PROHIBIDO no deja publicar.
const DOCS = [...['SISTEMA', 'PUESTA-EN-MARCHA', 'HARDWARE', 'ATAJOS', 'PLANTILLAS-CICLO'].map((n) => `docs/${n}`), 'recipes/master/README'];
const secciones = (md) => md.split(/^## /m).slice(1).map((s) => ({ titulo: s.slice(0, s.indexOf('\n')).trim(), cuerpo: s }));
// Las filas de tabla con un enlace a un .md: el archivo (sin .en ni .md), su título, la celda que sigue y la última.
const filas = (md) => [...md.matchAll(/^\|.*\|$/gm)].flatMap(([fila]) => {
  const celdas = fila.slice(1, -1).split('|').map((c) => c.trim());
  const i = celdas.findIndex((c) => /^\[[^\]]+\]\([^)#\s]+\.md\)$/.test(c));
  if (i < 0) return [];
  const [, titulo, archivo] = celdas[i].match(/^\[([^\]]+)\]\(([^)#\s]+?)(?:\.en)?\.md\)$/);
  return [{ archivo, titulo: plano(titulo), para: plano(celdas[i + 1] ?? ''), ultima: plano(celdas.at(-1)) }];
});
function indiceGuias(en) {
  const nombre = `guias/README${en ? '.en' : ''}.md`, [lograr, temas] = secciones(leer(nombre));
  if (!temas || !filas(lograr.cuerpo).length || !/^### /m.test(temas.cuerpo)) falla(`${nombre}: sus dos primeras secciones tienen que ser los recorridos (una tabla) y las guías por tema (### con su tabla)`);
  // Los recorridos, en el orden en que los nombra lo que sigue a la tabla («Para la primera sala»); los que no nombra, al final.
  const tabla = filas(lograr.cuerpo);
  const orden = [...lograr.cuerpo.split(/^### /m).slice(1).join('\n').matchAll(/\]\(([^)#\s]+?)(?:\.en)?\.md[)#]/g)].map((m) => m[1]);
  return {
    recorridos: { titulo: lograr.titulo, guias: [...new Set([...orden, ...tabla.map((f) => f.archivo)])].map((a) => tabla.find((f) => f.archivo === a)).filter(Boolean) },
    temas: temas.cuerpo.split(/^### /m).slice(1).map((s) => ({ titulo: s.slice(0, s.indexOf('\n')).trim(), guias: filas(s) })),
  };
}
const IG = [indiceGuias(false), indiceGuias(true)];
const IL = [false, true].map((en) => filas(leer(`aprender/README${en ? '.en' : ''}.md`)).filter((f) => /^\d\d-/.test(f.archivo)));
const forma = (ig) => JSON.stringify([ig.recorridos, ...ig.temas].map((t) => t.guias.map((g) => g.archivo)));
if (forma(IG[0]) !== forma(IG[1])) falla('guias/README.md y README.en.md no tienen las mismas guías, en los mismos grupos y en el mismo orden');
if (IL[0].map((l) => l.archivo).join() !== IL[1].map((l) => l.archivo).join()) falla('aprender/README.md y README.en.md no tienen las mismas lecciones en el mismo orden');
const dos = (es, en) => `<span lang="es">${escapar(es)}</span><span lang="en">${escapar(en)}</span>`;
const oracion = (s) => s && s[0].toUpperCase() + s.slice(1).replace(/\.?$/, '.');
const itemPortada = (dir, g, e, n, frases = [g.para, e.para]) => `<li><a data-sitio="${dir}/${g.archivo}.html">${n ? `<span class="n">${n}</span>` : ''}` +
  `<span><b>${dos(g.titulo, e.titulo)}</b><small>${dos(...frases.map(oracion))}</small></span></a></li>`;
const itemGuia = (g, e, n) => itemPortada('guias', g, e, n);
// Los recorridos y las lecciones de la portada: los primeros a la vista y el resto en un desplegable («Ocho recorridos más»).
const VISIBLES = 5;
const NUMEROS = [['Dos', 'Two'], ['Tres', 'Three'], ['Cuatro', 'Four'], ['Cinco', 'Five'], ['Seis', 'Six'], ['Siete', 'Seven'], ['Ocho', 'Eight'],
  ['Nueve', 'Nine'], ['Diez', 'Ten'], ['Once', 'Eleven'], ['Doce', 'Twelve'], ['Trece', 'Thirteen'], ['Catorce', 'Fourteen'], ['Quince', 'Fifteen']];
function aLaVista(items, id, [uno, varios], [one, many]) {
  const resto = items.length - VISIBLES, n = NUMEROS[resto - 2];
  if (resto > 1 && !n) falla(`la portada no sabe decir «${resto} ${varios} más»: sumalo a NUMEROS`);
  const mas = resto === 1 ? dos(`${uno} más`, `One more ${one}`) : resto > 1 ? dos(`${n[0]} ${varios} más`, `${n[1]} more ${many}`) : '';
  return `<ol class="lista"${id ? ` id="${id}"` : ''}>\n${items.slice(0, VISIBLES).join('\n')}\n</ol>` + (resto > 0 ? `\n<details class="desplegable">` +
    `<summary>${mas}</summary>\n<ol class="lista">\n${items.slice(VISIBLES).join('\n')}\n</ol>\n</details>` : '');
}
const recorridosHtml = aLaVista(IG[0].recorridos.guias.map((g, i) => itemGuia(g, IG[1].recorridos.guias[i], i + 1)), 'recorridos',
  ['Un recorrido', 'recorridos'], ['walkthrough', 'walkthroughs']);
// La frase de cada lección es la columna «Te sirve para» de aprender/README.
const leccionesHtml = aLaVista(IL[0].map((l, i) => itemPortada('aprender', l, IL[1][i], l.archivo.slice(0, 2), [`Para ${l.ultima}`, `For ${IL[1][i].ultima}`])),
  '', ['Una lección', 'lecciones'], ['lesson', 'lessons']);
const guiasHtml = IG[0].temas.map((t, i) => `<div class="tema"><h3 class="sub">${dos(t.titulo, IG[1].temas[i].titulo)}</h3>\n<ul class="lista">\n` +
  t.guias.map((g, j) => itemGuia(g, IG[1].temas[i].guias[j])).join('\n') + '\n</ul></div>').join('\n');
const datos = JSON.stringify({ objetivos: O, manifests: [...manifests.keys()] }).replace(/</g, '\\u003c');
// los rangos de «Cuánto sale» salen de objetivos.json y quedan escritos en la página, para que se lean también sin JS
const usd = (r) => (cinco(r).some(Boolean) ? '~' : '') + 'US$ ' + cinco(r).join('–');
const costo = (k) => O.costos.nodos[k] ?? O.costos.piezas?.[k] ?? O.costos[k] ?? falla(`sitio/inicio.html: data-costo="${k}" no está en los costos de objetivos.json`);
const portada = inicio.replace('/*DATOS*/null', () => datos)
  .replace('<!--RECORRIDOS-->', () => recorridosHtml).replace('<!--LECCIONES-->', () => leccionesHtml).replace('<!--GUIAS-->', () => guiasHtml)
  .replace('<!--CUARTO-->', () => cuarto.figura).replace('/*CUARTO_CSS*/', () => cuarto.css).replace('/*CUARTO_JS*/', () => cuarto.js)
  .replace(/\{\{sitio\}\}/g, () => escapar(SITIO)).replace(/\{\{version\}\}/g, () => escapar(version)).replace(/\{\{repo\}\}/g, () => REPO)
  .replace(/<span data-costo="([^"]+)"><\/span>/g, (m, k) => `<span data-costo="${k}">${usd(costo(k))}</span>`);
// Cada guía de guias/ figura en los dos índices: el de GitHub (guias/README.md y su .en.md) y el de la portada (los
// recorridos de #aprender y los temas de #guias), en los dos idiomas.
{
  const guias = readdirSync(join(root, 'guias')).filter((f) => f.endsWith('.md') && !/^README(\.en)?\.md$/.test(f));
  const enlazadas = (md) => new Set([...md.matchAll(/\]\(([^)#\s]+\.md)(?:#[^)]*)?\)/g)].map((m) => m[1]));
  const seccion = (id) => portada.match(new RegExp(`<section[^>]*\\sid="${id}"[\\s\\S]*?</section>`))?.[0] ?? '';
  const enPortada = new Set([...['aprender', 'guias'].map(seccion).join('').matchAll(/<a\s[^>]*>/g)].flatMap(([a]) => {
    const es = a.match(/\sdata-sitio="guias\/([^"#]+)\.html/)?.[1];
    return es ? [es + '.md', (a.match(/\sdata-sitio-en="guias\/([^"#]+)\.html/)?.[1] ?? es + '.en') + '.md'] : [];
  }));
  for (const [indice, tiene, cuales] of [
    ['guias/README.md', enlazadas(leer('guias', 'README.md')), guias.filter((g) => !g.endsWith('.en.md'))],
    ['guias/README.en.md', enlazadas(leer('guias', 'README.en.md')), guias.filter((g) => g.endsWith('.en.md'))],
    ['la portada (#aprender y #guias)', enPortada, guias],
  ]) {
    const faltan = cuales.filter((g) => !tiene.has(g));
    if (faltan.length) falla(`${indice} no lista ${faltan.length} guías de guias/: ${faltan.join(' ')}`);
  }
}
const faltan = [...binarios.values()].filter((b) => !existsSync(b));
if (faltan.length && !sinFirmware) falla(`faltan binarios de fábrica (python tools/fabrica.py): ${faltan.join(' ')}`);

const grabado = JSON.stringify(JSON.parse(leer('sitio', 'simu', 'grabado.json'))).replace(/</g, '\\u003c');
const injerto = `<script>const GRABADO = ${grabado};</script>\n<script>\n${leer('sitio', 'simu', 'cuarto.js')}</script>\n` +
  `<script>\n${leer('sitio', 'simu', 'master.js')}</script>\n`;
let master = leer('web', 'index.html');
for (const [re, por] of [
  [/<link rel="manifest"[^>]*>\n/, ''],   // la muestra no se instala como app
  [/href="\/cp\/(icono[^"]*)"/g, 'href="$1"'],
  [/<head>\n/, (m) => m + injerto],
]) {
  if (!master.match(re)) falla(`la web del master cambió: no encuentro ${re}`);
  master = master.replace(re, por);
}

// La web del master ya trae sus ejemplos de IP: se mira lo que agrega la muestra.
for (const [nombre, html] of [['la portada', portada], ['el master falso', injerto]]) {
  const malos = PROHIBIDO.filter((p) => p.test(html));
  if (malos.length) falla(`${nombre} lleva un dato de una instalación: ${malos.join(' ')}`);
}

// Las lecciones, las guías, los docs de DOCS y las preguntas frecuentes. Un enlace a otra de ellas, a un dibujo de img/, a la portada, a una
// guía de nodo (con su ancla) o a un diagrama de nodo queda en el sitio; el resto va al repo.
const PAGINAS = [...['aprender', 'guias'].flatMap((d) => readdirSync(join(root, d)).filter((f) => f.endsWith('.md'))
  .map((f) => `${d}/${f}`)), ...DOCS.flatMap((d) => [`${d}.md`, `${d}.en.md`]), 'FAQ.md', 'FAQ.en.md'];
const IMAGENES = ['aprender/img', 'guias/img', 'docs/img', 'recipes/master/diagramas'];
// Archivos del repo que en el sitio son otra página: la portada (y el README de la raíz, que la resume) y la web del
// master, que en el sitio es el simulador.
const EN_EL_SITIO = { 'sitio/inicio.html': 'index.html', 'web/index.html': 'master.html', 'README.md': 'index.html', 'README.en.md': 'index.html' };
// Las guías de nodo: el README, el PINOUT y las PRUEBAS (en español o en inglés) van a nodos/<n>.html, y sus diagramas, a
// nodos/<n>/diagramas. El ancla va si el id existe en esa guía; si no, el primero de sus alias que exista (una sección, un
// id suelto o el grupo de conexiones cx-<id>), y si no, ninguna. Las PRUEBAS sin ancla van a la sección de banco.
const NODO_PAG = /^Nodos\/([^/]+)\/(README|PINOUT|PRUEBAS)(\.en)?\.md$/;
const NODO_DIA = /^Nodos\/([^/]+)\/diagramas\/([^/]+)$/;
const ANCLA_NODO = {
  'tubo-aspirado': 'tubo', 'aspirated-tube': 'tubo',
  'flotantes-del-tanque-de-solución': 'tanques', 'nutrient-solution-tank-float-switches': 'tanques',
  'qué-hace-cada-salida': 'salidas', 'what-each-output-does': 'salidas',
  'salidas-configurables': 'salidas', 'configurable-outputs': 'salidas',
  'qué-pasa-ante-fallas': 'fallas', 'what-happens-on-failures': 'fallas', 'what-happens-on-failure': 'fallas',
  'what-happens-on-faults': 'fallas',
  'cómo-se-comporta': 'funciona', 'how-it-behaves': 'funciona',
  'qué-hace': 'foto', 'what-it-does': 'foto',
  'qué-mide': 'sensores', 'what-it-measures': 'sensores',
  'qué-master-la-admite': 'master', 'which-master-supports-it': 'master',
  'i²c--todos-los-sensores-a-3v3': 'sensores', 'i²c--all-sensors-at-3v3': 'sensores',
  'alimentación': 'cx-pwr', 'power-supply': 'cx-pwr', 'consumo': 'cx-pwr', 'power-draw': 'cx-pwr',
  'dht--5-v-con-bss138': 'cx-dht', 'dht--5-v-with-bss138': 'cx-dht',
  'medición-del-riel-de-5-v': 'cx-riel', 'measuring-the-5-v-rail': 'cx-riel',
  'uart--sensores-de-co₂': 'cx-co2', 'uart--co₂-sensors': 'cx-co2',
  'módulo-de-8-relés-disparo-en-bajo': 'cx-m8', '8-relay-module-active-low': 'cx-m8',
  'módulo-de-relés-4-u-8-canales': 'cx-m4', 'relay-module-4-or-8-channels': 'cx-m4',
  'dim-por-pwm-2n2222': 'cx-dim', 'dimming-by-pwm-2n2222': 'cx-dim',
  'la-puerta-switch-de-microondas': 'cx-puerta', 'the-door-microwave-switch': 'cx-puerta',
  'otras-placas': 'placa', 'other-boards': ['otras-placas', 'placa'],
  'placas-waveshare': ['otras-placas', 'placa'], 'waveshare-boards': ['otras-placas', 'placa'],
  'protecciones-valores-de-fábrica': 'protecciones', 'protections-factory-defaults': 'protecciones',
  'calibrar-humedad-prueba-de-la-sal': 'calibrar-humedad', 'calibrating-humidity-the-salt-test': 'calibrar-humedad',
  'alta-en-canopilot': 'grabar', 'onboarding-in-canopilot': 'grabar',
  'primera-prueba-con-una-placa': 'banco', 'first-test-on-a-board': 'banco',
  'led-ir-con-transistor-fábrica': 'cx-ir', 'ir-led-with-transistor-factory': 'cx-ir',
  'sensor-opcional-de-salida-ds18b20': 'cx-ds', 'optional-outlet-sensor-ds18b20': 'cx-ds',
  'sensor-opcional-de-salida': 'cx-ds', 'optional-outlet-sensor': 'cx-ds',
  'esp32-c3-supermini': 'otras-placas', armado: 'cableado', assembly: 'cableado', protocol: 'protocolo',
  materials: 'materiales', board: 'placa', sensors: 'sensores', flashing: 'grabar', pending: 'pendiente',
};
const nodos = readdirSync(join(root, 'Nodos'), { withFileTypes: true })
  .filter((d) => d.isDirectory() && existsSync(join(root, 'Nodos', d.name, 'web.html'))).map((d) => d.name);
// Los ids de la web: los del HTML y los de los grupos de conexiones, que dibuja el motor (cx-<id>, de NODO.conex). Un grupo
// que no es de la placa elegida no se dibuja: el motor salta a su variante (cx-pwr-ws) o a la sección de cableado.
const idsWeb = (html) => new Set([
  ...[...html.matchAll(/\sid="([a-z0-9-]+)"/g)].map((m) => m[1]),
  ...[...(html.match(/\n  conex: \[\n([\s\S]*?)\n  \],/)?.[1] ?? '').matchAll(/^    \{id: '([a-z0-9-]+)'/gm)].map((m) => 'cx-' + m[1]),
]);
const IDS_NODO = new Map(nodos.map((n) => [n, idsWeb(leer('Nodos', n, 'web.html'))]));
// Los enlaces con ancla a una guía de nodo cuya ancla no llega a la web (ni su id ni un alias): el enlace cae al tope de la
// ficha. Cada uno se anota acá, con la página que lo trae, y la lista de abajo (ANCLA_SIN_ID) dice cuáles se conocen: un
// enlace nuevo que se degrada, o uno de la lista que ya no, hace fallar el armado. Se saca de la lista cuando la web del nodo
// (artifacts/<n>/fuente.html) suma el id.
const DEGRADADAS = new Map();
const anclaNodo = (carpeta, tipo, ancla, pagina) => {
  const ids = IDS_NODO.get(carpeta), buscada = ancla || (tipo === 'PRUEBAS' ? 'banco' : '');
  if (ids.has(buscada)) return '#' + buscada;
  const alias = [].concat(ANCLA_NODO[buscada] ?? []).find((a) => ids.has(a));
  if (alias) return '#' + alias;
  if (ancla) DEGRADADAS.set(`${carpeta}/${tipo}#${ancla}`, [...(DEGRADADAS.get(`${carpeta}/${tipo}#${ancla}`) ?? []), pagina]);
  return '';
};
const ANCLA_SIN_ID = new Set([]);
// Lo que va entre el «Tenés que ver» de las lecciones y su lista: un <details> cerrado, para comparar con la imagen.
const VER = [['Tenés que ver', 'Tenés que ver (tocá para comparar)'], ['You should see', 'You should see (tap to compare)']];
const plegarVer = (h, [etiqueta, resumen]) => h.replace(
  new RegExp(`(<p><strong>${etiqueta}(?::</strong>|</strong>[^<]*)</p>)\\n(<(ul|ol)>[\\s\\S]*?</\\3>)`, 'g'),
  // el párrafo sólo con la etiqueta ya lo dice el summary; si trae algo más (la 12), queda
  (m, parrafo, lista) => `<details class="ver"><summary>${resumen}</summary>\n${parrafo === `<p><strong>${etiqueta}:</strong></p>` ? '' : parrafo + '\n'}${lista}\n</details>`);
// Las etapas de una guía de armado («Etapa 3 · …», «Stage 3 · …»): al final de cada una, una línea chica con la anterior y
// la siguiente de su tanda (las etapas seguidas del mismo nivel; un título de ese nivel o de más arriba que no es etapa la corta).
function etapas(html) {
  const titulos = [...html.matchAll(/<h([1-6]) id="([^"]+)">([\s\S]*?)<\/h\1>/g)]
    .map((m) => ({ nivel: +m[1], id: m[2], texto: m[3].replace(/<[^>]+>/g, ''), donde: m.index }));
  const tandas = [];
  let tanda = null;
  for (const t of titulos) {
    const etapa = /^(?:Etapa|Stage) \S+ · /.test(t.texto);
    if (tanda && t.nivel <= tanda.nivel) {
      tanda.fin.push(t.donde);
      if (etapa && t.nivel === tanda.nivel) { tanda.etapas.push(t); continue; }
      tandas.push(tanda);
      tanda = null;
    }
    if (etapa && !tanda) tanda = { nivel: t.nivel, etapas: [t], fin: [] };
  }
  if (tanda) { tanda.fin.push(html.length); tandas.push(tanda); }
  const lineas = [], nombre = (t) => t.texto.split(' · ')[0];
  for (const { etapas: es, fin } of tandas.filter((x) => x.etapas.length > 1)) {
    es.forEach((e, i) => {
      const ant = es[i - 1], sig = es[i + 1];
      lineas.push([fin[i], `<p class="etapas">${ant ? `<a href="#${ant.id}">← ${nombre(ant)}</a>` : ''}${ant && sig ? '<span>·</span>' : ''}` +
        `${sig ? `<a href="#${sig.id}">${nombre(sig)} →</a>` : ''}</p>\n`]);
    });
  }
  return lineas.sort(([a], [b]) => b - a).reduce((h, [donde, linea]) => h.slice(0, donde) + linea + h.slice(donde), html);
}
// Lo que sale del sitio (GitHub y el resto de internet) se marca: la plantilla le pone ↗.
const salen = (html, en) => html.replace(/<a href="(https?:\/\/[^"]+)"/g, (m, u) =>
  `<a class="sale" href="${u}"${u.startsWith(REPO) ? ` title="${en ? 'On GitHub' : 'En GitHub'}"` : ''}`);
const copias = new Map();   // los diagramas de nodo, de ruta en el sitio a archivo del repo
// Dos pasadas: primero se convierte cada página y se anota a qué páginas del sitio lleva (para las relacionadas); después
// cada una va a la plantilla con dónde estás, la anterior y la siguiente, y las relacionadas.
const convertidas = new Map();   // página del sitio (x.html) -> { p, html, titulo, salidas: Map(página del sitio -> veces) }
for (const p of PAGINAS) {
  const dir = posix.dirname(p), salidas = new Map();
  const anotar = (destino) => { salidas.set(destino, (salidas.get(destino) ?? 0) + 1); return destino; };
  const enlace = (destino) => {
    // una URL del sitio escrita entera (la de los .md de Nodos/) queda en el sitio, relativa
    if ((destino + '/').startsWith(SITIO)) return posix.relative(dir, destino.slice(SITIO.length).split('#')[0] || 'index.html') + (destino.includes('#') ? '#' + destino.split('#')[1] : '');
    if (/^[a-z][a-z0-9+.-]*:/i.test(destino) || destino.startsWith('#')) return destino;
    const [ruta, ancla] = destino.split('#'), a = ancla === undefined ? '' : '#' + ancla;
    const r = posix.normalize(posix.join(dir, ruta));
    if (r.startsWith('..') || !existsSync(join(root, r))) falla(`${p}: el enlace ${destino} no lleva a nada del repo`);
    const nodo = r.match(NODO_PAG), dia = r.match(NODO_DIA);
    if (nodo && IDS_NODO.has(nodo[1])) return posix.relative(dir, anotar(`nodos/${nodo[1].toLowerCase()}.html`)) + anclaNodo(nodo[1], nodo[2], ancla, p);
    if (dia) {
      const enSitio = `nodos/${dia[1].toLowerCase()}/diagramas/${dia[2]}`;
      copias.set(enSitio, join(root, r));
      return posix.relative(dir, enSitio);
    }
    // el README de la raíz va a la portada sólo entero: sus secciones no están en ella tal cual y siguen en GitHub (un .md
    // que quiere una sección de la portada la nombra con la URL del sitio, https://canopilot.com/#nodos)
    const otra = /^README(\.en)?\.md$/.test(r) && a ? null : EN_EL_SITIO[r];
    const aca = PAGINAS.includes(r) ? anotar(r.replace(/\.md$/, '.html')) : otra ?? (IMAGENES.includes(posix.dirname(r)) ? r : null);
    // Una imagen que el sitio no publica caería en la página de GitHub, no en la imagen: su carpeta va en IMAGENES.
    if (!aca && /\.(png|svg|jpe?g|gif|webp)$/i.test(r)) falla(`${p}: la imagen ${destino} no la publica el sitio (sumá su carpeta a IMAGENES)`);
    return aca ? posix.relative(dir, aca) + a : `${REPO}/${statSync(join(root, r)).isDirectory() ? 'tree' : 'blob'}/main/${r}${a}`;
  };
  const { html: crudo, titulo } = mdAHtml(leer(p), { enlace });
  if (!titulo) falla(`${p}: le falta el título (# ...)`);
  const html = salen(etapas(VER.reduce((h, v) => plegarVer(h, v), crudo)), p.endsWith('.en.md'));
  convertidas.set(p.replace(/\.md$/, '.html'), { p, html, titulo: plano(titulo), salidas });
}
// Dónde está cada página: su sección (Guías, Lecciones, Documentación), su grupo (un tema de las guías, los recorridos, las
// lecciones) y, en el grupo, la anterior y la siguiente. Una guía que está en un tema y en los recorridos va con su tema.
const UBICACION = new Map();
for (const en of [false, true]) {
  const E = en ? '.en' : '', ig = IG[+en], t = (es, ing) => (en ? ing : es);
  const guias = [t('Guías', 'Guides'), `guias/README${E}.html`], lecciones = [t('Lecciones', 'Lessons'), `aprender/README${E}.html`];
  const grupos = [
    ...ig.temas.map((g) => ({ migas: [guias, [g.titulo, `guias/README${E}.html#${ancla(g.titulo)}`]], paginas: g.guias.map((x) => `guias/${x.archivo}${E}.html`) })),
    { migas: [guias, [t('Recorridos', 'Walkthroughs'), `guias/README${E}.html#${ancla(ig.recorridos.titulo)}`]], paginas: ig.recorridos.guias.map((x) => `guias/${x.archivo}${E}.html`) },
    { migas: [lecciones], paginas: IL[+en].map((l) => `aprender/${l.archivo}${E}.html`) },
  ];
  for (const g of grupos) {
    g.paginas = g.paginas.filter((x) => !UBICACION.has(x));
    g.paginas.forEach((x, i) => UBICACION.set(x, { migas: g.migas, grupo: g.paginas, anterior: g.paginas[i - 1], siguiente: g.paginas[i + 1] }));
  }
  for (const [x, html] of convertidas) {
    if (UBICACION.has(x) || x.endsWith('.en.html') !== en) continue;
    const seccion = /^guias\/(?!README)/.test(x) ? [guias] : /^aprender\/(?!README)/.test(x) ? [lecciones] :
      DOCS.includes(x.replace(/(\.en)?\.html$/, '')) ? [[t('Documentación', 'Documentation'), `indice${E}.html#docs`]] : [];
    UBICACION.set(x, { migas: seccion, grupo: [], anterior: null, siguiente: null });
  }
}
const nombreNodo = (x, en) => { const n = O.nodos[x.match(/^nodos\/(\w+)\.html$/)[1]]; return en ? (/node/i.test(n.en) ? n.en : `${n.en} node`) : `Nodo ${n.es}`; };
const tituloPagina = (x, en) => (x.startsWith('nodos/') ? nombreNodo(x, en) : convertidas.get(x).titulo);
// Relacionadas: hasta cuatro, las que más se cruzan con ésta (enlaces de ida y de vuelta; las de su grupo suman uno), sin
// los índices ni la anterior y la siguiente.
const ORDEN = [...UBICACION.keys()];
function relacionadas(x) {
  const u = UBICACION.get(x), puntos = new Map();
  const sumar = (y, n) => puntos.set(y, (puntos.get(y) ?? 0) + n);
  for (const [y, n] of convertidas.get(x).salidas) sumar(y, n);
  for (const [y, c] of convertidas) sumar(y, c.salidas.get(x) ?? 0);
  for (const y of u.grupo) sumar(y, 1);
  return [...puntos].filter(([y, n]) => n > 0 && y !== x && y !== u.anterior && y !== u.siguiente && !/^(aprender|guias)\/README|^FAQ/.test(y)
    && y.endsWith('.en.html') === x.endsWith('.en.html') && (convertidas.has(y) || y.startsWith('nodos/')))
    .sort(([a, n], [b, m]) => m - n || (ORDEN.indexOf(a) + 1 || 1e9) - (ORDEN.indexOf(b) + 1 || 1e9)).slice(0, 4).map(([y]) => y);
}
const plantilla = leer('sitio', 'pagina.html');
if (plantilla.split('/*SISTEMA*/').length !== 2) falla('/*SISTEMA*/ tiene que estar una vez en sitio/pagina.html');
// Una página a la plantilla. x: su ruta en el sitio; contenido: su HTML, con la línea de idioma arriba.
function armarPagina(x, { titulo, descripcion, contenido, fuente, ubicacion = { migas: [] }, relacion = [] }) {
  const en = x.endsWith('.en.html'), dir = posix.dirname(x), a = (y) => escapar(posix.relative(dir, y.split('#')[0]) + (y.includes('#') ? '#' + y.split('#')[1] : ''));
  const [, idiomas = '', resto = contenido] = contenido.match(/^(<p class="idiomas">[\s\S]*?<\/p>)\n?([\s\S]*)$/) ?? [];
  const migas = `<nav class="migas" aria-label="${en ? 'You are here' : 'Dónde estás'}"><a href="${a('index.html')}">${en ? 'Home' : 'Inicio'}</a>` +
    ubicacion.migas.map(([t, y]) => `<span>›</span><a href="${a(y)}">${escapar(t)}</a>`).join('') + `<span>›</span><span aria-current="page">${escapar(titulo)}</span></nav>`;
  const paso = (y, clase, rotulo) => (y ? `<a class="${clase}" href="${a(y)}"><small>${rotulo}</small>${escapar(tituloPagina(y, en))}</a>` : '');
  const seguir = (ubicacion.anterior || ubicacion.siguiente ? `<nav class="seguir" aria-label="${en ? 'Previous and next' : 'Anterior y siguiente'}">` +
    paso(ubicacion.anterior, 'ant', en ? '← Previous' : '← Anterior') + paso(ubicacion.siguiente, 'sig', en ? 'Next →' : 'Siguiente →') + '</nav>' : '') +
    (relacion.length ? `<aside class="relacionadas"><h2>${en ? 'Related' : 'Relacionadas'}</h2><ul>` +
      relacion.map((y) => `<li><a href="${a(y)}">${escapar(tituloPagina(y, en))}</a></li>`).join('') + '</ul></aside>' : '');
  const valores = { lang: en ? 'en' : 'es', titulo: escapar(titulo), raiz: dir === '.' ? '' : '../'.repeat(dir.split('/').length), en: en ? '.en' : '',
    canonical: escapar(absoluta(x)), sitio: escapar(SITIO), descripcion: escapar(descripcion), locale: en ? 'en_US' : 'es_AR',
    secciones: en ? 'Sections' : 'Secciones', tema: en ? 'Switch theme' : 'Cambiar el tema', fuente, migas, idiomas, contenido: resto, seguir,
    indice: en ? 'Index' : 'Índice', ancho: x.startsWith('indice') ? ' ancho' : '' };
  const pagina = plantilla.replace('/*SISTEMA*/', () => css)
    .replace(/\{\{(\w+)\}\}/g, (m, k) => (k in valores ? valores[k] : falla(`sitio/pagina.html: no sé qué va en ${m}`)));
  const malos = PROHIBIDO.filter((y) => y.test(pagina));
  if (malos.length) falla(`${x} lleva un dato de una instalación: ${malos.join(' ')}`);
  paginas.set(x, pagina);
}
const paginas = new Map();
for (const [x, c] of convertidas) {
  armarPagina(x, { titulo: c.titulo, descripcion: primeraFrase(leer(c.p)), fuente: `${REPO}/blob/main/${c.p}`, ubicacion: UBICACION.get(x),
    relacion: relacionadas(x),
    // la línea de idioma de arriba (python tools/docs_en.py selector), más chica
    contenido: c.html.replace(/^<p>(?=<strong>Español<\/strong> · <a |<a [^>]*>Español<\/a> · <strong>English)/, '<p class="idiomas">') });
}
// El índice general: todo lo del sitio, de un vistazo, con el orden de los README.
for (const en of [false, true]) {
  const E = en ? '.en' : '', x = `indice${E}.html`, t = (es, ing) => (en ? ing : es), ig = IG[+en];
  const item = (y, titulo, para) => `<li><a href="${escapar(y)}">${escapar(titulo)}</a>${para ? `<small>${escapar(oracion(para))}</small>` : ''}</li>`;
  const grupo = (id, titulo, cuerpo) => `<section id="${id}"><h2>${escapar(titulo)}</h2>\n${cuerpo}\n</section>`;
  const contenido = `<p class="idiomas">${en ? `<a href="indice.html">Español</a> · <strong>English</strong>` : `<strong>Español</strong> · <a href="indice.en.html">English</a>`}</p>\n` +
    `<h1>${t('Índice', 'Index')}</h1>\n<div class="mapa">\n` + [
    grupo('recorridos', t('Recorridos', 'Walkthroughs'), `<ol>${ig.recorridos.guias.map((g) => item(`guias/${g.archivo}${E}.html`, g.titulo, g.para)).join('')}</ol>`),
    grupo('guias', t('Guías por tema', 'Guides by topic'), ig.temas.map((g) => `<h3>${escapar(g.titulo)}</h3><ul>${g.guias.map((y) => item(`guias/${y.archivo}${E}.html`, y.titulo, y.para)).join('')}</ul>`).join('\n')),
    grupo('lecciones', t('Lecciones', 'Lessons'), `<ul>${IL[+en].map((l) => item(`aprender/${l.archivo}${E}.html`, `${l.archivo.slice(0, 2)} · ${l.titulo}`, l.para)).join('')}` +
      item(`aprender/glosario${E}.html`, convertidas.get(`aprender/glosario${E}.html`).titulo) + '</ul>'),
    grupo('nodos', t('Nodos', 'Nodes'), `<ul>${nodos.slice().sort((a, b) => Object.keys(O.nodos).indexOf(a.toLowerCase()) - Object.keys(O.nodos).indexOf(b.toLowerCase())).map((n) => item(`nodos/${n.toLowerCase()}.html`, nombreNodo(`nodos/${n.toLowerCase()}.html`, en))).join('')}</ul>`),
    grupo('docs', t('Documentación', 'Documentation'), `<ul>${DOCS.map((d) => item(`${d}${E}.html`, convertidas.get(`${d}${E}.html`).titulo)).join('')}</ul>`),
    grupo('mas', t('Más', 'More'), '<ul>' + item(`FAQ${E}.html`, convertidas.get(`FAQ${E}.html`).titulo) +
      item('master.html', t('El master, con una sala simulada', 'The master, with a simulated room')) + '</ul>'),
  ].join('\n') + '\n</div>';
  armarPagina(x, { titulo: t('Índice', 'Index'), contenido, fuente: `${REPO}/blob/main/guias/README${E}.md`,
    descripcion: t('Todo lo de Canopilot de un vistazo: recorridos, guías, lecciones, nodos y documentación.',
      'All of Canopilot at a glance: walkthroughs, guides, lessons, nodes and documentation.') });
}
{
  const nuevas = [...DEGRADADAS].filter(([k]) => !ANCLA_SIN_ID.has(k)).map(([k, ps]) => `${k} (${[...new Set(ps)].join(', ')})`);
  const viejas = [...ANCLA_SIN_ID].filter((k) => !DEGRADADAS.has(k));
  if (nuevas.length) falla(`enlaces con ancla que la guía de nodo no tiene (caen al tope de la ficha): sumá el id a la web del nodo o un alias a ANCLA_NODO:\n  ${nuevas.join('\n  ')}`);
  if (viejas.length) falla(`ya andan, sacalos de ANCLA_SIN_ID:\n  ${viejas.join('\n  ')}`);
}

// Un índice chico por idioma y dos paquetes de texto. Las fuentes se conservan como Markdown, con sus enlaces .md
// desde la raíz del repo para encontrarlas dentro del paquete. Las direcciones de ejemplo no identifican instalaciones.
const DOCUMENTOS = ['README.md', ...['SISTEMA', 'PUESTA-EN-MARCHA', 'HARDWARE', 'ATAJOS', 'ZIGBEE', 'API'].map((n) => `docs/${n}.md`), 'FAQ.md'];
const DESARROLLO = ['ARQUITECTURA', 'DESARROLLO', 'PRUEBA-LARGA'].map((n) => `docs/${n}.md`);
const idioma = (p, en) => en ? p.replace(/\.md$/, '.en.md') : p;
const repoURL = (p) => `${REPO}/blob/main/${p}`;
const humana = (p) => p === 'README.md' || p === 'README.en.md' ? SITIO :
  PAGINAS.includes(p) ? absoluta(p.replace(/\.md$/, '.html')) : repoURL(p);
function primeraFrase(md) {
  // Se omiten el selector de idioma, los títulos, las imágenes y las tablas; se toma el primer párrafo de prosa.
  const parrafo = md.split(/\n\s*\n/).map((s) => s.trim()).find((s) => s &&
    !/^(?:#|>|```|~~~|\||[-*+] |\d+[.)] |<|!\[)/.test(s) && !s.includes('Español') && !s.includes('**English**'));
  const texto = plano((parrafo || '').replace(/\s+/g, ' '));
  return texto.match(/^.*?[.!?](?=\s|$)/)?.[0] || texto;
}
const tituloDe = (p) => plano(leer(p).match(/^# (.+)$/m)?.[1] || falla(`${p}: le falta el título`));
function paquete(archivos, en) {
  return archivos.map((p) => {
    const md = leer(p).replace(/(!?\[[^\]]*\]\()([^\s)]+)(\))/g, (m, antes, destino, despues) => {
      if (/^[a-z][a-z0-9+.-]*:/i.test(destino) || destino.startsWith('#')) return m;
      const [ruta, ancla] = destino.split('#');
      if (!/\.md$/.test(ruta)) return m;
      const desdeRaiz = posix.normalize(posix.join(posix.dirname(p), ruta));
      if (desdeRaiz.startsWith('..') || !existsSync(join(root, desdeRaiz))) falla(`${p}: enlace .md sin fuente: ${destino}`);
      return antes + desdeRaiz + (ancla === undefined ? '' : '#' + ancla) + despues;
    }).replace(/127\.0\.0\.1/g, 'localhost').replace(/192\.168\.\d+\.\d+/g, en ? 'node.local' : 'nodo.local');
    return `# Archivo: ${p} · ${humana(p)}\n\n${md.trim()}\n`;
  }).join('\n');
}
const textos = new Map();
for (const en of [false, true]) {
  const sufijo = en ? '.en' : '', docs = DOCUMENTOS.map((p) => idioma(p, en));
  const lecciones = PAGINAS.filter((p) => /^(aprender|guias)\//.test(p) && p.endsWith('.en.md') === en).sort();
  const lista = (archivos) => archivos.map((p) => `- [${tituloDe(p)}](${humana(p)}): ${primeraFrase(leer(p))}`).join('\n');
  const indice = [
    `## ${en ? 'Documentation' : 'Documentación'}\n\n` + lista(docs),
    `## ${en ? 'Learn' : 'Aprender'}\n\n` + lista(lecciones.filter((p) => p.startsWith('aprender/'))),
    `## ${en ? 'Guides' : 'Guías'}\n\n` + lista(lecciones.filter((p) => p.startsWith('guias/'))),
    `## ${en ? 'Nodes' : 'Nodos'}\n\n` + nodos.map((n) => {
      const nombre = O.nodos[n.toLowerCase()];
      return `- [${nombre?.[en ? 'en' : 'es'] || n}](${absoluta(`nodos/${n.toLowerCase()}.html`)})`;
    }).join('\n'),
    `## ${en ? 'Optional' : 'Opcional'}\n\n` + lista(DESARROLLO.map((p) => idioma(p, en))),
  ].join('\n\n');
  const valores = { version, sitio: SITIO, repo: REPO, indice };
  textos.set(`llms${sufijo}.txt`, leer('sitio', `llms${sufijo}.md`).replace(/\{\{([^{}]+)\}\}/g, (m, k) =>
    k.startsWith('costo:') ? usd(costo(k.slice(6))) : valores[k] ?? falla(`llms${sufijo}.md: marcador desconocido ${m}`)));
  textos.set(`llms-full${sufijo}.txt`, paquete(docs, en));
  textos.set(`llms-aprender${sufijo}.txt`, paquete(lecciones, en));
}
const htmls = ['index.html', 'master.html', ...nodos.map((n) => `nodos/${n.toLowerCase()}.html`), ...paginas.keys()].sort();
const sitemap = '<?xml version="1.0" encoding="UTF-8"?>\n' +
  '<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9" xmlns:xhtml="http://www.w3.org/1999/xhtml">\n' +
  htmls.map((p) => {
    const es = p.replace(/\.en\.html$/, '.html'), en = es.replace(/\.html$/, '.en.html');
    const pares = htmls.includes(es) && htmls.includes(en) ? [['es', es], ['en', en]].map(([lang, ruta]) =>
      `    <xhtml:link rel="alternate" hreflang="${lang}" href="${escapar(absoluta(ruta))}"/>\n`).join('') : '';
    // La portada se anuncia con su canonical (la raíz), no como index.html.
    return `  <url>\n    <loc>${escapar(absoluta(p === 'index.html' ? '' : p))}</loc>\n${pares}  </url>`;
  }).join('\n') + '\n</urlset>\n';
textos.set('robots.txt', `# ${absoluta('llms.txt')}\nUser-agent: *\nAllow: /\nSitemap: ${absoluta('sitemap.xml')}\n`);

try { rmSync(salida, { recursive: true, force: true }); } catch (e) {
  // En Windows, casi siempre un proceso con el cwd adentro: un http.server que quedó vivo después de parar su bash.
  if (e.code === 'EPERM' || e.code === 'EBUSY') falla(`no se puede borrar ${salida}: algún proceso la tiene abierta. Buscalo con ` +
    `Get-CimInstance Win32_Process | ? CommandLine -match 'http.server' y servila desde la carpeta de arriba (--directory)`);
  throw e;
}
mkdirSync(join(salida, 'nodos'), { recursive: true });
writeFileSync(join(salida, 'index.html'), portada);
writeFileSync(join(salida, 'master.html'), master);
writeFileSync(join(salida, '.nojekyll'), '');
for (const f of ['icono.svg', 'icono-180.png']) copyFileSync(join(root, 'web', f), join(salida, f));
copyFileSync(join(root, 'docs', 'img', 'canopilot.png'), join(salida, 'canopilot.png'));
mkdirSync(join(salida, 'fuentes'), { recursive: true });
for (const f of readdirSync(join(root, 'sitio', 'fuentes'))) copyFileSync(join(root, 'sitio', 'fuentes', f), join(salida, 'fuentes', f));
mkdirSync(join(salida, 'figuras'), { recursive: true });
for (const f of figuras) copyFileSync(join(root, 'sitio', 'figuras', f), join(salida, 'figuras', f));
mkdirSync(join(salida, 'ewt'), { recursive: true });
for (const f of readdirSync(join(root, 'third_party', 'esp-web-tools'))) copyFileSync(join(root, 'third_party', 'esp-web-tools', f), join(salida, 'ewt', f));
// Las guías de nodo van tal cual, con una barra fina arriba para volver al sitio (la de Nodos/<Nodo>/ queda sin ella: esa
// carpeta se usa suelta).
for (const n of nodos) {
  const html = leer('Nodos', n, 'web.html'), x = `nodos/${n.toLowerCase()}.html`;
  if (html.split('<header class="heroe">').length !== 2) falla(`Nodos/${n}/web.html: no encuentro su <header class="heroe"> para ponerle la vuelta al sitio`);
  const barra = '<style>.cp-volver{display:flex;flex-wrap:wrap;gap:0 .45em;max-width:1200px;margin:0 auto;padding:8px 20px;font-size:13.5px;' +
    'color:var(--muted)}.cp-volver a{color:var(--muted);text-decoration:none}.cp-volver a:hover{color:var(--accent);text-decoration:underline}' +
    '.cp-volver>span{color:var(--line-strong)}.cp-volver b{color:var(--ink);font-weight:550}</style>\n' +
    '<nav class="cp-volver" aria-label="Canopilot"><a href="../index.html">Canopilot</a><span>›</span>' +
    '<a href="../indice.html#nodos" lang="es">Nodos</a><a href="../indice.en.html#nodos" lang="en">Nodes</a><span>›</span>' +
    `<b lang="es">${escapar(nombreNodo(x, false))}</b><b lang="en">${escapar(nombreNodo(x, true))}</b></nav>\n`;
  writeFileSync(join(salida, x), html.replace('<header class="heroe">', () => barra + '<header class="heroe">'));
}
for (const [ruta, origen] of copias) {
  mkdirSync(join(salida, posix.dirname(ruta)), { recursive: true });
  copyFileSync(origen, join(salida, ruta));
}
for (const [ruta, pagina] of paginas) {
  mkdirSync(join(salida, posix.dirname(ruta)), { recursive: true });
  writeFileSync(join(salida, ruta), pagina);
}
for (const d of IMAGENES) cpSync(join(root, d), join(salida, d), { recursive: true });
for (const [nombre, texto] of textos) writeFileSync(join(salida, nombre), texto);
writeFileSync(join(salida, 'sitemap.xml'), sitemap);
// El build es el guardián: también se revisan las URLs de texto corrido y de ejemplos, no sólo los enlaces del índice.
for (const [nombre, texto] of textos) {
  if (/\{\{[^}]*\}\}/.test(texto)) falla(`${nombre}: quedó un marcador sin llenar`);
  if (PROHIBIDO.some((p) => p.test(texto))) falla(`${nombre}: lleva un dato de una instalación`);
  for (const [url] of texto.matchAll(/https?:\/\/[^\s<>"'`\])}]+/g)) {
    const u = new URL(url);
    if (u.origin !== sitioURL.origin || !u.pathname.startsWith(sitioURL.pathname)) continue;
    const ruta = decodeURIComponent(u.pathname.slice(sitioURL.pathname.length)) || 'index.html';
    const archivo = join(salida, ruta.endsWith('/') ? ruta + 'index.html' : ruta);
    if (!existsSync(archivo) || !statSync(archivo).isFile()) falla(`${nombre}: la URL ${url} no existe en la salida`);
  }
}
// Cada Nodos/<Nodo>/ se baja y se usa sola, fuera del repo: sus .md no enlazan con rutas que salgan de la carpeta (../../guias),
// que ahí se rompen. Enlazan con URL absolutas: lo que el sitio publica, a su dirección (sitio/URL, la de los .md y no la de
// SITIO_URL); lo demás, al repo (REPO/blob/main/<ruta>). Acá se comprueba que cada una lleve a algo que existe, con su ancla:
// la página en la salida recién armada y el ancla entre sus ids; el archivo del repo y el ancla entre sus títulos.
{
  const base = new URL(leer('sitio', 'URL').trim().replace(/\/*$/, '/'));
  const idsDe = (html) => new Set([...idsWeb(html), ...[...html.matchAll(/\sid="([^"]+)"/g)].map((m) => m[1])]);
  const mal = [];
  for (const d of readdirSync(join(root, 'Nodos'), { withFileTypes: true }).filter((e) => e.isDirectory())) {
    for (const f of readdirSync(join(root, 'Nodos', d.name)).filter((x) => x.endsWith('.md'))) {
      const p = `Nodos/${d.name}/${f}`;
      const texto = leer(p).replace(/^ *(```|~~~)[\s\S]*?^ *\1/gm, '');
      for (const [, destino] of texto.matchAll(/!?\[[^\]]*\]\(([^)\s]+)\)/g)) {
        const falta = (porque) => mal.push(`${p}: ${destino}: ${porque}`);
        if (destino.startsWith('#')) continue;
        if (!/^[a-z][a-z0-9+.-]*:/i.test(destino)) {
          if (!posix.normalize(posix.join(`Nodos/${d.name}`, destino)).startsWith(`Nodos/${d.name}/`)) falta('sale de la carpeta del nodo: va con la URL absoluta');
          continue;
        }
        const url = new URL(destino), ancla = decodeURIComponent(url.hash.slice(1));
        if (url.origin === base.origin && url.pathname.startsWith(base.pathname)) {
          const ruta = decodeURIComponent(url.pathname.slice(base.pathname.length)) || 'index.html';
          const archivo = join(salida, ruta.endsWith('/') ? ruta + 'index.html' : ruta);
          if (!existsSync(archivo) || !statSync(archivo).isFile()) falta('el sitio no tiene esa página');
          else if (ancla && !(ruta.endsWith('.html') && idsDe(readFileSync(archivo, 'utf8')).has(ancla))) falta(`el sitio no tiene el ancla #${ancla} en ${ruta}`);
        } else if (destino.startsWith(REPO + '/')) {
          const m = destino.slice(REPO.length).match(/^\/(blob|tree)\/main\/([^#]+)(?:#.*)?$/);
          if (!m) continue;   // el resto del repo (issues, releases...) no tiene fuente que mirar
          const ruta = decodeURIComponent(m[2]);
          if (!existsSync(join(root, ruta)) || statSync(join(root, ruta)).isDirectory() !== (m[1] === 'tree')) falta(`el repo no tiene ${ruta}`);
          else if (PAGINAS.includes(ruta) || IMAGENES.includes(posix.dirname(ruta))) falta('lo publica el sitio: va con su dirección');
          else if (ancla && !(ruta.endsWith('.md') ? anclas(leer(ruta)).includes(ancla) : /^L\d+(-L\d+)?$/.test(ancla))) falta(`${ruta} no tiene el ancla #${ancla}`);
        }
      }
    }
  }
  if (mal.length) falla(`enlaces de Nodos/<Nodo>/ que no andan fuera del repo (la carpeta se usa suelta):\n  ${mal.join('\n  ')}`);
}
if (!sinFirmware) {
  mkdirSync(join(salida, 'firmware'));
  for (const [bin, origen] of binarios) copyFileSync(origen, join(salida, 'firmware', bin));
  for (const [nombre, m] of manifests) writeFileSync(join(salida, 'firmware', nombre), JSON.stringify(m, null, 2) + '\n');
  for (const [nombre, a] of actualizaciones) {
    const md5 = createHash('md5').update(readFileSync(join(salida, 'firmware', a.ota))).digest('hex');
    writeFileSync(join(salida, 'firmware', nombre), JSON.stringify({ name: a.name, version,
      builds: [{ chipFamily: a.chipFamily, ota: { path: a.ota, md5 } }] }, null, 2) + '\n');
  }
}
if (candidato && !sinFirmware) {
  copyFileSync(join(root, '.build/fabrica/candidate.json'), join(salida, 'firmware/candidate.json'));
  writeManifest(root, salida, filesIn(salida), 'pages', candidato);
}
const kb = (s) => Math.round(Buffer.byteLength(s) / 1024);
const fw = sinFirmware ? 'sin firmware' : `${binarios.size} binarios, ${manifests.size} manifests de fábrica y ${actualizaciones.size} de actualización`;
console.log(`sitio: index.html ${kb(portada)} KB, master.html ${kb(master)} KB, ${nodos.length} guías de nodo, ` +
  `${paginas.size} páginas de aprender/, guias/, docs/, la receta del master, FAQ e índice, ${fw}; ` +
  [...textos, ['sitemap.xml', sitemap]].map(([n, t]) => `${n} ${Buffer.byteLength(t)} B`).join(', ') + ` -> ${salida}`);
