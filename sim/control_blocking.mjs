// Witness del master PC real. No fija una política de latencia de producción.
// Uso: node sim/control_blocking.mjs [--rows 1000000] [--delay-ms 1800] [--expect-responsive] [--scenario command|history] [--timeout] [--connection-error]
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { createHash } from 'node:crypto';
import { mkdir, mkdtemp, open, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { createWriteStream } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { setTimeout as sleep } from 'node:timers/promises';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const options = new Map();
let expectResponsive = false, timeoutReply = false, connectionError = false;
for (let i = 0; i < args.length; i++) {
  if (args[i] === '--expect-responsive') expectResponsive = true;
  else if (args[i] === '--timeout') timeoutReply = true;
  else if (args[i] === '--connection-error') connectionError = true;
  else {
    assert(['--rows', '--delay-ms', '--master', '--date', '--scenario'].includes(args[i]), 'opción desconocida: ' + args[i]);
    assert(args[i + 1] && !options.has(args[i]), 'falta valor u opción repetida: ' + args[i]);
    options.set(args[i], args[++i]);
  }
}
const integer = (name, fallback, min, max) => {
  const value = Number(options.get(name) ?? fallback);
  assert(Number.isSafeInteger(value) && value >= min && value <= max, name + ': entero entre ' + min + ' y ' + max);
  return value;
};
// Presupuesto técnico del witness (disco y watchdog); no son umbrales de la prueba larga.
const selectedScenario = options.get('--scenario');
assert(!selectedScenario || ['command', 'history'].includes(selectedScenario), '--scenario: command o history');
assert(!(timeoutReply && connectionError), 'elegir timeout o error de conexión');
assert(!(timeoutReply || connectionError) || selectedScenario === 'command', 'los errores requieren --scenario command');
const rows = integer('--rows', 1000000, 1000, 5000000);
const delayMs = integer('--delay-ms', 1800, 500, 2500); // menor que el read_timeout REAL de 3 s
const binary = resolve(root, options.get('--master') ?? '.build/sim/cp_master_host.exe');
await mkdir(join(root, '.build/control-blocking'), { recursive: true });
const dir = await mkdtemp(join(root, '.build/control-blocking/run-'));
console.log('Evidencia: ' + dir);
const fixtureDate = options.get('--date') ?? new Date(Date.now() - 86400000).toISOString().slice(0, 10);
assert(/^\d{4}-\d{2}-\d{2}$/.test(fixtureDate) &&
  new Date(fixtureDate).toISOString().slice(0, 10) === fixtureDate &&
  Date.parse(fixtureDate) + 86400000 <= Date.now(), '--date: día UTC completo y pasado');
const report = { binary, binary_sha256: createHash('sha256').update(await readFile(binary)).digest('hex'),
  node: process.version, platform: process.platform, arch: process.arch,
  rows, delay_ms: delayMs, speed: 1, expect_responsive: expectResponsive, timeout_reply: timeoutReply, connection_error: connectionError, scenarios: {} };

async function listen(server) {
  server.listen(0, '127.0.0.1');
  await once(server, 'listening');
  return server.address().port;
}
async function freePort() {
  const server = createServer();
  const port = await listen(server);
  await new Promise(r => server.close(r));
  return port;
}
async function until(fn, label, timeout = 10000, every = 25) {
  const deadline = performance.now() + timeout;
  while (performance.now() < deadline) {
    const result = await fn();
    if (result) return result;
    await sleep(every);
  }
  throw new Error('watchdog técnico: ' + label);
}
async function timing(file) {
  let csv;
  try { csv = await readFile(file, 'utf8'); }
  catch (e) { if (e.code === 'ENOENT') throw new Error('falta timing.csv: el master no tiene instrumentación --timing'); throw e; }
  const lines = csv.split(/\r?\n/);
  lines.pop(); // ignorar la última línea si se leyó mientras otro hilo la estaba escribiendo
  assert.equal(lines.shift(), 'event,start_us,acquired_us,end_us,interval_us,tick_ms');
  return lines.filter(Boolean).map(line => {
    const [event, ...values] = line.split(',');
    assert.equal(values.length, 5, 'registro de timing incompleto');
    const [start_us, acquired_us, end_us, interval_us, tick_ms] = values.map(Number);
    assert([start_us, acquired_us, end_us, interval_us, tick_ms].every(Number.isFinite));
    assert(start_us <= acquired_us && acquired_us <= end_us);
    return { event, start_us, acquired_us, end_us, interval_us, tick_ms,
      wait_us: acquired_us - start_us, hold_us: end_us - acquired_us };
  });
}
async function fixture() {
  const data = join(dir, 'data');
  await mkdir(data);
  // Día UTC completo. El rango from/to permite repetir el fixture exacto aun meses después.
  const date = fixtureDate;
  const file = join(data, date + '.csv');
  const out = await open(file, 'wx');
  const hash = createHash('sha256');
  let bytes = 0;
  const append = async text => { hash.update(text); bytes += Buffer.byteLength(text); await out.writeFile(text); };
  try {
    await append('ts,room,kind,id,value,cause,min,max,n\n');
    // 32 sensores sintéticos; el query tiene que leer TODO el archivo aunque pida sólo el primero.
    for (let offset = 0; offset < rows; offset += 4096) {
      let chunk = '';
      for (let i = offset; i < Math.min(rows, offset + 4096); i++) {
        const sec = Math.floor(i * 86400 / rows);
        const ts = new Date(Date.parse(date + 'T00:00:00Z') + sec * 1000).toISOString().slice(0, 19) + 'Z';
        chunk += ts + ',cuarto,sensor,fixture-' + (i % 32) + '/temp,24.5,,,,\n';
      }
      await append(chunk);
    }
  } finally { await out.close(); }
  report.fixture = { file, date, rows, bytes, sha256: hash.digest('hex'), keys: 32, selected_rows: Math.ceil(rows / 32),
    query: 'history?from=' + Date.parse(date) / 1000 + '&to=' + (Date.parse(date) / 1000 + 86400) + '&keys=fixture-0/temp&stats=1' };
  await writeFile(join(dir, 'fixture.json'), JSON.stringify(report.fixture, null, 2) + '\n');
  return data;
}

async function scenario(name, data) {
  const work = join(dir, name);
  await mkdir(work);
  await writeFile(join(work, 'settings.json'), '{}\n');
  const timingPath = join(work, 'timing.csv');
  const requests = [];
  let on = false, arm = false, delayed = false, pausedAt;
  let releaseReply;
  const replyGate = new Promise(resolveReply => { releaseReply = resolveReply; });
  const device = createServer(async (req, res) => {
    const url = new URL(req.url, 'http://127.0.0.1');
    const record = { method: req.method, path: req.url, start_ms: performance.now() };
    requests.push(record);
    res.on('close', () => { record.closed_before_reply = !res.writableEnded; });
    let body;
    if (url.pathname === '/rpc/Switch.Set') {
      const was = on;
      on = url.searchParams.get('on') === 'true';
      record.command = true;
      record.on = on;
      if (name === 'command' && arm && on && !delayed) {
        delayed = true;
        record.delayed = true;
        // El equipo recibe/aplica la orden ahora y demora ÚNICAMENTE su respuesta HTTP.
        await Promise.all([sleep(delayMs), replyGate]);
      }
      body = { was_on: was };
    } else if (url.pathname === '/rpc/Shelly.GetStatus') {
      body = { sys: { uptime: 1000 }, 'switch:0': { id: 0, output: on, apower: 0, voltage: 225, current: 0, aenergy: { total: 0 } } };
    } else { res.statusCode = 404; body = { error: 'ruta no prevista' }; }
    record.end_ms = performance.now();
    record.duration_ms = record.end_ms - record.start_ms;
    res.setHeader('Content-Type', 'application/json');
    res.end(JSON.stringify(body));
  });
  const devicePort = await listen(device);
  const port = await freePort();
  const cli = ['--bind', '127.0.0.1', '--port', String(port), '--speed', '1', '--state', work,
    '--timing', timingPath, ...(data ? ['--data', data] : [])];
  await writeFile(join(work, 'command.json'), JSON.stringify({ binary, args: cli }, null, 2) + '\n');
  const stdout = createWriteStream(join(work, 'master.log'));
  const child = spawn(binary, cli, { cwd: root, windowsHide: true, stdio: ['ignore', 'pipe', 'pipe'] });
  child.stdout.pipe(stdout, { end: false });
  child.stderr.pipe(stdout, { end: false });
  let spawnError;
  child.on('error', e => { spawnError = e; });
  const exited = new Promise(resolveExit => child.once('close', resolveExit));
  let authorization = "";
  const api = async (path, body) => {
    const response = await fetch('http://127.0.0.1:' + port + '/cp/api/' + path, {
      ...(body ? { method: 'POST', body: JSON.stringify(body) } : {}),
      headers: { ...(body ? { 'Content-Type': 'application/json' } : {}), ...(authorization ? { Authorization: authorization } : {}) },
      signal: AbortSignal.timeout(30000),
    });
    const json = await response.json();
    assert.equal(response.status, 200, path + ': ' + JSON.stringify(json));
    return json;
  };
  try {
    await until(async () => {
      if (spawnError) throw spawnError;
      assert.equal(child.exitCode, null, 'el master terminó antes de responder');
      try { await api('state'); return true; } catch (e) { if (e.name === 'AssertionError') throw e; return false; }
    }, 'arranque del master');
    // /state pasa por la API instrumentada y confirma que el estado inicial del fixture se cargó.
    assert((await timing(timingPath)).some(e => e.event === 'api'), 'la respuesta no pasó por nuestro master instrumentado');
    assert.equal(child.exitCode, null, 'nuestro master no conservó el puerto');
    {
      await api('devices/add', { driver: 'shelly', host: '127.0.0.1', port: devicePort, id: 'fixture' });
      await api('devices/confirm', { id: 'fixture', kind: 'potencia', links: [{ entity: 'switch:0', key: 'fixture/aux', role: 'extractor' }] });
      await until(() => requests.some(r => !r.command && r.end_ms), 'primer sondeo real');
    }
    const baselineStart = Math.max(0, ...(await timing(timingPath)).map(e => e.end_us));
    await sleep(3300); // tres intervalos reales; excluir el trabajo de arranque de la comparación
    const baseline = (await timing(timingPath)).filter(e => e.start_us > baselineStart);
    const baselineEnd = Math.max(...baseline.map(e => e.end_us));
    const baselineTicks = baseline.filter(e => e.event === 'tick' && e.interval_us > 0 && e.start_us - e.interval_us >= baselineStart);
    assert(baselineTicks.length >= 2, 'faltan ticks basales');
    const baselineWait = Math.max(...baseline.filter(e => e.event === 'ticker').map(e => e.wait_us));
    let clientMs;
    if (name === 'command') {
      arm = true;
      if (connectionError) {
        device.closeAllConnections();
        await new Promise(r => device.close(r));
      }
      await api('manual', { output: 'fixture/aux', on: true });
      if (!connectionError) {
        await until(() => requests.some(r => r.delayed), 'llegada de COMMAND');
        const tickBefore = Math.max(...(await timing(timingPath)).filter(e => e.event === 'tick').map(e => e.tick_ms));
        await until(async () => (await timing(timingPath)).some(e => e.event === 'tick' && e.tick_ms > tickBefore),
          'tick mientras la respuesta está retenida', 2500); // menor que el timeout real de lectura (3 s)
        assert(!(await timing(timingPath)).some(e => e.event === 'http_command' && e.start_us > baselineEnd),
          'el ticker debe avanzar ANTES de terminar el HTTP');
      }
      await api('shortcut', { id: 'fumigar' });
      pausedAt = performance.now();
      assert(!requests.some(r => r.delayed && r.end_ms), 'la pausa debe aceptarse con la respuesta retenida');
      if (timeoutReply || connectionError) {
        await until(async () => (await timing(timingPath)).some(e => e.event === 'http_command' && e.start_us > baselineEnd),
          'error de transporte COMMAND');
        if (timeoutReply) assert(requests.find(r => r.delayed).closed_before_reply, 'el cliente debe agotar el timeout real');
      }
      releaseReply();
      if (!connectionError) {
        await until(() => requests.some(r => r.delayed && r.end_ms), 'respuesta demorada de COMMAND');
        await until(() => requests.some(r => r.command && !r.on && r.start_ms >= pausedAt), 'OFF posterior a la pausa');
      }
    } else {
      // La ruta desacoplada conserva auth y el historial legado sin parámetros de rango.
      await api('settings', { web_password_enabled: true, web_password: 'fixture-history' });
      authorization = 'Basic ' + Buffer.from('admin:fixture-history').toString('base64');
      const denied = await fetch('http://127.0.0.1:' + port + '/cp/api/' + report.fixture.query);
      assert.equal(denied.status, 401);
      assert.equal(denied.headers.get('www-authenticate'), 'Basic realm="canopilot"');
      assert.deepEqual(await denied.json(), { ok: false, error: 'falta la contraseña' });
      assert(!(await timing(timingPath)).some(e => e.event === 'history_query'), 'sin auth no debe leer disco');
      assert(Array.isArray((await api('history?limit=1')).actions), 'conservar historial legado');
      // El manual se acepta al instante pero el ON sale en el próximo tick. Sin sincronizar, ese tick
      // caía a una fase fija de la consulta (~0,7 s, por el arranque) y competía con lo que tarda el CSV.
      // La consulta arranca justo antes de un tick: el ON sale al principio de la lectura.
      const ticks = async () => (await timing(timingPath)).filter(e => e.event === 'tick');
      const lastTick = (await ticks()).at(-1);
      await until(async () => (await ticks()).at(-1).start_us > lastTick.start_us, 'tick para sincronizar la consulta', 3000, 5);
      const tickSeen = performance.now();
      const tickMs = baselineTicks.at(-1).interval_us / 1000;
      const manualAfterMs = 100; // el CSV grande debe seguir activo al empezar las entradas concurrentes
      const tickAfterMs = 300; // tick después del manual aceptado y antes del fin de la consulta
      await sleep(tickMs - tickAfterMs);
      const start = performance.now();
      let historyDone = false, historyMs;
      const pending = api(report.fixture.query).finally(() => { historyDone = true; historyMs = performance.now() - start; });
      await sleep(manualAfterMs);
      await api('manual', { output: 'fixture/aux', on: true });
      await until(() => requests.some(r => r.command && r.on), 'ON durante historial');
      const onMs = requests.find(r => r.command && r.on).start_ms - start;
      await api('note', { text: 'escritura durante historial' });
      await api('shortcut', { id: 'fumigar' });
      pausedAt = performance.now();
      const acceptedDuringHistory = !historyDone;
      const json = await pending;
      assert(acceptedDuringHistory, 'control, escritura y pausa deben terminar antes que la consulta' +
        ` (consulta ${Math.round(historyMs)} ms; ON a ${Math.round(onMs)} ms y pausa a ${Math.round(pausedAt - start)} ms` +
        ` de empezada; tick visto ${Math.round(start - tickSeen)} ms antes)`);
      await until(() => requests.some(r => r.command && !r.on && r.start_ms >= pausedAt), 'OFF posterior a pausa durante historial');
      assert(!requests.some(r => r.command && r.on && r.start_ms > pausedAt), 'ningún ON después de pausar');
      clientMs = performance.now() - start;
      assert(json.series?.['fixture-0/temp']?.length, 'consulta vacía: no ejercitó el CSV');
      const selected = json.series['fixture-0/temp'].reduce((sum, bucket) => sum + bucket[5], 0);
      assert.equal(selected, report.fixture.selected_rows, 'debe consultar todas las filas del sensor elegido');
      // Ayer UTC puede ser hoy local: la nota también puede anexarse al CSV del fixture.
      const daily = (await readdir(data)).filter(file => file.endsWith('.csv'));
      const written = await Promise.all(daily.map(file => readFile(join(data, file), 'utf8')));
      assert(written.some(csv => csv.includes('escritura durante historial')), 'la nota debe estar escrita en disco');
    }
    await sleep(1400); // deja registrar el tick post-bloqueo y la recuperación
    const all = await timing(timingPath);
    const event = name === 'command' ? 'command' : 'api_history';
    const locks = all.filter(e => e.event === event && e.start_us > baselineEnd);
    assert(locks.length || (name === 'command' && connectionError), 'falta medición de ' + event);
    if (!locks.length) locks.push({ acquired_us: 0, end_us: 0, hold_us: 0 });
    const lock = locks.reduce((a, b) => a.hold_us > b.hold_us ? a : b);
    const waiters = all.filter(e => e.event === 'ticker' && e.start_us >= lock.acquired_us &&
      e.start_us < lock.end_us && e.acquired_us >= lock.end_us && e.wait_us > baselineWait);
    const ticks = all.filter(e => e.event === 'tick' && e.start_us > baselineEnd);
    const maxTick = Math.max(...ticks.map(e => e.interval_us));
    const basalTick = Math.max(...baselineTicks.map(e => e.interval_us));
    if (name === 'command' && !connectionError) {
      const delayedRequest = requests.find(r => r.delayed);
      assert.equal(delayedRequest.method, 'GET');
      assert.match(delayedRequest.path, /^\/rpc\/Switch.Set\?id=0&on=true$/);
      assert(delayedRequest.duration_ms >= delayMs * 0.9, 'el equipo debe demorar la orden');
      assert(!requests.some(r => !r.command && r.duration_ms >= delayMs * 0.9), 'no se demora el sondeo');
      const http = all.find(e => e.event === 'http_command' && e.end_us - e.start_us >= (timeoutReply ? 2900000 : delayMs * 900));
      assert(http, 'falta espera HTTP COMMAND');
      assert(all.some(e => e.event === 'tick' && e.start_us > http.start_us && e.start_us < http.end_us),
        'debe haber un tick dentro de la espera HTTP');
      assert(!requests.some(r => r.command && r.on && r.start_ms > pausedAt), 'ningún ON posterior a una pausa efectiva');
    }
    const historyQuery = name === 'history' ? all.find(e => e.event === 'history_query' && e.start_us > baselineEnd) : undefined;
    if (name === 'history') {
      assert(historyQuery, 'falta intervalo de consulta fuera del mutex');
      const inside = e => e.start_us > historyQuery.start_us && e.end_us < historyQuery.end_us;
      assert(all.some(e => e.event === 'tick' && inside(e)), 'debe haber tick dentro de la lectura CSV');
      assert(all.filter(e => e.event === 'api' && inside(e)).length >= 3,
        'manual, nota y pausa deben completar dentro de la consulta');
      assert(all.some(e => e.event === 'http_command' && inside(e)), 'debe despacharse control durante la consulta');
    }
    const blocked = waiters.length > 0 && maxTick > basalTick;
    const result = { baseline_tick_max_ms: basalTick / 1000, baseline_wait_max_ms: baselineWait / 1000,
      tick_max_ms: maxTick / 1000, mutex_hold_ms: lock.hold_us / 1000,
      ticker_wait_max_ms: Math.max(0, ...waiters.map(e => e.wait_us)) / 1000,
      overlapping_waits: waiters.length, client_ms: clientMs,
      query_ms: historyQuery?.hold_us / 1000, concurrent_control: name === 'history', blocked };
    report.scenarios[name] = result;
    console.log(name + ': ' + JSON.stringify(result));
    // COMMAND e historial deben dejar avanzar el ticker. Se conserva el flag por compatibilidad.
    const expectedBlocked = false;
    assert.equal(blocked, expectedBlocked, expectedBlocked ? 'no se expuso bloqueo de historia' : 'el ticker se bloqueó');
  } finally {
    releaseReply();
    child.kill();
    await exited;
    stdout.end();
    device.closeAllConnections();
    if (device.listening) await new Promise(r => device.close(r));
    await writeFile(join(work, 'device-requests.json'), JSON.stringify(requests, null, 2) + '\n');
  }
}

try {
  // Cada escenario arranca un master limpio; la historia no contamina el estímulo de red.
  let failed = false;
  const names = selectedScenario ? [selectedScenario] : ['command', 'history'];
  const data = names.includes('history') ? await fixture() : undefined;
  for (const name of names) {
    try { await scenario(name, name === 'history' ? data : undefined); }
    catch (e) { failed = true; report.scenarios[name] = { ...report.scenarios[name], error: e.message }; console.error(name + ': ' + e.message); }
  }
  report.passed = !failed;
  if (failed) process.exitCode = 1;
} finally {
  await writeFile(join(dir, 'report.json'), JSON.stringify(report, null, 2) + '\n');
}
// Cada corrida deja hasta 40 MB de CSV: en verde se borra; con una falla queda entera para mirarla.
if (report.passed) {
  try {
    await rm(dir, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
    console.log('Evidencia borrada: corrida verde');
  } catch (e) { console.error('No se pudo borrar la evidencia: ' + e.message); }
}
