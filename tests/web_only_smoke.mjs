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
// with it, the device starts up on that storage, as after a power cycle.
function start(flash) {
  c = new WebAssembly.Instance(module, {}).exports;
  c._initialize();
  if (flash) new Uint8Array(c.memory.buffer, c.sim_flash(), FLASH_BYTES).set(flash);
  c.sim_boot(flash ? 0 : 1);
}
const flashCopy = () => new Uint8Array(c.memory.buffer, c.sim_flash(), FLASH_BYTES).slice();
start();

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

const SILENT = 1e-4, AUDIBLE = 0.01;
const OCT_UP = 1, GLO = 7, HOME = 8, SAVE = 9, ARP = 10; // buttons
const SELECT = 0, ALGORITHM = 1, KNOB1 = 2, KNOB2 = 3;   // encoders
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
const FX = 2, SCL = 3, EDIT = 6, CRT_GREEN = 0x37e6;
const green = () => new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600).reduce((n, p) => n + (p === CRT_GREEN), 0);
check('the screen is in CRT green', green() > 1000, `${green()} green pixels`);

// The battery sits left of the eye: the simulator reads 900, four green bars.
const batteryBars = () => { const p = new Uint16Array(c.memory.buffer, c.sim_pixels(), 57600); let n = 0;
  for (let y = 9; y < 20; y++) for (let x = 137; x < 159; x++) n += p[y * 240 + x] === 0x07e0; return n; };
check('the battery shows four bars', batteryBars() > 90, `${batteryBars()} bar pixels`);

// The page buttons: HOME opens Words, and the top row FX, SCL, ENV, LFO,
// EDIT, GLO opens Trigger, Sustain, Release and Formant 1-3. Each lights up
// while its page shows. Nothing is stored for it.
const vbPage = () => (c.sim_lcd_context() >> 8) & 0xff;
press(FX);
peak(0.1);
check('FX opens the Trigger page and lights up', vbPage() === 1 && led(FX) === 1 && led(HOME) === 0, `page ${vbPage()}`);
check('and is no longer a colour switch', green() > 1000, `${green()} green pixels`);
press(EDIT);
peak(0.1);
check('EDIT opens Formant 2', vbPage() === 5 && led(EDIT) === 1 && led(FX) === 0, `page ${vbPage()}`);
press(GLO);
peak(0.1);
check('GLO opens Formant 3', vbPage() === 6 && shownPage() === VERBALIZER_PAGE, `page ${vbPage()}`);
press(HOME);
peak(0.1);
check('HOME opens Words', vbPage() === 0 && led(HOME) === 1, `page ${vbPage()}`);
press(SCL);
peak(0.1);
check('SCL opens Sustain', vbPage() === 2 && led(SCL) === 1, `page ${vbPage()}`);
press(FX);
peak(2.0);
check('the settings sector is still blank', word(flashCopy(), SETTINGS) === 0xffffffff, word(flashCopy(), SETTINGS).toString(16));

// The page's shortcuts into the stock editors have nothing to open.
check('a stock editor shortcut is refused', c.sim_open(2) === -1, 'sim_open(2)');
check('and the page stays', shownPage() === VERBALIZER_PAGE, `page ${shownPage()}`);

// One page back from Trigger is Words, where ALGORITHM picks the word. The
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

// From Trigger, three pages on is Formant 1: Formants mode, a voiced vowel.
turn(SELECT, 3);
midi(0x90, 60, 127);
level = peak(0.5);
check('Formant pages play the Formants patch', level > AUDIBLE, level.toFixed(4));
turn(ALGORITHM, -40);  // VOICE down to nothing
peak(0.3);
level = peak(0.2);
check('turning VOICE down silences it', level < SILENT, level.toExponential(2));
midi(0x80, 60, 0);

// SAVE keeps the knobs.
check('the knob sector starts blank', word(flashCopy(), KNOBS) === 0xffffffff, word(flashCopy(), KNOBS).toString(16));
press(SAVE);
peak(0.2);
check('SAVE writes the knobs', word(flashCopy(), KNOBS) === 0x31424256, word(flashCopy(), KNOBS).toString(16));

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
check('SAVE twice replaces the stock data with the knobs', word(saved, KNOBS) === 0x31424256, word(saved, KNOBS).toString(16));
check('and the settings sector with the settings', word(saved, SETTINGS) === 0x31534256, word(saved, SETTINGS).toString(16));
check('the DX7 banks after them are untouched',
  saved.subarray(KNOBS + 4096).every((byte, i) => byte === foreign[KNOBS + 4096 + i]), 'sectors compared');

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

// REC: Seven, the same hymn sung on the word "seven". It starts at once.
const REC = 13;
press(REC);
level = peak(3.0);
check('REC starts Seven', level > AUDIBLE && led(REC) === 1 && led(PLAY) === 0, level.toFixed(4));
check('and does not clip', level < 0.999, level.toFixed(4));
press(PLAY);
peak(1.5);
level = peak(0.3);
check('PLAY stops Seven too, without starting the hymn', level < SILENT && led(REC) === 0 && led(PLAY) === 0,
  level.toExponential(2));
press(REC);
peak(2.0);
press(REC);
peak(1.5);
level = peak(0.3);
check('REC again stops it', level < SILENT && led(REC) === 0, level.toExponential(2));

console.log(failures ? `${failures} check(s) failed` : 'all checks passed');
process.exit(failures ? 1 : 0);
