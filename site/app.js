/* SPDX-License-Identifier: MIT */
/*
 * The studio's page. One store (store.js) is the state; every change goes
 * through change(), which keeps the undo steps, the copy in this browser and
 * the engine up to date. draw() writes the page shown from the store.
 */
{
const $ = s => document.querySelector(s), KEEP = 'verbalizer-studio:store';
const esc = s => String(s).replace(/[&<>"']/g, c => `&#${c.charCodeAt(0)};`);
const clamp = (v, lo, hi) => Math.max(lo, Math.min(hi, v));
const PARTS_NAMES = ['Bass', 'Left', 'Right', 'Lead'];
/* as firmware/fm1_verbalizer_ui.c names them */
const TEMPLATES = [
  ['SHANTY', 'BOSUN TIDE ANCHOR HARBOR GALE LANTERN', 'DRIFT CAPSTAN JIG HAUL STORM'],
  ['LOUNGE', 'MOON VELVET SMOKE NEON MARTINI RAIN', 'STRAIGHT EASY SWING SHUFFLE HARD'],
  ['CHIP', 'LEVEL-1 CASTLE SPACE BOSS VICTORY PIXEL', 'BLIP ARP BOUNCE SHUFFLE TURBO'],
  ['FOLK', 'CABIN RAILWAY RAGTIME HOLLOW GOSPEL SWEETIE', 'PORCH RADIO HOEDOWN TRAIN REEL'],
  ['WEAVE', 'WARP WEFT SHUTTLE LOOM SKEIN QUILT', 'THREAD BRAID SWAY KNOT LACE']];

let store, page = 'songs', octave = 0, undo = [], redo = [], lastKey = '', lastAt = 0, saveOk = true;
const at = { sound: 'AW', word: 0, step: 0, song: 0, part: LEAD, note: -1, length: 40, len: 2, scroll: null };
let playing = false, recording = false, tick = -1, auditions = 0;

/* ---- the state ---- */
const load = text => { try { return readStore(text); } catch (e) { return { problems: ['This file could not be read: ' + e.message], notes: [] }; } };
function keep() { try { localStorage.setItem(KEEP, writeStore(store)); saveOk = true; } catch { saveOk = false; } }
function change(fn, key = '') {
  const now = Date.now(), before = JSON.stringify(store);
  fn(store);
  if (JSON.stringify(store) === before) return;
  if (!key || key !== lastKey || now - lastAt > 1500) { undo.push(before); if (undo.length > 100) undo.shift(); }
  redo = []; lastKey = key; lastAt = now;
  after();
}
function after() { keep(); sendBank(); sendSong(); buttons(); }
function step(from, to) {
  if (!from.length) return;
  to.push(JSON.stringify(store)); store = JSON.parse(from.pop()); lastKey = '';
  at.song = clamp(at.song, 0, Math.max(0, store.songs.length - 1)); at.note = -1; at.step = 0;
  after(); draw();
}
function buttons() { $('#undo').disabled = !undo.length; $('#redo').disabled = !redo.length; }
const touch = r => { r.updated = Math.floor(Date.now() / 1000); r.rev = Math.min(65535, (r.rev || 0) + 1); };
let sayTimer;
function say(text, bad) { const s = $('#say'); s.textContent = text; s.className = bad ? 'err' : ''; clearTimeout(sayTimer); if (!bad) sayTimer = setTimeout(() => s.textContent = '', 9000); }

/* ---- the engine ---- */
const song = () => store.songs[at.song];
const call = (...list) => audio.send({ call: list });
function sendBank() { const bytes = packBank(store); audio.send({ bytes, call: [['bank_load', bytes.length]] }); }
function sendSong() {
  const s = song(); if (!s || page !== 'songs') return;
  audio.send({ bytes: songBytes(s), call: [['bank_select', s.bank === 'user' ? 1 : 0], ['song'], ['key_part', at.part]] });
}
function soundPots(s) {
  const f = s.hz ? s.hz.map(units) : [25, 76, 128, 179];
  return [s.aa, f[3], f[2], f[0], f[1], 136, 10, Math.min(255, s.voice * 3), 0, 0, s.fa, 0, 0, units2(s.ff), s.na, units(s.nf)].map((v, i) => ['pot', i, v]);
}
/* What the keys play belongs to the page shown. */
function sendPage() {
  if (page === 'sounds') call(['key_part', -1], ['mode', 2], ...soundPots(soundOf(store, at.sound)));
  else if (page === 'words') call(['key_part', -1], ['bank_select', 1], ['mode', 0], ['pot', 0, at.word * 10 + 5], ['pot', 1, at.length]);
  else if (page === 'songs') sendSong();
}
function play(on) {
  const s = song(); audio.start();
  if (on && s) { audio.send({ bytes: songBytes(s), call: [['bank_select', s.bank === 'user' ? 1 : 0], ['play'], ['key_part', at.part]] }); playing = true; }
  else { call(['stop']); playing = false; tick = -1; }
  const b = $('#play'); if (b) { b.textContent = playing ? 'Stop' : 'Play'; b.setAttribute('aria-pressed', playing); }
  roll();
}
audio.onTick = t => { if (!playing) return; tick = t; roll(); };

/* ---- keys: the screen's, the computer's, MIDI's ---- */
const held = new Map(), recNotes = new Map();
function noteOn(n, v = 100) {
  if (n < 20 || n > 83) return;
  audio.start();
  if (!held.has(n)) { held.set(n, 1); call(['midi', 0x90, n, v]); light(n, true); }
  if (recording && playing && tick >= 0 && song() && n >= NOTE_LOW && n <= NOTE_HIGH) recNotes.set(n, Math.round(tick / 6) % (song().bars * 16));
}
function noteOff(n) {
  if (!held.delete(n)) return;
  call(['midi', 0x80, n, 0]); light(n, false);
  if (!recNotes.has(n)) return;
  const start = recNotes.get(n), s = song(); recNotes.delete(n);
  if (!s || tick < 0) return;
  const end = s.bars * 16, len = ((Math.round(tick / 6) - start) % end + end) % end || 1;
  change(() => { const t = s.tracks[at.part]; writeNote(t.steps, at.part === LEAD ? s.say : null, end, start, len, n); touch(s); });
  roll();
}
const light = (n, on) => $(`#keys b[data-n="${n}"]`)?.classList.toggle('on', on);
const allOff = () => [...held.keys()].forEach(noteOff);
function drawKeys() {
  const low = 48 + 12 * octave, count = innerWidth < 600 ? 13 : 25, white = [], out = [];
  for (let n = low; n < low + count; n++) if (![1, 3, 6, 8, 10].includes(n % 12)) white.push(n);
  const w = 100 / white.length;
  for (let n = low; n < low + count; n++) {
    const black = !white.includes(n), i = white.filter(x => x < n).length;
    out.push(`<b data-n="${n}" class="${black ? 'k' : ''}" style="left:${black ? i * w - w * .3 : i * w}%;width:${black ? w * .6 : w}%">${n % 12 ? '' : noteName(n)}</b>`);
  }
  $('#keys').innerHTML = out.join('');
  $('#down').disabled = octave <= -2; $('#up').disabled = octave >= 1;
}
const fingers = new Map(), keyAt = e => +(document.elementFromPoint(e.clientX, e.clientY)?.closest?.('#keys b')?.dataset.n || 0);
$('#keys').addEventListener('pointerdown', e => { e.preventDefault(); const n = keyAt(e); if (n) { fingers.set(e.pointerId, n); noteOn(n); } });
addEventListener('pointermove', e => { if (!fingers.has(e.pointerId)) return; const n = keyAt(e), was = fingers.get(e.pointerId); if (n !== was) { noteOff(was); fingers.set(e.pointerId, n); if (n) noteOn(n); } });
for (const x of ['pointerup', 'pointercancel']) addEventListener(x, e => { if (fingers.has(e.pointerId)) { noteOff(fingers.get(e.pointerId)); fingers.delete(e.pointerId); } });
const LOW_KEYS = 'KeyZ KeyS KeyX KeyD KeyC KeyV KeyG KeyB KeyH KeyN KeyJ KeyM'.split(' '), HIGH_KEYS = 'KeyQ Digit2 KeyW Digit3 KeyE KeyR Digit5 KeyT Digit6 KeyY Digit7 KeyU KeyI'.split(' ');
const typed = new Map(), writing = e => /^(TEXTAREA|SELECT)$/.test(e.target.tagName) || (e.target.tagName === 'INPUT' && e.target.type === 'text');
addEventListener('keydown', e => {
  if ($('#ask').open) return;
  if ((e.ctrlKey || e.metaKey) && e.code === 'KeyZ' && !writing(e)) { e.preventDefault(); e.shiftKey ? step(redo, undo) : step(undo, redo); return; }
  if (e.ctrlKey || e.metaKey || e.altKey || writing(e)) return;
  if (e.code === 'Space' && page === 'songs' && e.target.tagName !== 'BUTTON') { e.preventDefault(); play(!playing); return; }
  if ((e.key === 'Delete' || e.key === 'Backspace') && page === 'songs') { removeNote(); return; }
  if (/^Arrow/.test(e.key) && page === 'songs' && at.note >= 0 && !/^(INPUT|A)$/.test(e.target.tagName)) { e.preventDefault(); nudge(e.key); return; }
  const i = LOW_KEYS.indexOf(e.code), k = HIGH_KEYS.indexOf(e.code);
  if (e.repeat || typed.has(e.code) || (i < 0 && k < 0)) return;
  const n = 48 + 12 * octave + (i >= 0 ? i : 12 + k); typed.set(e.code, n); noteOn(n);
});
addEventListener('keyup', e => { if (typed.has(e.code)) { noteOff(typed.get(e.code)); typed.delete(e.code); } });
addEventListener('blur', () => { typed.clear(); allOff(); });
$('#down').onclick = () => { allOff(); octave--; drawKeys(); };
$('#up').onclick = () => { allOff(); octave++; drawKeys(); };
$('#midi').onclick = async () => {
  audio.start();
  if (!navigator.requestMIDIAccess) return say('This browser has no Web MIDI. Chrome and Edge do.', true);
  try {
    const m = await navigator.requestMIDIAccess(), hook = () => {
      const names = []; m.inputs.forEach(i => { names.push(i.name); i.onmidimessage = ({ data: [s, a, b] }) => {
        const k = s & 0xF0;
        if (k === 0x90 && b) noteOn(a, b); else if (k === 0x80 || k === 0x90) noteOff(a);
        else if (k === 0xE0 || (k === 0xB0 && (a === 1 || a === 64))) call(['midi', k, a, b]);
      }; });
      $('#midi').setAttribute('aria-pressed', names.length > 0);
      say(names.length ? 'Listening to ' + names.join(', ') + '.' : 'No MIDI keyboard found. Plug one in and it will be picked up.');
    };
    m.onstatechange = hook; hook();
  } catch { say('The browser did not allow MIDI here. It works when the studio is opened from its own web address.', true); }
};
/* Hear something briefly, at middle C or thereabouts. */
function audition(n = 57, ms = 500) { const id = ++auditions; allOff(); noteOn(n); setTimeout(() => { if (id === auditions) noteOff(n); }, ms); }

/* ---- parts of pages ---- */
const range = (k, label, v, lo, hi, show, more = '') => `<label for="f-${k}">${label}<output>${esc(show(v))}</output><input type="range" id="f-${k}" data-k="${k}" min="${lo}" max="${hi}" value="${v}" ${more}></label>`;
const options = (list, v) => list.map(([val, t]) => `<option value="${esc(val)}"${String(val) === String(v) ? ' selected' : ''}>${esc(t)}</option>`).join('');
const select = (k, label, list, v) => `<label for="f-${k}">${label}<select id="f-${k}" data-k="${k}">${options(list, v)}</select></label>`;
const textBox = (k, label, v, max) => `<label for="f-${k}">${label}<input type="text" id="f-${k}" data-k="${k}" value="${esc(v)}" maxlength="${max}" autocomplete="off" spellcheck="false"></label>`;
const ear = r => select('conf', 'How settled is it?', [[90, 'Not heard on the FM-1 yet'], [110, 'Heard, still rough'], [200, 'Tuned by ear']], [90, 110, 200].includes(r.conf) ? r.conf : r.conf > 150 ? 200 : 90);
const plain = v => v, hzOf = v => v + ' Hz';
const wordName = (bank, n) => bank === 'user' ? store.words[n] ? store.words[n].name : `${n} (empty)` : FACTORY.words[n].name;
const wordList = bank => Array.from({ length: WORDS }, (_, n) => [n, wordName(bank, n)]);

/* ---- sounds ---- */
const fx = hz => 100 * (2700 - hz) / 2200, fy = hz => 100 * (hz - 180) / 720;
function drawSounds() {
  if (!soundOf(store, at.sound)) at.sound = 'AH';
  const s = soundOf(store, at.sound), own = store.sounds.includes(s), off = own ? '' : 'disabled';
  const item = (x, mine) => `<button data-do="sound" data-v="${x.id}" aria-pressed="${x === s}">${x.id}<small>${mine ? x.fa ? 'hiss' : x.na ? 'nasal' : x.voice ? 'voice' : 'breath' : esc(x.title)}</small></button>`;
  $('#page').innerHTML = `<h2>${own ? '' : 'Built-in: '}${s.id}</h2>
  <p class="dim">${own ? 'Drag the red point: across for the tongue, down to open the jaw. Hold a key below to hear it change as you go.' : 'Built-in sounds stay as they are. Make a copy to change one.'}</p>
  <div class="cols"><div><div class="list">${store.sounds.map(x => item(x, 1)).join('')}</div>
    <div class="row" style="margin:10px 0 18px"><button data-do="new-sound">New sound</button></div>
    <details ${own ? '' : 'open'}><summary>Built-in sounds</summary><div class="list" style="margin-top:8px">${FACTORY.sounds.map(x => item(x)).join('')}</div></details></div>
  <div><svg id="chart" aria-label="Vowel chart"></svg>
    <div class="grid">${s.hz ? range('hz0', 'Jaw (F1)', s.hz[0], 180, 900, hzOf, off) + range('hz1', 'Tongue (F2)', s.hz[1], 500, 2700, hzOf, off) + range('hz2', 'F3', s.hz[2], 1200, 3600, hzOf, off) + range('hz3', 'F4', s.hz[3], 2400, 4900, hzOf, off) : '<p class="dim">This sound leaves the mouth where the one before put it.</p>'}
      ${range('voice', 'Voice', s.voice, 0, 60, plain, off)}${range('aa', 'Breath', s.aa, 0, 60, plain, off)}
      ${range('fa', 'Hiss', s.fa, 0, 40, plain, off)}${range('ff', 'Hiss pitch', s.ff, 0, 9500, hzOf, off + ' step="50"')}
      ${range('na', 'Nose', s.na, 0, 255, plain, off)}${range('nf', 'Nose pitch', s.nf, 0, 4900, hzOf, off + ' step="50"')}</div>
    <div class="bar">${own ? textBox('id', 'Name', s.id, 7) + ear(s) : ''}<button class="go" data-do="hear">Hear it</button><button data-do="copy-sound">Make a copy</button>${own ? `<button data-do="keep-mouth">${s.hz ? 'Leave the mouth where it is' : 'Give it a mouth shape'}</button><button data-do="drop-sound">Delete</button>` : ''}</div></div></div>`;
  chart();
}
function chart() {
  const svg = $('#chart'); if (!svg) return;
  const s = soundOf(store, at.sound), own = store.sounds.includes(s), W = svg.clientWidth, H = svg.clientHeight, X = hz => fx(hz) * W / 100, Y = hz => fy(hz) * H / 100;
  const dot = (x, mine) => `<circle cx="${X(x.hz[1])}" cy="${Y(x.hz[0])}" r="${mine ? 7 : 5}" fill="${mine ? '#ff8a80' : '#1f8a1f'}"/><text x="${X(x.hz[1]) + 10}" y="${Y(x.hz[0]) + 6}">${x.id}</text>`;
  svg.innerHTML = [300, 500, 700].map(h => `<line x1="0" x2="${W}" y1="${Y(h)}" y2="${Y(h)}" stroke="#0f3d0f"/>`).join('') + [1000, 1500, 2000, 2500].map(h => `<line y1="0" y2="${H}" x1="${X(h)}" x2="${X(h)}" stroke="#0f3d0f"/>`).join('') +
    `<text x="10" y="22">tongue forward</text><text x="${W - 10}" y="22" text-anchor="end">tongue back</text><text x="10" y="${H - 12}">jaw open</text>` +
    FACTORY.sounds.filter(x => x.hz && x.voice >= 20 && !x.na && x !== s).map(x => dot(x)).join('') + store.sounds.filter(x => x.hz && x !== s).map(x => dot(x, 1)).join('') +
    (s.hz ? `<circle cx="${X(s.hz[1])}" cy="${Y(s.hz[0])}" r="17" fill="${own ? '#f00' : '#3f3'}" stroke="#fff" stroke-width="4"/><circle cx="${X(s.hz[1])}" cy="${Y(s.hz[0])}" r="7"/><text x="${X(s.hz[1]) + 24}" y="${Y(s.hz[0]) + 7}" style="fill:#fff;font-size:28px">${s.id}</text>` : '');
}
function dragSound(e) {
  const s = store.sounds.find(x => x.id === at.sound); if (!s || !s.hz) return;
  const b = $('#chart').getBoundingClientRect();
  change(() => {
    s.hz[1] = Math.round(clamp(2700 - 2200 * (e.clientX - b.left) / b.width, 500, 2700));
    s.hz[0] = Math.round(clamp(180 + 720 * (e.clientY - b.top) / b.height, 180, 900));
    touch(s);
  }, 'drag');
  for (const k of [0, 1]) { const i = $('#f-hz' + k); i.value = s.hz[k]; i.previousElementSibling.textContent = s.hz[k] + ' Hz'; }
  chart(); sendPage();
}
const freeId = base => { let id = base.slice(0, 5); for (let k = 2; soundOf(store, id); k++) id = base.slice(0, 5) + k; return id; };
function addSound(from, base) {
  if (store.sounds.length >= OWN_SOUNDS) return say(`A store holds ${OWN_SOUNDS} sounds. Delete one first.`, true);
  const id = freeId(base);
  change(st => st.sounds.push({ id, hz: from.hz && [...from.hz], voice: from.voice, aa: from.aa, fa: from.fa, ff: from.ff, na: from.na, nf: from.nf, conf: 90, note: '' }));
  at.sound = id; draw(); sendPage();
}

/* ---- words ---- */
function drawWords() {
  const w = store.words[at.word]; if (w) at.step = clamp(at.step, 0, Math.max(0, w.steps.length - 1));
  const frames = w ? framesOf(store, w) : 0, ms = w ? w.steps.reduce((a, s) => a + stepMs(s), 0) : 0, st = w && w.steps[at.step];
  const scale = clamp(780 / (ms || 1), .3, 2.4);
  const sounds = [...store.sounds, ...FACTORY.sounds].map(s => [s.id, s.id + (store.sounds.includes(s) ? ' (mine)' : '')]);
  $('#page').innerHTML = `<h2>My words</h2><p class="dim">A bank of 24, switched in beside the built-in one. Each word keeps its place on the FM-1's WORD knob.</p>
  <div class="cols"><div class="list">${store.words.map((x, i) => `<button data-do="word" data-v="${i}" aria-pressed="${i === at.word}">${x ? esc(x.name) : '<span class="dim">empty</span>'}<small>${i}</small></button>`).join('')}</div>
  <div>${w ? `<div class="bar" style="margin-top:0">${textBox('wname', 'Name', w.name, 7)}${ear(w)}<button class="go" data-do="hear-word">Say it</button><button data-do="copy-word">Duplicate</button><button data-do="drop-word">Delete</button></div>
    <div class="steps">${w.steps.map((s, i) => { const x = soundOf(store, s[0]) || {}; return `<button data-do="step" data-v="${i}" aria-pressed="${i === at.step}" class="${s[0] === 'QUIET' ? 'hush' : x.fa || (x.aa && !x.voice) ? 'hiss' : ''}" style="width:${Math.max(16, stepMs(s) * scale)}px;transform:translateY(${-clamp(s[3], -12, 12) * 4}px)" title="${s[0]}, ${Math.round(stepMs(s))} ms">${s[0] === 'QUIET' ? '·' : s[0]}</button>`; }).join('') || '<span class="dim">No sounds yet. Write some below.</span>'}</div>
    <p class="${frames > MAX_FRAMES ? 'err' : 'dim'}" style="margin-top:6px">${Math.round(ms)} ms. ${frames > MAX_FRAMES ? `Too long: it needs ${frames} moves of the mouth and a voice holds ${MAX_FRAMES}, so the end will be cut.` : `${frames} of ${MAX_FRAMES} moves of the mouth.`}</p>
    ${st ? `<div class="grid">${select('ssound', 'Sound', sounds, st[0])}${range('stime', 'Time', st[2], 1, 127, () => Math.round(stepMs(st)) + ' ms')}${range('spitch', 'Pitch', st[3], -12, 12, v => (v > 0 ? '+' : '') + v)}
      <label><input type="checkbox" id="f-slen" data-k="slen" ${st[1] ? 'checked' : ''}>Stretches with the note</label></div>
      <div class="row"><button data-do="s-left">Move left</button><button data-do="s-right">Move right</button><button data-do="s-add">Add after</button><button data-do="s-drop">Remove</button></div>` : ''}` : `<p>Place ${at.word} is empty.</p>`}
    <h3 style="margin-top:26px">Write it in sounds</h3>
    <div class="bar" style="margin-top:0"><label for="spell" style="flex:1 1 280px">Such as M OO N-2<input type="text" id="spell" autocomplete="off" spellcheck="false" placeholder="M OO N-2"></label><button data-do="spell">${w ? 'Replace the word' : 'Make the word'}</button></div>
    <p class="dim">A number after a sound moves its pitch in semitones. The names are those on the Sounds page.</p>
    <div class="bar">${select('from', 'Or start from a built-in word', [['', 'Choose one'], ...FACTORY.words.map((x, i) => [i, x.name]).slice(1)], '')}${range('length', 'LENGTH knob', at.length, 0, 255, plain)}</div></div></div>`;
}
const freeName = () => { let k = 1; while (store.words.some(w => w && w.name === 'WORD' + k)) k++; return 'WORD' + k; };
function setWord(steps, name) {
  change(st => { const w = st.words[at.word]; if (w) { w.steps = steps; touch(w); } else st.words[at.word] = { name: name || freeName(), steps, conf: 90, note: '' }; });
  at.step = 0; draw(); sendPage(); audition();
}
const editStep = (fn, key) => change(() => { const w = store.words[at.word]; fn(w); touch(w); }, key);

/* ---- songs ---- */
const CELL = 15, ROW = 12, TOP = 20, FOOT = 26, SIDE = 40;
function drawSongs() {
  const s = song();
  $('#page').innerHTML = `<div class="bar" style="margin-top:0">${store.songs.length ? select('song', 'Song', store.songs.map((x, i) => [i, x.name]), at.song) : '<h2>No songs yet</h2>'}
    ${s ? `<button class="go" id="play" data-do="play" aria-pressed="${playing}">${playing ? 'Stop' : 'Play'}</button><button class="rec" data-do="rec" aria-pressed="${recording}">Record</button>` : ''}
    <button data-do="template">New from a built-in song</button><button data-do="new-song">New, empty</button>${s ? `<button data-do="copy-song">Duplicate</button><button data-do="wav">Download WAV</button><button data-do="drop-song">Delete</button>` : ''}</div>
  ${s ? `<div class="roll" id="roll" tabindex="0" aria-label="Piano roll"><canvas id="cv"></canvas><i id="size"></i></div>
    <div class="bar" id="notebar"></div>
    <div class="tracks">${s.tracks.map((t, i) => `<div class="track ${i === at.part ? 'on' : ''}"><button data-do="part" data-v="${i}" aria-pressed="${i === at.part}">${PARTS_NAMES[i]}</button>
      <select id="f-sings${i}" data-k="sings" data-p="${i}" aria-label="${PARTS_NAMES[i]} sings">${options([[2, 'Word'], [0, 'Vowel'], [1, 'Seven']], t.sings)}</select>
      <select id="f-tword${i}" data-k="tword" data-p="${i}" aria-label="${PARTS_NAMES[i]} word" ${t.sings === 2 ? '' : 'disabled'}>${options(wordList(s.bank), t.word)}</select>
      <label>Level<input type="range" id="f-level${i}" data-k="level" data-p="${i}" min="0" max="255" value="${t.level}"></label>
      <label>Left to right<input type="range" id="f-pan${i}" data-k="pan" data-p="${i}" min="0" max="65535" step="1024" value="${t.pan}"></label>
      <button data-do="mute" data-v="${i}" aria-pressed="${!!t.mute}">Mute</button></div>`).join('')}</div>
    <div class="grid">${textBox('sname', 'Name', s.name, 12)}${select('bank', 'Words from', [['factory', 'The built-in bank'], ['user', 'My bank']], s.bank)}
      ${select('bars', 'Bars', [1, 2, 3, 4, 5, 6, 7, 8].map(x => [x, x]), s.bars)}${range('tempo', 'Tempo', s.tempo, 40, 220, v => v + ' BPM')}${range('swing', 'Swing', s.swing, 0, 8, v => v ? v === '4' || v === 4 ? 'triplet' : v : 'straight')}${range('echo', 'Echo', s.echo, 0, 7, v => +v || 'off')}
      ${range('transpose', PARTS_NAMES[at.part] + ' transpose', s.tracks[at.part].transpose, -24, 24, v => (v > 0 ? '+' : '') + v)}${range('croon', PARTS_NAMES[at.part] + ' vibrato', s.tracks[at.part].croon & 127, 0, 24, v => +v || 'off')}
      <label><input type="checkbox" id="f-slide" data-k="slide" ${s.tracks[at.part].croon & 128 ? 'checked' : ''}>${PARTS_NAMES[at.part]} slides into notes</label>${ear(s)}</div>` : ''}`;
  if (!s) return;
  const r = $('#roll');
  r.onscroll = () => { at.scroll = [r.scrollLeft, r.scrollTop]; roll(); };
  if (!at.scroll) { const n = notesOf(s.tracks[at.part].steps, s.bars), mid = n.length ? n.reduce((a, x) => a + x.n, 0) / n.length : 60; at.scroll = [0, (NOTE_HIGH - mid) * ROW - r.clientHeight / 2 + TOP]; }
  roll(); [r.scrollLeft, r.scrollTop] = at.scroll; roll(); noteBar();
}
function noteBar() {
  const s = song(), box = $('#notebar'); if (!box || !s) return;
  const n = notesOf(s.tracks[at.part].steps, s.bars).find(x => x.at === at.note);
  box.innerHTML = n ? `<span style="font:28px/44px var(--big);color:var(--hot)">${noteName(n.n)}</span>
    ${at.part === LEAD && s.tracks[LEAD].sings === 2 ? select('lyric', 'Says', [[0, `the track's word`], ...wordList(s.bank).map(([v, t]) => [v + 1, t])], s.say[n.at]) : ''}
    <button data-do="shorter">Shorter</button><button data-do="longer">Longer</button><button data-do="drop-note">Delete note</button><small>Arrow keys move it.</small>`
    : `<p class="dim">Click in the grid to add a note, and drag to make it longer. Drag a note to move it.${at.part === LEAD ? ' Each lead note can say its own word.' : ''}</p>`;
}
/* The roll draws only what is in view, on a canvas that stays put while its frame scrolls. */
function roll() {
  const box = $('#roll'), cv = $('#cv'), s = song(); if (!box || !cv || !s) return;
  const W = box.clientWidth, H = box.clientHeight, dpr = devicePixelRatio || 1, end = s.bars * 16, cell = Math.max(CELL, (W - SIDE) / end), rows = NOTE_HIGH - NOTE_LOW + 1;
  $('#size').style.cssText = `width:${SIDE + end * cell}px;height:${TOP + rows * ROW + FOOT}px`;
  if (cv.width !== Math.round(W * dpr) || cv.height !== Math.round(H * dpr)) { cv.width = Math.round(W * dpr); cv.height = Math.round(H * dpr); cv.style.width = W + 'px'; cv.style.height = H + 'px'; }
  if (playing && tick >= 0) { const x = tick / 6 * cell - box.scrollLeft; if (x < 0 || x > W - SIDE - 20) box.scrollLeft = Math.max(0, tick / 6 * cell - 40); }
  const g = cv.getContext('2d'), X = k => SIDE + k * cell - box.scrollLeft, Y = n => TOP + (NOTE_HIGH - n) * ROW - box.scrollTop;
  g.setTransform(dpr, 0, 0, dpr, 0, 0); g.fillStyle = '#000'; g.fillRect(0, 0, W, H);
  for (let n = NOTE_LOW; n <= NOTE_HIGH; n++) { const y = Y(n); if (y < -ROW || y > H) continue; if (![1, 3, 6, 8, 10].includes(n % 12)) { g.fillStyle = '#071c07'; g.fillRect(SIDE, y, W, ROW - 1); } }
  for (let k = 0; k <= end; k++) { const x = X(k); if (x < SIDE - 1 || x > W) continue; g.fillStyle = k % 16 ? k % 4 ? '#0a260a' : '#125012' : '#2aa02a'; g.fillRect(x, TOP, 1, H); }
  g.font = '18px VT323,monospace'; g.textBaseline = 'middle';
  s.tracks.map((t, i) => [t, i]).sort((a, b) => (a[1] === at.part) - (b[1] === at.part)).forEach(([t, i]) => {
    const mine = i === at.part;
    for (const n of notesOf(t.steps, s.bars)) {
      const x = X(n.at), y = Y(n.n), w = n.len * cell - 1; if (x + w < SIDE || x > W) continue;
      g.fillStyle = !mine ? '#1a6a1a' : n.at === at.note ? '#ff3b30' : '#33ff33'; g.fillRect(x, y, w, ROW - 1);
      if (mine && t.sings === 2 && H - FOOT > 0) { g.save(); g.beginPath(); g.rect(Math.max(SIDE, x), y - 16, Math.max(w, 60), 16); g.clip(); g.fillStyle = '#d3ffd3'; g.fillText(wordName(s.bank, i === LEAD && s.say[n.at] ? s.say[n.at] - 1 : t.word), x, y - 7); g.restore(); }
    }
  });
  if (tick >= 0) { g.fillStyle = '#ff3b30'; g.fillRect(X(tick / 6), TOP, 2, H); }
  g.fillStyle = '#000'; g.fillRect(0, 0, SIDE, H); g.fillRect(0, 0, W, TOP);
  for (let n = NOTE_LOW; n <= NOTE_HIGH; n++) { const y = Y(n); if (y < TOP - 4 || y > H) continue; if (n % 12 === 0 || held.has(n)) { g.fillStyle = held.has(n) ? '#ff3b30' : '#4fbf4f'; g.fillText(noteName(n), 4, y + ROW / 2); } }
  g.fillStyle = '#4fbf4f'; for (let b = 0; b < s.bars; b++) { const x = X(b * 16); if (x >= SIDE - 2) g.fillText(b + 1, x + 4, TOP / 2); }
}
const spot = e => {
  const box = $('#roll'), b = $('#cv').getBoundingClientRect(), s = song(), cell = Math.max(CELL, (box.clientWidth - SIDE) / (s.bars * 16)), x = e.clientX - b.left, y = e.clientY - b.top;
  return { x: (x - SIDE + box.scrollLeft) / cell, n: NOTE_HIGH - Math.floor((y - TOP + box.scrollTop) / ROW), out: x < SIDE || y < TOP };
};
let drag = null;
function rollDown(e) {
  const s = song(), p = spot(e), end = s.bars * 16; if (p.out || p.x >= end || p.n < NOTE_LOW || p.n > NOTE_HIGH) return;
  const t = s.tracks[at.part], hit = notesOf(t.steps, s.bars).find(n => n.n === p.n && p.x >= n.at && p.x < n.at + n.len);
  e.preventDefault(); $('#cv').setPointerCapture(e.pointerId); $('#roll').focus({ preventScroll: true });
  if (hit) drag = { how: hit.at + hit.len - p.x < Math.min(.6, hit.len / 3) ? 'size' : 'move', from: hit, dx: p.x - hit.at, word: s.say[hit.at], steps: [...t.steps], say: [...s.say], key: 'roll' + Date.now() };
  else drag = { how: 'new', from: { at: Math.floor(p.x), len: 1, n: p.n }, dx: 0, word: 0, steps: [...t.steps], say: [...s.say], key: 'roll' + Date.now(), fresh: true };
  if (!hit) place({ ...drag.from, len: at.len });
  at.note = drag.from.at; roll(); noteBar();
  if (!playing) audition(clamp(drag.from.n + t.transpose, 21, 77), 300);
}
/* Write the dragged note over the track as it was before the drag. */
function place(to) {
  const s = song(), t = s.tracks[at.part], end = s.bars * 16, lead = at.part === LEAD;
  change(() => {
    t.steps = [...drag.steps]; if (lead) s.say = [...drag.say];
    if (!drag.fresh) writeNote(t.steps, lead ? s.say : null, end, drag.from.at, drag.from.len, REST);
    writeNote(t.steps, lead ? s.say : null, end, to.at, to.len, to.n, drag.word); touch(s);
  }, drag.key);
  at.note = to.at;
}
function rollMove(e) {
  if (!drag) return;
  const p = spot(e), end = song().bars * 16, f = drag.from;
  if (drag.how === 'move') place({ at: clamp(Math.round(p.x - drag.dx), 0, end - f.len), len: f.len, n: clamp(p.n, NOTE_LOW, NOTE_HIGH) });
  else { const len = clamp(Math.ceil(p.x) - f.at, 1, end - f.at); if (drag.how === 'new' && len <= 1 && !drag.moved) return; drag.moved = true; at.len = len; place({ ...f, len }); }
  roll();
}
const current = () => { const s = song(); return s && notesOf(s.tracks[at.part].steps, s.bars).find(x => x.at === at.note); };
function redoNote(to) {
  const s = song(), t = s.tracks[at.part], n = current(); if (!n) return;
  drag = { from: n, word: s.say[n.at], steps: [...t.steps], say: [...s.say], key: 'nudge' }; place(to || { ...n }); drag = null; roll(); noteBar();
}
function nudge(k) {
  const n = current(), end = song().bars * 16; if (!n) return;
  redoNote({ at: clamp(n.at + (k === 'ArrowRight') - (k === 'ArrowLeft'), 0, end - n.len), len: n.len, n: clamp(n.n + (k === 'ArrowUp') - (k === 'ArrowDown'), NOTE_LOW, NOTE_HIGH) });
}
function removeNote() {
  const s = song(), n = current(); if (!n) return;
  change(() => { writeNote(s.tracks[at.part].steps, at.part === LEAD ? s.say : null, s.bars * 16, n.at, n.len, REST); touch(s); });
  at.note = -1; roll(); noteBar();
}
function addSong(s) {
  change(st => st.songs.push(s)); play(false); at.song = store.songs.length - 1; at.note = -1; at.part = LEAD; at.scroll = null; page = 'songs'; draw(); sendPage();
}
const songName = base => { base = base.replace(/-\d+$/, '').slice(0, 9); let name = base; for (let k = 2; store.songs.some(s => s.name === name); k++) name = base + '-' + k; return name; };
function askTemplate(kind = 0) {
  const e = makeSynth(engineModule()).e, d = e.template_default(kind), [, chords, grooves] = TEMPLATES[kind], list = t => t.split(' ').map((x, i) => [i, x]);
  ask(`<h3>New from a built-in song</h3><p class="dim">The FM-1 works these out from a few settings. Here the result is yours to change, note by note.</p>
    <div class="grid">${select('t-kind', 'Song', TEMPLATES.map((t, i) => [i, t[0]]), kind)}${select('t-key', 'Key', NOTE_NAMES.map((n, i) => [i, n]), d >> 16 & 255)}${select('t-chords', 'Chords and tune', list(chords), d & 255)}${select('t-groove', 'Groove', list(grooves), d >> 8 & 255)}${select('t-lead', 'Lead', [[0, 'Off, for me to write'], [1, 'Lyric 1'], [2, 'Lyric 2'], [3, 'Lyric 3'], [4, 'One word']], d >>> 24)}</div>`, 'Make the song', () => {
    const v = k => +$('#f-t-' + k).value; e.template(kind, v('key'), v('chords'), v('groove'), v('lead'));
    addSong(Object.assign(songFrom(new Uint8Array(e.memory.buffer, e.io(), 696), songName(TEMPLATES[kind][0])), { conf: 200, note: '' }));
  });
  $('#f-t-kind').onchange = ev => { $('#ask').close(); askTemplate(+ev.target.value); };
}

/* ---- the store ---- */
let showText = false;
function drawStore() {
  const n = store.words.filter(Boolean).length;
  $('#page').innerHTML = `<h2>My store</h2><p>Everything you make is one text file, a TTDB, that you can read, edit, share and open again. ${saveOk ? 'A copy is kept in this browser after every change.' : '<b class="err">This browser will not keep a copy, so download the store before you leave.</b>'}</p>
  <div class="bar">${textBox('store', 'Name', store.name, 60)}<button class="go" data-do="save">Download store</button><button data-do="open">Open a store</button><button data-do="add">Add from a store</button><button data-do="copy-text">Copy the text</button></div>
  <p class="dim">${store.sounds.length} of ${OWN_SOUNDS} sounds, ${n} of ${WORDS} words, ${store.songs.length} ${store.songs.length === 1 ? 'song' : 'songs'}. Opening replaces what is here; adding keeps it and fills the free places. Either can be undone.</p>
  <div class="row" style="margin:14px 0"><button data-do="example">Back to the example</button><button data-do="empty">Start empty</button><button data-do="text" aria-pressed="${showText}">Edit the text</button></div>
  ${showText ? `<label for="text">The store as text</label><textarea id="text" spellcheck="false">${esc(writeStore(store))}</textarea><div class="bar"><button data-do="use-text">Use this text</button></div>` : ''}
  <pre id="problems" class="err" style="white-space:pre-wrap"></pre>
  <h3 style="margin-top:20px">Sharing</h3><p>Put the file anywhere on the web that allows other sites to read it, such as GitHub, and link to this studio with <code>?store=</code> and its address.</p>
  <h3 style="margin-top:20px">On the FM-1</h3><p>The firmware cannot take a store yet. Your words are already checked and packed here as it will take them, so what you make now will be ready.</p>`;
}
function replace(next, text) { undo.push(JSON.stringify(store)); redo = []; lastKey = ''; store = next; play(false); Object.assign(at, { song: 0, word: 0, step: 0, note: -1, scroll: null, sound: next.sounds[0]?.id || 'AH' }); after(); draw(); sendPage(); say(text); }
function take(text, add) {
  const r = load(text);
  if (r.problems.length) { const p = $('#problems'), m = 'Nothing was changed.\n' + r.problems.join('\n'); if (p) p.textContent = m; else say(m, true); return; }
  const more = r.notes.length ? ' ' + r.notes.slice(0, 2).join(' ') + (r.notes.length > 2 ? ` And ${r.notes.length - 2} more like these.` : '') : '';
  if (!add) return replace(r.store, `Opened ${r.store.name}.${more}`);
  let left; change(st => { left = mergeStore(st, r.store); }); draw(); sendPage();
  say(`Added ${r.store.name}.${left.length ? ` No room for ${left.join(', ')}.` : ''}${more}`, left.length > 0);
}
let adding = false;
$('#file').onchange = async e => { const f = e.target.files[0]; e.target.value = ''; if (!f) return; if (f.size > 4e6) return say('That file is too big to be a store.', true); take(await f.text(), adding); };
const saver = window.claude?.use ? window.claude.use('downloads').catch(() => null) : null;
async function save(data, filename, type) {
  try {
    const d = saver && await saver;
    if (d) await d.save({ filename, data: new Blob([data], { type }) });
    else { const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([data], { type })); a.download = filename; document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 9000); }
  } catch { say('The file was not saved.', true); }
}
const fileName = s => (s.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || 'verbalizer');
function ask(html, yes, fn) {
  const d = $('#ask'); d.innerHTML = `<form method="dialog">${html}<div class="row" style="margin-top:18px"><button class="go" value="yes">${esc(yes)}</button><button value="no">Cancel</button></div></form>`;
  d.onclose = () => { if (d.returnValue === 'yes') fn(); }; d.returnValue = ''; d.showModal();
}

/* ---- what the controls do ---- */
const usedBy = id => store.words.filter(w => w && w.steps.some(s => s[0] === id)).map(w => w.name);
const singers = n => store.songs.filter(s => s.bank === 'user' && (s.tracks.some(t => t.sings === 2 && t.word === n) || s.say.slice(0, s.bars * 16).includes(n + 1))).map(s => s.name);
const DO = {
  sound(v) { at.sound = v; draw(); sendPage(); audition(); },
  hear() { sendPage(); audition(57, 700); },
  'new-sound'() { addSound(soundOf(store, 'UH'), 'NEW'); },
  'copy-sound'() { const s = soundOf(store, at.sound); addSound(s, s.id.replace(/\d+$/, '')); },
  'keep-mouth'() { const s = soundOf(store, at.sound); change(() => { s.hz = s.hz ? null : [500, 1500, 2500, 3500]; touch(s); }); draw(); sendPage(); },
  'drop-sound'() {
    const used = usedBy(at.sound); if (used.length) return say(`${at.sound} is used in ${used.join(', ')}. Change those words first.`, true);
    change(st => { st.sounds = st.sounds.filter(s => s.id !== at.sound); }); at.sound = store.sounds[0]?.id || 'AH'; draw(); sendPage();
  },
  word(v) { at.word = +v; at.step = 0; draw(); sendPage(); if (store.words[at.word]) audition(); },
  'hear-word'() { sendPage(); audition(); },
  'copy-word'() {
    const to = store.words.indexOf(null); if (to < 0) return say('All 24 places are full. Delete a word first.', true);
    change(st => { const w = st.words[at.word]; st.words[to] = { name: freeName(), steps: w.steps.map(s => [...s]), conf: w.conf, note: '' }; }); at.word = to; draw(); sendPage();
  },
  'drop-word'() { const s = singers(at.word); change(st => { st.words[at.word] = null; }); draw(); sendPage(); if (s.length) say(`${s.join(', ')} sang that word and will be silent there. Undo brings it back.`, true); },
  step(v) { at.step = +v; draw(); },
  's-left'() { if (at.step > 0) { editStep(w => w.steps.splice(at.step - 1, 0, ...w.steps.splice(at.step, 1))); at.step--; draw(); } },
  's-right'() { if (at.step < store.words[at.word].steps.length - 1) { editStep(w => w.steps.splice(at.step + 1, 0, ...w.steps.splice(at.step, 1))); at.step++; draw(); } },
  's-add'() { editStep(w => w.steps.splice(at.step + 1, 0, [...w.steps[at.step]])); at.step++; draw(); },
  's-drop'() { editStep(w => w.steps.splice(at.step, 1)); draw(); },
  spell() {
    const text = $('#spell').value, r = readSteps(store, text);
    if (r.bad.length) return say(`There is no sound called ${r.bad.join(', ')}.`, true);
    if (!r.steps.length) return say('Write the sounds first, such as M OO N.', true);
    setWord(r.steps);
  },
  play() { play(!playing); },
  rec() { recording = !recording; if (recording) { if (!playing) play(true); say(`Recording ${PARTS_NAMES[at.part].toLowerCase()}: play the keys and each note lands on the nearest sixteenth.`); } draw(); },
  'new-song'() { addSong({ ...newSong(songName('SONG')) }); },
  template() { askTemplate(); },
  'copy-song'() { const s = JSON.parse(JSON.stringify(song())); s.at = null; delete s.created; s.name = songName(s.name); addSong(s); },
  'drop-song'() { play(false); change(st => st.songs.splice(at.song, 1)); at.song = Math.max(0, at.song - 1); at.note = -1; at.scroll = null; draw(); sendPage(); say('Song deleted. Undo brings it back.'); },
  wav() { const s = song(); say('Rendering two times round…'); setTimeout(() => { save(songWav(packBank(store), songBytes(s), s.bank === 'user', s, 2), fileName(s.name) + '.wav', 'audio/wav'); say('Rendered, two times round.'); }, 30); },
  part(v) { at.part = +v; at.note = -1; allOff(); draw(); sendPage(); },
  mute(v) { const s = song(); change(() => { s.tracks[v].mute ^= 1; touch(s); }); draw(); },
  shorter() { const n = current(); at.len = Math.max(1, n.len - 1); redoNote({ ...n, len: at.len }); },
  longer() { const n = current(); at.len = Math.min(song().bars * 16 - n.at, n.len + 1); redoNote({ ...n, len: at.len }); },
  'drop-note': removeNote,
  save() { save(writeStore(store), fileName(store.name) + '.ttdb.md', 'text/markdown'); },
  open() { adding = false; $('#file').click(); },
  add() { adding = true; $('#file').click(); },
  async 'copy-text'() { try { await navigator.clipboard.writeText(writeStore(store)); say('Copied.'); } catch { showText = true; draw(); say('Copying was refused. The text is below to select.', true); } },
  text() { showText = !showText; draw(); },
  'use-text'() { take($('#text').value, false); },
  example() { ask('<h3>Back to the example?</h3><p>This replaces your store here. You can undo it until you close the page.</p>', 'Replace my store', () => replace(exampleStore(), 'This is the example.')); },
  empty() { ask('<h3>Start empty?</h3><p>This replaces your store here. You can undo it until you close the page.</p>', 'Replace my store', () => replace(newStore('My Verbalizer store'), 'An empty store.')); }
};
/* A field changed. `done` is false while a slider is still moving. */
function field(k, el, done) {
  const v = el.type === 'checkbox' ? +el.checked : el.type === 'range' ? +el.value : el.value, key = done ? '' : el.id;
  const s = song(), snd = store.sounds.find(x => x.id === at.sound), w = store.words[at.word], capitals = (t, n, re) => String(t).toUpperCase().replace(re, '').slice(0, n);
  const upd = (r, fn) => change(() => { fn(); touch(r); }, el.id);
  if (/^hz\d$/.test(k)) upd(snd, () => { snd.hz[k[2]] = v; });
  else if (['voice', 'aa', 'fa', 'ff', 'na', 'nf'].includes(k)) upd(snd, () => { snd[k] = v; });
  else if (k === 'conf') { const r = page === 'sounds' ? snd : page === 'words' ? w : s; upd(r, () => { r.conf = +v; }); }
  else if (k === 'id') {
    const id = capitals(v, 7, /[^A-Z0-9]/gi).replace(/^\d+/, ''); if (id === snd.id) return draw();
    if (!id || soundOf(store, id)) { say(id ? `There is already a sound called ${id}.` : 'A sound needs a name of capitals and digits.', true); return draw(); }
    upd(snd, () => { store.words.forEach(x => x && x.steps.forEach(st => { if (st[0] === snd.id) st[0] = id; })); snd.id = id; }); at.sound = id;
  } else if (k === 'wname') { const n = capitals(v, 7, /[^A-Z0-9'.-]/gi); if (n) upd(w, () => { w.name = n; }); }
  else if (k === 'ssound') editStep(x => { x.steps[at.step][0] = v; });
  else if (k === 'stime') editStep(x => { x.steps[at.step][2] = v; }, el.id);
  else if (k === 'spitch') editStep(x => { x.steps[at.step][3] = v; }, el.id);
  else if (k === 'slen') editStep(x => { x.steps[at.step][1] = v; });
  else if (k === 'length') at.length = v;
  else if (k === 'from') { if (v !== '') setWord(FACTORY.words[v].steps.map(x => [...x]), FACTORY.words[v].name.slice(0, 7)); return; }
  else if (k === 'song') { play(false); at.song = +v; at.note = -1; at.scroll = null; }
  else if (['tempo', 'swing', 'echo'].includes(k)) upd(s, () => { s[k] = v; });
  else if (k === 'bars') { upd(s, () => { s.bars = +v; }); at.note = -1; if (playing) play(true); }
  else if (k === 'bank') upd(s, () => { s.bank = v; });
  else if (k === 'sname') { const n = capitals(v, 12, /[^A-Z0-9'.-]/gi); if (n) upd(s, () => { s.name = n; }); }
  else if (k === 'lyric') upd(s, () => { s.say[at.note] = +v; });
  else if (k === 'transpose') upd(s, () => { s.tracks[at.part].transpose = v; });
  else if (k === 'croon') upd(s, () => { const t = s.tracks[at.part]; t.croon = t.croon & 128 | v; });
  else if (k === 'slide') upd(s, () => { const t = s.tracks[at.part]; t.croon = t.croon & 127 | v << 7; });
  else if (['sings', 'tword', 'level', 'pan'].includes(k)) upd(s, () => { s.tracks[el.dataset.p][k === 'tword' ? 'word' : k] = +v; });
  else if (k === 'store') { change(st => { st.name = oneLine(v) || st.name; }); }
  sendPage();
  if (page === 'words' && done && ['ssound', 'stime', 'spitch', 'slen'].includes(k)) audition();
}
const shows = { stime: () => Math.round(stepMs(store.words[at.word].steps[at.step])) + ' ms', spitch: v => (v > 0 ? '+' : '') + v, transpose: v => (v > 0 ? '+' : '') + v, tempo: v => v + ' BPM', swing: v => v === 4 ? 'triplet' : v || 'straight', echo: v => v || 'off', croon: v => v || 'off' };
$('#page').addEventListener('click', e => { const b = e.target.closest('[data-do]'); if (b && !b.disabled) { audio.start(); DO[b.dataset.do](b.dataset.v); } });
$('#page').addEventListener('input', e => {
  const el = e.target, k = el.dataset.k; if (!k || el.type !== 'range') return;
  field(k, el, false);
  const o = el.previousElementSibling; if (o?.tagName === 'OUTPUT') o.textContent = shows[k] ? shows[k](+el.value) : /^hz|^[fn]f$/.test(k) ? el.value + ' Hz' : el.value;
  if (page === 'sounds') chart(); if (page === 'songs') roll();
});
$('#page').addEventListener('change', e => { const el = e.target, k = el.dataset.k; if (!k) return; field(k, el, true); const id = el.id; draw(); document.getElementById(id)?.focus({ preventScroll: true }); });
$('#page').addEventListener('keydown', e => { if (e.key === 'Enter' && e.target.id === 'spell') DO.spell(); });
let charting = false;
$('#page').addEventListener('pointerdown', e => {
  if (e.target.id === 'cv') rollDown(e);
  if (e.target.closest?.('#chart') && store.sounds.find(x => x.id === at.sound)?.hz) { e.preventDefault(); audio.start(); charting = true; $('#chart').setPointerCapture(e.pointerId); dragSound(e); auditions++; allOff(); noteOn(57); }
});
$('#page').addEventListener('pointermove', e => { rollMove(e); if (charting) dragSound(e); });
for (const x of ['pointerup', 'pointercancel']) $('#page').addEventListener(x, () => { if (drag) { drag = null; noteBar(); } if (charting) { charting = false; noteOff(57); } });
$('#undo').onclick = () => step(undo, redo); $('#redo').onclick = () => step(redo, undo);

function draw() {
  ({ songs: drawSongs, words: drawWords, sounds: drawSounds, store: drawStore })[page]();
  document.querySelectorAll('nav a').forEach(a => a.hash === '#' + page ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current')); buttons();
}
function route() {
  const to = location.hash.slice(1), next = ['songs', 'words', 'sounds', 'store'].includes(to) ? to : 'songs';
  if (next !== page) { allOff(); if (playing) play(false); recording = false; }
  page = next; draw(); sendPage(); scrollTo(0, 0);
}
addEventListener('hashchange', route);
new ResizeObserver(() => { drawKeys(); if (page === 'sounds') chart(); if (page === 'songs') roll(); }).observe(document.body);
if (!matchMedia('(prefers-reduced-motion:reduce)').matches) addEventListener('pointermove', e => { const x = e.clientX / innerWidth, y = e.clientY / innerHeight; $('#iris').setAttribute('transform', `translate(${(x - .1) * 14} ${(y - .1) * 14})`); });

/* ---- start ---- */
let kept = null; try { kept = localStorage.getItem(KEEP); } catch { saveOk = false; }
const first = kept && load(kept); store = first && !first.problems.length ? first.store : exampleStore();
/* a copy this version cannot read is put aside, not written over */
if (first && first.problems.length) { try { localStorage.setItem(KEEP + ':unread', kept); } catch {} say('The copy in this browser could not be read. It was put aside and the example is shown.', true); }
at.sound = store.sounds[0]?.id || 'AH';
sendBank(); route(); document.fonts?.ready.then(roll);
let link = null; try { link = new URLSearchParams(location.search).get('store'); } catch {}
if (link) (async () => {
  try {
    const r = await fetch(link); if (!r.ok) throw 0; const text = await r.text(), seen = load(text);
    if (seen.problems.length) return say('The linked store has problems: ' + seen.problems[0], true);
    if (!kept) return take(text, false);
    ask(`<h3>Open ${esc(seen.store.name)}?</h3><p>It replaces the store kept in this browser. You can undo it until you close the page; download yours first to be safe.</p>`, 'Open it', () => take(text, false));
  } catch { say('The linked store could not be fetched. Its site may not allow other sites to read it.', true); }
})();
}
