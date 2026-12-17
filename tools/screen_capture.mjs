// Captures the Verbalizer's screen from the browser simulator as a PNG,
// each pixel scaled up. Used for fmhub-screen.png, the poster The Firmware
// Hub shows: the title page that SEL opens.
//
//     node tools/screen_capture.mjs <out.png> [screen] [scale] [simulator.wasm]
//
// screen is one of: title (the default), words, trigger, parts, rec,
// sequence (two tracks written, REC on), playing (the same, looping),
// template and voices (REGGAE's two pages, playing), lead (REC on, writing
// one's own), lounge (LOUNGE, playing).
// The default scale is 4 (960 x 960) and the default simulator is
// ../fm1_open_only/build/web/simulator.wasm, as for tests/web_only_smoke.mjs.
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { deflateSync } from 'node:zlib';

const here = dirname(fileURLToPath(import.meta.url));
const [out, screen = 'title', scaleText = '4', wasm] = process.argv.slice(2);
if (!out) {
  console.error('usage: node tools/screen_capture.mjs <out.png> [title|words|trigger|parts|rec|sequence|playing|template|voices|lead|lounge] [scale] [simulator.wasm]');
  process.exit(2);
}
const scale = Number(scaleText);
const module = new WebAssembly.Module(readFileSync(wasm ?? join(here, '..', '..', 'fm1_open_only', 'build', 'web', 'simulator.wasm')));
const c = new WebAssembly.Instance(module, {}).exports;
c._initialize();
c.sim_boot(1);

const frames = c.sim_block_frames();
const run = (seconds) => { for (let i = 0; i < Math.ceil(seconds * 44100 / frames); i++) c.sim_render(); };
const press = (button) => { c.sim_control(0, button, 1); run(0.05); c.sim_control(0, button, 0); run(0.05); };
const turn = (encoder, detents) => { for (let i = 0; i < Math.abs(detents); i++) { c.sim_control(2, encoder, Math.sign(detents)); run(0.06); } };
const SCL = 3, HOME = 8, SEQ = 11, REC = 13, PRESETS = 6;

run(0.5);
if (!['title', 'template', 'voices', 'lead', 'lounge'].includes(screen)) turn(PRESETS, 20);   // from REGGAE to HYMN
switch (screen) {
  case 'title': press(SCL); break;
  case 'words': press(HOME); break;
  case 'trigger': break;
  case 'parts': press(SEQ); turn(PRESETS, -7); break;
  case 'rec': press(SEQ); turn(PRESETS, -7); press(REC); break;
  case 'sequence':
  case 'playing': {
    const key = (k) => { c.sim_control(1, k, 1); run(0.1); c.sim_control(1, k, 0); run(0.1); };
    turn(PRESETS, -20);                      // SEQ 1
    press(REC);
    [0, 0, 7, 3, 5, 5, 0, 7].forEach(key);
    press(REC);
    press(SEQ); key(12); press(SEQ); key(15); press(SEQ); key(17);
    if (screen === 'playing') { press(REC); press(REC); press(REC); press(12); }
    break;
  }
  case 'template': press(SEQ); press(12); run(6); break;
  case 'lounge': press(SEQ); turn(PRESETS, 1); press(12); run(6); break;
  case 'voices': press(SEQ); press(SEQ); press(12); run(10); break;
  case 'lead': {
    const key = (k) => { c.sim_control(1, k, 1); run(0.1); c.sim_control(1, k, 0); run(0.1); };
    press(REC);
    [4, 7, 9, 7, 4].forEach(key);
    break;
  }
  default: console.error(`unknown screen ${screen}`); process.exit(2);
}
run(2.5);                                    // past any popup and notice

const pixels = new Uint16Array(c.memory.buffer, c.sim_pixels(), 240 * 240);
const side = 240 * scale, row = 1 + side * 3, raw = Buffer.alloc(row * side);
for (let y = 0; y < side; y++) {
  raw[y * row] = 0;                          // no filter
  for (let x = 0; x < side; x++) {
    const p = pixels[(y / scale | 0) * 240 + (x / scale | 0)], at = y * row + 1 + x * 3;
    raw[at] = (p >> 11) * 255 / 31;
    raw[at + 1] = (p >> 5 & 63) * 255 / 63;
    raw[at + 2] = (p & 31) * 255 / 31;
  }
}
const crcTable = Array.from({ length: 256 }, (_, n) => {
  for (let k = 0; k < 8; k++) n = n & 1 ? 0xedb88320 ^ (n >>> 1) : n >>> 1;
  return n >>> 0;
});
const crc = (bytes) => { let x = 0xffffffff; for (const b of bytes) x = crcTable[(x ^ b) & 255] ^ (x >>> 8); return (x ^ 0xffffffff) >>> 0; };
const chunk = (type, data) => {
  const head = Buffer.alloc(8), tail = Buffer.alloc(4), body = Buffer.concat([Buffer.from(type), data]);
  head.writeUInt32BE(data.length, 0);
  head.write(type, 4);
  tail.writeUInt32BE(crc(body), 0);
  return Buffer.concat([head, data, tail]);
};
const header = Buffer.alloc(13);
header.writeUInt32BE(side, 0);
header.writeUInt32BE(side, 4);
header[8] = 8;                               // bits per channel
header[9] = 2;                               // RGB
writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', header),
  chunk('IDAT', deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
console.log(`${out}: ${screen}, ${side} x ${side}`);
