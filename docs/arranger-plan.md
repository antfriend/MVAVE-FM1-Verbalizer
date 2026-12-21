# Arranger plan: take the monk songs apart, rebuild them, sync to MIDI clock

Status (2026-12-11): steps 0 and 1 are done and work on the FM-1; step 2, the engine, is built and tested on the desktop; step 3, MIDI clock and transport, works on the FM-1 over USB (section 8). Decisions taken with Dan on 2026-12-11 are marked **Decided** and listed at the end. Step 0 is now partly answered: DIN MIDI works on the device (notes and pitch bend from a keyboard, 2026-12-11), but whether clock messages arrive is still untested.

The goal is to let a player take the singing monks and Seven apart (mute, solo, re-voice and re-order the four parts and their phrases), build their own arrangements from the pieces, keep them, and play them in time with a DAW or drum machine over MIDI clock. The same work tidies the FM-1's buttons and knobs, so that each button has one clear job.

## Why the current demo can't just follow a clock

`engine/demo_monks.c` plays both pieces exactly as the Spin code did:

- The pieces have no beat. `advance()` queues glides measured in tract steps of 700 µs. A hymn note is about 1,000 steps (0.7 s, roughly 86 BPM), plus a random wobble from `next_random`.
- Pacing comes from queue pressure. A part advances only when its tract has room for the next note's frames. That is why Seven comes out staggered and runs about 75 s.
- That behaviour is what `tests/golden/monks.txt` checks, bit for bit.

So there will be two ways to play:

| | **Original** | **Arranger** (new) |
|---|---|---|
| Timing | Queue-paced, as the Propeller | A beat grid driven by a clock |
| Tests | The existing golden tests, unchanged | New host tests and listening |
| Character (rule 4) | Untouched | New code, an addition |

## 1. The data: parts on a beat grid

`tools/monks_ref.py` already parses the Spin score. As built (step 2), the grid needs no second copy of it: `engine/arrange.c` reads the same score bytes and works out the phrases when it starts. The tool adds only the `ORIGINAL` onsets (`monks_onset` in `engine/demo_monks_score.c`, checked by `tests/golden/onsets.txt`).

- **Note lengths:**
  - A plain note is 1 beat.
  - `HALF_NOTE` is half a beat; they come in pairs. (An earlier draft said two half-beats: wrong.)
  - `PAUSE_NOTE` is a fermata: hold, then rest. **Decided: settable**, a hold of 1 to 8 beats and a rest of 0 to 4 beats. The default is 1 + 1, the nearest to the Spin's own (1,200 steps sounding and 1,250 silent, about 1.2 + 1.25 beats); this draft had said 2 + 1. With a rest of 0 the silent frames are left out.
- **Phrases.** The fermatas mark phrase ends, so each part is split there. A phrase is the unit a player re-orders. Every part has four phrases of eight beats, counting the fermata as one; the bass's last phrase has no fermata, so it falls silent while the others hold theirs. On the grid a phrase lasts as long as its longest part: 7 beats plus hold plus rest.
- **Seven's stagger. Decided: offered as an option** (STAGGER on the SONG page):
  - `OFF`: all four parts on the beat.
  - `ORIGINAL`: each note where the Propeller played it, from a model of the Spin loop in `monks_ref.py`, rounded to the grid (1/24 beat) at the native tempo (86 BPM for the hymn, 62 for Seven). This is the Propeller's drift, made repeatable. It plays the whole piece once with the demo's own note shapes, stretched to the tempo; the chain and fermata settings do not apply.
  - `CANON 1`–`8`: each part starts that many beats after the part below it.
- **An arrangement:**
  - The piece (hymn or Seven).
  - Per part:
    - what it sings: the hymn vowel, "seven", a Words-mode word, or the current Trigger/Sustain/Release phonemes
    - transpose, level, stereo angle
    - mute and solo
  - A chain of up to 16 phrase slots, with loop start and end points.
  - Tempo, fermata hold and rest, and stagger.

  The whole arrangement is about 64 bytes.
- **Note shapes.** Each note keeps its Spin shape: `monks_hymn_note` and `monks_seven_note` in `demo_monks.c` build its frames, and the demos use the same builders. At play time the frames are stretched to the note's length in proportion, each ending where its share of the time ends, so rounding never adds up. Ticks become 700 µs steps as `ticks × 25000 / (7 × BPM)`, the remainder carried to the part's next note: 32-bit integer maths, no 64-bit division, so it is safe in code the audio interrupt reaches.

