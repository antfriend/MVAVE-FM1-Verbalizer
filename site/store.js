/* SPDX-License-Identifier: MIT */
/*
 * The store: a player's own sounds, words and songs, kept as a TTDB
 * (RFCs/TTDB-RFC-0001 to 0005), the way engine/phonemes.ttdb.md keeps the
 * built-in ones. This file reads, checks and writes that text, and packs the
 * sounds and words for the engine (engine/voice.h, vb_bank_load) and a song
 * for site/wasm/studio.c. No page code here: tests/site_test.mjs runs it too.
 *
 * A song's step is a MIDI note, or REST, or TIE to hold the note before.
 */
const REST = 0, TIE = 255, STEPS = 128, PARTS = 4, LEAD = 3, WORDS = 24, OWN_SOUNDS = 32;
const NOTE_LOW = 21, NOTE_HIGH = 77, MAX_FRAMES = 24, OWN = 0x40;
const SINGS = ['vowel', 'seven', 'word'];
const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const noteName = n => NOTE_NAMES[n % 12] + (Math.floor(n / 12) - 1);
const noteNumber = s => { const m = /^([A-G]#?)(-?\d)$/.exec(s); return m ? NOTE_NAMES.indexOf(m[1]) + 12 * (+m[2] + 1) : -1; };
const units = hz => Math.floor(hz * 100 / 1953), units2 = hz => Math.floor(hz * 100 / 3906);
const isFactory = id => FACTORY.sounds.some(s => s.id === id);
const soundOf = (store, id) => store.sounds.find(s => s.id === id) || FACTORY.sounds.find(s => s.id === id);

const newTrack = (word, level, pan) => ({ sings: 2, word, level, pan, transpose: 0, mute: 0, lift: 28, croon: 0, steps: Array(STEPS).fill(REST) });
const newSong = name => ({
  name, bank: 'factory', tempo: 100, bars: 4, swing: 0, echo: 3,
  tracks: [newTrack(18, 220, 32768), newTrack(6, 150, 8192), newTrack(6, 150, 57344), newTrack(1, 255, 36864)],
  say: Array(STEPS).fill(0), conf: 90, note: ''
});
const newStore = name => ({ name, sounds: [], words: Array(WORDS).fill(null), songs: [] });

/* ---- songs ---------------------------------------------------------------- */

function notesOf(steps, bars) {
  const out = [], end = bars * 16;
  for (let i = 0; i < end; i++) {
    if (steps[i] === REST || steps[i] === TIE) continue;
    let len = 1;
    while (i + len < end && steps[i + len] === TIE) len++;
    out.push({ at: i, len, n: steps[i] });
  }
  return out;
}
/* As arr_pattern_write(): what is left of a note this cuts into goes silent. */
function writeNote(steps, say, end, at, len, n, word) {
  len = Math.max(1, Math.min(len, end - at));
  for (let k = at + len; k < end && steps[k] === TIE; k++) steps[k] = REST;
  for (let k = at; k < at + len; k++) { steps[k] = n === REST ? REST : k === at ? n : TIE; if (say) say[k] = 0; }
  if (say && n !== REST) say[at] = word || 0;
}

/* The bytes site/wasm/studio.c reads as a song. */
function songBytes(song) {
  const b = new Uint8Array(696);
  b[0] = song.bars; b[1] = song.swing; b[2] = song.tempo & 255; b[3] = song.tempo >> 8; b[4] = song.echo;
  song.tracks.forEach((t, i) => {
    b.set([t.sings, t.transpose & 255, t.level, t.mute, 0, t.word, t.pan & 255, t.pan >> 8, t.lift, t.croon], 8 + 12 * i);
    /* a tie with no note before it, such as after a bar was cut, is a rest */
    t.steps.forEach((s, k) => b[56 + STEPS * i + k] = s === REST || s === TIE ? s : (s - 20) * 4);
  });
  b.set(song.say, 568);
  return b;
}
function songFrom(b, name) {
  const song = newSong(name);
  song.bars = b[0]; song.swing = b[1]; song.tempo = b[2] | b[3] << 8; song.echo = b[4];
  song.tracks.forEach((t, i) => {
    const p = 8 + 12 * i;
    Object.assign(t, { sings: b[p], transpose: b[p + 1] << 24 >> 24, level: b[p + 2], mute: b[p + 3], word: b[p + 5], pan: b[p + 6] | b[p + 7] << 8, lift: b[p + 8], croon: b[p + 9] });
    t.steps = [...b.slice(56 + STEPS * i, 56 + STEPS * (i + 1))].map(s => s === REST || s === TIE ? s : s / 4 + 20);
  });
  song.say = [...b.slice(568, 696)];
  return song;
}

/* ---- the pack ---------------------------------------------------------------- */

function crc32(bytes) {
  let c = ~0;
  for (const b of bytes) { c ^= b; for (let k = 0; k < 8; k++) c = c >>> 1 ^ (c & 1 ? 0xEDB88320 : 0); }
  return ~c >>> 0;
}
/* The frames a voice queues for a word: vb_bank_load() counts the same way. */
function framesOf(store, word) {
  let frames = 1, hiss = 0, nasal = 0;
  for (const [id] of word.steps) {
    const s = soundOf(store, id);
    if (!s) continue;
    frames += 1 + ((s.fa && !hiss) || (s.na && !nasal) ? 1 : 0);
    hiss = s.fa; nasal = s.na;
  }
  return frames;
}
/* 0x80 on a time: the LENGTH knob stretches it. In ms, with LENGTH at its usual 40. */
const stepMs = ([, stretch, time]) => time * 0.7 * (stretch ? 4.8 : 1);

function packBank(store) {
  const steps = [], names = [], sounds = [];
  for (const s of store.sounds)
    sounds.push(...(s.hz ? s.hz.map(units) : [0, 0, 0, 0]), s.voice, s.aa, s.fa, units2(s.ff), s.na, units(s.nf));
  for (const w of store.words) {
    const name = [...(w ? w.name : '')].map(c => c.charCodeAt(0));
    names.push(...name, ...Array(8 - name.length).fill(0));
    /* one that is too long plays as far as it can; the page says so */
    let use = w ? w.steps : [];
    while (use.length && framesOf(store, { steps: use }) > MAX_FRAMES) use = use.slice(0, -1);
    for (const [id, stretch, time, pitch] of use) {
      const own = store.sounds.findIndex(s => s.id === id);
      const n = own >= 0 ? OWN + own : FACTORY.sounds.findIndex(s => s.id === id);
      if (n >= 0) steps.push(n, stretch ? 0x80 | time : time, pitch & 255);
    }
    steps.push(255);
  }
  const body = [86, 66, 80, 49, store.sounds.length, WORDS, steps.length & 255, steps.length >> 8, ...sounds, ...names, ...steps];
  const c = crc32(body);
  return new Uint8Array([...body, c & 255, c >>> 8 & 255, c >>> 16 & 255, c >>> 24]);
}

/* ---- the text ------------------------------------------------------------------ */

const EARS = { 90: 'not heard on the FM-1', 110: 'not yet tuned by ear', 200: 'tuned by ear' };
const oneLine = s => String(s || '').replace(/\s+/g, ' ').trim();

/* Give each record without one a place on the globe, as phonemes.ttdb.md does;
 * a record keeps its place afterwards (TTDB-RFC-0004). */
function placeAll(store) {
  const all = [...store.sounds, ...store.words.filter(Boolean), ...store.songs], used = new Set();
  for (const r of all) if (r.at) { const k = r.at.join(); if (used.has(k)) r.at = null; else used.add(k); }
  const put = (r, lat, lon) => {
    if (r.at) return;
    while (used.has([lat, lon].join())) { lon++; if (lon > 179) { lon = -179; lat++; } }
    r.at = [lat, lon]; used.add(r.at.join());
  };
  for (const s of store.sounds) {
    const [f1, f2] = s.hz || [800, 1500];
    put(s, Math.max(-80, Math.min(80, Math.floor((800 - f1) / 10))), Math.max(-179, Math.min(179, Math.floor((1500 - f2) / 10))));
  }
  store.words.forEach((w, i) => w && put(w, 0, -120 + 10 * i));
  store.songs.forEach((s, i) => put(s, 86, -120 + 10 * (i % 24)));
}
const idOf = r => `@LAT${r.at[0]}LON${r.at[1]}`;

function writeStore(store) {
  placeAll(store);
  const now = Math.floor(Date.now() / 1000), out = [];
  const title = oneLine(store.name) || 'My Verbalizer store';
  const record = (r, name, edges, about, lines) => {
    r.created = r.created || now; r.updated = r.updated || now; r.rev = r.rev || 0;
    out.push('---', '', `${idOf(r)} | created:${r.created} | updated:${r.updated} | relates:${edges.map(e => 'uses>' + e).join()}`,
      '[ew]', `conf:${r.conf}`, `rev:${r.rev}`, 'sal:0', `touched:${r.updated}`, '[/ew]', '', `## ${name}`, '', `*${about}*`, '', ...lines, '',
      ...(oneLine(r.note) ? [`- **Note:** ${oneLine(r.note)}`, ''] : []));
  };
  const usedSounds = w => [...new Set(w.steps.map(s => s[0]))].map(id => store.sounds.find(s => s.id === id)).filter(Boolean).map(idOf);
  for (const [slot, s] of store.sounds.entries())
    record(s, s.id.toLowerCase(), [], s.hz ? 'A sound of my own.' : 'A sound of my own, which leaves the formants where they are.', [
      `**SOUND** id:${s.id} slot:${slot} ${s.hz ? s.hz.map((h, i) => `f${i + 1}_hz:${h}`).join(' ') : 'formants:keep'} voice:${s.voice} aa:${s.aa} fa:${s.fa} ff_hz:${s.ff} na:${s.na} nf_hz:${s.nf}`]);
  store.words.forEach((w, i) => w && record(w, w.name.toLowerCase(), usedSounds(w), `Word ${i} of my bank.`, [
    `**WORD** number:${i} screen:${w.name}`,
    ...w.steps.map(([s, l, t, p]) => `**STEP** sound:${s} time:${l ? 'len' : ''}${t} pitch:${p}`)]));
  store.songs.forEach((s, i) => {
    const words = new Set(), end = s.bars * 16, lines = [];
    if (s.bank === 'user') {
      s.tracks.forEach(t => t.sings === 2 && words.add(t.word));
      s.say.slice(0, end).forEach(w => w && words.add(w - 1));
    }
    lines.push(`**SONG** number:${i} screen:${s.name} bank:${s.bank} tempo:${s.tempo} bars:${s.bars} swing:${s.swing} echo:${s.echo}`);
    s.tracks.forEach((t, k) => {
      lines.push(`**TRACK** part:${k + 1} sings:${SINGS[t.sings]} word:${t.word} level:${t.level} pan:${t.pan} transpose:${t.transpose} mute:${t.mute} lift:${t.lift} croon:${t.croon}`);
      for (let b = 0; b < s.bars; b++) {
        const bar = t.steps.slice(b * 16, b * 16 + 16);
        if (bar.some(x => x !== REST)) lines.push(`**BAR** part:${k + 1} bar:${b + 1} steps:${bar.map(x => x === REST ? '.' : x === TIE ? '-' : noteName(x)).join()}`);
      }
    });
    for (let b = 0; b < s.bars; b++) {
      const bar = s.say.slice(b * 16, b * 16 + 16);
      if (bar.some(Boolean)) lines.push(`**LYRIC** bar:${b + 1} words:${bar.map(x => x ? x - 1 : '.').join()}`);
    }
    record(s, s.name.toLowerCase(), [...words].map(w => store.words[w]).filter(Boolean).map(idOf), `A song for four voices, on ${s.bank === 'user' ? 'my words' : 'the built-in words'}.`, lines);
  });
  const first = [...store.sounds, ...store.words.filter(Boolean), ...store.songs][0];
  return [`# ${title}`, '',
    'Sounds, words and songs for the Verbalizer, made in its studio. Values are on the machine lines, which start with a bold kind; everything else is for people. The built-in sounds the words also use are in the Verbalizer\'s `engine/phonemes.ttdb.md`.', '',
    '```mmpdb', 'db_id: ttdb:verbalizer:studio:v1', `db_name: ${JSON.stringify(title)}`, 'coord_increment:', '  lat: 1', '  lon: 1',
    'collision_policy: southeast_step', 'timestamp_kind: unix_utc', 'umwelt:', '  umwelt_id: umwelt:verbalizer:studio:v1', '  role: composer_store',
    '  perspective: "The Verbalizer\'s voice, as its player shapes it."', '  scope: "One player\'s own sounds, a bank of 24 words, and songs."', '  constraints:',
    '    - "SOUND, WORD and STEP lines are as in phonemes.ttdb.md. SONG, TRACK, BAR and LYRIC are the studio\'s."',
    '    - "BAR steps are sixteenths: a note starts one, - holds it, . is a rest. LYRIC gives the word a lead note says, by number."',
    '    - "[ew] conf: 200 tuned by ear, 110 not yet tuned by ear, 90 not heard on the FM-1."',
    '  globe:', '    frame: "vowel_chart"', '    origin: "F1 800 Hz, F2 1500 Hz."',
    '    mapping: "Sounds: lat = (800 - F1) / 10, lon = (1500 - F2) / 10. Words: lat 0, lon = -120 + 10 x number. Songs: lat 86."',
    'cursor_policy:', '  max_preview_chars: 240', '  max_nodes: 24', 'typed_edges:', '  enabled: true', '  syntax: "type>@TARGET_ID"',
    '  note: "uses>: a word is made of that sound, or a song says that word."', '```', '',
    '```cursor', ...(first ? ['selected:', `  - ${idOf(first)}`, 'preview:', `  ${idOf(first)}: ${JSON.stringify(first.id || first.name)}`] : ['selected: []', 'preview: {}']), '```', '', ...out].join('\n');
}

/* Returns { store, problems, notes }. With any problem the store is not to be used. */
function readStore(text) {
  const problems = [], notes = [], lines = text.replace(/\r\n?/g, '\n').split('\n');
  const store = newStore(/^# /.test(lines[0]) ? lines[0].slice(2).trim() : 'My Verbalizer store');
  if (!/^```mmpdb$/m.test(text.replace(/\r/g, ''))) return { store, notes, problems: ['This is not a TTDB: it has no mmpdb block.'] };
  let at = null, r = null, song = null, word = null, ew = false, slots = [], line = 0;
  const bad = m => { if (problems.length < 12) problems.push(`Line ${line}: ${m}`); };
  const num = (f, k, lo, hi) => { const v = Number(f[k]); if (!/^-?\d+$/.test(f[k] || '') || v < lo || v > hi) { bad(`${k} must be ${lo} to ${hi}`); return lo; } return v; };
  const meta = () => ({ at: at.at, created: at.created, updated: at.updated, conf: at.conf, rev: at.rev, note: '' });
  for (const raw of lines) {
    line++;
    let m = /^@LAT(-?\d+)LON(-?\d+) \| created:(\d+) \| updated:(\d+) \| relates:/.exec(raw);
    if (m) { at = { at: [+m[1], +m[2]], created: +m[3], updated: +m[4], conf: 90, rev: 0 }; r = song = word = null; ew = false; continue; }
    if (!at) continue;
    if (raw === '[ew]') { ew = true; continue; }
    if (raw === '[/ew]') { ew = false; continue; }
    if (ew) { m = /^(conf|rev):(\d+)$/.exec(raw); if (m) at[m[1]] = Math.min(+m[2], m[1] === 'conf' ? 255 : 65535); continue; }
    m = /^- \*\*Note:\*\* (.+)$/.exec(raw);
    if (m && r) { r.note = m[1]; continue; }
    m = /^\*\*([A-Z_]+)\*\*((?: [a-z0-9_]+:\S+)+)\s*$/.exec(raw);
    if (!m) continue;
    const kind = m[1], f = Object.fromEntries(m[2].trim().split(' ').map(x => [x.slice(0, x.indexOf(':')), x.slice(x.indexOf(':') + 1)]));
    if (kind === 'SOUND') {
      if (isFactory(f.id)) { notes.push(`${f.id} is a built-in sound, so it was left out.`); continue; }
      if (!/^[A-Z][A-Z0-9]{0,6}$/.test(f.id || '')) { bad('a sound\'s id is 1 to 7 capitals and digits'); continue; }
      if (slots.some(s => s.id === f.id)) { bad(`${f.id} is there twice`); continue; }
      const hz = f.formants === 'keep' ? null : ['f1_hz', 'f2_hz', 'f3_hz', 'f4_hz'].map(k => num(f, k, k === 'f1_hz' ? 20 : 0, 4999));
      r = { id: f.id, hz, voice: num(f, 'voice', 0, 255), aa: num(f, 'aa', 0, 255), fa: num(f, 'fa', 0, 255), ff: num(f, 'ff_hz', 0, 9999), na: num(f, 'na', 0, 255), nf: num(f, 'nf_hz', 0, 4999), ...meta() };
      r.slot = num(f, 'slot', 0, 254); slots.push(r);
    } else if (kind === 'WORD') {
      word = null;
      const n = num(f, 'number', 0, WORDS - 1);
      if (f.values === 'code') { notes.push(`${f.screen} is made by the engine's code, so it was left out.`); continue; }
      if (!/^[A-Z0-9'.-]{1,7}$/.test(f.screen || '')) { bad('a word\'s name is 1 to 7 capitals, digits or - . \''); continue; }
      if (store.words[n]) { bad(`word ${n} is there twice`); continue; }
      r = word = store.words[n] = { name: f.screen, steps: [], ...meta() };
    } else if (kind === 'STEP') {
      if (!word) continue;
      const t = /^(len)?(\d+)$/.exec(f.time || '');
      if (!t || +t[2] > 127) { bad('time is 0 to 127, or len0 to len127'); continue; }
      word.steps.push([f.sound, t[1] ? 1 : 0, +t[2], num(f, 'pitch', -24, 24), line]);
    } else if (kind === 'SONG') {
      if (!/^[A-Z0-9'.-]{1,12}$/.test(f.screen || '')) { bad('a song\'s name is 1 to 12 capitals, digits or - . \''); song = null; continue; }
      if (f.bank !== 'user' && f.bank !== 'factory') bad('bank is user or factory');
      r = song = { ...newSong(f.screen), bank: f.bank === 'user' ? 'user' : 'factory', tempo: num(f, 'tempo', 20, 300), bars: num(f, 'bars', 1, 8), swing: num(f, 'swing', 0, 8), echo: num(f, 'echo', 0, 7), ...meta() };
      store.songs.push(song);
    } else if (song && kind === 'TRACK') {
      const t = song.tracks[num(f, 'part', 1, PARTS) - 1], s = SINGS.indexOf(f.sings);
      if (s < 0) bad('sings is vowel, seven or word');
      Object.assign(t, { sings: Math.max(0, s), word: num(f, 'word', 0, WORDS - 1), level: num(f, 'level', 0, 255), pan: num(f, 'pan', 0, 65535), transpose: num(f, 'transpose', -24, 24), mute: num(f, 'mute', 0, 1), lift: num(f, 'lift', 0, 64), croon: num(f, 'croon', 0, 255) });
    } else if (song && kind === 'BAR') {
      const t = song.tracks[num(f, 'part', 1, PARTS) - 1], b = num(f, 'bar', 1, 8) - 1, s = (f.steps || '').split(',');
      if (s.length !== 16) { bad('a bar has 16 steps'); continue; }
      s.forEach((x, k) => { const n = x === '.' ? REST : x === '-' ? TIE : noteNumber(x); if (n !== REST && n !== TIE && (n < NOTE_LOW || n > NOTE_HIGH)) bad(`${x} is not a note from ${noteName(NOTE_LOW)} to ${noteName(NOTE_HIGH)}`); else t.steps[b * 16 + k] = n; });
    } else if (song && kind === 'LYRIC') {
      const b = num(f, 'bar', 1, 8) - 1, s = (f.words || '').split(',');
      if (s.length !== 16) { bad('a lyric line has 16 places'); continue; }
      s.forEach((x, k) => { if (x === '.') return; if (!/^\d+$/.test(x) || +x >= WORDS) bad(`${x} is not a word's number`); else song.say[b * 16 + k] = +x + 1; });
    }
  }
  store.sounds = slots.sort((a, b) => a.slot - b.slot);
  store.sounds.forEach(s => delete s.slot);
  if (store.sounds.length > OWN_SOUNDS) problems.push(`There are ${store.sounds.length} sounds; a store holds ${OWN_SOUNDS}.`);
  for (const w of store.words) if (w) w.steps = w.steps.map(([id, l, t, p, at]) => { line = at; if (!soundOf(store, id)) bad(`there is no sound ${id}`); return [id, l, t, p]; });
  return { store, problems, notes };
}

/* Add another store's things to this one, in the free places. Returns what did not fit. */
function mergeStore(into, from) {
  const left = [], ids = {}, places = {}, plain = r => ({ ...r, at: null });
  for (const s of from.sounds) {
    const same = into.sounds.find(x => x.id === s.id && ['voice', 'aa', 'fa', 'ff', 'na', 'nf'].every(k => x[k] === s[k]) && String(x.hz) === String(s.hz));
    if (same) { ids[s.id] = s.id; continue; }
    if (into.sounds.length >= OWN_SOUNDS) { left.push(s.id); continue; }
    let id = s.id;
    for (let k = 2; soundOf(into, id); k++) id = s.id.slice(0, 6 - String(k).length + 1) + k;
    ids[s.id] = id; into.sounds.push({ ...plain(s), id });
  }
  from.words.forEach((w, i) => {
    if (!w) return;
    const steps = w.steps.map(([id, ...rest]) => [ids[id] || id, ...rest]);
    if (steps.some(([id]) => !soundOf(into, id))) { left.push(w.name); return; }
    let n = into.words.findIndex(x => x && x.name === w.name && JSON.stringify(x.steps) === JSON.stringify(steps));
    if (n < 0) n = into.words[i] ? into.words.indexOf(null) : i;
    if (n < 0) { left.push(w.name); return; }
    places[i] = n;
    if (!into.words[n]) into.words[n] = { ...plain(w), steps };
  });
  for (const s of from.songs) {
    const song = { ...plain(s), tracks: s.tracks.map(t => ({ ...t, steps: [...t.steps] })), say: [...s.say] };
    if (song.bank === 'user') {
      song.tracks.forEach(t => { if (t.word in places) t.word = places[t.word]; });
      song.say = song.say.map(w => w && w - 1 in places ? places[w - 1] + 1 : w);
    }
    into.songs.push(song);
  }
  return left;
}

/* The store the site opens with. Its sounds and tune are examples, not tuned by ear. */
function exampleStore() {
  const st = newStore('My Verbalizer store'), snd = (id, hz, voice, aa, fa, ff, na = 0, nf = 0) => st.sounds.push({ id, hz, voice, aa, fa, ff, na, nf, conf: 90, note: 'An example.' });
  snd('AW', [600, 900, 2450, 3500], 24, 0, 0, 0);
  snd('ER', [480, 1350, 1650, 3200], 26, 0, 0, 0);
  snd('K', null, 0, 0, 20, 2000);
  snd('P', null, 0, 6, 14, 900);
  snd('GHOST', [520, 1450, 2500, 3500], 8, 24, 0, 0);
  const w = (i, name, text) => st.words[i] = { name, steps: readSteps(st, text).steps, conf: 90, note: 'An example.' };
  w(0, 'TOOT', 'T OO T'); w(1, 'EYE', 'AH IH-1'); w(2, 'SING', 'S IH NG'); w(3, 'MOON', 'M OO N-2');
  w(4, 'LOOK', 'L UH K'); w(5, 'BOO', 'GHOST GHOST OO-2'); w(6, 'POP', 'P AW P'); w(7, 'TO', 'T OO');
  w(8, 'ME', 'M EE'); w(9, 'THE', 'D UH'); w(10, 'HUM', 'M');
  st.words[10].steps[1] = ['M', 1, 60, 0];
  const s = newSong('TOOT-TOOT');
  Object.assign(s, { bank: 'user', tempo: 104, bars: 4, echo: 3, conf: 90, note: 'An example: a small round for the eye.' });
  const roots = [45, 41, 43, 40], thirds = [60, 60, 59, 56], fifths = [64, 65, 62, 59];
  [6, 0, 0, 0].forEach((x, i) => s.tracks[i].word = x);
  Object.assign(s.tracks[1], { word: 10, level: 170 }); Object.assign(s.tracks[2], { word: 10, level: 170 });
  Object.assign(s.tracks[3], { word: 2, croon: 4 });
  for (let b = 0; b < 4; b++) {
    const a = b * 16, W = (t, at, len, n) => writeNote(s.tracks[t].steps, null, 64, a + at, len, n);
    W(0, 0, 3, roots[b]); W(0, 6, 2, roots[b]); W(0, 8, 3, roots[b] + 7); W(0, 14, 2, roots[b] + 12);
    W(1, 4, 8, thirds[b]); W(2, 4, 8, fifths[b]);
  }
  [[0, 3, 69, 0], [4, 3, 69, 0], [8, 2, 72, 2], [10, 2, 71, 7], [12, 4, 69, 8], [16, 4, 65, 4], [20, 2, 67, 9], [22, 6, 69, 3], [32, 3, 67, 0], [36, 3, 67, 0], [40, 2, 71, 2], [42, 2, 69, 7], [44, 4, 67, 8], [48, 3, 64, 5], [52, 3, 68, 5], [56, 7, 71, 1]]
    .forEach(([at, len, n, word]) => writeNote(s.tracks[LEAD].steps, s.say, 64, at, len, n, word + 1));
  st.songs.push(s);
  return st;
}

/* "T OO N-2": sounds by name, each with how far its pitch falls or rises, given
 * usual lengths. A vowel glides in and then holds; T and K get their silence. */
function readSteps(store, text) {
  const steps = [], bad = [];
  for (const token of text.trim().toUpperCase().split(/[\s,]+/).filter(Boolean)) {
    const m = /^([A-Z][A-Z0-9]*)([+-]\d{1,2})?$/.exec(token), s = m && soundOf(store, m[1]);
    if (!s || Math.abs(+(m[2] || 0)) > 24) { bad.push(token); continue; }
    const p = +(m[2] || 0), id = s.id, vowel = s.voice >= 20 && !s.fa && !s.na;
    if (!s.hz && s.fa) steps.push(['QUIET', 0, steps.length ? 30 : 10, p], [id, 0, 8, p], ['QUIET', 0, 15, p]);
    else if (id === 'QUIET') steps.push([id, 0, 30, p]);
    else if (vowel) steps.push([id, 1, steps.length ? 25 : 8, p], [id, 1, 45, p]);
    else if (s.na) steps.push([id, 0, 40, p], [id, 0, 45, p]);
    else steps.push([id, 0, 30, p], ...(s.fa ? [[id, 0, 45, p]] : []));
  }
  return { steps, bad };
}
