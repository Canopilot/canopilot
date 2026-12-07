// Un candidato es un SHA completo. Nunca se sustituye por el HEAD del runner.
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync, readdirSync, lstatSync, realpathSync } from 'node:fs';
import { resolve, relative, isAbsolute, join, sep } from 'node:path';
import { pathToFileURL } from 'node:url';

const git = (root, ...args) => execFileSync('git', args, { cwd: root, encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe'] }).trim();
function fullSha(commit) {
  if (!/^[a-f0-9]{40}$/.test(commit ?? '')) throw new Error('se exige un SHA completo de 40 caracteres');
}
export function resolveCandidate(root, ref, expected) {
  fullSha(expected);
  const commit = git(root, 'rev-parse', '--verify', '--end-of-options', (ref || expected) + '^{commit}');
  if (commit !== expected) throw new Error('referencia inconsistente: ' + ref + ' apunta a ' + commit + ', se esperaba ' + expected);
  const version = git(root, 'show', commit + ':VERSION').trim();
  if (!/^\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?$/.test(version)) throw new Error('VERSION inválida');
  return { commit, version };
}
// ls-remote da el objeto del tag y, para tags anotados, el commit pelado (^{}).
export function verifyTagListing(listing, tag, expected) {
  fullSha(expected);
  const refs = new Map(listing.trim().split(/\r?\n/).filter(Boolean).map(line => line.split(/\s+/).reverse()));
  const ref = 'refs/tags/' + tag;
  const commit = refs.get(ref + '^{}') || refs.get(ref);
  if (commit !== expected) throw new Error('tag remoto ausente o inconsistente: ' + tag);
  return commit;
}
export function verifyCandidate(root, expected) {
  const candidate = resolveCandidate(root, 'HEAD', expected);
  if (git(root, 'status', '--porcelain', '--untracked-files=all')) throw new Error('hay cambios fuera del commit del candidato');
  if (readFileSync(join(root, 'VERSION'), 'utf8').trim() !== candidate.version) throw new Error('VERSION inconsistente');
  return candidate;
}
function artifact(dir, file) {
  const path = resolve(dir, file), rel = relative(resolve(dir), path);
  if (!rel || rel.startsWith('..' + sep) || rel === '..' || isAbsolute(rel)) throw new Error('artefacto fuera del paquete: ' + file);
  const real = relative(realpathSync(dir), realpathSync(path));
  if (real.startsWith('..' + sep) || real === '..' || isAbsolute(real) || !lstatSync(path).isFile()) throw new Error('artefacto fuera del paquete o no regular: ' + file);
  const bytes = readFileSync(path);
  return { path: rel.split(sep).join('/'), bytes: bytes.length, sha256: createHash('sha256').update(bytes).digest('hex') };
}
export function filesIn(dir) {
  return readdirSync(dir, { withFileTypes: true }).flatMap(d => d.isDirectory() ? filesIn(join(dir, d.name)).map(p => d.name + '/' + p) : [d.name]);
}
export function writeManifest(root, dir, files, kind, expected, name = 'candidate.json') {
  const candidate = verifyCandidate(root, expected);
  if (!files.length) throw new Error('paquete vacío');
  if (files.includes(name) || new Set(files).size !== files.length) throw new Error('inventario repetido o autorreferente');
  const manifest = { schema: 1, kind, ...candidate, artifacts: [...files].sort().map(file => artifact(dir, file)) };
  writeFileSync(join(dir, name), JSON.stringify(manifest, null, 2) + '\n');
  return manifest;
}
export function verifyManifest(root, dir, expected, name = 'candidate.json') {
  const candidate = verifyCandidate(root, expected);
  const manifest = JSON.parse(readFileSync(join(dir, name), 'utf8'));
  if (manifest.schema !== 1 || manifest.commit !== candidate.commit || manifest.version !== candidate.version || !manifest.artifacts?.length) throw new Error('manifiesto de otro candidato o inválido');
  const seen = new Set();
  for (const entry of manifest.artifacts) {
    if (seen.has(entry.path)) throw new Error('artefacto repetido');
    seen.add(entry.path);
    const actual = artifact(dir, entry.path);
    if (actual.sha256 !== entry.sha256 || actual.bytes !== entry.bytes) throw new Error('hash o tamaño inconsistente: ' + entry.path);
  }
  if (['pages', 'master-pc', 'master-linux'].includes(manifest.kind)) {
    const inventory = filesIn(dir).filter(p => p !== name).sort();
    if (JSON.stringify(inventory) !== JSON.stringify([...seen].sort())) throw new Error('archivos fuera del inventario');
  }
  return manifest;
}
if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
  const root = process.cwd();
  const [command, ...args] = process.argv.slice(2);
  try {
    if (command === 'resolve') console.log(resolveCandidate(root, args[0], args[1]).commit);
    else if (command === 'verify') console.log(JSON.stringify(verifyCandidate(root, args[0] || process.env.CANDIDATE_COMMIT)));
    else if (command === 'verify-tag') {
      const tag = args[0];
      if (!tag || tag.startsWith('-')) throw new Error('falta tag');
      verifyTagListing(git(root, 'ls-remote', '--exit-code', 'origin', 'refs/tags/' + tag, 'refs/tags/' + tag + '^{}'), tag, process.env.CANDIDATE_COMMIT);
    } else if (command === 'manifest') {
      const [dir, kind, name = 'candidate.json', ...files] = args;
      writeManifest(root, dir, files.length ? files : filesIn(dir).filter(p => p !== name), kind, process.env.CANDIDATE_COMMIT, name);
      console.log('ok: ' + join(dir, name));
    } else if (command === 'verify-manifest') verifyManifest(root, args[0], process.env.CANDIDATE_COMMIT, args[1]);
    else throw new Error('uso: candidato.mjs resolve <ref> <sha> | verify [sha] | manifest <dir> <tipo> [nombre] [archivos...] | verify-manifest <dir> [nombre] | verify-tag <tag>');
  } catch (e) { console.error('candidato: ' + e.message); process.exitCode = 1; }
}
