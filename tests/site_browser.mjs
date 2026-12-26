// The studio in a real browser, driven as a player would:
//   node tests/site_browser.mjs      needs Playwright; CHROME may name a Chromium to use
import { createRequire } from 'node:module';
import { createServer } from 'node:http';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import assert from 'node:assert/strict';
const { chromium } = createRequire(process.env.PLAYWRIGHT_FROM || import.meta.url)('playwright');
const site = join(dirname(fileURLToPath(import.meta.url)), '..', 'site');
let extra = '';
const server = createServer((q, r) => {
  const p = new URL(q.url, 'http://x').pathname;
  try { const d = p === '/linked.md' ? extra : readFileSync(join(site, p === '/' ? 'index.html' : p)); r.setHeader('content-type', p.endsWith('.js') ? 'text/javascript' : p.endsWith('.md') ? 'text/plain' : 'text/html'); r.end(d); } catch { r.statusCode = 404; r.end(); }
}).listen(0);
await new Promise(r => server.once('listening', r));
const url = `http://localhost:${server.address().port}/`;
const browser = await chromium.launch({ executablePath: process.env.CHROME, args: ['--autoplay-policy=no-user-gesture-required'] });
const context = await browser.newContext({ viewport: { width: 1280, height: 1000 }, acceptDownloads: true }), page = await context.newPage(), errors = [];
page.on('pageerror', e => errors.push(e.message));
const text = () => page.evaluate(() => localStorage.getItem('verbalizer-studio:store'));
const go = async h => { await page.click(`nav a[href="#${h}"]`); await page.waitForTimeout(80); };
// the loudest sample heard in the next `ms`
const loud = ms => page.evaluate(async ms => {
  while (!audio.port) await new Promise(r => setTimeout(r, 10));
  const a = audio.ctx.createAnalyser(); a.fftSize = 2048; audio.node.connect(a); const b = new Float32Array(2048); let m = 0;
  for (const end = performance.now() + ms; performance.now() < end;) { a.getFloatTimeDomainData(b); for (const x of b) m = Math.max(m, Math.abs(x)); await new Promise(r => setTimeout(r, 15)); }
  audio.node.disconnect(a); return m;
}, ms);
await page.goto(url); await page.waitForTimeout(300);