## 2. The scheduler (engine)

- **Where it runs.** In the instrument's scan, every 40 tract samples (2 ms), as `VB_COLD_CODE`. Its position counts 24 ticks per beat, the resolution of MIDI clock.
- **What it does.** When a part's next note comes due, it queues that note's frames with `vt_go`. It uses the same frame-building code as `advance()` and `seven()`, now taking the note length as a parameter. The tract, the spatializer and the golden paths don't change.
- **Clock and length are separate.**
  - The position advances only on ticks, from MIDI clock or the internal clock, so notes never drift from the master.
  - The measured beat length only sets how long the glides last. A poor estimate makes notes slightly legato or staccato, never late.
  - `vt_set_pace` alone is not enough: it steps in whole percent, which drifts by about 1 BPM.
- **Playing over the song. Decided: keys play over the arrangement**; they don't stop it. There are only four tracts:
  - A key first takes the tract of a muted part. Mute the soprano and you sing its line yourself.
  - **Decided: with no part muted, the key silences a part.** It takes the tract of the part nearest its pitch, which stays silent while the key is held and comes back on its next note.
  - In Original mode a key still stops the demo, as now.

## 3. MIDI sync

| Message | Effect |
|---|---|
| `F8` clock | Advances one tick and feeds the beat-length estimate (one-pole smoothing over about one beat, more for Bluetooth, whose timing jitters) |
| `FA` start | Plays from the top of the chain |
| `FB` continue | Carries on from where it stopped |
| `FC` stop | Fades out |
| `F2` song position | Jumps to that sixteenth. As built, not to the start of a phrase: each part comes in with its next note, so the arrangement stays on the DAW's bar |
| Control changes | Part mutes, which phrase plays, transpose, so a DAW can automate the arrangement. The numbers go in `docs/midi.md`. Not in step 3: they come with the arrangement pages (step 4) |

- **Internal clock.** With no clock coming in, the TEMPO control (GLO page) sets the speed. Sync is `AUTO` by default: external clock takes over when `F8` arrives, and the internal clock returns after 500 ms without it.
- **Routing.** `fm1_app_midi_received` (`firmware/only/app/midi_router.c`) already passes 1- to 3-byte messages on, but `vb_midi` ignores system messages today. Clock goes through the same MIDI queue as notes.
- **Load.** Clock at 180 BPM is 72 messages a second, far below the 400 note messages a second that sometimes restart the device (see `firmware/README.md`). Measure it anyway.
- **`TODO(verify)`:** whether M-VAVE's SDK delivers real-time messages (`F8`, `FA`, `FB`, `FC`) to `fm1_app_midi_received` at all, on USB, DIN and Bluetooth. This is step 0.

## 4. Saving arrangements

**Decided: arrangements are saved.**

On "why can't the demo save state": nothing technical stops it. The line in `CLAUDE.md` ("the demo never changes the user's patch or saved state") was a rule from the demo's spec, so that pressing PLAY could never overwrite the sound you had made. It still holds in that sense: playing never writes anything, and an arrangement is a record of its own, apart from the patch. SAVE writes it only when the player asks.

Where it goes:

- The saved knobs are a 60-byte record in their own 4 KB sector (see "Where the knobs are kept" in `firmware/README.md`). Eight arrangement slots of about 64 bytes fit in the same sector.
- The record gets a new version. A start-up that finds the old 60-byte version still loads it.
- One erase and write covers both the knobs and the arrangements, with the same "only erase a blank sector or our own record" check as now.
- **Decided: 4 slots, more if they fit.** An arrangement is about 64 bytes, and about 576 with recorded parts (REC, later). Six recorded arrangements plus the knobs fit the one 4 KB sector with room to spare, so the plan is **6 slots**, falling back to 4 if recording turns out bigger. More than that would need another sector, and the stock firmware uses all the rest of the user flash. Only the playing arrangement is held in RAM (under 600 bytes); the others are read from flash when chosen.
- **Decided: a SAVE during playback writes straight away.** It makes the same tiny dropout as now, which may fall on a beat.
- The sector can hold stock sample data after a V15 restore. Since 2026-12-11, SAVE asks, and a second SAVE replaces that data (`firmware/README.md`, "Where the knobs are kept"). Arrangements use the same rule.
- `CLAUDE.md`'s demo rule should be reworded when this is built: the demo never changes the patch, and arrangements are saved only by SAVE.

