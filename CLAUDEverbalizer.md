# CLAUDE.md — MVAVE FM1 Verbalizer

Guidance for Claude Code working in this repo. Read it before making changes.

## What this project is

Custom firmware that turns the **M-VAVE FM-1** pocket synth into **The Verbalizer**, Dan's vocal-tract instrument originally built on a Parallax Propeller (upstream: https://github.com/antfriend/Verbalizer).

The sound engine is a C port of Chip Gracey's `VocalTract.spin`, a real-time **formant (source-filter)** synthesizer. A planned second layer, inspired by Jameson Hodge's CHIMERA (https://github.com/jamesondh/chimera-vocal-synth), adds an **articulatory control layer**: you move a virtual tongue, jaw, lips and velum, and the layer works out the formant frame. The formant engine stays the sound source. We are **not** porting CHIMERA's FDTD tube model; it is too heavy for this hardware.

Status: early development. Nothing is known-good on hardware yet.

## Hard rules

1. **Never flash a device.** Do not run any installer, updater, flasher or USB-write script, and do not add one to a build or test target. Dan flashes by hand. FM-1 firmware sits in a single flash bank with no proven recovery path.
2. **The desktop build comes first.** Every DSP change must build and pass `host/` tests before it touches `firmware/`.
3. **Fixed-point only in the audio path.** No `float` or `double` in per-sample code. Floats are fine in host tools, offline table generators and tests.
4. **Keep the character.** Do not "fix" the Propeller engine's quirks (overflow crackle, 19.53 Hz formant steps, the delta-modulation feel) unless a task says to. Add any cleanup as an option, off by default.
5. **Don't guess hardware facts.** If something isn't written below or in the base firmware's source, leave a `TODO(verify):` comment and ask; don't invent register names, pins or API calls.
6. **Licenses:** Keep every upstream notice intact (see Licensing).

## Hardware: what we know

| Item | Value | Confidence |
|---|---|---|
| SoC | JieLi AC791N / WL82, pi32v2 CPU, 240 MHz | Reverse-engineered, solid |
| FPU | Don't rely on one | Stock engine is fixed-point |
| Stock audio | 44,118 Hz, 64-sample blocks, mono engine and effects | From fm1_open source |
| Output jack | Stereo TRS | Whether we can drive two channels depends on the base firmware: `TODO(verify)` |
| App flash slot | Just under 600 KB | From custom-firmware notes |
| Controls | 27 silicone keys, 4 knobs + MASTER, page/mode buttons, small LCD | Exact resolution: read from base firmware |
| MIDI | USB, 3.5 mm TRS in, BLE | |
| Toolchain | JieLi PI32v2 clang 4.0.1 fork (old C; no newer-standard features) | |
| Hardware revisions | Newer units use a different flash chip | Base firmware support may be beta |

## Base firmware

**Undecided** between:

- **Felucca** (hugelton/Felucca): community firmware. Sound engines are MIT, the hardware layer (felucca-bsp) is MPL-2.0, and about 13 engines already ship in it. Preferred, because it handles the display, keys, installer and return-to-stock. Its engine interface isn't confirmed yet; read the source before writing glue.
- **fm1_open** (m-vave/fm1_open): M-VAVE's official app source, GPL-3.0 with an SDK linking exception. The FM engine is a binary library and the build is Windows-only. Audio code must live in internal SRAM.

Until Dan picks one, keep `engine/` free of either dependency.

## Repository layout (target)

```
engine/          Portable C99-ish DSP: vocal tract, voice/phoneme logic, articulator map.
                 No platform headers. Fixed-point. Builds on desktop and device.
  tract.c/.h       Port of VocalTract.spin (13-byte frame -> samples)
  voice.c/.h       Port of Voice.spin (phoneme tables, trigger/sustain/release)
  artic.c/.h       Articulatory layer (planned; see below)
  spatial.c/.h     Port of StereoSpatializer (only if stereo is confirmed)
host/            Desktop harness: render WAVs, golden-file tests, MIDI-file playback
tools/           Offline generators (tables, articulator map), Python OK here
firmware/        Glue for the chosen base firmware. Only place with platform code.
docs/            Design notes, knob pages, reference renders
reference/       Original Spin sources (UTF-8 converted) and Propeller captures
```

## Engine reference

The `VocalTract` frame has 13 bytes:

| Param | Meaning |
|---|---|
| `aa` | aspiration (breath) amplitude |
| `ga`, `gp` | glottal amplitude, glottal pitch |
| `vp`, `vr` | vibrato depth, vibrato rate |
| `f1`–`f4` | formant resonator frequencies (units are about 19.53 Hz at 20 kHz) |
| `na`, `nf` | nasal anti-resonator amplitude, frequency |
| `fa`, `ff` | frication amplitude, frequency |

Facts about the original:

- One 80 MHz cog per voice at a 20 kHz sample rate. The Verbalizer runs four voices plus a spatializer.
- Arithmetic: 15-step shift-add multiply and 13-step CORDIC. Port these **bit-exact** first; optimize later.
- About 500 lines of PASM and about 1,000 lines of Spin voice logic.
- Frames are interpolated over time by the object itself; keep that behaviour.

**Sample-rate decision:** Run the tract at 22.05 kHz with formant units rescaled by 20000/22050, or run it at the original 20 kHz and resample to 44,118 Hz. Default plan: tract at 22,059 Hz (44,118 / 2) and a 2x upsample, with `f`-unit coefficients rescaled. Record the choice in `docs/` and in the commit message.

## Playback modes (from the original instrument)

- **Words**: plays phoneme sequences; a knob sets word duration.
- **Trigger / Sustain / Release**: key down, hold and key up each have their own phoneme and duration.
- **Formants**: direct control of the 13 parameters, paged four at a time on the knobs.
- **Tract** (new, planned): the articulatory layer below.

The knob-page layout is a draft in `docs/`; don't treat it as settled.

## Play button: the four-monk demo

Pressing the FM-1's **Play** button plays Chip Gracey's 2006 "singing monks" demo. In it, four voices sing a 16th-century hymn in four-part harmony. It shipped as about 3.1 KB of code, running four `VocalTract` objects at once with `StereoSpatializer` spreading them across the stereo field.

- **Source:** the OBEX object "Singing 16th century 4-part harmony" (object ID 2237, Chip Gracey, Propeller 1, Spin), https://obex.parallax.com/obex/singing-16th-century-4-part-harmony/. It's also attached to the Parallax forum thread "Singing monk squad" (Oct 2006). Dan downloads the zip; put the original files, converted to UTF-8, in `reference/monks/`. Don't fetch or reconstruct it from memory.
- **License:** OBEX lists it as "Other". Read the header of every file before copying anything, and keep the notices. If the terms are unclear, stop and ask Dan before the demo data goes into `firmware/`.
- **Port, don't re-record.** Convert the demo's score and frame data into a C table (`engine/demo_monks.c`, generated by `tools/` if that's cleaner). It plays through the same `voice.c`/`tract.c` engine as live play. **No WAV or sample playback**: the point is that the FM-1 is singing it live.
- **Voices:** four tract voices, one per part. This is the CPU-budget test case: if four voices don't fit in the block, the demo shows it first.
- **Stereo:** if the spatializer is ported and stereo is confirmed, use the original part positions. If not, mix to mono and keep a `TODO(verify)` comment.
- **Behaviour:**
  - Play starts the demo, and pressing it again stops it.
  - Pressing any key stops the demo and returns to normal play.
  - The demo never changes the user's patch or saved state.
  - The screen shows the four parts (and the tract diagram, once it exists).
- **Button mapping:** confirm the button's real name and its event in the chosen base firmware (`TODO(verify)`). If the base firmware already uses Play for a sequencer, ask Dan before taking it over.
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
   - **Anchor it on the vowel formants already in `Voice.spin`**, so Tract mode sounds like the Verbalizer.
   - Use published vowel data (e.g. Hillenbrand 1995) only to sanity-check the anchors.
   - Lip rounding lowers the formants, mostly F2 and F3; apply it as a multiplicative trim.
   - `velum` drives `na` and `nf`.
   - Generate the table in `tools/` (floats are fine there) and emit a C header of fixed-point values.
4. **Output.** The layer writes ordinary 13-byte frames into `tract.c`. Nothing in the DSP changes.
5. **Rate.** Update articulators at control rate, once per 64-sample block, not per sample.

Not in scope: FDTD or Kelly-Lochbaum tube simulation, two-mass folds, syrinx models. If Dan asks for them, flag the CPU cost first.

## Build and test

Fill in the real commands once they exist, and keep this section current.

```
# desktop
cmake -S host -B build && cmake --build build
./build/render --frame tests/frames/ah.txt --out out/ah.wav
ctest --test-dir build
```

Tests that must exist before the firmware work starts:

- **Bit-exact tract**: C output matches captured Propeller output for the reference frames in `reference/`. If no captures exist yet, compare against a straight Spin-semantics reference model, and say so in the test name.
- **Voice sequencing**: the trigger/sustain/release timing matches the Spin logic for scripted key events.
- **No-float check**: a grep or `nm` check that `engine/` per-sample paths don't pull in float symbols.
- **CPU budget** (on device, run manually by Dan): four voices plus the articulatory layer must fit in the 64-sample block with headroom. Record the measurements in `docs/perf.md`.

## Coding conventions

- C, written for the old clang: declare variables at block start if the base firmware does; no VLAs; no `_Generic`.
- Fixed-point types are named by format (`q15_t`, `q31_t`). Saturate explicitly wherever the original would overflow on purpose, and comment it.
- No heap allocation in the audio path. Every buffer is static and sized at compile time.
- Name tables and units clearly: a variable holding 19.53 Hz units must say so (`f1_units`, not `f1`).
- Small commits, and each one states whether it changes the sound.

## Licensing

- `VocalTract.spin` and `StereoSpatializer.spin`: Parallax/Chip Gracey, MIT terms in the file headers. Keep the notices in the C ports.
- Verbalizer code: Dan's. The upstream repo has no top-level LICENSE yet.
- Felucca engines are MIT and felucca-bsp is MPL-2.0. fm1_open is GPL-3.0 with an SDK exception. If firmware/ builds on either, the combined firmware follows those terms (likely GPL-3.0 for fm1_open).
- CHIMERA is MIT. We borrow ideas, not code. If any of its code is ever copied in, carry its copyright notice.

## Open decisions (ask Dan; don't decide)

- Felucca or fm1_open as the base.
- Project license.
- Stereo spatializer: keep it, or go mono.
- Final knob pages, and whether Tract mode gets its own page set or replaces Formants on a shift layer.
- Whether the "save formant creations as phonemes" feature uses the base firmware's patch storage.
- Licensing of the four-monk demo data (OBEX "Other").
- Whether the demo stays on Play if the base firmware uses that button for something else.

## References

- Verbalizer: https://github.com/antfriend/Verbalizer
- VocalTract (OBEX): https://obex.parallax.com/obex/vocal-tract/
- Four-monk demo (OBEX): https://obex.parallax.com/obex/singing-16th-century-4-part-harmony/
- "Singing monk squad" thread: https://forums.parallax.com/discussion/89291/singing-monk-squad
- CHIMERA: https://github.com/jamesondh/chimera-vocal-synth (see `docs/architecture.md` there)
- Felucca: https://github.com/hugelton/Felucca
- fm1_open: https://github.com/m-vave/fm1_open
- FM-1 internals: https://thesynthsource.com/inside-the-m-vave-fm-1/
- Install and recovery: https://thesynthsource.com/fm1-custom-firmware-install-guide/
