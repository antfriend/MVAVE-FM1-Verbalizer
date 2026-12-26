// The studio's store and engine, without a browser:  node tests/site_test.mjs [phonemes.ttdb.md out path]
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';
const site = join(dirname(fileURLToPath(import.meta.url)), '..', 'site');
const src = ['engine.js', 'store.js', 'synth.js'].map(f => readFileSync(join(site, f), 'utf8')).join('\n');
const S = new Function(src + `;return {FACTORY,exampleStore,writeStore,readStore,packBank,songBytes,songFrom,mergeStore,newStore,newSong,readSteps,framesOf,songWav,makeSynth,engineModule,noteName,noteNumber,writeNote,notesOf}`)();
const strip = st => JSON.parse(JSON.stringify(st));

// text there and back
const ex = S.exampleStore(), text = S.writeStore(ex), back = S.readStore(text);
assert.deepEqual(back.problems, []); assert.deepEqual(strip(back.store), strip(ex));
assert.equal(S.writeStore(back.store), text);
if (process.argv[2]) writeFileSync(process.argv[2], text);

// the engine takes the pack, and plays the built-in words the same from the user bank
const load = pack => { const s = S.makeSynth(S.engineModule()); new Uint8Array(s.e.memory.buffer).set(pack, s.e.io()); return [s, s.e.bank_load(pack.length)]; };
assert.equal(load(S.packBank(ex))[1], 0);
const bad = S.packBank(ex); bad[40] ^= 1; assert.notEqual(load(bad)[1], 0);
const own = S.newStore('x');
S.FACTORY.words.forEach((w, i) => { if (w.steps.length) own.words[i] = { name: w.name, steps: w.steps, conf: 90 }; });
const say = (bank, word) => {
  const [s, r] = load(S.packBank(own)); assert.equal(r, 0);
  s.take({ call: [['bank_select', bank], ['mode', 0], ['pot', 0, word * 10 + 5], ['pot', 1, 40], ['midi', 0x90, 60, 100]] });
  const l = new Float32Array(44100), q = new Float32Array(44100); s.render(l, q); return l;
};
for (let w = 1; w < 24; w++) assert.deepEqual(say(1, w), say(0, w));
assert.ok(S.FACTORY.words.every(w => S.framesOf(own, w) <= 24));

// every built-in song goes through the store unchanged and is heard
for (let k = 0; k < 5; k++) {
  const s = S.makeSynth(S.engineModule()), d = s.e.template_default(k);
  s.e.template(k, d >> 16 & 255, d & 255, d >> 8 & 255, d >>> 24);
  const b = new Uint8Array(s.e.memory.buffer, s.e.io(), 696).slice(), st = S.newStore('x');
  st.songs.push({ ...S.songFrom(b, 'T' + k), conf: 200 });
  const again = S.readStore(S.writeStore(st)); assert.deepEqual(again.problems, []);
  assert.deepEqual(S.songBytes(again.store.songs[0]), b);
}
const wav = S.songWav(S.packBank(ex), S.songBytes(ex.songs[0]), true, ex.songs[0], 1), pcm = new Int16Array(wav.buffer, 44);
const peak = pcm.reduce((m, x) => Math.max(m, Math.abs(x)), 0); assert.ok(peak > 8000 && peak < 32767, 'peak ' + peak);

// the repository's own phonemes file opens; damaged text is refused, not guessed at
const ph = S.readStore(readFileSync(join(site, '..', 'engine', 'phonemes.ttdb.md'), 'utf8'));
assert.deepEqual(ph.problems, []); assert.equal(ph.store.words.filter(Boolean).length, 23);
for (const [a, b] of [['tempo:104', 'tempo:9999'], ['sound:AW', 'sound:XYZ'], ['f1_hz:600', 'f1_hz:6000'], ['steps:A2,', 'steps:Q2,'], ['```mmpdb', '```'], ['bank:user', 'bank:mine']]) {
  assert.ok(text.includes(a), a); assert.ok(S.readStore(text.replace(a, b)).problems.length, b);
}

// merging: the same store twice adds only the song; clashes get new names and places
const m = S.exampleStore(); assert.deepEqual(S.mergeStore(m, S.exampleStore()), []);
assert.equal(m.sounds.length, ex.sounds.length); assert.equal(m.words.filter(Boolean).length, 11); assert.equal(m.songs.length, 2);
const o = S.newStore('o'); o.sounds.push({ id: 'AW', hz: [700, 1000, 2400, 3500], voice: 20, aa: 0, fa: 0, ff: 0, na: 0, nf: 0, conf: 90 });
o.words[0] = { name: 'LAW', steps: [['L', 0, 30, 0], ['AW', 1, 50, 0]], conf: 90 }; o.songs.push({ ...S.newSong('S'), bank: 'user', conf: 90 }); o.songs[0].tracks[0].word = 0;
S.mergeStore(m, o); assert.equal(m.words[11].name, 'LAW'); assert.equal(m.words[11].steps[1][0], 'AW2'); assert.equal(m.songs[2].tracks[0].word, 11);
assert.deepEqual(S.readStore(S.writeStore(m)).problems, []);
for (let n = 21; n < 78; n++) assert.equal(S.noteNumber(S.noteName(n)), n);
console.log('site: all checks pass; example peak', peak);