## 5. Buttons and knobs

Today:

- SELECT turns through seven pages, and HOME and the top row (FX, SCL, ENV, LFO, EDIT, GLO) each open one page.
- The echo takes the PRESETS encoder on most pages.
- SEQ does nothing.
- PLAY sings the hymn and REC sings Seven.

The proposal gives each button a job of its own and frees encoders.

The panel's buttons (`enum` in `firmware/only/app/screen.c`): OCT −, OCT +, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC.

**Group buttons cycle.** A button that owns several pages:

- opens the one last used when you come from elsewhere
- steps to the next one when pressed again
- stays lit on all of them

The screen title shows which page you are on, with a small tab row (for example `T S R`).

| Button | Pages | Engine mode |
|---|---|---|
| HOME | Words | Words |
| **ENV** | **Trigger → Sustain → Release → Trigger …** | Trigger / Sustain / Release |
| LFO | Vibrato: the depth and rate of all three phases side by side, one per encoder | Trigger / Sustain / Release |
| **EDIT** | **Formant 1 → 2 → 3 → 1 …** | Formants |
| FX | Space: echo preset, stereo or mono (`vb_set_stereo`), crackle (`vb_set_crackle`) | Unchanged |
| SCL | Pitch: transpose and bend range (both new controls) | Unchanged |
| GLO | Clock: tempo, sync source (`AUTO` / `INT` / `EXT`), later clock out | Unchanged |
| **SEQ** | **Arranger: PARTS → SONG → PARTS …** | Unchanged |
| ARP | Bluetooth, as now | — |

Pages that set no mode leave the engine in the mode it was in, so you can change the echo or the tempo without losing your place.

The echo moves to FX. That frees PRESETS on Words, Trigger, Sustain, Release and Formant 3. Formant 1 (glide time) and Formant 2 (pitch offset) keep theirs.

**Encoders on the new pages.** ALGORITHM, KNOB 1–4 and PRESETS are the six editing encoders. SELECT still turns through every page in order.

| Page | ALGORITHM | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 | PRESETS |
|---|---|---|---|---|---|---|
| Vibrato (LFO) | trigger depth | trigger rate | sustain depth | sustain rate | release depth | release rate |
| Space (FX) | echo preset | stereo | crackle | | | |
| Clock (GLO) | tempo | sync source | | | | |
| PARTS (SEQ) | part | sings | transpose | level | pan | mute / solo |
| SONG (SEQ) | arrangement (slots 1–6, or hymn / Seven original) | chain slot | phrase in that slot | fermata hold | fermata rest | stagger |

**Other buttons:**

- *(2026-12-17: SONG's order is now SEQ 1–4, REGGAE, LOUNGE, ARR 1–6, SEVEN, HYMN (2026-12-20: SHANTY in REGGAE's place); a sequence, and a song template worked out (`engine/song_template.c`), is a pattern the same player plays, see firmware/README.md.)*
- **PLAY** is the transport, on every page: it starts and stops the arrangement chosen on the SONG page. **Decided:** it no longer has a job of its own as "sing the hymn". The SONG page's first choices are the hymn and Seven as originally sung, and the hymn is the default before anything is saved.
- **REC** sings Seven (Original) on every page but the Arranger pages. On Parts and Song it records the keys into the part Parts shows, quantised to sixteenths (step 6).
- **SAVE** saves an arrangement on the Arranger pages and the patch on every other page.
- **OCT − / OCT +** stay as the octave.
- **MASTER** stays the output level.
- **Hold SEQ to turn the keys into launch pads.** Tapping SEQ changes page; holding it changes what the keys do:
  - F3, F♯3, G3 and G♯3 mute and unmute the bass, tenor, alto and soprano.
  - The keys above launch phrases 1, 2, 3 … at the next bar.
  - Releasing SEQ gives the keys back to playing.

  This is how the piece gets taken apart and put back together live.
- **`TODO(verify)`:** whether the encoders can be pushed. The plan doesn't rely on it.

Changing ENV and EDIT from one page each to cycling, and moving the echo, changes what players learned in v1.0.0. `docs/controls.md`, `firmware/README.md` and the release notes need updating, and `tests/web_only_smoke.mjs` needs to cover the cycling.

## 6. The screen