// songs: play, then write, move, lengthen and delete a note
await page.click('#play'); assert.ok(await loud(900) > .05, 'the song is heard');
await page.click('#play'); await page.waitForTimeout(1300); assert.ok(await loud(200) < .02, 'and stops');
const box = await page.locator('#cv').boundingBox(), cell = (box.width - 40) / 64;
const spotOf = (at, n) => page.evaluate(([at, n]) => { const r = document.querySelector('#roll'), b = document.querySelector('#cv').getBoundingClientRect(); return [b.left + 40 + at * (r.clientWidth - 40) / 64 + 3, b.top + 20 + (77 - n) * 12 - r.scrollTop + 5]; }, [at, n]);
let [x, y] = await spotOf(28, 74);
await page.mouse.move(x, y); await page.mouse.down(); await page.mouse.move(x + cell * 3, y, { steps: 5 }); await page.mouse.up();
assert.match(await text(), /BAR\*\* part:4 bar:2 steps:F4,-,-,-,G4,-,A4,-,-,-,-,-,D5,-,-,-/);
await page.selectOption('#f-lyric', { label: 'EYE' }); assert.match(await text(), /LYRIC\*\* bar:2 words:4,\.,\.,\.,9,\.,3,\.,\.,\.,\.,\.,1,/);
[x, y] = await spotOf(28, 74); const [x2, y2] = await spotOf(29, 76);
await page.mouse.move(x, y); await page.mouse.down(); await page.mouse.move(x2, y2, { steps: 5 }); await page.mouse.up();
assert.match(await text(), /bar:2 steps:F4,-,-,-,G4,-,A4,-,-,-,-,-,\.,E5,-,-/, 'moved, three steps left in the bar'); assert.match(await text(), /bar:2 words:4,.*,\.,1,/, 'with its word');
await page.keyboard.press('ArrowDown'); assert.match(await text(), /\.,D#5,-,-/);
await page.keyboard.press('Delete'); assert.doesNotMatch(await text(), /D#5/);
for (let k = 0; k < 5; k++) await page.click('#undo');
assert.match(await text(), /bar:2 steps:F4,-,-,-,G4,-,A4,-,-,-,-,-,\.,\.,\.,\./, 'undone'); 

// recording from the keys, onto the left voice
const left = (await text()).match(/part:2 bar.*/g).join();
await page.click('[data-do=part][data-v="1"]'); await page.click('[data-do=rec]'); await page.waitForTimeout(700);
await page.keyboard.down('KeyQ'); await page.waitForTimeout(500); await page.keyboard.up('KeyQ'); await page.click('[data-do=rec]'); await page.click('#play');
await page.waitForTimeout(100); assert.match(await text(), /BAR\*\* part:2 .*C4.*/); assert.notEqual((await text()).match(/part:2 bar.*/g).join(), left, 'a note was recorded');

// a built-in song made one's own
await page.click('[data-do=template]'); await page.selectOption('#f-t-kind', '3'); await page.selectOption('#f-t-key', '2'); await page.click('#ask button.go'); await page.waitForTimeout(150);
assert.match(await text(), /SONG\*\* number:1 screen:FOLK bank:factory tempo:112 bars:8 swing:2/);
await page.selectOption('#f-bank', 'user'); assert.match(await text(), /screen:FOLK bank:user/);
const [wav] = await Promise.all([page.waitForEvent('download'), page.click('[data-do=wav]')]); assert.equal(wav.suggestedFilename(), 'folk.wav');

// words: spelled out, a step changed, heard; nonsense refused
await go('words'); await page.click('[data-do=word][data-v="12"]'); await page.fill('#spell', 'G OO QQ'); await page.click('[data-do=spell]');
assert.match(await page.textContent('#say'), /no sound called QQ/);
await page.fill('#spell', 'g oo n-3'); await page.click('[data-do=spell]'); assert.ok(await loud(450) > .03, 'the word is heard');
assert.match(await text(), /WORD\*\* number:12 screen:WORD1\n\*\*STEP\*\* sound:G time:30 pitch:0\n\*\*STEP\*\* sound:OO time:len25/);
await page.fill('#f-wname', 'goon!'); await page.press('#f-wname', 'Tab'); assert.match(await text(), /number:12 screen:GOON\n/);
await page.click('[data-do=step][data-v="1"]'); await page.selectOption('#f-ssound', 'AW'); await page.click('[data-do=s-right]'); await page.click('[data-do=s-add]');
await page.selectOption('#f-from', { label: 'HELLO' }); await page.click('#undo'); assert.match(await text(), /screen:GOON\n\*\*STEP\*\* sound:G/);

// sounds: dragged while sounding, renamed in its words too, kept while used
await go('sounds'); await page.click('[data-do=sound][data-v="AW"]'); await page.waitForTimeout(700);
const c = await page.locator('#chart').boundingBox();
await page.mouse.move(c.x + c.width * .8, c.y + c.height * .6); await page.mouse.down(); await page.waitForTimeout(150);
for (let k = 0; k < 10; k++) { await page.mouse.move(c.x + c.width * (.8 - k * .05), c.y + c.height * .5); await page.waitForTimeout(20); }
assert.ok(await loud(250) > .03, 'still sounding after the drag'); await page.mouse.up(); await page.waitForTimeout(400); assert.ok(await loud(150) < .01, 'and quiet when let go');
await page.fill('#f-id', 'aww'); await page.press('#f-id', 'Tab'); assert.match(await text(), /STEP\*\* sound:AWW/); assert.doesNotMatch(await text(), /sound:AW /);
await page.click('[data-do=drop-sound]'); assert.match(await page.textContent('#say'), /AWW is used in POP/);
await page.click('[data-do=copy-sound]'); await page.locator('#f-fa').fill('12'); assert.match(await text(), /SOUND\*\* id:AWW2 .* fa:12/);

// the store: kept over a reload; bad text refused; opened, added and linked
const before = await text(); await page.reload(); await page.waitForTimeout(200); await go('store'); await page.click('[data-do=text]');
assert.equal(await page.inputValue('#text'), before, 'kept');
await page.fill('#text', before.replace('tempo:104', 'tempo:9')); await page.click('[data-do=use-text]'); assert.match(await page.textContent('#problems'), /Nothing was changed[^]*tempo must be 20 to 300/); assert.equal(await text(), before);
const [md] = await Promise.all([page.waitForEvent('download'), page.click('[data-do=save]')]); assert.equal(md.suggestedFilename(), 'my-verbalizer-store.ttdb.md');
const hostile = before.replace('# My Verbalizer store', '# <img src=x onerror=alert(1)>');
await page.click('[data-do=open]'); await page.setInputFiles('#file', { name: 'a.md', mimeType: 'text/plain', buffer: Buffer.from(hostile) }); await page.waitForTimeout(150);
assert.equal(await page.locator('#page img, #say img').count(), 0); assert.match(await text(), /^# <img/);
await page.click('[data-do=add]'); await page.setInputFiles('#file', { name: 'p.md', mimeType: 'text/plain', buffer: readFileSync(join(site, '..', 'engine', 'phonemes.ttdb.md')) }); await page.waitForTimeout(150);
assert.match(await page.textContent('#say'), /No room for/);
extra = before.replace('# My Verbalizer store', '# Linked'); await page.goto(url + '?store=linked.md'); await page.waitForTimeout(400); await page.click('#ask button.go'); await page.waitForTimeout(150); assert.match(await text(), /^# Linked/);

// nothing wider than a narrow window, on any page
await page.setViewportSize({ width: 390, height: 800 });
for (const h of ['songs', 'words', 'sounds', 'store']) { await go(h); assert.ok(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), h + ' fits'); if (process.env.SHOTS) await page.screenshot({ path: `${process.env.SHOTS}/n-${h}.png` }); }
if (process.env.SHOTS) { await page.setViewportSize({ width: 1280, height: 1500 }); for (const h of ['songs', 'words', 'store']) { await go(h); await page.screenshot({ path: `${process.env.SHOTS}/w-${h}.png` }); } }
assert.deepEqual(errors, []);
console.log('studio: all browser checks pass');
await browser.close(); server.close();
