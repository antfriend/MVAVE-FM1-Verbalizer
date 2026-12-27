# A TTDB and learning in the Verbalizer: feasibility and applicability

Could the Verbalizer use a TTDB (the Toot Toot Database), and could it learn? This note weighs the Toot Toot Engineering RFCs, copied into [RFCs/](../RFCs/README.md), against what the FM-1 allows. It was written on 2026-12-17 from the 1.4.0 firmware plus the unreleased work since (REGGAE and LOUNGE). Since then option 2's first stage and option 3's fitting tool have been built (see their progress notes); nothing else here is. The decisions at the end are Dan's.

"Learning" means two different things here, and they come out differently:

- **The instrument learns while it is played**: it changes what it does from what the player does.
- **The tables are learned from data on a computer**: phonemes, words or the articulatory map are fitted to recordings, and the result is built into the firmware as data.

## Short answer

| | Option | Feasible? | Useful? | Cost on the FM-1 | Verdict |
|---|---|---|---|---|---|
| 1 | A TTDB read on the FM-1 (the A32 design) | Low | Low | Parsing and record ids alone are 2.5 KB (measured) of the 3.4 KB free | No |
| 2 | A TTDB as the source of the phoneme and word tables, turned into C by `tools/` | High | Medium | None | Yes: stage 1 built, 2026-12-17 |
| 3 | Phoneme frames learned from recordings on a computer | Medium | High | None, unless the tables change | **Yes: the tool is built, stage 1 passed, 2026-12-17** |
| 4 | A melodic trace the instrument learns from the player (a FIELD lane) | Medium | Medium | About 1–1.5 KB of code (estimate); at most 0.6 KB in the save | Only after a test on the desktop |
| 5 | The Dream Cycle as written | Low | Low | | No; two of its rules go into 4 |
| 6 | Precision weighting of MIDI clock, per input | Medium | Low | Under 0.3 KB (estimate) | Measure first |
| 7 | The Verbalizer in the robot_team band (Fleet Pulse over MIDI) | Medium | Medium-low | None for tempo; about 0.1–0.2 KB for song changes (estimate) | Possible, on the robot_team side |
| 8 | The grimoire speaking through the FM-1 | High | Low-medium | None for the 24 words | Possible, on the browser side |

The TTDB belongs on the computer, where the tables are made, and learning belongs there too. On the FM-1 the limit is code space, not data or processor time. A learning feature on the device has room only if it is small and stays out of the audio interrupt, and it should be tested by ear on the desktop first.

## What the FM-1 allows

| Resource | What there is | Source |
|---|---|---|
| Program image | 453,921 bytes allowed, 450,528 used: **3,393 bytes free**. It cannot grow: the packager is hash-checked. | `CLAUDE.md`, [fm1-platform.md](fm1-platform.md) |
| Data flash | The user partition is 536,576 bytes: stock projects (68 KiB), the sample area (428 KiB, 107 sectors), then the Bluetooth settings sector, the Verbalizer's save sector, four DX7 sectors and a tuning sector. The Verbalizer never reads the projects or the sample area, but "Restore original V15" writes the factory samples there. | `app/instrument.h` in the fork |
| The save sector | The `VBB5` record is 2,700 bytes (computed with the device compiler) of the sector's 4,096: **1,396 bytes free**. | `struct stored`, [fm1_verbalizer.c](../firmware/fm1_verbalizer.c) |
| Reading data | `fm1_flash_map` returns a pointer into the user partition, so a reader needs no file system. | `sdk/include/fm1_device.h` |
| Writing data | Only from the control task. Each write erases a 4 KB sector and makes a tiny audible dropout. | [firmware/README.md](../firmware/README.md) |
| RAM | Not a limit: when the spatializer's 16 KB buffer went in, the build had about 250 KB of run-time heap, of which the SDK needs 48 KB. | `CLAUDE.md`, step 1c |
| Processor | The audio interrupt carries four voices and the spatializer with unknown headroom. Anything new has to run in the 2 ms control scan or the control task. | `CLAUDE.md` |
| Getting data in | An application SysEx channel exists (`F0 7D 'F' 'M' 02 cmd …`), so a new command could carry data in. Today it answers only commands 19 and 20, the audio and MIDI statistics. The firmware takes no song select or program change. | [transfer.c](../firmware/only/app/transfer.c), [midi.md](midi.md) |
| Installs from the hub | The Firmware Hub writes only the `.fwsc`. Data that a web page writes separately never reaches a player who installs from the hub. | `CLAUDE.md`, step 3 |