- **PARTS:** four lanes (B T A S) of note blocks scrolling past a playhead. Muted lanes are dimmed, and a lane is marked while a key has taken its tract.
- **SONG:** the chain as a row of numbered slots, the playing one lit, with loop markers.
- **Header:** the BPM and `INT` or `EXT`, beside the eye and the battery. The `AUDIO OVERLOAD` and `MIDI FULL` notices stay.

*Done 2026-12-12, works on the FM-1:* the three of them. Each part keeps a trail of its last 8 notes in the engine (`arr_mark`: the tick it was reached, how long it sounds, its pitch as written, whether it was sung), and the firmware's `fm1_verbalizer_view()` copies the arranger's clock, tempo, trails, lent parts and chain slots with the audio interrupt held off, once a frame. PARTS: the lanes take the place of the page's big name (y 31–74), soprano at the top; one pixel a tick, the playhead 160 pixels in, so about 6½ beats of past and the rest of the note playing; each block sits higher or lower in its lane by its pitch among the notes shown, so the tune reads; a muted or soloed-away lane is dim, the part edited has its letter lit, a lent part has its letter boxed. SONG: the chain as 13-pixel slots with the phrase number, those any part is in lit, the slot edited underlined, the loop between two marks, and "4 SLOTS  LOOP 2-3" below. Header: "86 BPM" and INT or EXT in place of VERBALIZER on Clock, Parts and Song, and on every page while an arrangement plays. `test_engine.c` checks the trail against the notes' onsets; the simulator test checks the header, blocks that scroll, the lit slot and the title coming back. Firmware 417,056 bytes. On the FM-1 (2026-12-12): the lanes, the chain and the header work; logged every 3 s for 5 minutes of play, `overruns` stayed at the start-up 1 and `blocks` kept real time, so drawing the lanes every frame costs the sound nothing.

## 7. Tests (desktop first, rule 2)

- The existing golden tests for the monks stay untouched.
- `verbalize` scores get new commands: `arrange`, `tempo`, `mute`, `chain`, `fermata`, `stagger`, and `clock <bpm> <jitter>` to send simulated `F8` messages.
- `test_engine.c`:
  - notes start exactly on ticks
  - a tempo change stretches the glides
  - start, stop, continue and song position work
  - the 2-ms scan's rounding never builds up over a long piece
  - with STAGGER `ORIGINAL` at native tempo, onsets fall within one tick of the Spin run
  - keys take muted parts' tracts first
- Renders to listen to: `out/arrange-90.wav`, `out/arrange-140.wav`, `out/seven-canon.wav`.
- The browser simulator takes Web MIDI clock. `web_only_smoke.mjs` covers the pages, the button cycling and the SEQ launch keys.
- On the device: `overruns` must not move with four parts plus four held keys (taken over muted parts), echo at 7, and external clock at 240 BPM. Read with `tools/fm1_stats.ps1`.

## 8. Order of work

0. **Does clock arrive?** Claude sends `F8`, `FA` and `FC` over USB with winmm, as `fm1_stats.ps1` does, and a firmware counter shown on screen reports them. Then Dan checks DIN and Bluetooth. Everything else waits on this.
   *USB: done 2026-12-11.* On the FM-1, every clock, start, continue, stop and song position sent over USB arrived and was counted, none lost or extra (1,970 clocks in four runs), and the gaps between clocks were within the 1 ms timer's reach of the sent ones (40–43 ms at 60 BPM, 20–22 at 120, 12–15 at 180). The screen showed CLOCK IN - USB with the tempo, and no audio block was dropped. Still to try: DIN and Bluetooth, from a drum machine or DAW (Dan). The firmware counts system messages per input (`firmware/only/app/midi_router.c`), answers them on command 20 (`transfer.c`, read with `tools/fm1_stats.ps1 -Commands 20`) and shows them on screen. `tools/fm1_clock_send.ps1` sends clock and transport over USB. The browser simulator test passes.
1. **Buttons and knobs.** The new page table, ENV and EDIT cycling, echo on FX, the Vibrato page. This stands alone and is useful without the Arranger.
   *Done 2026-12-11, works on the FM-1:* nine pages; ENV, EDIT, LFO, FX and HOME as in section 5; the Space page has echo, stereo and crackle. Stereo and crackle are not saved yet: they go into the saved record with the arrangements (step 4). SCL (Pitch) and GLO (Clock) have no page yet: transpose and bend range need engine work, and the Clock page comes with step 3. The browser simulator test passes.
