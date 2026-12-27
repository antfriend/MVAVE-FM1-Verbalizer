// Checks the Verbalizer-only firmware inside the fm1_open browser simulator:
// that it starts on the Verbalizer's page, that keys and MIDI play it and
// nothing else, in stereo, that its knobs and the Bluetooth settings are kept, and that
// the page's stock shortcuts do no harm.
//
//     node tests/web_only_smoke.mjs [path to simulator.wasm]
//
// The default path is ../fm1_open_only/build/web/simulator.wasm, which
// tools\Build-Web.ps1 -LocalPreview writes in an fm1_open checkout after
// `firmware/install.py` has been run on it.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const path = process.argv[2] ?? join(here, '..', '..', 'fm1_open_only', 'build', 'web', 'simulator.wasm');
const module = new WebAssembly.Module(readFileSync(path));
const FLASH_BYTES = 536576;
let c;

// Starts a fresh device. Without `flash` its storage is as from the factory;
// with it, the device starts up on that storage, as after a power cycle. A
// fresh one's song is SHANTY; most checks here want the hymn, the last one.
function start(flash, song = 'hymn') {
  c = new WebAssembly.Instance(module, {}).exports;
  c._initialize();
  if (flash) new Uint8Array(c.memory.buffer, c.sim_flash(), FLASH_BYTES).set(flash);
  c.sim_boot(flash ? 0 : 1);
  if (flash || song !== 'hymn') return;
  turn(PRESETS, 20);
  peak(2.2);                                 // past the knob popup
}
const flashCopy = () => new Uint8Array(c.memory.buffer, c.sim_flash(), FLASH_BYTES).slice();
start(undefined, 'as it comes');

const frames = c.sim_block_frames();
let failures = 0;

function midi(...bytes) {
  new Uint8Array(c.memory.buffer, c.sim_file(), bytes.length).set(bytes);
  return c.sim_midi(bytes.length);
}

// Renders for `seconds` and returns the loudest sample, full scale = 1.
function peak(seconds) {
  let loudest = 0;
  for (let block = 0; block < Math.ceil(seconds * 44100 / frames); block++) {
    const at = c.sim_render();
    for (const sample of new Float32Array(c.memory.buffer, at, frames * 2))
      loudest = Math.max(loudest, Math.abs(sample));
  }
  return loudest;
}