## Measured: a TTDB reader on this processor

robot_team's TTDB library (`firmware/libraries/TTDB`) is the A32 reader in practice: 1,407 lines of C++ for ESP32. Its parsing half is plain C++ over the C string library, so it was compiled with the FM-1's compiler, using the build's flags and `-Oz`:

| File | Code | Constants | Notes |
|---|---|---|---|
| `TtdbParse.cpp`: record headers and edges | 1,578 bytes | 72 bytes | Calls `strstr`, `strtol` and `strtoul`, which the firmware does not link yet |
| `Sid.cpp`: stable record ids (TTDB-RFC-0010 §4) | 820 bytes | 35 bytes | |
| `TTDB.cpp`: the index and file reading | not compiled | | Written for Arduino's `String` and a file system; the FM-1 has neither. A port would read through `fm1_flash_map`. |

Parsing alone takes 1.65 KB, and 2.5 KB with record ids, of the 3.4 KB free. That is before the C library functions, an index, a way to write the file in, or any use of what is read. And the FM-1 has little use for reading text at run time: the value of a TTDB (readable, editable, linked, with provenance) shows on a computer, not on a 240 × 240 screen. That settles option 1.

## The options

### 2. A TTDB as the source of the tables

The phonemes and words in [voice.c](../engine/voice.c) become TTDB records, one per phoneme or word. Each record holds:

- the frame values
- an `[ew]` block whose `conf` says how settled the record is: high for Chip Gracey's originals, low for the added words "not yet tuned by ear" ([controls.md](controls.md))
- edges: `revises>` for the vowels [phonemes.md](phonemes.md) corrects, and `derived_from>` for a recording or a fit

A generator in `tools/` writes the C table, as `tools/monks_ref.py` already does for the hymn.

- **Feasible:** yes, a few hundred lines of Python with no device cost. A first stage can be checked exactly: the generated table must equal today's byte for byte, so the golden hashes and `test_engine` stay as they are and the sound does not change.
- **Useful:** on its own, it is only a refactor. It pays off as the record-keeping for option 3, for user phonemes (an open decision in `CLAUDE.md`) and for the articulatory map, which the plan already says should be generated in `tools/`.
- **Risk:** two sources of truth. The C table has to be generated and never edited by hand.

**Progress (2026-12-17): stage 1 is built, and the sound does not change.**

- [engine/phonemes.ttdb.md](../engine/phonemes.ttdb.md) has 71 records: one for each phoneme (36 records for the 37 numbers, since silence is both 0 and 2), one for each of the 12 sounds only the words use, and one for each of words 1–23. Blah is phoneme 34 and word 0 in one record. Each record has its values on machine lines (`**SOUND** id:M slot:0 f1_hz:250 …`), prose for people, and an `[ew]` block.
- `conf` says how settled a sound is by ear:
  - 230: Chip Gracey's values, as he had them (10 records)
  - 200: his values with the port's correction, or the port's own and checked on the FM-1 (15: since 2026-12-17 also the words added that day, which sound right on the FM-1; jah, rasta and babylon, and ZH with jah, were taken out on 2026-12-20)
  - 110: added in the port, not yet tuned by ear (43)
  - 90: added and not yet heard on the FM-1 (3: heave, ho and away, added on 2026-12-20 for SHANTY)
- Edges:
  - `uses>` goes from a word to each sound it is made of.
  - `derived_from>` goes from six of the words' vowels to the table vowels whose formants they copy.
  - There is no `revises>` for the corrected vowels. The original's wrong values have no record of their own to point at, so each corrected vowel says so in its note and its `conf`.
