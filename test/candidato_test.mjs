// Regresión del vínculo entre referencia, código y paquetes; no crea commits en el repo, sólo en su clon descartable.
import assert from 'node:assert/strict';
import { mkdtempSync, mkdirSync, writeFileSync, readFileSync, unlinkSync } from 'node:fs';
import { execFileSync, spawnSync } from 'node:child_process';
import { resolve, join } from 'node:path';
import { resolveCandidate, verifyCandidate, writeManifest, verifyManifest, verifyTagListing } from '../tools/candidato.mjs';
const root = resolve(import.meta.dirname, '..');
mkdirSync(join(root, '.build/candidato-test'), { recursive: true });
let work = mkdtempSync(join(root, '.build/candidato-test/run-'));
const git = (...args) => execFileSync('git', args, { cwd: work, encoding: 'utf8' }).trim();
const bundle = join(work, 'source.bundle');
execFileSync('git', ['bundle', 'create', bundle, 'HEAD'], { cwd: root });
const repo = join(work, 'repo');
execFileSync('git', ['-c', 'advice.detachedHead=false', 'clone', '--quiet', bundle, repo]);
work = repo;
// El repo publicado puede tener un solo commit: el clon descartable suma uno vacío para que haya un candidato anterior.
git('-c', 'user.name=prueba', '-c', 'user.email=prueba@example.invalid', 'commit', '--quiet', '--allow-empty', '-m', 'candidato de prueba');
const sha = git('rev-parse', 'HEAD');
assert.equal(resolveCandidate(work, 'HEAD', sha).commit, sha);
assert.equal(verifyTagListing(sha + '\trefs/tags/v-test', 'v-test', sha), sha);
assert.equal(verifyTagListing('b'.repeat(40) + '\trefs/tags/v-test\n' + sha + '\trefs/tags/v-test^{}', 'v-test', sha), sha);
assert.throws(() => verifyTagListing('', 'v-test', sha), /tag/);
assert.throws(() => verifyTagListing('a'.repeat(40) + '\trefs/tags/v-test', 'v-test', sha), /tag/);
assert.equal(resolveCandidate(work, sha, sha).commit, sha);
const older = git('rev-parse', 'HEAD~1');
assert.equal(resolveCandidate(work, older, older).commit, older, 'elegir un candidato distinto del HEAD actual');
git('update-ref', 'refs/heads/candidato-test', sha);
assert.equal(resolveCandidate(work, 'candidato-test', sha).commit, sha);
git('update-ref', 'refs/heads/candidato-test', older);
assert.throws(() => resolveCandidate(work, 'candidato-test', sha), /inconsistente/);
assert.throws(() => resolveCandidate(work, 'HEAD', ''), /SHA completo/);
assert.throws(() => resolveCandidate(work, 'HEAD', git('rev-parse', 'HEAD~1')), /inconsistente/);
assert.throws(() => resolveCandidate(work, 'HEAD', sha.slice(0, 7)), /SHA completo/);
assert.throws(() => resolveCandidate(work, 'no-existe', sha));
verifyCandidate(work, sha);
writeFileSync(join(work, 'sin-versionar.txt'), 'no pertenece al SHA');
assert.throws(() => verifyCandidate(work, sha), /cambios/);
unlinkSync(join(work, 'sin-versionar.txt'));
const cli = execFileSync('node', [join(root, 'tools/candidato.mjs'), 'resolve', older, older], { cwd: work, encoding: 'utf8' }).trim();
assert.equal(cli, older);
const rejected = spawnSync('node', [join(root, 'tools/candidato.mjs'), 'resolve', 'HEAD', older], { cwd: work, encoding: 'utf8' });
assert.equal(rejected.status, 1, 'la CLI debe rechazar referencias inconsistentes con rc 1');
assert.match(rejected.stderr, /inconsistente/);
git('checkout', '--quiet', '--detach', 'HEAD~1');
assert.throws(() => verifyCandidate(work, sha), /HEAD/);
git('checkout', '--quiet', '--detach', sha);
const dir = join(work, '.build/paquete');
mkdirSync(dir, { recursive: true });
git('archive', '--format=zip', '--output=' + join(dir, 'master.zip'), sha, 'VERSION');
const zipBytes = readFileSync(join(dir, 'master.zip'));
assert.equal(zipBytes.subarray(0, 2).toString(), 'PK');
execFileSync('node', [join(root, 'tools/candidato.mjs'), 'manifest', dir, 'master-pc', 'candidate.json', 'master.zip'], {
  cwd: work, env: { ...process.env, CANDIDATE_COMMIT: sha },
});
execFileSync('node', [join(root, 'tools/candidato.mjs'), 'verify-manifest', dir], {
  cwd: work, env: { ...process.env, CANDIDATE_COMMIT: sha },
});
const m = verifyManifest(work, dir, sha);
assert.equal(m.commit, sha);
writeFileSync(join(dir, 'extra.bin'), 'sin inventario');
assert.throws(() => verifyManifest(work, dir, sha), /fuera del inventario/);
unlinkSync(join(dir, 'extra.bin'));
verifyManifest(work, dir, sha);
assert.equal(m.version, readFileSync(join(work, 'VERSION'), 'utf8').trim());
const original = readFileSync(join(dir, 'candidate.json'), 'utf8');
writeFileSync(join(dir, 'candidate.json'), original.replace(sha, older));
assert.throws(() => verifyManifest(work, dir, sha), /otro candidato/);
writeFileSync(join(dir, 'candidate.json'), original);
assert.match(m.artifacts[0].sha256, /^[a-f0-9]{64}$/);
assert.equal(m.artifacts[0].bytes, zipBytes.length);
assert.throws(() => writeManifest(work, dir, ['../escapa'], 'master-pc', sha), /fuera/);
assert.throws(() => writeManifest(work, dir, [], 'master-pc', sha), /vacío/);
writeFileSync(join(dir, 'master.zip'), 'alterado');
assert.throws(() => verifyManifest(work, dir, sha), /hash|tamaño/);
writeFileSync(join(work, 'VERSION'), '999.0.0\n');
assert.throws(() => verifyCandidate(work, sha), /cambios/);
writeFileSync(join(dir, 'master.zip'), 'otro');
assert.throws(() => writeManifest(work, dir, ['master.zip'], 'master-pc', sha), /cambios/);
// El DAG debe impedir armar/publicar antes de todas las suites del mismo SHA.
for (const [file, job] of [['pages', 'publicar'], ['master-pc', 'zip']]) {
  const source = readFileSync(join(root, '.github/workflows/' + file + '.yml'), 'utf8');
  const build = source.split('\n  ' + job + ':\n')[1];
  assert.match(source, /candidate_commit:[\s\S]*?required: true/);
  assert.match(build, /needs: \[candidato, comprobaciones\]/);
  assert.match(build, /ref: \$\{\{ needs.candidato.outputs.commit \}\}/);
  assert.match(source, /uses: \.\/.github\/workflows\/pruebas.yml\n    with:\n      candidate_commit: \$\{\{ needs.candidato.outputs.commit \}\}/);
}
const masterWorkflow = readFileSync(join(root, '.github/workflows/master-pc.yml'), 'utf8');
assert.match(masterWorkflow, /verify-tag "\$GITHUB_REF_NAME"/);
assert.match(masterWorkflow, /--verify-tag --target "\$CANDIDATE_COMMIT"/);
const publica = masterWorkflow.split('\n  publicar:\n')[1].split('\n    steps:\n')[0];
assert.match(publica, /\n    if: github.event_name == 'push' && github.ref_type == 'tag'\n/);
assert.match(publica, /\n    needs: \[candidato, zip, linux\]\n/);
const checks = readFileSync(join(root, '.github/workflows/pruebas.yml'), 'utf8');
assert.doesNotMatch(checks, /mkdir -p logs|tee logs\//, 'los logs no deben ensuciar el candidato');
for (const job of ['cpp', 'web', 'recetas', 'esphome', 'estilo']) {
  const block = checks.split('\n  ' + job + ':\n')[1].split(/\n  [a-z]+:\n/)[0];
  assert.match(block, /ref: \$\{\{ inputs.candidate_commit \|\| github.sha \}\}/);
  assert.match(block, /run: node tools\/candidato.mjs verify/);
}
console.log('candidato_test: ok (referencia, HEAD, árbol limpio y hashes; ZIP de prueba generado con git archive)');