function check(name, ok, detail) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} (${detail})`);
  if (!ok) failures++;
}

const RECORD = 0x37424256;   // "VBB7", what SAVE writes
const SILENT = 1e-4, AUDIBLE = 0.01;
const OCT_UP = 1, GLO = 7, HOME = 8, SAVE = 9, ARP = 10; // buttons
const SELECT = 0, ALGORITHM = 1, KNOB1 = 2, KNOB2 = 3, KNOB4 = 5, PRESETS = 6;   // encoders
const VERBALIZER_PAGE = 19, BLUETOOTH_PAGE = 7;
const state = () => new Uint8Array(c.memory.buffer, c.sim_state(), 225);
const shownPage = () => state()[1];
const led = (button) => state()[168 + button];
const press = (button) => { c.sim_control(0, button, 1); c.sim_control(0, button, 0); };
const turn = (encoder, detents) => {
  for (let i = 0; i < Math.abs(detents); i++) {
    c.sim_control(2, encoder, Math.sign(detents));
    c.sim_render();
  }
};
// How many pixels of the 240 x 240 screen are not background.
const lit = () => new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600).reduce((n, p) => n + (p !== 0), 0);
const KNOBS = FLASH_BYTES - 6 * 4096, SETTINGS = FLASH_BYTES - 7 * 4096;
const word = (flash, at) => new DataView(flash.buffer).getUint32(at, true);
let level;

level = peak(0.5);
check('silent after start-up', level < SILENT, level.toExponential(2));
check('it starts on the Verbalizer page', shownPage() === VERBALIZER_PAGE, `page ${shownPage()}`);
check('which draws something', lit() > 2000, `${lit()} pixels`);

// MIDI on any channel plays it. Channel 1 was the stock DX7's.
midi(0x90, 60, 127);
level = peak(0.6);
check('a MIDI note on channel 1 sounds', level > AUDIBLE, level.toFixed(4));
check('and does not clip', level < 0.999, level.toFixed(4));
midi(0x80, 60, 0);
peak(1.0);
level = peak(0.2);
check('silent after the note is released', level < SILENT, level.toExponential(2));

// Stereo: each voice is placed by its key, low keys to the left. Returns
// left energy over right energy while `note` plays.
function balance(note) {
  let left = 0, right = 0;
  midi(0x90, note, 127);
  for (let block = 0; block < Math.ceil(0.5 * 44100 / frames); block++) {
    const f = new Float32Array(c.memory.buffer, c.sim_render(), frames * 2);
    for (let i = 0; i < frames; i++) {
      left += f[2 * i] * f[2 * i];
      right += f[2 * i + 1] * f[2 * i + 1];
    }
  }
  midi(0x80, note, 0);
  peak(1.5);
  return left / right;
}
level = balance(53);
check('the lowest key sounds on the left', level > 2, `left/right ${level.toFixed(2)}`);
level = balance(79);
check('the highest on the right', level < 0.5, `left/right ${level.toFixed(2)}`);

// A panel key (kind 1) plays it too, and lights its key.
c.sim_control(1, 7, 1);
level = peak(0.5);
check('a panel key sounds', level > AUDIBLE, level.toFixed(4));
check('and its light is on', state()[168 + 14 + 7] === 1, 'key light');
c.sim_control(1, 7, 0);
peak(1.0);
level = peak(0.2);
check('silent after the key is released', level < SILENT, level.toExponential(2));

// With the Verbalizer's three volume knobs at zero (CC 104, 109, 115) a key
// is silent: nothing else is sounding underneath.
for (const controller of [104, 109, 115]) midi(0xb0, controller, 0);
c.sim_control(1, 7, 1);
level = peak(0.6);
check('no stock instrument plays underneath', level < SILENT, level.toExponential(2));
c.sim_control(1, 7, 0);
for (const controller of [104, 109, 115]) midi(0xb0, controller, 90);
peak(0.5);

press(OCT_UP);
peak(0.1);
check('OCT + lights up', led(OCT_UP) === 1, 'button light');

// The screen is in the green CRT colours, and stays so.
const FX = 2, SCL = 3, ENV = 4, LFO = 5, EDIT = 6, CRT_GREEN = 0x37e6;
const green = () => new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600).reduce((n, p) => n + (p === CRT_GREEN), 0);
check('the screen is in CRT green', green() > 1000, `${green()} green pixels`);

// The battery sits left of the eye: the simulator reads 900, four green bars.
const batteryBars = () => { const p = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600); let n = 0;
  for (let y = 9; y < 20; y++) for (let x = 137; x < 159; x++) n += p[y * 240 + x] === 0x07e0; return n; };
check('the battery shows four bars', batteryBars() > 90, `${batteryBars()} bar pixels`);

// The page buttons (pages 0-9: Words, Trigger, Sustain, Release, Vibrato,
// Formant 1-3, Space, Clock). HOME opens Words, ENV steps through Trigger,
// Sustain and Release, LFO opens Vibrato, EDIT steps through Formant 1-3, FX
// opens Space, GLO Clock; a button with several pages comes back to the one
// last used. Each lights up while its pages show. SCL (SEL) opens the title
// page over whatever shows, and lights for it; again, the page comes back.
// Nothing is stored for any of it.
const vbPage = () => (c.sim_lcd_context() >> 8) & 0xff;
const tap = (button) => { press(button); peak(0.05); return vbPage(); };
check('it starts on Trigger, with ENV lit', vbPage() === 1 && led(ENV) === 1, `page ${vbPage()}`);
check('ENV steps to Sustain and Release, then round to Trigger',
  [tap(ENV), tap(ENV), tap(ENV), tap(ENV)].join() === '2,3,1,2', 'pages');
check('EDIT steps through Formant 1-4', [tap(EDIT), tap(EDIT), tap(EDIT), tap(EDIT), tap(EDIT)].join() === '5,6,7,8,5' && led(EDIT) === 1 && led(ENV) === 0, 'pages');
tap(EDIT); tap(EDIT);                        // on to Formant 3
check('ENV comes back to Sustain, where it was left', tap(ENV) === 2 && led(ENV) === 1, `page ${vbPage()}`);
check('LFO opens Vibrato', tap(LFO) === 4 && led(LFO) === 1, `page ${vbPage()}`);
check('FX opens Space', tap(FX) === 9 && led(FX) === 1 && shownPage() === VERBALIZER_PAGE, `page ${vbPage()}`);
check('and is no longer a colour switch', green() > 1000, `${green()} green pixels`);
check('HOME opens Words', tap(HOME) === 0 && led(HOME) === 1 && led(FX) === 0, `page ${vbPage()}`);
check('SEL opens the title page, lit, over Words', tap(SCL) === 0 && led(SCL) === 1 && led(HOME) === 0,
  `page ${vbPage()}`);
check('SEL again goes back to Words', tap(SCL) === 0 && led(SCL) === 0 && led(HOME) === 1, `page ${vbPage()}`);
check('GLO opens Clock', tap(GLO) === 10 && led(GLO) === 1 && led(HOME) === 0, `page ${vbPage()}`);
check('EDIT comes back to Formant 3', tap(EDIT) === 7, `page ${vbPage()}`);
tap(ENV); tap(ENV);  // back to Sustain, where ENV was left, then Release
check('SELECT turns from Release to Vibrato', (turn(SELECT, 1), vbPage()) === 4 && led(LFO) === 1, `page ${vbPage()}`);
// Space leaves the mode alone: the Trigger / Sustain / Release echo is shown
// and changed there. KNOB 2 turns stereo off: the lowest key then sounds in
// the middle; on again, on the left.
tap(FX);
check('Space keeps the mode, and shows its echo', vbPage() === 9, `page ${vbPage()}`);
turn(KNOB2, -1);
peak(0.1);
level = balance(53);
check('STEREO off: the lowest key sounds in the middle', level > 0.9 && level < 1.1, `left/right ${level.toFixed(2)}`);
turn(KNOB2, 1);
peak(0.1);
level = balance(53);
check('STEREO on: back on the left', level > 2, `left/right ${level.toFixed(2)}`);
tap(ENV); tap(ENV);  // Release, Trigger
check('and ENV still cycles from where it was', vbPage() === 1, `page ${vbPage()}`);
peak(2.0);
check('the settings sector is still blank', word(flashCopy(), SETTINGS) === 0xffffffff, word(flashCopy(), SETTINGS).toString(16));

// The page's shortcuts into the stock editors have nothing to open.
check('a stock editor shortcut is refused', c.sim_open(2) === -1, 'sim_open(2)');
check('and the page stays', shownPage() === VERBALIZER_PAGE, `page ${shownPage()}`);

// One page back from Trigger is Words; ALGORITHM picks its word. The
// fourteenth is "yes": it ends in a hiss, which "blah" has none of, so its
// signal changes sign far more often. Samples below -60 dB are not counted:
// the faint echo of the original's spatializer (42 dB down even with the echo
// knob at 0) wiggles round zero as each sound fades.
const crossings = (seconds) => {
  let count = 0, last = 0;
  for (let block = 0; block < Math.ceil(seconds * 44100 / frames); block++) {
    const at = c.sim_render();
    for (const sample of new Float32Array(c.memory.buffer, at, frames * 2).filter((_, i) => i % 2 === 0)) {
      if (Math.abs(sample) < 1e-3) continue;
      if (sample * last < 0) count++;
      last = sample;
    }
  }
  return count / seconds;
};
turn(SELECT, -1);
midi(0x90, 60, 127);
const blah = crossings(0.5);
peak(3.0);
midi(0x80, 60, 0);
turn(ALGORITHM, 14);
midi(0x90, 60, 127);
const yes = crossings(0.5);
check('Words: ALGORITHM picks another word', yes > 2 * blah && blah > 0, `${Math.round(blah)} and ${Math.round(yes)} sign changes a second`);
peak(3.0);
level = peak(0.2);
check('and the word ends while the key is still held', level < SILENT, level.toExponential(2));
midi(0x80, 60, 0);
turn(SELECT, 1);

// From Trigger, four pages on is Formant 1: Formants mode, a voiced vowel.
// VOICE is KNOB 1 of the next, Formant 2.
turn(SELECT, 5);
midi(0x90, 60, 127);
level = peak(0.5);
check('Formant pages play the Formants patch', level > AUDIBLE, level.toFixed(4));
turn(KNOB1, -40);  // VOICE down to nothing
peak(0.3);
level = peak(0.2);
check('turning VOICE down silences it', level < SILENT, level.toExponential(2));
midi(0x80, 60, 0);

// SAVE keeps the knobs.
check('the knob sector starts blank', word(flashCopy(), KNOBS) === 0xffffffff, word(flashCopy(), KNOBS).toString(16));
press(SAVE);
peak(0.2);
check('SAVE writes the knobs', word(flashCopy(), KNOBS) === RECORD, word(flashCopy(), KNOBS).toString(16));

// ARP opens the Bluetooth page; KNOB 1 anticlockwise turns Bluetooth off, and
// the setting is written a moment later without a SAVE.
press(ARP);
peak(0.1);
check('ARP opens the Bluetooth page', shownPage() === BLUETOOTH_PAGE, `page ${shownPage()}`);
turn(KNOB1, -1);
peak(2.0);
let saved = flashCopy();
check('a changed Bluetooth setting is written', word(saved, SETTINGS) === 0x31534256, word(saved, SETTINGS).toString(16));
check('as Bluetooth off', saved[SETTINGS + 4] === 1, `flags ${saved[SETTINGS + 4]}`);
press(HOME);
peak(0.1);
check('HOME goes back to the Verbalizer page, on Words', shownPage() === VERBALIZER_PAGE && vbPage() === 0, `page ${shownPage()}`);

// A power cycle: Formants mode with VOICE at nothing, so a note is silent.
start(saved);
peak(0.3);
midi(0x90, 60, 127);
level = peak(0.5);
check('after a restart the saved knobs are back', level < SILENT, level.toExponential(2));
midi(0x80, 60, 0);
// Bluetooth is still off: turning Bluetooth audio off as well must store both.
press(ARP);
turn(KNOB2, -1);
peak(2.0);
saved = flashCopy();
check('and so is the Bluetooth setting', saved[SETTINGS + 4] === 3, `flags ${saved[SETTINGS + 4]}`);

// KNOB 4 there is BALANCE, Bluetooth audio against the Verbalizer: to the right
// the Verbalizer gets quieter, to the left it stays (the simulator has no
// Bluetooth audio to turn down). It is stored in the byte that was spare, so a
// record from 1.4 (0 there) starts in the middle.
{
  start();
  peak(0.3);
  const sung = () => { midi(0x90, 60, 127); const v = peak(0.5); midi(0x80, 60, 0); peak(0.5); return v; };
  const even = sung();
  press(ARP);
  turn(KNOB4, 5); peak(0.2);
  const half = sung();
  check('BALANCE half-way right turns the Verbalizer down to a quarter', Math.abs(half / even - 0.25) < 0.05, (half / even).toFixed(3));
  turn(KNOB4, 20); peak(2.0);
  check('all the way right it is silent', sung() < SILENT, 'peak');
  const kept = flashCopy();
  check('the balance is stored', kept[SETTINGS + 7] === 10, `${kept[SETTINGS + 7]}`);
  check('and Bluetooth is still on', kept[SETTINGS + 4] === 0, `flags ${kept[SETTINGS + 4]}`);
  start(kept);
  peak(0.3);
  check('it is back after a restart', sung() < SILENT, 'peak');
  press(ARP);
  turn(KNOB4, -20); peak(2.0);
  const left = sung();
  check('all the way left the Verbalizer is at full level', Math.abs(left / even - 1) < 0.05, (left / even).toFixed(3));
  check('stored as -10', flashCopy()[SETTINGS + 7] === 246, `${flashCopy()[SETTINGS + 7]}`);

  // The keyboard last used as MIDI host is kept after them ("VBH1"). The
  // simulator has no radio to connect one, so its record is made here.
  const host = kept.slice(), at = SETTINGS + 12, view = new DataView(host.buffer);
  view.setUint32(at, 0x31484256, true);
  host.set([1, 2, 3, 4, 5, 6, 0, 1, ...Buffer.from('KEYS')], at + 4);
  let sum = 0x31484256;
  for (const x of host.subarray(at + 4, at + 36)) sum = ((sum << 5 | sum >>> 27) ^ x) >>> 0;
  view.setUint32(at + 36, ~sum >>> 0, true);
  const record = (f) => Buffer.from(f.subarray(at, at + 40)).toString('hex');
  start(host); peak(0.3); press(ARP); turn(KNOB4, -1); peak(2.0);
  check('the remembered keyboard outlives a changed setting', flashCopy()[SETTINGS + 7] === 9 && record(flashCopy()) === record(host), 'record');
  host[at + 5] ^= 1;
  start(host); peak(0.3); press(ARP); turn(KNOB4, -1); peak(2.0);
  check('a damaged one is dropped, the settings are not', flashCopy()[SETTINGS + 7] === 9 && flashCopy()[at + 11] === 0, 'record');
}

// Stock data in either sector (a sample bank reaching that far) is never
// overwritten.
const foreign = saved.slice();
foreign.fill(0x5a, SETTINGS, SETTINGS + 2 * 4096);
start(foreign);
peak(0.3);
press(SAVE);
press(ARP);
turn(KNOB1, 1);
peak(2.0);
check("someone else's data in the two sectors is left alone",
  flashCopy().subarray(SETTINGS, SETTINGS + 2 * 4096).every((byte) => byte === 0x5a), 'sectors compared');

// SAVE asks first; a second SAVE more than 3 s later asks again and writes nothing.
start(foreign);
peak(0.3);
press(SAVE);
peak(3.5);
press(SAVE);
peak(0.2);
check('a second SAVE after the question has lapsed writes nothing',
  flashCopy().subarray(SETTINGS, SETTINGS + 2 * 4096).every((byte) => byte === 0x5a), 'sectors compared');
// A second SAVE straight away replaces it: the knobs at once, and the
// Bluetooth settings in their own sector a moment later.
press(SAVE);
peak(2.0);
saved = flashCopy();
check('SAVE twice replaces the stock data with the knobs', word(saved, KNOBS) === RECORD, word(saved, KNOBS).toString(16));
check('and the settings sector with the settings', word(saved, SETTINGS) === 0x31534256, word(saved, SETTINGS).toString(16));
check('the DX7 banks after them are untouched',
  saved.subarray(KNOBS + 4096).every((byte, i) => byte === foreign[KNOBS + 4096 + i]), 'sectors compared');

// MIDI clock and transport (steps 0 and 3 of docs/arranger-plan.md): counted
// per input and answered on command 20; start and clock play the hymn as
// arranged, stop silences it.
{
  start();
  peak(0.3);
  c.sim_midi_ports(6, 0);
  c.sim_midi_capture(1);
  const from = (source, ...bytes) => {
    new Uint8Array(c.memory.buffer, c.sim_file(), bytes.length).set(bytes);
    return c.sim_midi_from(source, bytes.length);
  };
  const DIN = 0, USB = 1, BLE = 2;
  from(USB, 0xfa);
  let sung = 0;
  for (let i = 0; i < 48; i++) {           // about 20.3 ms apart: 7 blocks
    from(USB, 0xf8);
    for (let b = 0; b < 7; b++) {
      const f = new Float32Array(c.memory.buffer, c.sim_render(), frames * 2);
      for (const x of f) sung = Math.max(sung, Math.abs(x));
    }
  }
  check('MIDI start and clock sing the hymn', sung > AUDIBLE, sung.toFixed(4));
  from(USB, 0xfc);
  peak(2.5);                               // the hymn's echo rings on for a while
  level = peak(0.2);
  check('and MIDI stop silences it', level < SILENT, level.toExponential(2));
  from(DIN, 0xf8); from(DIN, 0xfe); from(DIN, 0xfe);
  from(BLE, 0xf2, 64, 0); from(BLE, 0xfb);
  from(USB, 0xfc);                         // before the continue's 500 ms run out
  level = peak(0.3);
  check('song position and continue, stopped again: silent', level < SILENT, level.toExponential(2));
  const request = [0xf0, 0x7d, 0x46, 0x4d, 2, 20, 1, 0, 0, 0xf7];
  request[8] = (128 - request.slice(1, 8).reduce((a, b) => a + b, 0) % 128) % 128;
  from(USB, ...request);
  peak(0.1);
  let reply = null;
  for (let out; (out = c.sim_midi_output());) {
    const bytes = new Uint8Array(c.memory.buffer, c.sim_file(), out & 255).slice();
    if (bytes[5] === (20 | 64)) reply = bytes;
  }
  check('command 20 is answered over USB', reply !== null && reply.length === 108, reply ? `${reply.length} bytes` : 'no reply');
  if (reply) {
    const data = [];
    for (let i = 8, v = 0, bits = 0; i < reply.length - 2; i++) {
      v |= reply[i] << bits; bits += 7;
      if (bits >= 8) { data.push(v & 255); v >>= 8; bits -= 8; }
    }
    const w = (source, k) => new DataView(Uint8Array.from(data).buffer).getUint32(1 + (source * 7 + k) * 4, true);
    const counts = (source) => [0, 1, 2, 3, 4, 5].map((k) => w(source, k)).join(',');
    check('USB: 48 clocks, a start and two stops', counts(USB) === '48,1,0,2,0,0', counts(USB));
    check('DIN: a clock and two active sensing', counts(DIN) === '1,0,0,0,0,2', counts(DIN));
    check('Bluetooth: a song position and a continue', counts(BLE) === '0,0,1,0,1,0', counts(BLE));
    const gaps = w(USB, 6), shortest = gaps & 0xffff, longest = gaps >>> 16;
    check('the gaps between USB clocks are timed', shortest >= 19 && longest <= 22 && shortest <= longest, `${shortest}..${longest} ms`);
    check('no gaps on the inputs with one clock or none', (w(DIN, 6) & 0xffff) === 0xffff && (w(BLE, 6) & 0xffff) === 0xffff, 'none');
  }
  midi(0x90, 60, 100);
  level = peak(0.5);
  midi(0x80, 60, 0);
  check('and the keys still play after them', level > AUDIBLE, level.toFixed(4));
  c.sim_midi_capture(0);

  // The Clock page: KNOB 2 (SYNC) clockwise from AUTO is INT, which ignores
  // MIDI start and clock; back to AUTO they play again. (The key above went
  // through the stopped arrangement's echo: let it die away.)
  peak(4.0);
  press(GLO);
  peak(0.05);
  check('GLO shows the Clock page', vbPage() === 10, `page ${vbPage()}`);
  turn(KNOB2, 1);
  peak(0.1);
  const clocked = () => {
    let most = 0;
    from(USB, 0xfa);
    for (let i = 0; i < 48; i++) {
      from(USB, 0xf8);
      for (let b = 0; b < 7; b++) {
        const f = new Float32Array(c.memory.buffer, c.sim_render(), frames * 2);
        for (const x of f) most = Math.max(most, Math.abs(x));
      }
    }
    from(USB, 0xfc);
    peak(3.0);
    return most;
  };
  level = clocked();
  check('SYNC INT ignores MIDI start and clock', level < SILENT, level.toExponential(2));
  turn(KNOB2, -1);
  peak(0.1);
  level = clocked();
  check('SYNC AUTO follows them again', level > AUDIBLE, level.toFixed(4));
}

// PLAY: the singing monks. They start silent (a glide of about 0.7 s), sing
// in stereo with their own page and the PLAY light, and stop on PLAY or on
// any key, which then plays as usual.
const PLAY = 12;
start();
peak(0.5);
const before = flashCopy();
press(PLAY);
level = peak(3.0);
check('PLAY starts the singing monks', level > AUDIBLE, level.toFixed(4));
check('and does not clip', level < 0.999, level.toFixed(4));
check('PLAY lights up while they sing', led(PLAY) === 1, 'button light');
const monksPixels = lit();
check('their page shows the four parts', monksPixels > 2000, `${monksPixels} pixels`);
press(PLAY);
peak(1.5);
level = peak(0.3);
check('PLAY again stops them', level < SILENT && led(PLAY) === 0, level.toExponential(2));
press(PLAY);
peak(2.0);
c.sim_control(1, 7, 1);
peak(0.3);
check('a key stops them too', led(PLAY) === 0, 'button light');
level = peak(0.5);
check('and plays as usual', level > AUDIBLE, level.toFixed(4));
c.sim_control(1, 7, 0);
peak(1.5);
check('the monks leave the stored sound alone', flashCopy().every((b, i) => b === before[i]), 'flash compared');
press(PLAY);
peak(0.5);
let seconds = 0.5;
while (led(PLAY) === 1 && seconds < 40) { peak(1.0); seconds++; }
check('they finish by themselves after about 30 s', seconds >= 28 && seconds <= 32, `${seconds} s`);
check('and the page comes back', led(PLAY) === 0 && shownPage() === VERBALIZER_PAGE, `page ${shownPage()}`);

// Seven, the same hymn sung on the word "seven", is the SONG before it.
turn(PRESETS, -1);
press(PLAY);
level = peak(3.0);
check('SONG SEVEN: PLAY sings Seven, lit', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
check('and does not clip', level < 0.999, level.toFixed(4));
press(PLAY);
peak(1.5);
level = peak(0.3);
check('PLAY stops it', level < SILENT && led(PLAY) === 0, level.toExponential(2));

// REC opens Parts (page 12) for any song but a sequence, REC lit: the keys write notes there.
// On Parts it goes off and on again.
const REC = 13;
{
  const vbPageNow = () => (c.sim_lcd_context() >> 8) & 0xff;
  press(REC);
  peak(0.1);
  check('REC opens Parts with REC on', vbPageNow() === 12 && led(REC) === 1, `page ${vbPageNow()} rec ${led(REC)}`);
  press(REC);
  peak(0.1);
  check('REC on Parts turns it off', vbPageNow() === 12 && led(REC) === 0, `rec ${led(REC)}`);
  press(8);                                  // HOME
  peak(0.1);
  press(REC);
  peak(0.1);
  check('from another page REC opens Parts again, on', vbPageNow() === 12 && led(REC) === 1, `page ${vbPageNow()}`);
  press(8);
  peak(0.1);
  check('and leaving Parts turns it off', led(REC) === 0 && vbPageNow() === 0, `rec ${led(REC)}`);
}

// The arranger (step 4 of docs/arranger-plan.md). A tap on SEQ opens Parts,
// another Song. Song's ALGORITHM chooses what PLAY plays: the hymn and Seven
// as sung, then arrangements 1-6. An arrangement plays with the pages still
// shown, PLAY lit, and the keys play over it. SEQ held turns the keys into
// launch pads: F3 mutes the bass. SAVE keeps the arrangements and the song
// chosen.
{
  const SEQ = 11;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  start();
  peak(0.3);
  check('SEQ opens Parts, then Mix and Song', tapSeq() === 12 && led(SEQ) === 1 && tapSeq() === 13 && tapSeq() === 14,
    `page ${vbPage()}`);
  turn(PRESETS, -7);                          // SONG: HYMN, SEVEN, ARR 6 ... ARR 1
  peak(0.1);
  press(PLAY);
  level = peak(3.0);
  check('PLAY plays arrangement 1', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  check('with the Song page still shown', vbPage() === 14 && shownPage() === VERBALIZER_PAGE, `page ${vbPage()}`);
  c.sim_control(1, 20, 1);
  level = peak(0.5);
  c.sim_control(1, 20, 0);
  check('a key plays over it and does not stop it', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  c.sim_control(0, SEQ, 1);
  peak(0.05);
  c.sim_control(1, 0, 1);                    // F3: the bass
  peak(0.05);
  c.sim_control(1, 0, 0);
  c.sim_control(0, SEQ, 0);
  peak(0.1);
  check('SEQ held: a key is a launch pad, and the page stays', vbPage() === 14 && led(PLAY) === 1, `page ${vbPage()}`);
  press(PLAY);
  peak(3.0);
  level = peak(0.3);
  check('PLAY stops it', level < SILENT && led(PLAY) === 0, level.toExponential(2));
  press(SAVE);
  peak(0.2);
  let record = flashCopy();
  // the record: magic, mode, knobs, check (60 bytes), then stereo, crackle,
  // sync, song, slot and 3 spare, then the arrangements; the bass's mute is
  // byte 5 of an arrangement
  check('SAVE keeps the song chosen', record[KNOBS + 63] === 2 && record[KNOBS + 64] === 0, `song ${record[KNOBS + 63]}`);
  check('and the bass muted from the launch pad', record[KNOBS + 68 + 5] === 1, `mute ${record[KNOBS + 68 + 5]}`);
  start(record);
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const again = flashCopy();
  check('after a restart they are back', again[KNOBS + 63] === 2 && again[KNOBS + 68 + 5] === 1,
    `song ${again[KNOBS + 63]} mute ${again[KNOBS + 68 + 5]}`);
}

// A save from 1.0.x ("VBB1": magic, mode, the three modes' knobs, a check)
// still loads, and the next SAVE turns it into the new record without
// asking, keeping the knobs and starting the arrangements as the hymn.
{
  start();
  const old = flashCopy();
  const view = new DataView(old.buffer);
  view.setUint32(KNOBS, 0x31424256, true);
  view.setUint32(KNOBS + 4, 0, true);              // Words mode
  for (let i = 0; i < 48; i++) old[KNOBS + 8 + i] = (i * 37 + 11) & 255;
  old[KNOBS + 8] = 150;                            // Words: the word knob, "no" at 15 a word
  let sum = 0x31424256;
  for (let i = 0; i < 56; i++) sum = (Math.imul(sum, 31) + old[KNOBS + i]) >>> 0;
  view.setUint32(KNOBS + 56, sum, true);
  start(old);
  peak(0.3);
  check('a 1.0.x save loads: it starts in its mode', vbPage() === 0, `page ${vbPage()}`);
  press(SAVE);
  peak(0.2);
  const now = flashCopy();
  const same = now.subarray(KNOBS + 9, KNOBS + 56).every((b, i) => b === old[KNOBS + 9 + i]);
  check('its word is the same one on the new scale', now[KNOBS + 8] === 105, `knob ${now[KNOBS + 8]}`);
  check('and SAVE rewrites it as the new record, knobs kept, without asking',
    word(now, KNOBS) === RECORD && word(now, KNOBS + 4) === 0 && same,
    `magic ${word(now, KNOBS).toString(16)} mode ${word(now, KNOBS + 4)} knobs ${same ? 'kept' : 'changed'}`);
  check('with the song a fresh FM-1 has, SHANTY', now[KNOBS + 63] === 12, `song ${now[KNOBS + 63]}`);
}

// Parts that sing words and keystrokes (step 5): SINGS runs VOWEL, SEVEN,
// the words BLAH to ROBOT, T/S/R. The bass on "yeah", the tenor on the
// Trigger / Sustain / Release knobs; it plays, and SAVE keeps them.
{
  const SEQ = 11;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  start();
  peak(0.3);
  check('SEQ opens Parts', tapSeq() === 12, `page ${vbPage()}`);
  turn(PRESETS, -7);                          // SONG: ARR 1, from any page
  peak(0.1);
  check('PRESETS chooses the song and the page stays', vbPage() === 12, `page ${vbPage()}`);
  turn(KNOB2, 3);                            // bass: VOWEL -> SEVEN -> BLAH -> YEAH
  turn(KNOB1, 1);                            // PART: the tenor
  turn(KNOB2, 40);                           // to the end: T/S/R
  peak(0.1);
  press(PLAY);
  level = peak(3.0);
  check('an arrangement with a word and a keystroke sings', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  press(PLAY);
  peak(3.0);
  press(SAVE);
  peak(0.2);
  const record = flashCopy();
  // songs[0] at KNOBS + 68: piece, then each part (8 bytes) from byte 2:
  // sings, transpose, level, mute, solo, word
  const bass = KNOBS + 68 + 2, tenor = bass + 8;
  check('SAVE keeps the bass on "yeah"', record[bass] === 2 && record[bass + 5] === 1,
    `sings ${record[bass]} word ${record[bass + 5]}`);
  check('and the tenor on the keystroke', record[tenor] === 3, `sings ${record[tenor]}`);
}

// A save from 1.1.x ("VBB2": the arrangements without takes, 62 bytes each,
// the check after them) still loads, and SAVE turns it into the new record.
{
  // made from this build's own save of the defaults, packed down
  start();
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const old = flashCopy();
  const view = new DataView(old.buffer);
  view.setUint32(KNOBS, 0x32424256, true);
  for (let s = 0; s < 6; s++)
    old.copyWithin(KNOBS + 68 + s * 62, KNOBS + 68 + s * 194, KNOBS + 68 + s * 194 + 62);
  old[KNOBS + 63] = 3;                             // song: ARR 2
  old[KNOBS + 64] = 1;                             // slot 1
  old[KNOBS + 68 + 62 + 5] = 1;                    // ARR 2: the bass muted
  old.fill(0xff, KNOBS + 444, KNOBS + 4096);
  let sum = 0x31424256;
  for (let i = 0; i < 440; i++) sum = (Math.imul(sum, 31) + old[KNOBS + i]) >>> 0;
  view.setUint32(KNOBS + 440, sum, true);
  start(old);
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const now = flashCopy();
  const second = KNOBS + 68 + 194;
  check('and SAVE rewrites it with takes, the song and its mute kept',
    word(now, KNOBS) === RECORD && now[KNOBS + 63] === 3 && now[second + 5] === 1 &&
      now[second + 62] === 0,
    `magic ${word(now, KNOBS).toString(16)} song ${now[KNOBS + 63]} mute ${now[second + 5]}`);
}

// A save from 1.2 to 1.4 ("VBB3": the check after the six arrangements, no
// sequences) still loads: song, takes and the Words knob's word kept.
{
  start();
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const old = flashCopy();
  const view = new DataView(old.buffer);
  view.setUint32(KNOBS, 0x33424256, true);
  old[KNOBS + 8] = 17 * 15 + 0;                    // "seven"
  old[KNOBS + 63] = 1;                             // song: SEVEN
  const end = 68 + 6 * 194, take = KNOBS + 68 + 62;
  old[take] = 2;                                   // ARR 1's bass: a take
  old[take + 1] = 152;
  old.fill(0xff, KNOBS + end + 4, KNOBS + 4096);
  let sum = 0x31424256;
  for (let i = 0; i < end; i++) sum = (Math.imul(sum, 31) + old[KNOBS + i]) >>> 0;
  view.setUint32(KNOBS + end, sum, true);
  start(old);
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const now = flashCopy();
  check('a 1.4 save loads: song, take and word kept', word(now, KNOBS) === RECORD && now[KNOBS + 63] === 1 &&
    now[take] === 2 && now[take + 1] === 152 && now[KNOBS + 8] === 175,
    `song ${now[KNOBS + 63]} take ${now[take]} word knob ${now[KNOBS + 8]}`);
}

// Sequences, SEQ 1-4: the first four songs. REC opens Sequence (page 11) and
// every key writes a note; a tap on SEQ a rest; REC again the next track,
// and off after the fourth; PLAY loops it; with REC on while it plays the
// keys are recorded in time. SAVE keeps all of it.
{
  const SEQ = 11, RED = 0xf800;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  const key = (k, down = 0.15, up = 0.1) => { c.sim_control(1, k, 1); peak(down); c.sim_control(1, k, 0); peak(up); };
  const red = (x, y, w, h) => { const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600); let n = 0;
    for (let r = y; r < y + h; r++) for (let q = x; q < x + w; q++) n += px[r * 240 + q] === RED; return n; };
  // the four sequences follow the arrangements: 32 bytes of parts, tempo,
  // knobs, then the pattern: bars and 64 steps a track; padded to 296
  const at = (n) => KNOBS + 68 + 6 * 194 + n * 294;
  const save = () => { press(SAVE); peak(0.2); return flashCopy(); };
  const steps = (flash, n, track) => Array.from(flash.subarray(at(n) + 37 + track * 64, at(n) + 37 + track * 64 + 64));
  const gp = (k) => (53 + k - 20) * 4;
  start();
  peak(0.3);
  turn(PRESETS, -20);                        // to the first song: SEQ 1
  const undo = () => { c.sim_control(0, SEQ, 1); peak(0.05); press(REC); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); };
  const count = (flash, n, track) => steps(flash, n, track).filter((x) => x !== 0 && x !== 255).length;
  const backing = save();
  check('SEQ 1 to 4 start as backings: tracks 1 to 3 written, 4 empty, four bars', [0, 1, 2, 3].every((n) =>
    [0, 1, 2].every((k) => count(backing, n, k) > 3) && steps(backing, n, 3).every((x) => x === 0) && (backing[at(n) + 36] & 7) === 4),
    [0, 1, 2, 3].map((n) => [0, 1, 2, 3].map((k) => count(backing, n, k)).join()).join(' '));
  check('at their songs\' tempos', [0, 1, 2, 3].map((n) => backing[at(n) + 32]).join() === '100,88,150,112',
    [0, 1, 2, 3].map((n) => backing[at(n) + 32]).join());
  press(PLAY);
  level = peak(3.0);
  check('PLAY sings SEQ 1\'s backing', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  press(REC); peak(0.1);
  c.sim_control(1, 9, 1); peak(0.6); c.sim_control(1, 9, 0); peak(0.3);
  press(REC); peak(0.1);
  check('REC is on for track 4, and off after it', led(REC) === 0 && led(PLAY) === 1, `rec ${led(REC)}`);
  press(PLAY); peak(1.0);
  const sung = save();
  check('and what was sung is on track 4, the backing as it was', count(sung, 0, 3) === 1 && steps(sung, 0, 3).includes(gp(9)) &&
    [0, 1, 2].every((k) => steps(sung, 0, k).join() === steps(backing, 0, k).join()), steps(sung, 0, 3).join());
  start(sung);
  peak(0.3);
  check('after a restart it is back', save().subarray(KNOBS, KNOBS + 4096).every((x, i) => x === sung[KNOBS + i]), 'sector compared');
  // a save whose sequences were never written (no 0x40 in bars) gets the backings
  const blank = sung.slice(), bv = new DataView(blank.buffer);
  for (let n = 0; n < 4; n++) { blank.fill(0, at(n) + 37, at(n) + 293); blank[at(n) + 36] = 2; }
  const end = at(4) + 8 * 144;
  let sum = 0x31424256;
  for (let i = KNOBS; i < end; i++) sum = (Math.imul(sum, 31) + blank[i]) >>> 0;
  bv.setUint32(end, sum, true);
  start(blank);
  peak(0.3);
  check('a save with empty sequences gets the backings', save().subarray(at(0), at(4)).every((x, i) => x === backing[at(0) + i]), 'sequences compared');
  // cleared track by track, it is a plain loop of one's own
  turn(KNOB1, -3); tapSeq(); if (vbPage() !== 11) tapSeq();
  turn(KNOB1, -3);
  undo(); turn(KNOB1, 1); undo(); turn(KNOB1, 1); undo();
  const plain = save();
  check('SEQ held + REC on each track leaves a blank loop', [0, 1, 2, 3].every((k) => count(plain, 0, k) === 0) &&
    plain[at(0) + 36] === 0x42 && plain[at(0) + 32] === 100, `bars ${plain[at(0) + 36]}`);
  undo();
  check('and once more brings the backing back', save().subarray(at(0), at(1)).every((x, i) => x === backing[at(0) + i]), 'sequence compared');
  start(plain);
  peak(0.3);
  check('a loop saved blank stays blank', save()[at(0) + 36] === 0x42, 'bars');
  press(PLAY);
  level = peak(1.0);
  check('and PLAY does not start it', led(PLAY) === 0 && level < SILENT, `light ${led(PLAY)}`);
  check('SEQ opens Sequence, then Mix, then round', tapSeq() === 11 && tapSeq() === 13 && tapSeq() === 11, `page ${vbPage()}`);
  turn(SELECT, 1);
  check('SELECT goes on to Mix, the last page there is', vbPage() === 13 && (turn(SELECT, 1), vbPage()) === 13, `page ${vbPage()}`);
  press(HOME);
  peak(0.1);
  press(REC);
  peak(0.1);
  check('REC opens Sequence with REC on', vbPage() === 11 && led(REC) === 1, `page ${vbPage()} rec ${led(REC)}`);
  c.sim_control(1, 0, 1);
  level = peak(0.15);
  c.sim_control(1, 0, 0);
  peak(0.1);
  check('a key sounds as it is written', level > AUDIBLE, level.toFixed(4));
  tapSeq();                                  // a rest
  check('SEQ writes a rest: the page stays', vbPage() === 11, `page ${vbPage()}`);
  key(5);
  turn(KNOB1 + 2, -1);                       // NOTE: an eighth
  key(7);
  key(8);
  let flash = save();
  let written = steps(flash, 0, 0);
  const note = (k, n) => [gp(k), ...Array(n - 1).fill(255)];
  const expected = [...note(0, 4), 0, 0, 0, 0, ...note(5, 4), ...note(7, 2), ...note(8, 2)];
  check('four keys and a rest are written one after another',
    written.slice(0, 16).join() === expected.join() && written.slice(16).every((x) => x === 0), written.slice(0, 18).join());
  press(REC);
  peak(0.1);
  key(12);
  flash = save();
  check('REC again: the next track, from its start', led(REC) === 1 && steps(flash, 0, 1).slice(0, 2).join() === note(12, 2).join(),
    steps(flash, 0, 1).slice(0, 4).join());
  press(REC); peak(0.1);
  press(REC); peak(0.1);
  check('on to the fourth', led(REC) === 1, `rec ${led(REC)}`);
  press(REC); peak(0.1);
  check('and then off', led(REC) === 0 && vbPage() === 11, `rec ${led(REC)}`);
  press(PLAY);
  level = peak(2.0);
  check('PLAY sings it', level > AUDIBLE && level < 0.999 && led(PLAY) === 1, level.toFixed(4));
  peak(10);
  level = peak(3.0);
  check('and loops', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  // recorded in time, on the third track, which is still empty
  press(REC);                                // it is the one shown
  peak(0.2);
  check('REC while it plays', led(REC) === 1 && led(PLAY) === 1, `rec ${led(REC)}`);
  c.sim_control(1, 10, 1);
  peak(0.6);                                 // a beat at 100 BPM
  check('a playhead and the note in red', red(16, 31, 216, 44) > 30, `${red(16, 31, 216, 44)} pixels`);
  c.sim_control(1, 10, 0);
  peak(0.3);
  midi(0x90, 72, 100);                       // over MIDI too
  peak(0.3);
  midi(0x80, 72, 0);
  peak(0.3);
  press(REC); peak(0.1);
  press(PLAY);
  peak(3.0);
  check('PLAY stops it', led(PLAY) === 0 && peak(0.3) < SILENT, 'stopped');
  flash = save();
  written = steps(flash, 0, 2).slice(0, 32);
  // the length of the note with this pitch, round the loop's end at most cut
  const length = (g) => { const i = written.indexOf(g); let n = 1; while (written[i + n] === 255) n++; return i < 0 ? 0 : n; };
  const a = written.indexOf(gp(10)), b = written.indexOf((72 - 20) * 4);
  check('the key and the MIDI note are on the track, as far apart as played', a >= 0 && b >= 0 &&
    Math.abs((b - a + 32) % 32 - 6) <= 1, written.join());
  check('and as long as held', Math.abs(length(gp(10)) - 4) <= 1 || a + 4 > 32, `${length(gp(10))} steps`);
  turn(ALGORITHM, 1);                        // SINGS: LA to AH-OO
  turn(KNOB2, 2);                            // four bars
  flash = save();
  check('WORD is what the track sings, BARS the loop', flash[at(0) + 2 * 8 + 0] === 2 && flash[at(0) + 36] === 0x44,
    `parts ${Array.from(flash.subarray(at(0), at(0) + 32)).join()} bars ${flash[at(0) + 36]}`);
  check('SAVE keeps the song: SEQ 1', flash[KNOBS + 63] === 8, `song ${flash[KNOBS + 63]}`);
  start(flash);
  peak(0.3);
  const again = save();
  check('after a restart it is all back', again.subarray(KNOBS, KNOBS + 4096).every((x, i) => x === flash[KNOBS + i]), 'sector compared');
  press(PLAY);
  level = peak(2.0);
  check('and plays', level > AUDIBLE, level.toFixed(4));
  // to an arrangement and back while it plays
  tapSeq();
  turn(PRESETS, 9);                          // past the five templates to ARR 1
  check('SONG ARR 1: Parts in place of Sequence', vbPage() === 12, `page ${vbPage()}`);
  peak(4.0);
  level = peak(1.0);
  check('which takes over', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  turn(PRESETS, -9);
  peak(4.0);
  level = peak(10.0);                        // its loop is 9.6 s, half of it empty
  check('and back to SEQ 1', level > AUDIBLE && led(PLAY) === 1 && vbPage() === 11, level.toFixed(4));
  turn(KNOB1, -3);                           // from the empty track 4 to track 1
  c.sim_control(0, SEQ, 1); peak(0.05);
  press(REC);
  c.sim_control(0, SEQ, 0); peak(0.05);
  press(PLAY);
  peak(3.0);
  flash = save();
  check('SEQ held + REC clears the track', steps(flash, 0, 0).every((x) => x === 0) && steps(flash, 0, 1)[0] === gp(12),
    steps(flash, 0, 0).slice(0, 8).join());
}

// SHANTY, the song template a fresh FM-1 starts on: SEQ opens Template and
// Voices (pages 15 and 16), PLAY loops it, its eight settings change it as it
// plays, the keys sing the lead over it, REC writes a lead of the player's
// own, SEQ held + REC takes that back and then everything. SAVE keeps it.
{
  const SEQ = 11, KNOB3 = KNOB1 + 2;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  const key = (k) => { c.sim_control(1, k, 1); peak(0.15); c.sim_control(1, k, 0); peak(0.1); };
  const save = () => { press(SAVE); peak(0.2); return flashCopy(); };
  const undo = () => { c.sim_control(0, SEQ, 1); peak(0.05); press(REC); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); };
  // after the sequences: tempo, used, spare, then the settings
  const at = KNOBS + 68 + 6 * 194 + 4 * 294, set = at + 4, lead = set + 12;
  const settings = (f) => Array.from(f.subarray(set, set + 12));
  start(undefined, 'as it comes');
  peak(0.3);
  const fresh = save();
  check('a fresh FM-1 has SHANTY chosen, at 100 BPM in A', fresh[KNOBS + 63] === 12 && fresh[at] === 100 && fresh[set + 1] === 9,
    `song ${fresh[KNOBS + 63]} tempo ${fresh[at]} settings ${settings(fresh).join()}`);
  press(PLAY);
  level = peak(4.0);
  check('PLAY sings it', level > AUDIBLE && level < 0.999 && led(PLAY) === 1, level.toFixed(4));
  check('SEQ opens Template, then Voices, then round', tapSeq() === 15 && tapSeq() === 16 && tapSeq() === 15, `page ${vbPage()}`);
  turn(SELECT, 5);
  check('SELECT ends on Voices, and goes back over the hidden pages to Clock', vbPage() === 16 && (turn(SELECT, -2), vbPage()) === 10, `page ${vbPage()}`);
  tapSeq();
  if (vbPage() !== 15) tapSeq();
  turn(KNOB1, 2);                            // KEY: A to B
  turn(KNOB2, 3);                            // CHORDS: HARBOR
  turn(KNOB3, 2);                            // GROOVE: HAUL
  turn(KNOB4, 4);                            // TEMPO
  tapSeq();
  turn(KNOB1, 1);                            // LEAD: LYRIC 2
  turn(KNOB2, 1);                            // BACKING: HO to AWAY
  turn(KNOB3, -3);                           // BALANCE
  turn(KNOB4, -1);                           // ECHO
  level = peak(3.0);
  check('its settings turn while it plays', level > AUDIBLE && led(PLAY) === 1 && vbPage() === 16, level.toFixed(4));
  let flash = save();
  check('and SAVE keeps all eight', settings(flash).join() === '0,11,3,3,2,2,253,0,2,23,2,21' && flash[at] > 100,
    `${settings(flash).join()} tempo ${flash[at]}`);
  start(flash);
  peak(0.3);
  check('after a restart they are back', save().subarray(KNOBS, KNOBS + 4096).every((x, i) => x === flash[KNOBS + i]), 'sector compared');
  tapSeq();
  undo();
  check('SEQ held + REC asks first', save()[set + 1] === 11, 'key kept');
  undo();
  flash = save();
  check('and the second time puts the song back as written',
    flash.subarray(at, at + 144).every((x, i) => x === fresh[at + i]), settings(flash).join());
  // REC: a lead of one's own, key by key
  press(HOME); peak(0.1);
  press(REC); peak(0.1);
  check('REC opens Voices with REC on', vbPage() === 16 && led(REC) === 1, `page ${vbPage()} rec ${led(REC)}`);
  key(4);
  tapSeq();
  key(7);
  flash = save();
  const note = (k) => [(53 + k - 20) * 4, 255, 255, 255];
  check('the keys write a lead of their own, SEQ a rest', flash[set + 7] === 1 && vbPage() === 16 &&
    Array.from(flash.subarray(lead, lead + 14)).join() === [...note(4), 0, 0, 0, 0, ...note(7), 0, 0].join(),
    Array.from(flash.subarray(lead, lead + 14)).join());
  press(PLAY);
  peak(5.0);
  c.sim_control(1, 9, 1); peak(0.5); c.sim_control(1, 9, 0); peak(0.3);
  flash = save();
  check('and in time while it plays', Array.from(flash.subarray(lead + 16, lead + 128)).includes(note(9)[0]), 'a third note');
  press(REC); peak(0.1);
  check('REC again: off, the song goes on', led(REC) === 0 && led(PLAY) === 1 && vbPage() === 16, `rec ${led(REC)}`);
  undo();
  flash = save();
  check('SEQ held + REC brings the written lead back', flash[set + 7] === 0 && flash[set + 1] === 9, `own ${flash[set + 7]}`);
  // the lead off, the keys play over it
  turn(KNOB1, -1);
  c.sim_control(1, 9, 1);
  level = peak(0.5);
  c.sim_control(1, 9, 0);
  check('LEAD off: the keys sing over it', level > AUDIBLE && led(PLAY) === 1 && save()[set + 4] === 0, level.toFixed(4));
  // LOUNGE, the other template: the same pages, its own song and settings
  turn(PRESETS, 1);
  check('SONG goes on to LOUNGE, on the same pages', vbPage() === 16, `page ${vbPage()}`);
  peak(4.0);
  level = peak(3.0);
  check('which takes over', level > AUDIBLE && level < 0.999 && led(PLAY) === 1, level.toFixed(4));
  turn(KNOB1, 2);                            // LEAD: LYRIC 3
  const two = save(), second = at + 144;
  check('and SAVE keeps it beside SHANTY', two[KNOBS + 63] === 13 && two[second] === 88 && two[second + 2] === 1 &&
    two[second + 4] === 1 && two[second + 8] === 3 && two[set + 4] === 0, Array.from(two.subarray(second, second + 16)).join());
  start(two);
  peak(0.3);
  check('after a restart it is back', save().subarray(KNOBS, KNOBS + 4096).every((x, i) => x === two[KNOBS + i]), 'sector compared');
  tapSeq();
  press(PLAY);
  peak(1.0);
  turn(PRESETS, 4);
  check('SONG goes on past CHIP, FOLK and WEAVE to ARR 1 and Parts', vbPage() === 12, `page ${vbPage()}`);
  peak(4.0);
  turn(PRESETS, -6);
  check('and back past the five to SEQ 4 and Sequence', vbPage() === 11, `page ${vbPage()}`);
  press(PLAY);
  peak(2.0);
  // the save of the build before the templates ("VBB4") still loads
  const old = flash.slice(), view = new DataView(old.buffer);
  view.setUint32(KNOBS, 0x34424256, true);
  old[KNOBS + 63] = 8;                             // SEQ 1
  old.fill(0xff, at + 4, KNOBS + 4096);
  let sum = 0x31424256;
  for (let i = 0; i < at - KNOBS; i++) sum = (Math.imul(sum, 31) + old[KNOBS + i]) >>> 0;
  view.setUint32(at, sum, true);
  start(old);
  peak(0.3);
  flash = save();
  check('a save without templates loads, SHANTY as written', word(flash, KNOBS) === RECORD && flash[KNOBS + 63] === 8 &&
    flash.subarray(at, at + 144).every((x, i) => x === fresh[at + i]), `song ${flash[KNOBS + 63]}`);
  // the save of the build with two templates ("VBB5") loads them, and CHIP and FOLK as written
  const five = two.slice(), view5 = new DataView(five.buffer), end5 = at + 2 * 144;
  view5.setUint32(KNOBS, 0x35424256, true);
  five.fill(0xff, end5, KNOBS + 4096);
  let sum5 = 0x31424256;
  for (let i = 0; i < end5 - KNOBS; i++) sum5 = (Math.imul(sum5, 31) + five[KNOBS + i]) >>> 0;
  view5.setUint32(end5, sum5, true);
  start(five);
  peak(0.3);
  flash = save();
  check('a save with two templates loads, CHIP, FOLK and WEAVE as written',
    word(flash, KNOBS) === RECORD && flash[KNOBS + 63] === 13 && flash[second + 4] === 1 &&
    flash.subarray(end5, end5 + 432).every((x, i) => x === fresh[end5 + i]) && flash[end5] === 150 && flash[end5 + 144] === 112 &&
    flash[end5 + 288] === 66,
    `song ${flash[KNOBS + 63]} lead ${flash[second + 4]} tempos ${flash[end5]} ${flash[end5 + 144]}`);
  // and the save of the build with four ("VBB6"), WEAVE as written
  const six = two.slice(), view6 = new DataView(six.buffer), end6 = at + 4 * 144;
  view6.setUint32(KNOBS, 0x36424256, true);
  six.fill(0xff, end6, KNOBS + 4096);
  let sum6 = 0x31424256;
  for (let i = 0; i < end6 - KNOBS; i++) sum6 = (Math.imul(sum6, 31) + six[KNOBS + i]) >>> 0;
  view6.setUint32(end6, sum6, true);
  start(six);
  peak(0.3);
  flash = save();
  check('a save with four templates loads, WEAVE as written',
    word(flash, KNOBS) === RECORD && flash[KNOBS + 63] === 13 && flash[second + 4] === 1 &&
    flash.subarray(end6, end6 + 144).every((x, i) => x === fresh[end6 + i]) && flash[end6] === 66,
    `song ${flash[KNOBS + 63]} lead ${flash[second + 4]} tempo ${flash[end6]}`);
}

// REC (docs/arranger-plan.md): REC on, nothing playing, KNOB 4 is POSITION
// and a key gives the part's note there its pitch, the take moving to that
// phrase; the lanes are the score around a red playhead, the part's notes
// red. With REC on, PLAY records the part's first phrase from the keys; REC
// while an arrangement plays arms its next phrase, the light blinking. SAVE
// keeps the take; SEQ held + REC clears it.
{
  const SEQ = 11, RED = 0xf800;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  const recLight = () => { let on = 0; for (let i = 0; i < 8; i++) { peak(0.07); on += led(REC); } return on; };
  const lanesRed = () => { const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600); let n = 0;
    for (let r = 31; r < 75; r++) for (let q = 16; q < 232; q++) n += px[r * 240 + q] === RED; return n; };
  const take = KNOBS + 68 + 62;              // ARR 1, the bass's take
  start();
  peak(0.3);
  tapSeq();
  turn(PRESETS, -7);                          // ARR 1; still Parts, the bass
  peak(2.5);
  check('Parts, REC off: no red in the lanes', lanesRed() === 0, `${lanesRed()} red pixels`);
  press(REC);
  peak(0.3);
  check('REC on: the playhead and the bass\'s notes are red', recLight() === 8 && lanesRed() > 150,
    `light ${led(REC)} red ${lanesRed()}`);
  c.sim_control(1, 5, 1);                    // A#3: gp (58 - 20) x 4
  peak(0.3);
  c.sim_control(1, 5, 0);
  peak(0.3);
  for (let i = 0; i < 32; i++) { turn(KNOB4, 1); peak(0.05); }   // POSITION 2:1.1, a detent at a time
  {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600); let eye = 0;
    for (let r = 16; r < 117; r++) for (let q = 8; q < 109; q++) eye += px[r * 240 + q] === RED;
    check('POSITION opens no popup: the lanes stay, scrolled', eye < 400 && lanesRed() > 50, `eye area ${eye} lanes ${lanesRed()}`);
  }
  c.sim_control(1, 9, 1);                    // D4
  peak(0.3);
  c.sim_control(1, 9, 0);
  peak(0.3);
  press(SAVE);
  peak(0.2);
  let record = flashCopy();
  // the first key moved POSITION on to the next note; 32 more is that
  // note's place in phrase 2
  const written = Array.from(record.subarray(take + 1, take + 33));
  check('a key writes the note at POSITION; the take follows it to phrase 2',
    record[take] === 2 && written.includes((62 - 20) * 4) && led(PLAY) === 0,
    `phrase ${record[take]} steps ${written.join(',')}`);
  press(PLAY);                               // REC on: the first phrase records
  peak(0.3);
  check('PLAY with REC on records the bass\'s first phrase', led(PLAY) === 1 && recLight() === 8, `light ${led(REC)}`);
  for (const key of [5, 7, 9]) {
    c.sim_control(1, key, 1);
    peak(0.6);
    c.sim_control(1, key, 0);
    peak(0.2);
  }
  peak(8.0);                                 // past the phrase's end
  press(REC);                                // off
  peak(0.1);
  press(REC);                                // on again while it plays: armed
  const light = recLight();
  check('REC while it plays arms the next phrase, the light blinking', light > 0 && light < 8, `light ${light}/8`);
  press(REC);
  peak(0.1);
  check('and REC again calls it off', recLight() === 0, `light ${led(REC)}`);
  press(PLAY);
  peak(3.0);
  press(SAVE);
  peak(0.2);
  record = flashCopy();
  const steps = Array.from(record.subarray(take + 1, take + 33));
  const notes = steps.filter((s) => s !== 0 && s !== 255).length;
  check('SAVE keeps the take recorded', record[take] === 1 && notes === 3,
    `phrase ${record[take]} steps ${steps.join(',')}`);
  c.sim_control(0, SEQ, 1);
  peak(0.05);
  press(REC);
  peak(0.05);
  c.sim_control(0, SEQ, 0);
  peak(0.1);
  press(SAVE);
  peak(0.2);
  record = flashCopy();
  check('SEQ held + REC clears it, and the page stays', record[take] === 0 && vbPage() === 12,
    `phrase ${record[take]} page ${vbPage()}`);
}

// Before any SAVE, ARR 2-6 are examples that loop: ARR 6 is phrase 1 alone.
{
  const SEQ = 11;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  start();
  peak(0.3);
  turn(PRESETS, -2);                         // HYMN, SEVEN, ARR 6
  press(PLAY);
  peak(20.0);
  level = peak(1.0);
  check('example ARR 6 still sings after 20 s: it loops', level > AUDIBLE && led(PLAY) === 1, level.toFixed(4));
  press(PLAY);
  peak(3.0);
}

// On Parts the keys sing the part shown, in its SINGS voice, and ALGORITHM
// is SINGS. SEL opens the title page: the big eye, THE VERBALIZER in green,
// and text that KNOB 1 scrolls; SEL again, the page as it was.
{
  const SEQ = 11, SCL = 3, GREEN = 0x07e0, RED = 0xf800;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  const area = (x, y, w, h) => {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600), out = [];
    for (let r = y; r < y + h; r++) for (let q = x; q < x + w; q++) out.push(px[r * 240 + q]);
    return out;
  };
  const same = (a, b) => a.every((p, i) => p === b[i]);
  start();
  peak(0.3);
  tapSeq();                                  // Parts
  turn(PRESETS, -7);                          // ARR 1
  c.sim_control(1, 14, 1);
  level = peak(0.5);
  c.sim_control(1, 14, 0);
  check('on Parts a key sings the part', level > AUDIBLE && led(SCL) === 0, level.toFixed(4));
  peak(1.5);
  level = peak(0.3);
  check('and falls silent after it', level < SILENT, level.toExponential(2));
  turn(ALGORITHM, 1);
  peak(0.3);
  press(SAVE);
  peak(0.2);
  // ARR 1's bass: its SINGS byte follows the piece and a byte of padding
  check('ALGORITHM on Parts turns SINGS, and the page stays', vbPage() === 12 && flashCopy()[KNOBS + 68 + 2] === 1,
    `page ${vbPage()} sings ${flashCopy()[KNOBS + 68 + 2]}`);
  press(SCL);
  peak(0.3);
  const green = area(36, 98, 168, 14).filter((p) => p === GREEN).length;
  const red = area(81, 11, 79, 79).filter((p) => p === RED).length;
  check('SEL: the title page, lit, with THE VERBALIZER in green and the big eye', led(SCL) === 1 && green > 300 && red > 800,
    `light ${led(SCL)} green ${green} red ${red}`);
  const text = area(6, 120, 228, 110);
  turn(KNOB1, 3);
  peak(0.2);
  check('KNOB 1 scrolls its text', !same(text, area(6, 120, 228, 110)), 'text compared');
  turn(KNOB1, -3);
  peak(0.2);
  check('and back', same(text, area(6, 120, 228, 110)), 'text compared');
  press(SCL);
  peak(0.3);
  check('SEL again: Parts as it was', led(SCL) === 0 && vbPage() === 12 &&
    area(36, 98, 168, 14).filter((p) => p === GREEN).length < 300, `page ${vbPage()}`);
}

// Another SONG while one plays takes over without a stop: the hymn, then
// ARR 1 a moment after, then ARR 2 on ARR 1's next bar.
{
  const SEQ = 11;
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  const area = (x, y, w, h) => {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600), out = [];
    for (let r = y; r < y + h; r++) for (let q = x; q < x + w; q++) out.push(px[r * 240 + q]);
    return out;
  };
  start();
  peak(0.3);
  tapSeq();                                  // Parts
  const empty = area(16, 33, 216, 40);
  press(PLAY);                               // the hymn, as sung
  peak(3.0);
  turn(PRESETS, -7);                          // ARR 1
  peak(3.0);
  level = peak(0.5);
  const blocks = area(16, 33, 216, 40).filter((p, i) => p !== empty[i]).length;
  check('SONG while the hymn plays: ARR 1 takes over', level > AUDIBLE && led(PLAY) === 1 && blocks > 300,
    `${level.toFixed(4)} ${blocks} pixels`);
  turn(PRESETS, 1);                          // ARR 2
  let quiet = 1;
  for (let i = 0; i < 30; i++) quiet = Math.min(quiet, peak(0.1));
  check('and ARR 2 after it, still playing', led(PLAY) === 1 && peak(0.5) > AUDIBLE, `quietest ${quiet.toFixed(4)}`);
  press(PLAY);
  peak(3.0);
  check('PLAY stops it', led(PLAY) === 0 && peak(0.3) < SILENT, 'stopped');
}

// FORMANT, the last phoneme on Trigger, Sustain and Release: the tract as
// the Formant pages set it.
{
  start();
  peak(0.3);
  turn(KNOB1, 30);                           // Trigger PHONEME, to the end of the list
  peak(0.3);
  press(SAVE);
  peak(0.2);
  check('FORMANT ends the phoneme list', flashCopy()[KNOBS + 8 + 16] === 10, `knob ${flashCopy()[KNOBS + 8 + 16]}`);
  c.sim_control(1, 7, 1);
  level = peak(0.6);
  c.sim_control(1, 7, 0);
  check('and sounds', level > AUDIBLE, level.toFixed(4));
  peak(1.5);
}

// The arranger's screen (section 6 of docs/arranger-plan.md): lanes of
// note blocks on Parts that scroll while it plays, the chain on Song with
// the playing slot lit, and the tempo in the header in place of the title.
{
  const SEQ = 11, ACCENT = 0xaff5;
  const area = (x, y, w, h) => {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600), out = [];
    for (let r = y; r < y + h; r++) for (let q = x; q < x + w; q++) out.push(px[r * 240 + q]);
    return out;
  };
  const same = (a, b) => a.every((p, i) => p === b[i]);
  const tapSeq = () => { c.sim_control(0, SEQ, 1); peak(0.05); c.sim_control(0, SEQ, 0); peak(0.05); return vbPage(); };
  start();
  peak(0.3);
  const title = area(0, 0, 135, 29);
  tapSeq();
  check('Parts shows the tempo in the header', !same(title, area(0, 0, 135, 29)), 'header compared');
  const empty = area(16, 33, 216, 40);
  turn(PRESETS, -7);                          // ARR 1 (PLAY closes its popup)
  press(PLAY);
  peak(3.0);
  const lanes = area(16, 33, 216, 40);
  const blocks = lanes.filter((p, i) => p !== empty[i]).length;
  check('Parts draws note blocks while it plays', blocks > 300, `${blocks} pixels`);
  peak(1.0);
  check('and they scroll', !same(lanes, area(16, 33, 216, 40)), 'lanes compared');
  tapSeq();                                  // Mix
  tapSeq();                                  // Song
  peak(0.3);
  const litSlots = area(8, 34, 224, 17).filter((p) => p === ACCENT).length;
  check('Song lights the slot playing', litSlots > 100, `${litSlots} pixels`);
  press(PLAY);
  peak(3.0);
  press(8);                                  // HOME: Words
  peak(0.3);
  check('stopped, Words shows the title again', same(title, area(0, 0, 135, 29)), 'header compared');
}

// PRESETS is SONG and ALGORITHM is WORD on every page; SELECT turns the
// banks of KNOB 1-4. WORD's list is T/S/R, then the words: on Trigger it
// shows T/S/R, and a turn sets the Words mode's word (knob 0 of the first
// knob set) to the first, leaves the trigger phoneme (knob 0 of the second)
// alone and goes to Words; back to T/S/R goes to Trigger. Turning any of them opens the knob popup: the big eye's
// red iris, and a list that rolls to the new value and settles. A button
// closes it; so does 2 s without a turn.
{
  const RED = 0xf800;
  const area = (x, y, w, h) => {
    const px = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600), out = [];
    for (let r = y; r < y + h; r++) for (let q = x; q < x + w; q++) out.push(px[r * 240 + q]);
    return out;
  };
  const same = (a, b) => a.every((p, i) => p === b[i]);
  const red = () => area(8, 16, 101, 101).filter((p) => p === RED).length;
  start();
  peak(0.3);
  press(SAVE);
  peak(0.2);
  const before = flashCopy();
  check('it starts on Trigger, with no popup', vbPage() === 1 && red() < 100, `page ${vbPage()} red ${red()}`);
  turn(ALGORITHM, 1);
  peak(0.05);
  check('WORD opens the popup with the big eye', red() > 800, `${red()} red pixels`);
  peak(0.5);
  press(SAVE);
  peak(0.2);
  check('SAVE closes it', red() < 100, `${red()} red pixels`);
  const after = flashCopy();
  check('WORD on Trigger (T/S/R) goes on to the first word', after[KNOBS + 8] === 5,
    `${before[KNOBS + 8]} -> ${after[KNOBS + 8]}`);
  check('and leaves the trigger phoneme alone', after[KNOBS + 8 + 16] === before[KNOBS + 8 + 16],
    `${before[KNOBS + 8 + 16]} -> ${after[KNOBS + 8 + 16]}`);
  check('and goes to the Words page', vbPage() === 0, `page ${vbPage()}`);
  turn(KNOB1, 1);                            // LENGTH
  peak(0.04);
  const rolling = area(116, 8, 116, 116);
  peak(0.6);
  const settled = area(116, 8, 116, 116);
  peak(0.3);
  check('the list rolls to the new value', !same(rolling, settled), 'window compared');
  check('and settles there', same(settled, area(116, 8, 116, 116)), 'window compared');
  peak(2.5);
  check('the popup goes 2 s after the last turn', red() < 100 && vbPage() === 0, `${red()} red pixels`);
  // MASTER opens no popup: it names its level on the bottom line instead.
  const bottom = () => area(6, 231, 228, 7);
  const hint = bottom();
  c.sim_control(3, 0, 512);                  // MASTER down from the simulator's 1023
  peak(0.3);
  check('MASTER opens no popup', red() < 100 && vbPage() === 0, `${red()} red pixels, page ${vbPage()}`);
  check('and shows its level on the bottom line', !same(hint, bottom()), 'bottom line compared');
  c.sim_control(3, 0, 1023);
  peak(1.5);
  turn(SELECT, 1);
  peak(0.3);
  check('SELECT turns the bank, with the popup', vbPage() === 1 && red() > 800, `page ${vbPage()} red ${red()}`);
  press(8);                                  // HOME: Words
  peak(0.3);
  turn(ALGORITHM, -1);
  peak(0.3);
  check('WORD back to T/S/R opens the Trigger pages', vbPage() === 1, `page ${vbPage()}`);
}

// Speech: command 21, as the personal grimoire sends it. The steps are its
// "I am your grimoire.", made by its speechPhrases().
{
  start();
  const steps = Buffer.from('542b45541e45512945532b43532f43001543002043041d405a2b405a2f401724400d123e0d153e17243e51273e511a3e00153e00203e03203e03073e142b3f14603a1724300e7f2d0e6d2d', 'hex');
  const message = (...body) => {
    const m = [0x7d, 0x46, 0x4d, 2, 21, 5, 6, ...body];
    return [0xf0, ...m, -m.reduce((a, b) => a + b, 0) & 127, 0xf7];
  };
  // sends it and gives the answer: its data bytes, unpacked from 7 bits
  const ask = (m) => {
    c.sim_midi_capture(1);
    midi(...m);
    peak(0.05);
    const out = c.sim_midi_output();
    const r = [...new Uint8Array(c.memory.buffer, c.sim_file(), out & 255)];
    c.sim_midi_capture(0);
    if (!out) return null;
    const data = [];
    let value = 0, bits = 0;
    for (const b of r.slice(8, -2)) {
      value |= b << bits; bits += 7;
      if (bits >= 8) { data.push(value & 255); value >>= 8; bits -= 8; }
    }
    return { head: r.slice(0, 8), sum: r.slice(1, -1).reduce((a, b) => a + b, 0) & 127, data };
  };
  const page = shownPage();
  let a = ask(message());
  check('speech: an empty message is answered', a && a.head.join() === '240,125,70,77,2,85,5,6' && a.sum === 0 && a.data[0] === 0, JSON.stringify(a));
  check('with the sounds and the most steps', a && a.data[1] === 34 && a.data[2] + a.data[3] * 256 === 336, a && a.data.join());
  level = peak(0.3);
  check('and says nothing', level < SILENT, level.toExponential(2));
  a = ask(message(45, ...steps));
  level = peak(0.8);
  check('a phrase is taken and said', a && a.data[0] === 0 && level > AUDIBLE && level < 0.999, level.toFixed(4));
  check('with the page as it was', shownPage() === page, `page ${shownPage()}`);
  peak(2);
  level = peak(0.2);
  check('it ends by itself', level < SILENT, level.toExponential(2));
  midi(...message(45, ...steps));
  peak(0.3);
  midi(...message());
  peak(0.6);
  level = peak(0.2);
  check('an empty message stops it', level < SILENT, level.toExponential(2));
  const bad = message(45, ...steps);
  bad[20] ^= 1;
  check('a damaged one is not answered', ask(bad) === null, 'no reply');
  check('nor one cut short', ask(message(45, ...steps.subarray(0, 20))) === null, 'no reply');
  check('one too long is refused', ask(message(45, ...Array(337 * 3).fill(20)))?.data[0] === 1 || 337 * 3 + 11 > 1024, 'status');
  level = peak(0.5);
  check('and none of them is heard', level < SILENT, level.toExponential(2));
  a = ask(message(45, ...Array(336 * 3).fill(20)));
  check('the longest is taken', a && a.data[0] === 0, a && a.data.join());
  level = peak(0.3);
  check('and said', level > AUDIBLE, level.toFixed(4));
  midi(...message());
  peak(1);
}

console.log(failures ? `${failures} check(s) failed` : 'all checks passed');
process.exit(failures ? 1 : 0);