- The globe is a vowel chart. Vowels sit in the north, placed by F1 and F2; consonants in the south, by manner and place; words along the equator. A record keeps its place when it is retuned (TTDB-RFC-0004 §4).
- [tools/phonemes.py](../tools/phonemes.py) checks the file: the RFC format, edges, ids and `[ew]` ranges. It checks the values too: against `voice.h`'s phoneme numbers, and against what a byte holds. For example, it refuses a formant over 4,999 Hz, which `HZ()` would wrap without a warning. Then it writes [engine/voice_tables.h](../engine/voice_tables.h), which `voice.c` includes.
- **Checked:**
  - `voice.c` compiles to the same bytes as before, with the desktop and FM-1 compilers, with and without the added sounds.
  - The firmware is 450,528 bytes, as before. Its ELF differs only in `fm1_build_id`, the build's hash of its source files.
  - `test_engine` (4,931 checks) and the simulator's smoke test pass.
- **The two sources of truth:**
  - `--check`, which CI also runs as the ctest test `phonemes_ttdb`, fails if the header is not the one the TTDB makes.
  - `firmware/install.py` copies the TTDB and the tool into the fork with the engine, so the firmware's published source includes the header's source.
- **Not yet:** five sounds are made by code: silence, FORMANT, noise, blah and the sustained ah. The TTDB describes them (`values:code`), but their numbers stay in `voice.c`.

### 3. Phoneme frames learned from recordings

