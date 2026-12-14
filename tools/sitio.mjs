// Arma la portada de Canopilot con su muestra viva en .build/sitio/, lo que publica GitHub Pages:
//   index.html      la portada: sitio/inicio.html con la sala del hero (sitio/cuarto.mjs, dibujado con tools/anatomy) y
//                   sitio/objetivos.json (lo que pide cada objetivo de «¿Qué querés lograr?» y las placas de Grabar)
//   fuentes/, figuras/   las tipografías de la portada (sitio/fuentes, OFL) y los dibujos de los nodos (sitio/figuras)
//   master.html     la web del master (web/index.html) con el master falso adelante: sitio/simu/grabado.json, cuarto.js
//                   y master.js al principio del <head>, así la web le habla a él y no a la red
//   nodos/<n>.html  la guía de cada nodo (Nodos/<Nodo>/web.html), tal cual
//   aprender/, guias/, FAQ.html   las lecciones, las guías y las preguntas frecuentes: cada .md y su .en.md como página
//                   (x.html, x.en.html), con sitio/pagina.html y tools/md_html.mjs. Los enlaces entre ellas van a .html;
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
import { mdAHtml, anclas } from './md_html.mjs';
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
for (const m of ['<!--CUARTO-->', '/*CUARTO_CSS*/', '/*CUARTO_JS*/']) if (inicio.split(m).length !== 2) falla(`${m} tiene que estar una vez en sitio/inicio.html`);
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
const datos = JSON.stringify({ objetivos: O, manifests: [...manifests.keys()] }).replace(/</g, '\\u003c');
// los rangos de «Cuánto sale» salen de objetivos.json y quedan escritos en la página, para que se lean también sin JS
const usd = (r) => (cinco(r).some(Boolean) ? '~' : '') + 'US$ ' + cinco(r).join('–');
const costo = (k) => O.costos.nodos[k] ?? O.costos.piezas?.[k] ?? O.costos[k] ?? falla(`sitio/inicio.html: data-costo="${k}" no está en los costos de objetivos.json`);
const portada = inicio.replace('/*DATOS*/null', () => datos)
  .replace('<!--CUARTO-->', () => cuarto.figura).replace('/*CUARTO_CSS*/', () => cuarto.css).replace('/*CUARTO_JS*/', () => cuarto.js)
  .replace(/\{\{sitio\}\}/g, () => escapar(SITIO)).replace(/\{\{version\}\}/g, () => escapar(version)).replace(/\{\{repo\}\}/g, () => REPO)
  .replace(/<span data-costo="([^"]+)"><\/span>/g, (m, k) => `<span data-costo="${k}">${usd(costo(k))}</span>`);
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

// Las lecciones, las guías y las preguntas frecuentes. Un enlace a otra de ellas, a un dibujo de img/, a la portada, a una
// guía de nodo (con su ancla) o a un diagrama de nodo queda en el sitio; el resto va al repo.
const PAGINAS = [...['aprender', 'guias'].flatMap((d) => readdirSync(join(root, d)).filter((f) => f.endsWith('.md'))
  .map((f) => `${d}/${f}`)), 'FAQ.md', 'FAQ.en.md'];
const IMAGENES = ['aprender/img', 'guias/img', 'recipes/master/diagramas'];
// Archivos del repo que en el sitio son otra página: la portada y la web del master, que en el sitio es el simulador.
const EN_EL_SITIO = { 'sitio/inicio.html': 'index.html', 'web/index.html': 'master.html' };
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
const plantilla = leer('sitio', 'pagina.html');
if (plantilla.split('/*SISTEMA*/').length !== 2) falla('/*SISTEMA*/ tiene que estar una vez en sitio/pagina.html');
const paginas = new Map(), copias = new Map();   // copias: los diagramas de nodo, de ruta en el sitio a archivo del repo
for (const p of PAGINAS) {
  const dir = posix.dirname(p), en = p.endsWith('.en.md');
  const enlace = (destino) => {
    if (/^[a-z][a-z0-9+.-]*:/i.test(destino) || destino.startsWith('#')) return destino;
    const [ruta, ancla] = destino.split('#'), a = ancla === undefined ? '' : '#' + ancla;
    const r = posix.normalize(posix.join(dir, ruta));
    if (r.startsWith('..') || !existsSync(join(root, r))) falla(`${p}: el enlace ${destino} no lleva a nada del repo`);
    const nodo = r.match(NODO_PAG), dia = r.match(NODO_DIA);
    if (nodo && IDS_NODO.has(nodo[1])) return posix.relative(dir, `nodos/${nodo[1].toLowerCase()}.html`) + anclaNodo(nodo[1], nodo[2], ancla, p);
    if (dia) {
      const enSitio = `nodos/${dia[1].toLowerCase()}/diagramas/${dia[2]}`;
      copias.set(enSitio, join(root, r));
      return posix.relative(dir, enSitio);
    }
    const aca = PAGINAS.includes(r) ? r.replace(/\.md$/, '.html') : EN_EL_SITIO[r] ?? (IMAGENES.includes(posix.dirname(r)) ? r : null);
    // Una imagen que el sitio no publica caería en la página de GitHub, no en la imagen: su carpeta va en IMAGENES.
    if (!aca && /\.(png|svg|jpe?g|gif|webp)$/i.test(r)) falla(`${p}: la imagen ${destino} no la publica el sitio (sumá su carpeta a IMAGENES)`);
    return aca ? posix.relative(dir, aca) + a : `${REPO}/${statSync(join(root, r)).isDirectory() ? 'tree' : 'blob'}/main/${r}${a}`;
  };
  const { html: crudo, titulo } = mdAHtml(leer(p), { enlace });
  const html = VER.reduce((h, v) => plegarVer(h, v), crudo);
  if (!titulo) falla(`${p}: le falta el título (# ...)`);
  const descripcion = primeraFrase(leer(p));
  const valores = { lang: en ? 'en' : 'es', titulo: escapar(titulo), raiz: dir === '.' ? '' : '../', en: en ? '.en' : '',
    canonical: escapar(absoluta(p.replace(/\.md$/, '.html'))), sitio: escapar(SITIO),
    descripcion: escapar(descripcion), locale: en ? 'en_US' : 'es_AR',
    secciones: en ? 'Sections' : 'Secciones', tema: en ? 'Switch theme' : 'Cambiar el tema', fuente: `${REPO}/blob/main/${p}`,
    // la línea de idioma de arriba (python tools/docs_en.py selector), más chica
    contenido: html.replace(/^<p>(?=<strong>Español<\/strong> · <a |<a [^>]*>Español<\/a> · <strong>English)/, '<p class="idiomas">') };
  const pagina = plantilla.replace('/*SISTEMA*/', () => css)
    .replace(/\{\{(\w+)\}\}/g, (m, k) => (k in valores ? valores[k] : falla(`sitio/pagina.html: no sé qué va en ${m}`)));
  const malos = PROHIBIDO.filter((x) => x.test(pagina));
  if (malos.length) falla(`${p} lleva un dato de una instalación: ${malos.join(' ')}`);
  paginas.set(p.replace(/\.md$/, '.html'), pagina);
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
for (const n of nodos) copyFileSync(join(root, 'Nodos', n, 'web.html'), join(salida, 'nodos', n.toLowerCase() + '.html'));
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
  `${paginas.size} páginas de aprender/, guias/ y FAQ, ${fw}; ` +
  [...textos, ['sitemap.xml', sitemap]].map(([n, t]) => `${n} ${Buffer.byteLength(t)} B`).join(', ') + ` -> ${salida}`);