2. **Engine.** The grid score from `monks_ref.py`, and the scheduler on the internal clock, with fermata and stagger options. Host tests and WAVs.
   *Built 2026-12-11, desktop only:* `engine/arrange.c` (`arr_default`, `arr_start`, `arr_scan`), run from the instrument's scan by `vb_arrange_start`; it has the voices to itself, and for now a key or a mode change stops it, as with the demos (playing over it is step 4). Per part: what it sings (vowel or "seven"), transpose, level, angle, mute, solo; a chain of up to 16 phrases with a loop; tempo 20–300 BPM; fermata; stagger `OFF`, `ORIGINAL` or `CANON n`; the echo. Mute and solo fade a part in 70 ms and keep its place. `test_engine.c` checks that every note is reached on its tick at 20, 62, 86, 140, 160 and 300 BPM, across a tempo change, with mutes and solos, in a canon and in a reordered chain; that the tract never holds more than the frame in progress when a note starts (nothing builds up); that `ORIGINAL` puts every note on the Spin model's tick; and that a loop keeps going. The `verbalize` commands are listed at the top of `host/verbalize.c`; `host/scores/arrange-90.txt`, `arrange-140.txt` and `seven-canon.txt` render the three WAVs of section 7. The firmware builds with it (408,128 bytes) and the simulator test passes; nothing on the FM-1 uses it yet.
3. **MIDI clock and transport.** Tested with simulated jitter.
   *Built 2026-12-11, works on the FM-1 over USB:* `arr_clock_in`, `arr_pause`, `arr_continue` and `arr_locate` in `engine/arrange.c`; `vb_midi` takes F8, FA, FB, FC and F2 and plays the instrument's arrangement (`vb->arr.a`, the hymn as written until step 4 brings the pages). Start and continue wait for the next clock, which plays the tick the arrangement is on; under AUTO with no clock at all they give up after 500 ms and play at the arrangement's tempo. Stop fades the parts out and keeps the place; the instrument counts as idle then. The tempo estimate is a one-pole average over 24 clocks of the time between them, stamped when the instrument handles each message (in the firmware, the audio block: about 3 ms). Before the first two clocks the glides use the arrangement's own tempo. `test_engine.c` checks: with 3 ms of jitter every note on its tick, the tempo measured at 120 ± 1, and no note's frames left over once the tempo is known; with Bluetooth-like 15 ms, every note within a tick and the tempo within 4; a change from 120 to 90 followed within two beats; stop and continue; song position into the second phrase; AUTO falling back and EXT waiting; INT ignoring the clock; and the same through `vb_midi`. `verbalize` has `sync`, `midi start|stop|continue`, `position` and `clock <bpm> <ms> [jitter]`; `host/scores/arrange-clock.txt` renders `out/arrange-clock.wav`. The firmware passes clock and transport from all three inputs to the engine after counting them, and GLO opens a Clock page: TEMPO, SYNC (AUTO / INT / EXT) and the MIDI clock's tempo; not saved yet. Firmware 410,016 bytes; the simulator test covers start, clock, stop, song position, continue and SYNC INT. On the FM-1 (2026-12-11), `tools\fm1_clock_send.ps1 -Bpm 120 -Seconds 10`: the hymn sang in time from the start, faded at the stop, and sang again from beat 16 after song position and continue; every message counted (528 clocks), `overruns` stayed at 1. The FM-1 timed the shortest gap between clocks at 8 ms (20.8 sent, none late from the PC): USB delivers some clocks bunched, which only nudges a note by a few ms. Still to try: a DAW or drum machine over DIN and Bluetooth (Dan).