This is "analysis by synthesis": take a recording (Dan's voice, or the original Propeller instrument), estimate each phoneme's frame, render it through the bit-exact tract on the computer, compare the spectra, and adjust until they match. The fitted frames become option 2's records, with the recording as their source. Floats are fine in `tools/`, and nothing changes on the device unless Dan takes a fitted table.

It serves three things already on the plan:

- tuning the added words and consonants
- comparing against recordings of the original hardware
- anchoring the articulatory layer's map

**A first probe (2026-12-17)** tried the easiest case there is: six vowels rendered in Formants mode at known settings, read back from the WAV. They came from the instrument's own output, at the same pitch, with no noise.

| Method | Result, in 19.53 Hz units |
|---|---|
| LPC analysis alone (order 24) | Median error 2.4 for F1 and 0.5–1.5 for F2–F4, but single vowels missed by up to 43 units, when the analysis took the wrong peak for a formant |
| Fitting by rendering, from those starting guesses, keeping F1 < F2 < F3 < F4 (without that rule the fit swaps formants), with a coarse search over F3 and F4 first | /a/ and /er/ within 3 units. /o/ and /u/, the rounded back vowels, still miss by up to 13 and 43 units |

Rendering is cheap: 165 renders, some of 60 candidates each, took 25 seconds. The search can afford far more than the probe used. It is feasible, but it is a real piece of work. The fitting needs a better measure of closeness, and a real voice is harder than the round trip: a different voice source, pitch, noise and vocal-tract length. The ear stays the judge.

The probe's scripts are scratch work and are not in the repository. The tool is now [tools/phoneme_fit.py](../tools/phoneme_fit.py) (progress note below).

**Before building it, decide what would count as failure**, as the TTDB RFCs do:

- **Stage 1:** the tool recovers f1–f4 of the Verbalizer's own vowel phonemes, rendered through the tract, within 2 units for at least 90% of formants. Below that it is FALSIFIED for the vowels it misses, and those stay hand-tuned.
- **Stage 2:** in blind pairs, Dan prefers a fitted word to the current one in at least 10 of 12 (by chance, about 2% of the time). That is a PASS. 6 or fewer is FALSIFIED. Anything between is INCONCLUSIVE.

A fitted frame changes how that phoneme sounds, so each change is Dan's decision. Chip's own phonemes keep their values unless he says otherwise ("keep the character").

**Progress (2026-12-17): the tool is built, and stage 1 passes.**

[tools/phoneme_fit.py](../tools/phoneme_fit.py) fits f1–f4 to a sung vowel in a WAV file at any sample rate:

1. It reads the pitch and renders reference vowels at that pitch, which measures the tract's glottal source harmonic by harmonic.
2. It searches a model of the tract's filter. Each formant is a complex one-pole resonator with a pole radius of 0.9842, about 101 Hz wide. Down to 60 dB below the strongest harmonic, the model agrees with the real tract within 0.1 dB. Stage 1's runs and the recording test below searched every pair of formants from four starting vowels; the search changed with the tilt allowance, further below.
3. It refines the best vowel through the real, bit-exact tract (`vt_script`).

It compares the level of each harmonic, not a smoothed spectrum. The probe's smoothing blurred F1 and F2 together in the back vowels, which is why /o/ and /u/ failed there.

Stage 1, with its details fixed before the run (in the tool's help): phonemes 3–19 at A2 and A3, 136 formants, fitted from the sound alone.

| Run | Result |
|---|---|
| First, every vowel at `ga` 30 as then written | 133 of 136 within 2 units: **PASS**. The three misses are R at A3, which wrapped round. The instrument never plays these keys so loud: `ga_wrapper` lowers `ga` by half the key. |
| Second, a change to the pitch reader not tested on its own | 121 of 136. It read 19 of the 51 pitches an octave low, 15 of them at A4, and was replaced. |
| Final: the instrument's `ga` for each key, and a pitch reader that works between samples | 136 of 136. A4, not judged, 68 of 68. |
| Held out: 40 random vowels (seed 1), run once with the final tool | 316 of 320 at A2 and A3, 155 of 160 at A4. All misses are one vowel, F2–F4 within 28 units of each other, which wrapped round even at the instrument's `ga`. The tool flags such a target. |

A recording of the whole instrument: the probe's six Formants-mode vowels, rendered by `verbalize` at 44.1 kHz through the resampler and the spatializer, all come back exactly, /o/ and /u/ included. With the voice knob at its top (`ga` 79, as the probe set it), the four with close formants saturate inside the tract and fit badly. The tool reports a 6.5 dB RMS mismatch for them, against 0.0 for a clean vowel.

**The tilt allowance (2026-12-17).** A human voice's source is not the tract's: it is brighter or darker, and its spectrum bends at another frequency. Before comparing, the tool now moves its prediction by a smooth curve in log frequency, fitted by least squares: the level only (order 0, as in the runs above), a tilt (order 1), or a tilt and a curvature (order 2). The curve takes up the difference in source; a formant, a peak about 100 Hz wide, it cannot take up. The tool reports the tilt it took up, in dB per octave brighter or darker than the tract's voice.

Building it exposed a fault in the search. With an allowance, the four starting vowels led it to a vowel with every formant moved up one place. On one development vowel, the true formants scored 0.00 and the search returned 7.7 to 38. The search now ranks every vowel on a 3-unit grid at once: without the negative-frequency term, a vowel's response in dB is the sum of its formants' own, so with the allowance projected out, the cost of every (F1, F2) beside every (F3, F4) is one matrix product. The best three, apart from each other, are then improved a pair of formants at a time. The model search takes 0.1 s instead of 2.9 s, and with no allowance stage 1 still scores 136 of 136 (A4 68 of 68).

The test was fixed before it was run, in the tool's help (`--tilt-test`). It uses the stage-1 vowels at A2 and A3, voiced unlike the tract:

- **T1:** rendered through the tract, then tilted by −6 and +6 dB per octave (272 formants).
- **T2:** through the model of the tract's filter, voiced by a smooth source that is flat to a corner at the pitch and falls 3, 6 or 9 dB per octave above it, as human voices do (408 formants).

Each passes if at least 90% of its formants come back within 2 units with the default allowance, and stage 1 must still pass with it.

The order was chosen first, on 10 other random vowels (seed 2), by a rule set before that run: the lowest order within one point of the best.

| Development set (80 formants a row) | Order 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| The tract's own voice | 80 | 80 | 80 | 80 |
| Tilted −6 / +6 dB per octave | 20 / 6 | 80 / 80 | 80 / 80 | 80 / 80 |
| Smooth source falling 3 / 6 / 9 dB per octave | 1 / 6 / 27 | 48 / 52 / 49 | 77 / 78 / 80 | 77 / 80 / 80 |
| All | 29.2% | 81.0% | 99.0% | 99.4% |

A tilt alone is not enough. The tract's own source falls about 4 dB per octave up to about eight times the pitch, and about 19 dB per octave above that, and no straight line follows that bend. Order 2 became the default.

| Run, with order 2 | Result |
|---|---|
| T1 | 272 of 272: **PASS**. With no allowance, 52 of 272. |
| T2 | 401 of 408, 98.3%: **PASS**. With no allowance, 67 of 408. The seven misses are all at A2, by 3 or 4 units, five of them with the brightest source (−3 dB per octave). |
| Stage 1 | 136 of 136: still **PASS**. At A4, not judged, 67 of 68: SOAP's F1 came back 14 units low, which it did not without the allowance. With 12 harmonics at A4, the allowance's three degrees of freedom can trade against F1. |
| Held out (40 random vowels, seed 1) | 316 of 320, as before, and 156 of 160 at A4 (155 before). The misses are the same vowel, which wrapped round. |

Not yet:

- **A real voice.** The test's voices differ from the tract's only in their source. A singer also brings formants wider or narrower than the tract's fixed 101 Hz, breath noise, jitter and vibrato, none of which the allowance takes up. High notes fit less surely: at A4 there are only 12 harmonics below 5.5 kHz.
- **Stage 2.** It needs recordings, which are Dan's decision (below).
- **Other sounds.** The tool fits steady vowels only: no nasals, frication or glides.

### 4. A melodic trace learned from the player

While the player plays over a template, or records a take, the instrument counts which interval follows which. Intervals are counted as steps of the song's scale, perhaps with their lengths in sixteenths. The count lives in RAM: a 7 × 7 table of scale steps is 49 bytes, and with lengths a few hundred.

A template's backing could then answer the player's phrase from the trace (call and response), or vary the written lead on its repeats. This would be a template setting, off by default.

TTDB-RFC-0010's FIELD rules fit an instrument well:

- **Correct when empty** (§6.3). With nothing learned, the template plays as written.
- **Decay is worked out on read, never written** (§5, rule 1). Here that means flash is written only by SAVE, never on a timer: each write is an erase and an audible dropout.
- **A field never changes the record of what happened** (§6.1–6.2). Takes and songs are never rewritten from the trace.
- **A faded trace is shown as faded** (§6.4), if the screen shows it at all.

Two rules carry over from the Dream Cycle (option 5):

- learn only while the instrument is idle
- promote a pattern only when it beats the same notes shuffled (TTDB-RFC-0007 §5.2.1), so that a few notes are not mistaken for a habit

**Cost (estimates):**

- **Code:** about 1–1.5 KB, which is a third or more of what is free.
- **RAM:** under 1 KB.
- **Processor:** next to nothing, since it works once per note in the control task.
- **Save:** at most 0.6 KB of the 1,396 bytes left in the record.

**The doubt:** an instrument that changes under the player's hands can feel unpredictable. So try it on the desktop first, where the build rules require it anyway.

**Test before it goes near the firmware:** render pairs of answers on the desktop with `verbalize`. One of each pair is drawn from a trace learned on Dan's own takes, the other at random from the scale.

- **PASS:** Dan, blind, prefers the learned one in at least 10 of 12 pairs.
- **FALSIFIED:** 6 or fewer. The field bought risk and no capability (TTDB-RFC-0010 §8, item 2), and it stops there.
- **INCONCLUSIVE:** anything between.

### 5. The Dream Cycle (TTDB-RFC-0007)

It consolidates episodes into beliefs while idle, through random walks over a map of percepts, a co-occurrence matrix and an Alexander-dual projection. It was designed for knowledge laid out in space. For a musician's phrases, counting in option 4 does the same job with far less code. Its two transferable rules are taken there, above.

### 6. Precision weighting (TTDB-RFC-0011)

Its integer gain (`K = 255·π / (π + conf)`) fits one place: the arranger's tempo from MIDI clock, trusting each input by how steady its clock is. USB and DIN should be steady and Bluetooth may jitter. Today each clock moves the arranger one tick, so its notes follow the sender's clock exactly, jitter included, and only the glide lengths use a tempo smoothed over about a beat ([midi.md](midi.md)). No problem has been reported.

Command 20 already reports each input's shortest and longest gap between clocks. So measure Bluetooth's jitter first, and adopt this only if it can be heard. The ignition filter and workspace have nothing to do here.

### 7. The Verbalizer in the robot_team band (TTN-RFC-0010)

Fleet Pulse looks ahead to "parts and melodies on purpose-built instrument hardware". A robot_team node could turn the band's `PULSE` chart into MIDI clock, start and song position, sent out of DIN or as a Bluetooth MIDI host. The arranger already follows all three, so the FM-1 needs no change to keep the band's tempo. The chart's `scene_id` has nothing to land on until the firmware reads song select (`F3`) to choose SONG; that is a small change.

Open points:

- the DIN connector type (`TODO(verify)`)
- the FM-1 has been tested only as a Bluetooth peripheral
- Bluetooth latency against the band's ±50 ms swing budget

It is a robot_team project more than a Verbalizer feature.

### 8. The grimoire speaking through the FM-1 (TTG-RFC-0007)

A scene's `device` step in the browser could make the FM-1 speak over Web MIDI today, with no firmware change:

- CC 118 chooses Words mode
- CC 102 chooses the word
- a note says it

Both sizes are built (2026-12-26): the grimoire's FM-1 store says the 24 words on any firmware from 1.5, and any text on 1.7, by speech over SysEx (`docs/midi.md`), which took 0.9 KB of code. As first weighed: it is limited to the 24 words. Saying any text would need a new SysEx command that queues phonemes (perhaps 0.5–1 KB) and letter-to-sound conversion in the browser. TTG-RFC-0007 asks for the owner's consent before a `device` call, which suits a page that suddenly makes a synth talk.

## If code space is wanted

Option 4 fits only at the cost of most of the free space. Ways to make room, each a decision for Dan:

- **The knob popup's descriptions** were about 7 KB, the largest single item. Shortened to about 5 KB on 2026-12-27, which freed 2 KB. They could still be compressed (a decoder costs a few hundred bytes).
- **The title page's text** (`title_text` is 878 bytes of code, plus its text).
- **Moving text into the user partition** would free code space, but installs from the hub would arrive without it.

## Recommendation

1. **Start with option 3, with option 2 as its record-keeping.** First generate today's tables from a TTDB source, byte for byte (no change in sound; done 2026-12-17). Then build the fitting tool against stage 1 (done 2026-12-17: PASS), give it an allowance for a real voice's source (done 2026-12-17: its test passes), and bring Dan fitted words to hear against stage 2.
2. **Try option 4 only on the desktop**, and only if its test passes. Then decide how to make room for it.
3. **Do not port the TTDB reader to the FM-1**, and do not build the Dream Cycle or the ignition filter here.
4. **Options 6, 7 and 8 can wait.** 6 needs a measurement first. 7 and 8 belong to robot_team and the grimoire.

## Decisions for Dan

- Should the instrument learn while it is played (option 4), or should only its tables be learned (option 3)?
- Which recordings: Dan's voice, a capture of the Propeller original, or both? Published vowel data stays a sanity check only (`CLAUDE.md`).
- Should the phoneme and word tables move to a TTDB source that `tools/` turns into C? Decided 2026-12-17: yes; stage 1 is built.
- Where would learned data live: in the save record's 1,396 free bytes, or in a sector of the sample area? A sector there would overwrite factory samples until a V15 restore.
- For option 4: should it learn from live playing, from REC takes or both? Should it age by bars played or by time? Does the screen show it?
