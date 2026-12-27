# CLAUDE.md — MVAVE FM1 Verbalizer

Guidance for Claude Code working in this repo. Read it before making changes.

## What this project is

Custom firmware that turns the **M-VAVE FM-1** pocket synth into **The Verbalizer**, Dan's vocal-tract instrument originally built on a Parallax Propeller (upstream: https://github.com/antfriend/Verbalizer).

The sound engine is a C port of Chip Gracey's `VocalTract.spin`, a real-time **formant (source-filter)** synthesizer. A planned second layer, inspired by Jameson Hodge's CHIMERA (https://github.com/jamesondh/chimera-vocal-synth), adds an **articulatory control layer**: you move a virtual tongue, jaw, lips and velum, and the layer works out the formant frame. The formant engine stays the sound source. We are **not** porting CHIMERA's FDTD tube model; it is too heavy for this hardware.

Status: the Verbalizer plays on a real FM-1. One firmware is kept, the **Verbalizer-only build**, in which the Verbalizer is the whole instrument. It has been flashed to one device: it starts, plays four voices without dropped audio blocks, answers over USB MIDI, and M-VAVE's update page still connects to it. SAVE on real flash works (2026-12-10; a tiny audible dropout, no dropped blocks); Bluetooth MIDI and DIN MIDI (2026-12-11) work on the device. After a "Restore original V15" round trip SAVE refused ("NO ROOM - STOCK SAMPLES ARE THERE": the factory sample bank reaches its sector); since 2026-12-11 a second SAVE replaces that data, and saving works on the device again (`461b00f`, released in 1.0.1). A combined build that played beside the stock instrument was dropped in `6d13046` (it had time for only three voices); it is in history up to `3d49915`.

## Hard rules

1. **Never flash a device.** Do not run any installer, updater, flasher or USB-write script, and do not add one to a build or test target. Dan flashes by hand: Claude may build the local install page (see Build and test) and open it, and Dan clicks the update. FM-1 firmware sits in a single flash bank. The install page also carries the stock V15 firmware and connects to the Verbalizer-only build, but no update back to stock has been run from it yet, so there is still no proven recovery path short of the RP2040 method.
2. **The desktop build comes first.** Every DSP change must build and pass the tests in `tests/` (`ctest`) before it touches `firmware/`.
3. **Fixed-point only in the audio path.** No `float` or `double` in per-sample code. Floats are fine in host tools, offline table generators and tests.
4. **Keep the character.** Do not "fix" the Propeller engine's quirks (for example the 19.53 Hz formant steps) unless a task says to. Add any cleanup as an option, off by default. One exception was decided on purpose: overflowing voices saturate by default, and the original's wrap-around crackle is the option (`vb_set_crackle`, `crackle on` in scores). See `docs/porting-notes.md`.
5. **Don't guess hardware facts.** If something isn't written below or in the base firmware's source, leave a `TODO(verify):` comment and ask; don't invent register names, pins or API calls.
6. **Licenses:** Keep every upstream notice intact (see Licensing).

## Hardware: what we know

| Item | Value | Confidence |
|---|---|---|
| SoC | JieLi AC791N (the SDK calls the chip WL82), pi32v2 CPU, 240 MHz | Reverse-engineered, solid |
| FPU | Don't rely on one | Stock engine is fixed-point |
| Audio | 44,100 Hz (11.2896 MHz = 256 fs). The audio interrupt handles blocks of 128 stereo frames (`FM1_BLOCK_FRAMES`), signed Q23 in 32-bit words, interleaved L/R. A block is about 2.9 ms, or 69,659 ticks of the 24 MHz timer. | From fm1_open source, measured on the device |
| Output | The block is stereo and the firmware writes both channels: the spatializer's left and right | Two channels reach the output: Dan heard the stereo spread on the device, 2026-12-10 |
| App image | 453,921 bytes allowed. The Verbalizer-only build uses 452,940 bytes with speech (1.7.0, 2026-12-27; 1.6.0 was 452,060 and 1.5.0 was 450,876, with CHIP, FOLK and WEAVE, the sequences' backings and the spatializer's log table built at start-up), so about 1 KB is free there; with the knob popup's descriptions shortened after it, 7 KB to 5 KB, the build is 450,860 and 3 KB are free. | From the SDK's build checks |
| RAM | Everything the audio interrupt runs or reads must be in RAM (`FM1_AUDIO_CODE`, and `VB_CODE`/`VB_DATA` in the engine): it keeps running while flash is written. No C library calls there, and no 64-bit division (a library call). | From fm1_open source |
| CPU | Four voices fit in the Verbalizer-only build. Data-dependent branches in the per-sample code are costly (mispredicted about half the time); the CORDIC is branch-free and unrolled for that reason. | Measured on the device with `tools/fm1_stats.ps1` |
| Controls | 27 note keys (F3–G5), 7 endless encoders, 1 analogue knob (MASTER), 14 buttons, 240 × 240 screen | From fm1_open source; see `docs/controls.md` |
| MIDI | USB, DIN (`FM1_MIDI_DIN` in the SDK) and BLE | All three play the Verbalizer on the device (DIN 2026-12-11). Physical DIN connector type: `TODO(verify)` |
| USB | On the open firmware the FM-1 appears as `USB-Midi` and `USB-Audio`, ID 3654:7756 (stock firmware: `FM-1 Midi`, 4C4A:C755) | Seen on the device |
| Toolchain | JieLi Windows toolchain 2.5.3: PI32v2 clang 4.0.1 fork (old C; no newer-standard features). The SDK checks its files by hash. Firmware builds are Windows-only. | |
| Hardware revisions | Newer units use a different flash chip | Base firmware support may be beta |

## Base firmware

**fm1_open** (m-vave/fm1_open), M-VAVE's official app source at V14, commit `4c7496d`. GPL-3.0 with an SDK linking exception. The stock FM engine is a closed binary library; the Verbalizer-only build keeps it linked (the SDK requires that) but never calls it. Felucca was considered and not used.

`firmware/install.py` copies the engine and glue into a checkout of its own (default `../fm1_open_only`), with the phonemes' TTDB and `tools/phonemes.py` so the fork carries the header's source, replaces stock sources with `firmware/only/`, and applies `firmware/fm1_open_only.patch`. Keep `engine/` free of fm1_open dependencies: platform code belongs in `firmware/`.

## Repository layout

```
engine/          Portable C99 DSP: vocal tract, voice/phoneme logic, mixing, resampler.
                 No platform headers. Fixed-point. Builds on desktop and device.
  vocal_tract.c/.h   Port of VocalTract.spin (13-byte frame -> samples), bit-exact
  vt_tables*.c/.h    Antilog and sine tables (or built in RAM at start-up, with sp_log_table)
  voice.c/.h         Port of Voice.spin (phonemes, trigger/sustain/release, words)
  phonemes.ttdb.md   The phonemes', sounds' and words' values as TTDB records (RFCs/): their source
  voice_tables.h     Those values as C, generated from phonemes.ttdb.md by tools/phonemes.py; never edit
  verbalizer.c/.h    Instrument: keys, modes, four-voice allocation, MIDI, stereo mix
  resampler.c/.h     20 kHz -> 44.1 kHz and the FM-1's block format
  vb_platform.h      Section macros (VB_CODE, VB_COLD_CODE, VB_DATA), vb_config.h hook
  demo_monks*.c/.h   The singing monks and Seven, ported from Chip Gracey's demos
  arrange.c/.h       The arranger: those pieces on a beat grid (docs/arranger-plan.md)
  song_template.c/.h Song templates (SHANTY, LOUNGE, CHIP, FOLK, WEAVE): settings worked out into a pattern
  artic.c/.h         Articulatory layer (planned; see below)
  spatializer.c/.h   Port of StereoSpatializer, bit-exact; the instrument's stereo and echo
  sp_log_table.c     Propeller ROM log table for the spatializer (generated; on the FM-1 built at start-up)
host/            Desktop tools: verbalize (score -> WAV), vt_script (tract script -> WAV)
tests/           test_engine.c, golden tract scripts and hashes, browser smoke test
tools/           Table generators (phonemes.py: the TTDB to voice_tables.h), phoneme_fit.py (fits vowels to recordings through the tract), pasm_ref.py (emulates the original PASM), fm1_stats.ps1
firmware/        Glue, page UI, patch and installer for fm1_open. Only place with platform code.
site/            The studio: a static site for composing sounds, words and songs (site/README.md).
                 engine.js is generated by site/build.py; run it after any change to engine/
docs/            Controls, phonemes, MIDI map, porting notes, FM-1 platform notes
RFCs/            Toot Toot Engineering RFCs on the TTDB and learning, copied unchanged
                 (source and commit in RFCs/README.md; docs/ttdb-and-learning.md weighs them)
```

There is no `reference/` folder yet; the original Spin sources are in the upstream repo.

## Engine reference

The `VocalTract` frame has 13 bytes:

| Param | Meaning |
|---|---|
| `aa` | aspiration (breath) amplitude |
| `ga`, `gp` | glottal amplitude, glottal pitch |
| `vp`, `vr` | vibrato depth, vibrato rate |
| `f1`–`f4` | formant resonator frequencies (one unit is 19.53 Hz at 20 kHz) |
| `na`, `nf` | nasal anti-resonator amplitude, frequency (`nf` also 19.53 Hz units) |
| `fa`, `ff` | frication amplitude, frequency (`ff` in 39.06 Hz units) |

Facts about the original and the port:

- One 80 MHz cog per voice at a 20 kHz sample rate. The Verbalizer runs four voices plus a spatializer.
- Arithmetic: a 15-step shift-add multiply and a CORDIC rotation (a 45° first step, then 13 steps). The C port is **bit-exact**: `tools/pasm_ref.py` runs the original PASM in an emulated cog and records sample hashes in `tests/golden`, and `test_engine` must reproduce them. Any optimisation must keep those hashes.
- Frames are interpolated over time by the object itself; the port keeps that behaviour.

**Sample rate (decided):** the tract runs at its original 20 kHz, which keeps it bit-exact, and `engine/resampler.c` (16 taps, 64 phases) converts to the FM-1's 44.1 kHz. See `docs/porting-notes.md`.

## Playback modes (from the original instrument)

- **Words**: plays phoneme sequences; a knob sets word duration.
- **Trigger / Sustain / Release**: key down, hold and key up each have their own phoneme and duration.
- **Formants**: direct control of the 13 parameters.
- **Tract** (new, planned): the articulatory layer below.

On the FM-1 PRESETS is SONG (what PLAY plays; another song while one plays takes over on the arrangement's next bar, `vb_switch`) and ALGORITHM is WORD (T/S/R first, which opens the ENV pages, then the Words mode's words, which open Words; on Parts and Sequence it is SINGS) on every page, shown SONG first, and the SELECT encoder turns through the banks of KNOB 1–4 (Words, Trigger, Sustain, Release, Vibrato, Formant 1–4, Space, Clock, Sequence, Parts, Mix, Song; Sequence shows only for SEQ 1–4, which hide Parts and Song); HOME opens Words, ENV steps through Trigger / Sustain / Release, LFO opens Vibrato, EDIT steps through Formant 1–4, FX opens Space (echo, stereo, crackle) and GLO opens Clock (the arranger's tempo, MIDI sync and stagger, step 3) and SEQ steps through Parts, Mix and Song (step 4), each coming back to the page last used (step 1 of `docs/arranger-plan.md`, 2026-12-11); On Parts the keys sing the part shown, in its SINGS voice (they used to need SEL); while REC is armed or recording they sing the part recorded. SEL (SCL in the code) toggles a title page: the 3× eye, THE VERBALIZER in green, and the README's opening that KNOB 1 scrolls (also the hub's poster, `tools/screen_capture.mjs`; 2026-12-14). Turning any encoder opens a knob popup for 2 s (a 3× eye looking along a dial at the value, a rolling list of the values either side, the knob's name and description from `fm1_verbalizer_ui.c`); MASTER opens none and only names its level on the bottom line (2026-12-17, seen on the device; released in 1.5.0). The page sets the mode (Space, Clock, Parts, Mix and Song keep it). PLAY is the transport: it plays what SONG chooses (in order: SEQ 1–4, SHANTY, LOUNGE, CHIP, FOLK, WEAVE, ARR 1–6, SEVEN and HYMN as sung; SHANTY is the default); MIDI start, clock, stop, continue and song position play the arranger (`engine/arrange.c`). A part sings the hymn's vowel, "seven", a Words-mode word or a T/S/R keystroke (step 5). Keys play over an arrangement by borrowing its parts' tracts; SEQ held makes F3–G♯3 mute parts and A3–C4 cue phrases, which start on each part's next bar. REC always opens Parts and turns on writing notes (2026-12-14): KNOB 4 is POSITION, the lanes show the score around a centred red playhead, the part's notes red, and a key re-pitches the part's note at POSITION (`arr_edit_note`, into its one take); PLAY with REC on, or REC while an arrangement plays, records a phrase live as before (step 6). Sequences (2026-12-17, played on the device; released in 1.5.0): an `arr_pattern`, four tracks of sixteenths looping 1–4 bars, which the arranger plays instead of the hymn's score; SEQ 1–4 start as backings (2026-12-20, played on the device), the first four bars of SHANTY, LOUNGE, CHIP and FOLK with track 4 empty and selected (`tpl_sequence`, `fm1_vb_seq_pick`; the record's `bars` byte carries two flags, `SEQ_FEEL` and `SEQ_KEPT`); REC opens Sequence, keys write note by note when stopped and are recorded in time while it plays (`fm1_verbalizer_next_note`), REC again is the next track, a SEQ tap a rest. Song templates (2026-12-17, likewise played on the device and released in 1.5.0): SHANTY (a sea shanty, which replaced REGGAE on 2026-12-20 with the words HEAVE, HO and AWAY in place of JAH, RASTA and BABYLON; played on the device), LOUNGE, CHIP (chiptune: arpeggios, a chop character '1'/'3'/'5'/'7' being a chord tone) FOLK (early-radio American folk) and WEAVE (slow, bringing the four together; CHIP, FOLK and WEAVE added 2026-12-20; all play on the device), between SEQ 4 and ARR 1, pre-written songs with eight settings on two pages, Template and Voices (the last two in the page enum), which `engine/song_template.c` works out into an eight-bar `arr_pattern`; REC writes the player's own lead, SEQ held + REC resets. LOUNGE swings (`arr_pattern.swing`) and its lead croons (`arr_pattern.croon`: slides, held pitch, growing vibrato). Seven is reached through SONG only. The phoneme list ends with FORMANT (phoneme 1, the Formants knobs; `VB_PH_FORMANT`), and the label is PHONEME. SAVE keeps the knobs, stereo, crackle, sync, the four sequences, the templates and the six arrangements with their takes in one record (`VBB7`, with room for eight templates; v1 to v6 still load). ARP opens the Bluetooth page, where KNOB 4 is BALANCE, Bluetooth audio against the Verbalizer (`fm1_output_balance` in the patched `app/audio_output.c`, stored with the Bluetooth settings; 2026-12-17, works on the device; released in 1.5.0). As Bluetooth MIDI host the FM-1 looks for the keyboard last used, at power-on and when the link is lost (`firmware/fm1_verbalizer_ble.c`, 2026-12-26; stored after the Bluetooth settings as `VBH1`; works on the device, in 1.6.0). Song titles over Bluetooth are not possible on this SDK: its library has no AVRCP/AVCTP, and `Build.ps1` refuses an image with them. Speech (released in 1.7.0; works on the device, 2026-12-27): SysEx command 21 in `firmware/only/app/transfer.c` says up to 336 steps of sound, time and pitch on one voice (`vb_say`, `docs/midi.md`); the personal grimoire in Dan's site repo turns text into them. Eight sounds (AO, RR, UU, PP, KK, TH, DH, ZH) were added to the TTDB for it. The screen has one colour scheme, the green CRT (FX no longer swaps it). The layout is in `docs/controls.md` and `firmware/README.md`. It has had only a first try on the device; don't treat it as settled.

## Play button: the four-monk demo (in the release; see step 1d)

Pressing the FM-1's **Play** button plays Chip Gracey's 2006 "singing monks" demo. In it, four voices sing a 16th-century hymn in four-part harmony. It shipped as about 3.1 KB of code, running four `VocalTract` objects at once with `StereoSpatializer` spreading them across the stereo field.

- **Source:** the OBEX object "Singing 16th century 4-part harmony" (object ID 2237, Chip Gracey, Propeller 1, Spin), https://obex.parallax.com/obex/singing-16th-century-4-part-harmony/. It's also attached to the Parallax forum thread "Singing monk squad" (Oct 2006). Dan downloads the zip; put the original files, converted to UTF-8, in `reference/monks/`. Don't fetch or reconstruct it from memory.
- **License:** OBEX lists it as "Other". Read the header of every file before copying anything, and keep the notices. If the terms are unclear, stop and ask Dan before the demo data goes into `firmware/`.
- **Port, don't re-record.** Convert the demo's score and frame data into a C table (`engine/demo_monks.c`, generated by `tools/` if that's cleaner). It plays through the same `voice.c`/`vocal_tract.c` engine as live play. **No WAV or sample playback**: the point is that the FM-1 is singing it live.
- **Voices:** four tract voices, one per part. Four voices are known to fit in the Verbalizer-only build when the keys play them; the demo adds its own control work, so check the overrun count with `tools/fm1_stats.ps1` while it plays.
- **Stereo:** through the spatializer (step 1c), with the original part positions. If two separate channels do not reach the jack, mix to mono and say so in the release notes.
- **Behaviour:**
  - Play starts the demo, and pressing it again stops it.
  - Pressing any key stops the demo and returns to normal play.
  - The demo never changes the user's patch or saved state.
  - Arrangements (step 4 of the arranger) are different: keys play over them, and they are changed only on the Parts, Mix, Song and Clock pages and saved only by SAVE.
  - The screen shows the four parts (and the tract diagram, once it exists).
- **Button mapping:** PLAY is panel button 12 (`enum { OCT_DOWN, ..., SEQ, PLAY, REC }` in `firmware/only/app/screen.c`), read from `fm1_controls.buttons`. The Verbalizer-only build has no sequencer and does nothing with PLAY today, so the demo can take it.
- **Tests:**
  - A host render, `out/monks.wav`, for Dan to listen to.
  - A golden test that the four voices' frame sequences match the Spin demo's timing.
  - A capture from a real Propeller, if Dan can make one.

## Articulatory layer (planned)

Goal: formant paths that curve the way a real mouth makes them. Chip Gracey pointed at this in 2006 ("lava-lamp-like morphing of the formants in response to mouth movement"), and it's what CHIMERA gets from physics. We approximate it cheaply:

1. **Articulator state.** About 5 controls, each Q15:
   - `jaw` (open)
   - `tongue_x` (front/back)
   - `tongue_y` (high/low)
   - `lips` (rounding/protrusion)
   - `velum` (nasal port)

   Add a constriction or `closure` control for stops later.
2. **Motion.** Each articulator chases its target through a critically damped second-order smoother, with a separate time constant per articulator: the tongue tip is fast, the jaw slow. Overlapping gestures give coarticulation for free (Öhman-style).
3. **Map.** A small 2-D or 3-D lookup table maps articulator state to `f1`–`f4`, interpolated bilinearly or trilinearly. Rules for the table:
   - **Anchor it on the vowel formants already in `Voice.spin`** (their records are in `engine/phonemes.ttdb.md`; see `docs/phonemes.md` for the vowels whose original values were wrong), so Tract mode sounds like the Verbalizer.
   - Use published vowel data (e.g. Hillenbrand 1995) only to sanity-check the anchors.
   - Lip rounding lowers the formants, mostly F2 and F3; apply it as a multiplicative trim.
   - `velum` drives `na` and `nf`.
   - Generate the table in `tools/` (floats are fine there) and emit a C header of fixed-point values.
4. **Output.** The layer queues ordinary 13-byte frames into `vocal_tract.c` (`vt_go`). Nothing in the DSP changes.
5. **Rate.** Update articulators at control rate, in the engine's scan, which runs every 40 tract samples (2 ms), not per sample. Code there is `VB_COLD_CODE` (compiled for size).

Not in scope: FDTD or Kelly-Lochbaum tube simulation, two-mass folds, syrinx models. If Dan asks for them, flag the CPU cost first.

## Build and test

```
# desktop (CI runs this on Windows, Ubuntu and macOS)
cmake -S . -B build
cmake --build build
ctest --test-dir build
build/verbalize host/scores/demo.txt demo.wav           # 20 kHz
build/verbalize host/scores/demo.txt demo-fm1.wav 44100 # through the FM-1 output stage
```

Phonemes and words: change their values in `engine/phonemes.ttdb.md`, never in `engine/voice_tables.h`, and run `python tools/phonemes.py`, which checks the TTDB and writes the header. `--check` (the ctest test `phonemes_ttdb`) fails if the header is out of date.

On Dan's Windows machine there is no host C compiler or CMake. Build `tests/test_engine.c` with `host/hostlib.c` and `engine/*.c` using the WASI SDK's clang (in the fm1_open checkout's `build/tools`) and run it under Node's `node:wasi`, preopening `tests/golden`.

Firmware (Windows, JieLi toolchain in `C:\JL\pi32`):

```
python firmware\install.py C:\git\fm1_open_only
cd C:\git\fm1_open_only
powershell -ExecutionPolicy Bypass -File sdk\Build.ps1 -FirmwareOnly -Toolchain C:\JL\pi32
powershell -ExecutionPolicy Bypass -File sdk\Build.ps1 -Package -Toolchain C:\JL\pi32 -SourceUrl <https URL of the source>
python <this repo>\firmware\finish_install_page.py build\official-web\FM1-Official-Open-Source.html
```

`finish_install_page.py` replaces the page's stock sample-bank step (which fails on the Verbalizer and tells players to write a bank that can reach the SAVE sector) with a Verbalizer quick start; run it on every page built, releases included. `sdk/Update.html.in` is hash-checked by `Build.ps1`, so never edit it.

`-Package` writes `build\official-web\FM1-Official-Open-Source.html`, a local copy of M-VAVE's workbench page with this firmware inside; that is how Dan installs it (the workbench website only installs M-VAVE's builds). `node tests/web_only_smoke.mjs` checks the browser simulator. `tools\fm1_stats.ps1` reads the device's audio counters over USB MIDI: watch `overruns`, which counts dropped blocks (one at start-up is normal); `peak_ticks` is not reliable on the device. Details in `firmware/README.md`.

Tests:

- **Bit-exact tract and spatializer** (exist): C output matches the original PASM, run in the emulator `tools/pasm_ref.py`, for the scripts in `tests/golden` (`*.vts` for the tract, `sp_*.vss` for the spatializer). No captures from real Propeller hardware yet.
- **Voice sequencing** (exists): `test_engine.c` checks trigger/sustain/release behaviour, the modes and voice allocation for scripted key events.
- **Phoneme TTDB** (exists): `tools/phonemes.py --check` checks `engine/phonemes.ttdb.md` against the TTDB RFCs, `voice.h` and the byte ranges, and that `voice_tables.h` is the header made from it. CI configures with `-DVB_REQUIRE_PYTHON=ON`, so a run without Python fails instead of passing with the test left out; elsewhere it is left out with a note.
- **Bluetooth host memory** (exists): `test_ble` (in ctest) runs `firmware/fm1_verbalizer_ble.c` against a radio played by the test, with the BLE part of `fm1.h` in `tests/stubs`.
- **User bank and studio** (exist): `test_bank` (in ctest, built with `VB_USER_BANK`, which the firmware does not set yet), `node tests/site_test.mjs`, and `node tests/site_browser.mjs` (needs Playwright).
- **Vowel fitting** (exists, run by hand): `python tools/phoneme_fit.py --stage1` renders the TTDB's vowels through the tract and fits them from the sound alone; every judged formant comes back within 2 units (`docs/ttdb-and-learning.md`, option 3). `--tilt-test` checks its allowance for a source unlike the tract's (tilted, or a smooth human-like one): both parts pass, 272 of 272 and 401 of 408. It needs numpy and `vt_script` (from CMake, or `out/vt_script.wasm` built with the WASI SDK; the command is in its help).
- **No-float check** (to do): a grep or `nm` check that `engine/` per-sample paths don't pull in float symbols.
- **CPU budget** (on device, run manually by Dan): four voices plus the articulatory layer must fit in the 128-frame block with headroom, judged by the overrun count. Results so far are in `firmware/README.md` ("What has been checked").

## Coding conventions

- C99, written for the old clang: no VLAs, no `_Generic`. The desktop build uses `-Wall -Wextra -Wpedantic`.
- Mark engine code `VB_CODE` (per-sample, kept fast) or `VB_COLD_CODE` (key events, scans, start-up; compiled for size), and tables `VB_DATA`. Use `vb_copy`/`vb_fill`, not `memcpy`/`memset`, in anything the audio interrupt reaches.
- The ported tract keeps the Propeller's own 32-bit fixed-point conventions. Name fixed-point types by format (`q15_t`, `q31_t`) in new code. Saturate explicitly wherever the original would overflow on purpose, and comment it.
- No heap allocation in the audio path. Every buffer is static and sized at compile time.
- Name tables and units clearly: a variable holding 19.53 Hz units must say so (`f1_units`, not `f1`).
- Small commits, and each one states whether it changes the sound.

## Licensing

- This repository is MIT (`LICENSE`).
- `VocalTract.spin` and `StereoSpatializer.spin`: Parallax/Chip Gracey, MIT terms in the file headers. The notices are kept in `engine/vocal_tract.c` and `engine/spatializer.c`.
- Verbalizer code: Dan's. The upstream repo has no top-level LICENSE yet.
- fm1_open is GPL-3.0 with an SDK linking exception, so the built firmware is GPL-3.0, and so are `firmware/fm1_open_only.patch` and `firmware/only/app/screen.c`, which modify M-VAVE's files. The rest of `firmware/` stays MIT. A distributed build must point at its source (the `-SourceUrl` of the install page).
- `RFCs/`: copies of Dan's Toot Toot Engineering RFCs, unchanged; their own repository's MIT licence is `RFCs/LICENSE`, and files whose footer says CC0 are CC0.
- CHIMERA is MIT. We borrow ideas, not code. If any of its code is ever copied in, carry its copyright notice.

## Final steps (release)

Both steps publish outside this repository, so do them only when Dan says the firmware is ready, and confirm with him before anything is sent. Claude prepares files and text; Dan pushes the website and fills in and sends the hub's form. Never put Dan's email address or other personal details into anything Claude sends.

### 1. Meet The Firmware Hub's requirements

What https://thefirmwarehub.com/submit/ asks of an FM-1 firmware (read 2026-12-10; read it again before submitting, `/lab/rules/`, `/kb/`, `/licences/` and `/fmhub.md` read the same day), and where this project stands:

| Hub requirement | Where we are | To do |
|---|---|---|
| Open licence, complete source public | Firmware is GPL-3.0; this repo holds only the engine, glue and a patch against fm1_open | Decided 2026-12-10: the fork, antfriend/fm1-verbalizer (below) |
| Source **in the submitted repository itself**, at the tag of each release ("an attached archive is fine as an extra, not instead") | The complete source is fm1_open `4c7496d` plus `firmware/`; it lives in Dan's `C:\git\fm1_open_only` checkout, branch `verbalizer-only` of antfriend/fm1-verbalizer (renamed from antfriend/fm1_open, 2026-12-10). Committed locally 2026-12-10 (`97d1d54`, from `ebf6fdd` here), with its own README (M-VAVE's kept as `README.fm1_open.md`); pushed 2026-12-10. The fork is public, and `verbalizer-only` is its default branch (2026-12-10) | **Decided: submit the fork.** This repo stays the development home. Per release: `install.py` into the fork, commit, tag, build the `.fwsc` from the tag, attach it to a release on the fork. |
| A GitHub release with the `.fwsc` attached; new releases are picked up within three hours | Tag `v1.0.0` (annotated, at `eff940d`) made in the fork and pushed 2026-12-11. Built from it into `C:\git\fm1_open_only\build\release\v1.0.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `fba5aa65…`), `FM1-Verbalizer-Install.html` (source URL `tree/v1.0.0`), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.0.0.md` | Done 2026-12-11: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.0.0, published by Dan, latest release; GitHub's digests of the three files match `SHA256SUMS.txt` |
| An update identity, `FM-1_` number, used by no other firmware ("not the number of the firmware you started from") | Decided 2026-12-10: `FM-1_8410001` (Dan checked it free with the hub's identity check), in `app/version.h` through `fm1_open_only.patch` (was M-VAVE's `FM-1_8000014`). `Build.ps1` accepts only `FM-1_8` plus six digits. | Done 2026-12-10: installed over the `FM-1_8000014` build, and the install page's check that the device reports the new identity passed. The `.fwsc` is encoded (stock V15's too), so the identity cannot be read from it here; the hub decodes it. (`/kb/` says a shared identity "breaks nothing" and gives `FM-1_9010003` as an example, but `/submit/` asks for our own, and our `Build.ps1` would refuse a `FM-1_9` number.) The hub also checks that the device reports the same identity over USB |
| The update loader is in the package, so players can leave again | `Build.ps1` packs M-VAVE's `ota.bin` loader | `TODO(verify)`: confirm it is inside the `.fwsc` |
| Tested on a real FM-1: installed from V15 **and** from another firmware, and leaving it again works. An emulator run is "not enough"; untested firmware is not listed. | Installed over open V14 and over the old combined build. 2026-12-10: updated from this build (`338708b`) back to stock V15 with the install page's Restore original V15; it came back as 4C4A:C755 and plays | Done 2026-12-10: installed from stock V15 with the page's force flash, and back. Re-checked on `v1.0.0` 2026-12-11: from that build to V15 and back, from the release's install page. `/kb/` (2026-12-10) also asks that an interrupted update resumes: done 2026-12-10 (USB pulled during Writing firmware; Connect on the same page resumed and finished; see `firmware/README.md`), and that the device reports its own `FM-1_` identity over USB |
| Units sold since autumn 2026 have a UC25HQ80 flash (JEDEC 0xB36014); firmware that checks only 0x856014 must accept both | No JEDEC check anywhere in the open sources (searched 2026-12-10); flash access is in M-VAVE's SDK and closed library. The hub's fix (`FL_JEDEC_OK`, `ldr_flash_known`) belongs to other firmwares' code, not ours. M-VAVE has not changed fm1_open since `4c7496d`. `/kb/`: on a new unit, a firmware that knows only 0x856014 "does not write the flash" | `TODO(verify)`: whether V14's SDK and `ota.bin` accept 0xB36014 (testing needs a new unit), and which chip Dan's unit has. Read 2026-12-10: the hub's `/tools/rescue/` shows the ID only in the chip's download mode (M-Flasher: "Nothing is written yet"; power-cycling returns the firmware), a step for Dan by hand, not Claude. The open sources never read the ID; the closed `libfm1_engine.a` has `read_flash_id`. Evidence so far: the Verbalizer's SAVE survived a power cycle on Dan's unit, which on a new chip with a firmware that does not know it would fail ("saves gone after switching off"), so either Dan's unit has 0x856014 or the V14 SDK writes 0xB36014. It does not tell which. A new-chip unit would only show us whether it works |
| `fmhub.json` in the repository root (fields below) | In the fork, checked against `/fmhub.md` 2026-12-10 (`ff4b269`, pushed 2026-12-10): what, displayname "Verbalizer", author, `kinds: ["synth"]` (a list), `devices: ["m-vave-fm-1"]`, cheat, image `fmhub-screen.png` (simulator capture, 960×960, 15 KB), color. `/fmhub.md` rules: `what` 20–300 characters, English; `author` 2–60; links https only; `verify` is required for a new submission (from the status page and mail; never invent it). `displayname` is not in `/fmhub.md` but is in `/submit/`'s example | Done 2026-12-11: form sent by Dan; `"verify": "hub-31cecba1"` added (fork `1e2f05c`, pushed). The hub reads `fmhub.json` every three hours; Sven reviews by hand. The hub's first check (2026-12-11) refused `displayname` ("unknown field"), so it was removed (fork, pushed); every other check passed: source, licence, release, identity `FM-1_8410001`, loader "mvave", flash chip "no chip check". After the fix every check passed (2026-12-11); waiting for Sven's review |
| Sounds: if the repository or package contains `.wav`, `.aif`, `.flac`, `.mp3`, `.ogg`, `.syx` or `.sf2`, `fmhub.json` needs a `sounds` line, and the form a checkbox | No such files in this repo. The image links M-VAVE's closed library, which may hold the stock sounds. `/fmhub.md`: `sounds` is needed when "samples, banks, ROMs or recordings" are carried; leave it out or set `"none"` otherwise; a `"none"` beside sound files is refused. The `/kb/#sounds` section it links to does not exist; `/licences/` says nothing on sounds | Decided 2026-12-11: the fork carries M-VAVE's V15 recovery image (`sdk/firmware/FM-1_015.fwsc`, with its 128 factory voices, Apache-2.0), and the release's install page embeds it; the simulator's demo bank is generated by code. Declared as `"sounds": "licensed: M-VAVE FM-1 V15 recovery image and its 128 factory voices, carried to go back to V15, Apache-2.0"` (fork `a5e5c56`, pushed); tick the form's sounds box |
| Names and links must be the submitter's own | | Use Dan's name and repositories only |

`fmhub.json` fields, per the page: `what` (required, up to 300 characters, no HTML, code or links); `displayname` (optional, at most 40); `author` (optional, at most 60); `kinds` (one of synth, groove, drums, chords, tracker, other: this is `synth`); `video` (optional: YouTube, Vimeo or .mp4); `play`, `editor`, `cheat` (optional links to a web page or PDF: `docs/controls.md` could serve as `cheat`); `image` (a path in the repo, square, 240×240 to 1024×1024, PNG, WebP or JPEG, at most 300 KB; a capture of the Verbalizer page from the simulator would fit); `color` (optional `#RRGGBB`, a very dark one is refused); `sounds` (only if sounds are carried); and after the confirmation mail, `"verify": "hub-<code>"`. The page asks to keep it friendly: no advertising, nothing hostile.

**1.0.1 (released 2026-12-11):** SAVE's question over stock data (`461b00f`) and mod-wheel vibrato (`8965a03`). Fork commit `618d5f3` and annotated tag `v1.0.1`, pushed 2026-12-11. Built from the tag into `C:\git\fm1_open_only\build\release\v1.0.1`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `4bedec10…`), `FM1-Verbalizer-Install.html` (source URL `tree/v1.0.1`), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.0.1.md` (its test list has a TODO). Dan installed it from that page and it works on the FM-1 (2026-12-11). Going back to V15 from it and returning also worked (2026-12-11), so the hub's checkbox holds for 1.0.1. Published by Dan 2026-12-11: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.0.1, the latest release; GitHub's digests of the `.fwsc` and the install page match `SHA256SUMS.txt`. Website (pushed 2026-12-11): `verbalizer/index.html` is 1.0.1's install page (favicon put back, "Release v1.0.1" link) and the home card links v1.0.1, committed in the site repo as `88fcb5e`.

**1.1.0 (released 2026-12-11):** the arranger, steps 0–5 of `docs/arranger-plan.md`. Fork commit `17f5340` (from `8816b12` here), pushed; annotated tag `v1.1.0` made locally, not pushed. Built from it into `C:\git\fm1_open_only\build\release\v1.1.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `6aa5ee4b…`, firmware 415,200 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.1.0`), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.1.0.md`. Dan installed it from that page over 1.0.1 with a saved sound, which came back, and went to V15 and back again (2026-12-11), so the hub's checkbox holds for 1.1.0. Tag pushed 2026-12-11. Published by Dan 2026-12-11: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.1.0, the latest release (first published without files; Dan attached them); GitHub's digests of all three files match `SHA256SUMS.txt`. Website (pushed by Dan 2026-12-11): `verbalizer/index.html` is 1.1.0's install page (favicon put back, "Release v1.1.0" link) and the home card links v1.1.0, site commit `34a2fc5`.

**1.2.0 (released 2026-12-12):** the arranger finished: REC takes, SEL (keys sing a part), the lanes and chain screens, cues on the bar, example arrangements, and the install page's quick start (`firmware/finish_install_page.py`, copied into the fork as `tools/finish_install_page.py`; run it on every built page). Fork commit `6676072` (from `f483868` here, arranger in fork `31a7244`), annotated tag `v1.2.0`, pushed 2026-12-12 (with the branch at `6676072`). Built from it into `C:\git\fm1_open_only\build\release\v1.2.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `0fcbbb97…`, firmware 421,800 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.2.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.2.0.md`. Dan installed it from that page over the development build with saved takes, which came back, and went to V15 and back (2026-12-12), so the hub's checkbox holds for 1.2.0. A real 1.1 (VBB2) save loading on the device is not tested (simulator only). Published by Dan 2026-12-12: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.2.0, the latest release, with the three files; GitHub's digests match `SHA256SUMS.txt`. Website: `verbalizer/index.html` is 1.2.0's install page (favicon put back, "Release v1.2.0" link) and the home card links v1.2.0, site commit `b133af6`, for Dan to push.

**1.3.0 (released 2026-12-13):** WORD and SONG encoders, fourteen banks of KNOB 1–4 on SELECT, the knob popup, a four-knob panel layout on every page but Words, and the song named on Clock, Parts, Mix and Song. Firmware 431,976 bytes. Dan has played the popup and panel builds on the FM-1. Fork commit `563947a` (from `a7c6356` here), annotated tag `v1.3.0`, pushed 2026-12-13. Built from the tag into `C:\git\fm1_open_only\build\release\v1.3.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `2ee20c65…`), `FM1-Verbalizer-Install.html` (source URL `tree/v1.3.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.3.0.md`. Dan installed it from that page over 1.2.0 with a saved sound and takes, which came back, checked WORD opening Words and Clock's song header, and went to V15 and back (2026-12-13), so the hub's checkbox holds for 1.3.0. Published by Dan 2026-12-13: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.3.0, the latest release, with the three files; GitHub's digests match `SHA256SUMS.txt`. Website: `verbalizer/index.html` is 1.3.0's install page (favicon put back, "Release v1.3.0" link) and the home card links v1.3.0, site commit `5e009e3`, pushed by Dan 2026-12-13 and live. The quick start in the release's own page still describes 1.2.0's controls; `firmware/finish_install_page.py` now has 1.3.0's (and updates a page it finished before), and the website's page was finished again with it (site commit `de9d123`, pushed and live 2026-12-13).

**1.4.0 (released 2026-12-14):** the SEL title page, REC writing notes on Parts (POSITION on KNOB 4, which opens no popup), keys singing the Parts page's SINGS, T/S/R first on WORD, SONG changes while playing (fading at the bar), and the FORMANT phoneme. Fork commit `4c45ecd` (from `d4571fd` here), annotated tag `v1.4.0`, pushed 2026-12-14. Built from it into `C:\git\fm1_open_only\build\release\v1.4.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `e3506b46…`, firmware 436,776 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.4.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.4.0.md` (TODOs for the device checks). Dan installed it from that page over 1.3.0 with a saved sound and takes, which came back, and went to V15 and back (2026-12-14), so the hub's checkbox holds for 1.4.0. Dan checked every new feature on the device (2026-12-14). Published by Dan 2026-12-14: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.4.0, the latest release, with the three files; GitHub's digests match `SHA256SUMS.txt`. Website: `verbalizer/index.html` is 1.4.0's install page (favicon put back, "Release v1.4.0" link) and the home card links v1.4.0, site commit `d8d632e`, pushed by Dan 2026-12-14 and live.

**1.5.0 (released 2026-12-20):** the song templates SHANTY, LOUNGE, CHIP, FOLK and WEAVE, SEQ 1–4 as backings with track 4 left for the player, six words, Bluetooth BALANCE, MASTER without the popup. Fork commit `e57459c` (from `af72350` here) and annotated tag `v1.5.0`, pushed 2026-12-20. Built from the tag into `C:\git\fm1_open_only\build\release\v1.5.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `db096f48…`, firmware 450,876 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.5.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.5.0.md`, finished. Dan heard CHIP, FOLK, WEAVE and a backing on the FM-1, recorded track 4, installed this build with a saved sound, which came back, and went to V15 and back (2026-12-20), so the hub's checkbox holds for 1.5.0. Published by Dan 2026-12-20: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.5.0, the latest release, with the three files; GitHub's digests match `SHA256SUMS.txt`. Website: `verbalizer/index.html` is 1.5.0's install page (favicon put back, "Release v1.5.0" link) and the home card links v1.5.0, site commit `0f70408`, pushed 2026-12-20 and live.

**1.6.0 (released 2026-12-26):** as Bluetooth MIDI host, reconnecting to the keyboard last used. Fork commit `8b2a343` (from `3e6f42e` here) and annotated tag `v1.6.0`, pushed 2026-12-26. Built from the tag into `C:\git\fm1_open_only\build\release\v1.6.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `b2df52b4…`, firmware 452,060 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.6.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.6.0.md`, finished. Dan installed it from that page over 1.5.0 with a saved sound, which came back, went to V15 and back, and checked the reconnecting, its stop, DISCONNECT, FORGET MIDI PAIRS and Bluetooth audio during a scan (2026-12-26), so the hub's checkbox holds for 1.6.0. Published by Dan 2026-12-26: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.6.0, the latest release, with the three files, which match the local build byte for byte. Website: `verbalizer/index.html` is 1.6.0's install page (favicon put back, "Release v1.6.0" link) and the home card links v1.6.0, site commit `836479d`, pushed by Dan 2026-12-26.

**1.7.0 (released 2026-12-27):** speech: SysEx command 21 says any text a computer has turned into sounds. Fork commit `780cd8d` (from `ba3c7ea` here) and annotated tag `v1.7.0`, pushed 2026-12-27. Built from the tag into `C:\git\fm1_open_only\build\release\v1.7.0`: `FM1_OFFICIAL_OPEN.fwsc` (SHA-256 `c6633f7e…`, firmware 452,940 bytes), `FM1-Verbalizer-Install.html` (source URL `tree/v1.7.0`, finished with the quick start), `SHA256SUMS.txt`. Notes: `docs/release-notes-v1.7.0.md`, finished. Dan installed it from that page over 1.6.0 with a saved sound, which came back, went to V15 and back, and heard the grimoire speak (2026-12-27), so the hub's checkbox holds for 1.7.0. Published by Dan 2026-12-27: https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.7.0, the latest release, with the three files; GitHub's digests match the local build. The grimoire's half is site commit `4e73021`. Website: `verbalizer/index.html` is 1.7.0's install page (favicon put back, "Release v1.7.0" link) and the home card links v1.7.0, site commit `3e8733e`, pushed 2026-12-27 and live.

### 1b. Finish the device checks the release depends on

Outstanding from the device testing (README "Still to do", `firmware/README.md` "Not checked yet"). A player can reach all of these on day one:

| Item | Why it belongs in the release | How |
|---|---|---|
| **A full update back to stock from this build** | The hub's checkbox asks for it, and it is the only proven way out | Done 2026-12-10 (Restore original V15 on the install page) |
| **SAVE on real flash**, and how long the audio stops | Players will press it. It erases and writes a flash sector; only the simulator has run it. | Done 2026-12-10: "VERBALIZER SAVED", the knobs came back after a power cycle, and no audio block was dropped or missed, though a brief tiny dropout is heard at the save (cause unknown; mention it in the release notes) |
| **Bluetooth MIDI and audio, DIN MIDI** | The firmware keeps the Bluetooth page and listens on all three inputs; none has been tried | Dan plays it from a phone or computer over Bluetooth and from a DIN source. If one cannot be tested, say so in the release notes instead. Bluetooth MIDI as a peripheral: done 2026-12-10 from the Windows PC (pair "FM1 Community_BLE"; Claude sends through WinRT `Windows.Devices.Midi`, since winmm does not list the port): notes, chords and bend clean. Bluetooth audio: done 2026-12-10 from the same PC ("Headphones (FM1 Community)"): clean stereo, the Verbalizer plays over it, one brief stutter with no dropped blocks. DIN: done 2026-12-11, another keyboard played it and its pitch wheel bent the notes. Still to do: the host (central) role |
| **The MIDI queue's interrupt lock** | If it is the wrong lock on this processor, dense MIDI could drop or corrupt notes | Claude can send a dense stream of notes and controllers over USB with winmm (as `fm1_stats.ps1` does) while Dan listens for stuck or missing notes and watches the screen: it shows "MIDI FULL - MESSAGES LOST" when the queue overflows (and "AUDIO OVERLOAD" on dropped blocks). A full queue under a deliberate flood is expected; stuck notes or wrong notes are not. Done 2026-12-10 with `tools/fm1_midi_flood.ps1` (Dan away, so not listened to): 400–1,600 note messages a second restart the device in about a third of runs; bend alone and a 24,000/s flood do not. Cause unknown; Dan chose to record it as a known issue for the release notes and leave the diagnosis (a reset-surviving diagnostic, `TODO(verify)` hardware facts) for later |
| **Battery** | Players will run it unplugged | A quick check that it runs on battery and the sound holds up; battery life can be "not measured" in the notes. Done 2026-12-10: clean on battery, no dropped blocks or restart; battery life not measured. The screen has a battery icon (2026-12-10); full (633) and empty (516-520, a floor it sits on until the FM-1 switches off, 2026-12-17) are measured, and Dan chose to estimate the bars between (released in 1.5.0). Over Bluetooth, the counters can be read with no cable (a WinRT program; PowerShell 5.1 cannot receive WinRT MIDI events) |
| **Tuning the added words and consonants by ear** | Not blocking, but they are what a new player hears first | Decided 2026-12-10: Dan chose to call them rough in the release notes rather than tune them first |
| **Install and return-to-stock instructions for players** | The README today explains building, not installing; the hub asks other devices for exactly this, and it is good practice for the FM-1 | Add a "Install" section to `README.md`: download, open the workbench, update, and how to go back to V15, with the recovery notes. Say that M-VAVE's update path only works from M-VAVE's firmware or this one: from Felucca or firmwares built on it (they appear over USB as 1209:0001 "Felucca"), go back to V15 with that firmware's own installer first. Installing over Felucca failed on 2026-12-10 with "The device stopped requesting data". |

Not part of the release (they stay in the README's plan): more than one stored sound; user phonemes; the on-screen tract diagram; the articulatory layer; comparing against recordings of the original hardware; the block dropped at start-up (inaudible, one block); and the DIN connector type in the hardware table.

### 1c. Stereo spatializer

The original instrument spread its four voices across a stereo field with Chip Gracey's `StereoSpatializer.spin` (MIT, same author and terms as `VocalTract`; in the upstream Verbalizer repo, UTF-16 text). What it does, from its header and `VerbalizeIt.spin`:

- **Inputs:** four mono channels, each with an `angle` word (left..centre..right) and a `depth` word (near..far).
- **Angle:** the sine of the angle sets a complementary 0–3 dB level difference and a ±350 µs delay between the ears. The internal angle chases the target at 1.76° per ms, so moving voices do not click.
- **Depth:** a logarithmic decay plus a delay of depth/16 samples into the buffer. The depth is chased smoothly, which gives doppler shifts.
- **`knobs` word:** 3-bit fields for dither, cross echo, parallel echo and the depth decay rate.
- **Buffer:** a stereo delay of 16 to 4,096 longs. The Verbalizer used 4,096, about 204 ms at 20 kHz, so it runs at the tract's rate.
- **How the Verbalizer used it:** each voice's angle came from its key, `angle := (37 - key) * 1771`, spreading the keyboard from left to right, with depth 1. The echo pot (`THE_KNOBS_POT`, pot 12) picked one of eight `knobs` presets. That pot is the "echo amount" control the README says does nothing yet.

The FM-1 side: the audio block is already stereo (interleaved L/R, Q23), and `fm1_output_mix` in fm1_open's `app/audio_output.c` handles the two channels separately (it mixes USB audio per channel). Today `vb_output_render` writes the same mono sample to both. fm1_open has no open stereo or delay effect to reuse: the stock FX are M-VAVE's own and not in the open sources, and the closed library is never called in this build.

Two ways to build it:

| | A. Port `StereoSpatializer.spin` | B. Own stereo stage in the glue, on fm1_open's stereo path |
|---|---|---|
| What | A C port of the PASM, like `vocal_tract.c`, in `engine/spatializer.c` | A constant-power pan per voice (angle from the key, as the original) plus a short stereo or ping-pong delay for the echo control, written for this firmware |
| Sound | The original instrument's: interaural delay, depth, doppler, its echo presets | Similar placement; the echo and depth are new, not the original's |
| Checking | Bit-exact, by extending `tools/pasm_ref.py` to run the spatializer's PASM and record hashes, as for the tract | Listening tests only |
| Cost | Roughly a cog's worth of work per sample at 20 kHz, maybe as much as one more tract: to be measured | A few multiplies per voice per sample, plus the delay |
| RAM | 16 KB for a 4,096-long buffer. The Verbalizer-only build has about 250 KB of run-time heap and the SDK needs 48 KB of it, so this fits. | Smaller |

**Recommendation: A**, with B as the fallback if A does not fit the processor budget. A keeps the project's promise to sound like the original, and it reuses the method that already made the tract bit-exact.

**Progress (A):** the port is done and bit-exact: `engine/spatializer.c`, checked by `tests/golden/sp_*.vss` against the original run in `tools/pasm_ref.py --spatializer` (see `docs/porting-notes.md`). Measured on the reference, the angle gives up to 6 dB and 700 µs between the ears, twice the level figure in the file's header. Wired in: `vb_render_stereo` (and `vb_render` as its mono average), two resamplers, stereo output to the FM-1, ECHO on the PRESETS encoder of every page, stereo WAVs from `verbalize`, and `vb_set_stereo(vb, false)` / `stereo off` as the mono fallback. The firmware builds (399 KB) and the simulator plays the lowest key left and the highest right. On the device (2026-12-10): four voices with ECHO 7 drop no blocks, and the stereo spread is heard. After any late block the firmware plays mono until every voice is silent (`fm1_verbalizer_overloaded`), so an overload cannot restart the device.

Either way:

- The engine mixes in stereo before resampling: `vb_render` gives L and R at 20 kHz, and the resampler runs twice, which is cheap next to the tracts.
- The echo control (pot 12) goes on a page, and the README's control table loses its "except the echo amount" note.
- **CPU:** four voices fit today, with unknown headroom. Measure with `tools/fm1_stats.ps1` while four keys are held and the echo is at its deepest. If blocks drop, try B, a smaller buffer, or skipping the spatializer's per-voice work for quiet voices.
- **On the device:** check that the two channels really are separate at the headphone jack (the `TODO(verify)` in the hardware table). If they are not, the release ships mono and the notes say so.
- The desktop renderer writes stereo WAVs, so the result can be heard before flashing.

### 1d. The four-monk demo

As specified in "Play button: the four-monk demo" above. For the release:

- **Inputs from Dan:** the OBEX zip (object 2237), with its files converted to UTF-8 in `reference/monks/`, and a decision on its licence ("Other" on OBEX). If the terms do not allow redistribution, the demo cannot ship and stays a private build.
- **Button:** PLAY, unused in this build (see above).
- **Order:** after the spatializer (1c), so the parts get their original positions. It is also the worst case for the processor: four voices plus the spatializer, all the time. Run it while reading `tools/fm1_stats.ps1`; `overruns` must not move.
- **Release notes:** say what the demo is and credit Chip Gracey and the original object.

**Progress:** the licence is MIT (in `SingingDemo.spin` itself; OBEX's "Other" was wrong), and the files are in `reference/monks/` as UTF-8. Ported: `engine/demo_monks.c` with the score generated by `tools/monks_ref.py`, frames checked against `tests/golden/monks.txt`, `vb_demo_start`/`vb_demo_stop` in the instrument (any key or a mode change stops it), and `monks` in `verbalize` scores (`host/scores/monks.txt` renders `out/monks.wav`). See "The singing monks" in `docs/porting-notes.md`. Firmware: PLAY starts and stops it (`fm1_verbalizer_demo`), the page shows each part's note and level, and the PLAY light is on while it sings; the browser smoke test covers it. On the device (2026-12-10): it sings cleanly, PLAY and keys stop it, and no blocks dropped. Step 1d is done, apart from the release notes. Also ported (engine, golden, `host/scores/seven.txt`): Chip's "Seven" demo (OBEX 2229, MIT, `reference/seven/`), the same hymn sung on the word "seven", staggered as on the Propeller (about 75 s). On the FM-1 REC plays it (Dan's choice); PLAY or REC stops either piece. Checked on the device 2026-12-10: clean, no dropped blocks (counters logged every 3 s).

### 2. Update the antfriend website

The page is `verbalizer/index.html` in Dan's site repo (`C:\Users\antfr\Documents\GitHub\antfriend.github.io`, https://antfriend.github.io/verbalizer/). It is the install page from `Build.ps1 -Package`, so the site already offers the firmware to anyone who opens it.

- Rebuild it from the release tag, with `-SourceUrl` pointing at that tag's source, and copy it over `verbalizer/index.html`.
- Put back Dan's change: `<link rel="icon" type="image/svg+xml" href="toot-toot-eye.svg">` in the head (commit `78d857d` there). A fresh build drops it.
- Point the home page's verbalizer card, and the README here, at the release and the hub listing once it exists.
- Commit in the site repo; Dan pushes.

**Progress (v1.0.0, 2026-12-11):** `verbalizer/index.html` is the release's install page (the attached `FM1-Verbalizer-Install.html`), with the favicon line put back and a "Release v1.0.0" link added beside its "源码与 SDK" source link; the home card (`index_ttdb.md`, `@LAT32LON-60`) links the release and both repositories. Committed in the site repo as `5cead97`; Dan pushes. This README's status note and Install section link the release.

### 3. Submit to The Firmware Hub

The form is on the page itself; there is no file upload. Sending it again for the same repository updates the submission. After sending, Dan opens the confirmation link in the hub's mail; only then does the check start. Then add the `verify` code to `fmhub.json` and push. The hub's owner, Sven, reviews every firmware by hand.

| Form field | Our answer |
|---|---|
| For which device? | M-VAVE FM-1 |
| Its source | Open source: the source on GitHub |
| Where players get it | Decided 2026-12-10: https://antfriend.github.io/verbalizer/ (the tested installer and simulator), linking to the fork's releases; each release also carries the `.fwsc` and the install page's HTML. Read 2026-12-10 (`/`, `/kb/`, `/submit/`): the hub installs listed firmwares itself, in Chrome or Edge over Web MIDI, from a copy of the release's `.fwsc` it mirrors ("mirrored unchanged from each project's GitHub release"; it re-checks identity and SHA-256 before writing), and has its own "Back to official V15". The running firmware starts the new package's loader; the hub names Felucca's loader and M-VAVE's ("V15 and firmwares built on V15"). How it uses this field for an open firmware is not said (for closed ones the card's button goes there). `TODO(verify)`: whether the hub's Install and Back to V15 work over the Verbalizer: its card for M-VAVE's FM1 Open V14, our base, says "Not hosted here" and that the Workbench "flashes it itself". Our own install page is the proven way in and out |
| What it is, in one line | Decided 2026-12-10: "The Verbalizer: a four-voice vocal-tract synth that speaks phonemes and words from the keys, ported from the Propeller original." (`fmhub.json`'s `what` adds "Unofficial; not affiliated with M-VAVE.") |
| Free or commercial? | Free |
| Repository | The repository chosen in step 1 |
| Name of the firmware | Decided 2026-12-10: "Verbalizer" (also `displayname` in `fmhub.json`) |
| Your name, as it should appear | Dan fills in |
| Your address | Dan fills in. Claude never types or stores it. |
| Which VIBE features does it use? | None (VIBE is another device); the field likely applies only when VIBE FM is chosen |
| Enter the VIBE Box Challenge | Does not apply: `/lab/rules/` (read 2026-12-10) is for Vibes built with the VIBE FM SDK; an FM-1 firmware could enter only as a port to a Vibe (submissions close 18 Dec 2026) |
| "I installed this release on a real FM-1, and leaving it again works" | Tick only after the step 1 tests have passed on that exact release |
| How you tested it | From stock V15 and from M-VAVE's open V14 to the Verbalizer, and back to V15: fill in what was really done |
| Sounds checkbox | Only if step 1 found that the package carries sounds, and Dan may share them |
| Anything Sven should know (optional) | Tested in and out (from V15, back to V15, an interrupted update resumed) with our own install page, which uses fm1_open's update protocol and M-VAVE's loader; not yet tried through the hub's Install or Back to V15: does the hub support it? Built on M-VAVE's fm1_open V14 (GPL-3.0 with the SDK linking exception); a bit-exact C port of Chip Gracey's VocalTract (MIT); Verbalizer-only, so no stock sounds or sequencer; four voices; the FM-1 screen shows the Toot Toot Engineering eye |

Describe the firmware everywhere as unofficial, not affiliated with M-VAVE, and installed at the user's own risk, as the README and the hub's own footer do, and link the recovery notes.

## Open decisions (ask Dan; don't decide)

- Final knob pages, and whether Tract mode gets its own page set or replaces Formants on a shift layer.
- Whether the "save formant creations as phonemes" feature uses fm1_open's flash storage (today one sector holds one saved set of knobs).
- For the hub (decided: the fork, antfriend/fm1-verbalizer; the name "Verbalizer"; the drafted one-line description; players get it from antfriend.github.io/verbalizer; update identity `FM-1_8410001`).

## References

- Verbalizer: https://github.com/antfriend/Verbalizer
- VocalTract (OBEX): https://obex.parallax.com/obex/vocal-tract/
- Four-monk demo (OBEX): https://obex.parallax.com/obex/singing-16th-century-4-part-harmony/
- "Singing monk squad" thread: https://forums.parallax.com/discussion/89291/singing-monk-squad
- CHIMERA: https://github.com/jamesondh/chimera-vocal-synth (see `docs/architecture.md` there)
- fm1_open: https://github.com/m-vave/fm1_open
- Felucca (considered, not used): https://github.com/hugelton/Felucca
- FM-1 internals: https://thesynthsource.com/inside-the-m-vave-fm-1/
- Install and recovery: https://thesynthsource.com/fm1-custom-firmware-install-guide/