4. **Firmware.** The PARTS and SONG pages, PLAY as transport, SEQ held for launch pads, playing over the song. Saving arrangements in the new record.
   *Done 2026-12-11, works on the FM-1:* the engine lends a part's tract to a key (`arr_lend`: a muted, soloed-away, finished or paused part first, else the part nearest the key's pitch, `gp + 4 × transpose`) and takes it back when the key's voice is done (`arr_return`); the part stays silent meanwhile, keeps its place and rejoins on its next note. Lent tracts are left out of the part's fades and of "still playing". Formants mode borrows the bass for voice 0. A key or a mode change no longer stops an arrangement (it still stops the demos); stop it with PLAY, MIDI stop or all sound off. `arr_cue` plays a chosen phrase next: each part takes it when its present phrase ends and then carries on from its place in the chain; ignored under `ORIGINAL`, whose drift is a fixed score. Firmware: SEQ opens PARTS and SONG (sections 5 and the table there), SONG's ALGORITHM chooses HYMN, SEVEN or ARR 1–6, PLAY plays it, SEQ held makes F3–G♯3 mute the parts and A3–C4 cue phrases 1–4. Six arrangements, each 68 bytes, held in RAM and given to the engine through a one-place mailbox at the audio block, so an edit never meets half-written data. The record becomes `VBB2`: v1's layout up to its check, then stereo, crackle, sync, the song and slot chosen, and the six arrangements, under one check; a v1 record still loads, and either is overwritten without the stock-data question. SAVE is one record for everything, on every page (section 5 had SAVE on the arranger pages save only the arrangement: one button for one record is simpler, and the arrangement's 68 bytes cost nothing). `test_engine.c`: the lending cases (pitch nearest, muted first, all four, Formants, stop under a held key, the notes going on meanwhile) and the cue (phrase 4 after the first, then the chain, then the end); 3,508 checks. The simulator test covers the pages, PLAY, playing over, a launch pad and SAVE across a restart. Firmware 413,984 bytes. Not done yet: the screen lanes of section 6 and the header's BPM, the arrangement's MIDI controllers, REC recording, and launches quantised to the bar rather than the phrase. On the FM-1 (2026-12-11): an arrangement played with keys held over it and the echo at 7, the SEQ pads muted parts and cued phrases, and the arrangement and song chosen came back after a SAVE during playback and a power cycle. Logged every 3 s for 5 minutes, `overruns` moved once, from 1 to 2, at the SAVE (the first SAVE test, with nothing playing, dropped none); `blocks` kept real time, so no restart.
5. **More voices for the parts.** Parts that sing Words or the Trigger/Sustain/Release phonemes.
   *Done 2026-12-11, works on the FM-1:* a part sings the hymn's vowel, Seven's "seven", a Words-mode word (`ARR_WORD`, the word in `arr_part.word`, a byte that was padding, so the record keeps its size) or a keystroke (`ARR_TSR`). `voice.c` can write a note down instead of playing it (`vb_voice_capture_word`, `vb_voice_capture_tsr`, into a `vb_capture` of up to 24 frames; a repeated frame only adds its time): the same code a key runs, at the note's pitch, with nothing of the key's voice (bend, velocity, mod wheel, staged parameters) going in or changed. The arranger borrows voice 0's code for it, never its tract, and lays the frames into the note: consonants and the trigger and release keep their times, and a word's drawn-out vowels and the held sustain share the rest; a note too short for the fixed frames squeezes all of them in proportion. A word ends in its fade, so a long note falls silent after it, as a word does on a key. Keystroke parts sing the Trigger / Sustain / Release knobs as they are when each note starts (in the firmware, its saved set, whatever page shows). Word parts keep the monks' vibrato. Each part now remembers the pitch of its note as written for `arr_lend`: a word's fade falls away from it. `test_engine.c` (3,958 checks): capture leaves the voice as it was and every word fits; every note on its tick at 20, 86, 140 and 300 BPM with long and short fermatas, with nothing left over; every part sounds; a keystroke part follows its knobs; without a singer a part sings the vowel; in the instrument a key on voice 0 is left as it was. `host/scores/arrange-words.txt` renders `out/arrange-words.wav`. Firmware: SINGS on the Parts page runs VOWEL, SEVEN, BLAH … ROBOT (Words mode's own "seven" is left out, as it would read the same as SEVEN), T/S/R. Firmware 415,200 bytes; the simulator test covers a word and a keystroke part and SAVE. On the FM-1 (2026-12-11): arrangements with parts on words and T/S/R sang, with keys played over them; logged every 3 s for 5 minutes, `overruns` stayed at the start-up 1 and `blocks` kept real time.
6. **Finishing: cues on the bar, REC.** Decided 2026-12-12: a launch pad's phrase starts on the next bar, not when the present phrase ends; REC records one phrase of one part, which then plays in place of the score's line wherever that phrase comes round.
   *Done in the engine and simulator 2026-12-12, not yet on the FM-1:* `arr_cue` now starts the phrase at each part's next bar (`ARR_BAR_TICKS`, four beats, counted in the part's own time, so a canon's parts take it a bar apart), then the chain goes on from the slot it was in. REC: `arr_record(part)` arms a part; the next time it enters a phrase it records it (from the start if nothing played), silent meanwhile, and `arr_record_key` writes the keys into an `arr_take`: 32 sixteenth steps, each a pitch as written (the part's transpose taken off), a rest or a tie; a held key is tied to the end. When the phrase ends the take goes into the arrangement (`take[part]`, the phrase it replaces) and plays there from then on; a take covers eight beats of the phrase and the rest is silent for the part. The arrangement grows to 194 bytes and the record becomes `VBB3` (about 1,240 bytes); `VBB2` and `VBB1` still load. Firmware: on Parts or Song, REC arms the part Parts shows and starts the chosen arrangement if nothing plays (so its first phrase records at once); the REC light blinks while armed and stays on while recording, and the screen says "RECORDING BASS PHRASE 2" and "BASS PHRASE 2 RECORDED". REC again calls it off. With the song on HYMN or SEVEN it asks for ARR 1–6, and with the stagger ORIG (a fixed score, never entering a phrase) it asks for OFF or CANON: the first device try (2026-12-12) stayed armed forever on an arrangement saved with ORIG. Over a part with a take, with nothing playing, REC asks "CLEAR BASS TAKE?" and a second REC within three seconds clears it. Parts shows a take as `BASS*2`. A finished take comes back from the audio interrupt through a one-place box that the control task copies into the arrangement, then mails back. `test_engine.c` (3,991 checks): the cue on the bar, in step and in canon; a take recorded, its steps, transpose, the part silent while it records, its playback and the end; disarming; a key recorded in the instrument. The simulator test records three keys, saves the take, clears it, and loads a `VBB2` record. Firmware 419,616 bytes.
   *Then, 2026-12-12 (Dan: "it is confusing for the key presses to play the selected WORD where the recording plays the selected SINGS voice"):* the keys can sing a part's voice. `vb_set_key_part` makes them sing a part's SINGS at the key's pitch, untransposed, at the part's level: a word part through Words mode's code with the word's knob as the arranger sets it, a keystroke part with the Trigger / Sustain / Release knobs, and the hymn's vowel or Seven's "seven" as the arranger shapes the note (`arr_key_attack`, then `arr_key_hold` while the key is down, `arr_key_release`). While REC is armed or recording the keys sing the part recorded, so what is heard is what the take will sing. A change of voice cuts the keys sounding, as a mode change does. Firmware: SEL (SCL in the code; Dan's panel reads SEL) toggles the keys onto the part Parts shows, and follows that part while on; it lights while the keys sing a part, REC's included. `test_engine.c` 4,016 checks; firmware 421,440 bytes.
   *And after Dan's try on the FM-1 (2026-12-12; recording worked, but the design got in the way):* REC over a take records a new one at once (the old "CLEAR ... TAKE? REC AGAIN" question blocked it); SEQ held + REC clears a take. Armed while playing, REC names the phrase it will record and the take it replaces. Parts marks a lane singing its take with a lit bar and the lane recorded with an amber frame (`takes_on` in the view). The six arrangements start as examples until a SAVE (`arr_example`): the hymn, the parts on words, Seven in canon, backwards and slow, quick on words with the tenor muted, and phrase 1 alone for practising REC; all but the first loop. The install page's sample-bank step, whose failure told players to write a sample bank, is replaced in the built page by a quick start (`firmware/finish_install_page.py`). `test_engine.c` 4,028 checks; firmware 421,800 bytes.
7. **Later.** Sending clock out (decided 2026-12-12: a switch on the Clock page, never sent while following external clock, saved), MIDI control changes for the arrangement.

## Decided 2026-12-11

- Keys play over the arrangement. With no part muted, a key silences the part nearest its pitch while held.
- Seven's stagger is an option (`OFF`, `ORIGINAL`, `CANON n`).
- Arrangements are saved. A SAVE during playback writes straight away.
- The fermata is settable (hold 1–8 beats, rest 0–4).
- PLAY is the transport on every page, not a separate "sing the hymn" button.
- 4 arrangement slots, more if they fit: planned as 6.

## Still open

- Whether the encoders can be pushed (`TODO(verify)`).
- Whether MIDI clock arrives over DIN and Bluetooth (step 0; over USB it does, 2026-12-11).
