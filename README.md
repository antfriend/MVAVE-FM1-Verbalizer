<p align="center"><img src="docs/toot-toot-eye.svg" alt="The Toot Toot Engineering eye" width="100" height="100"></p>

<p align="center"><em>A by product of Toot Toot Engineering!</em></p>

# The Verbalizer
## an M-VAVE FM1 firmware

A vocal-tract synthesizer firmware for the M-VAVE FM-1 pocket synth: a port of [The Verbalizer](https://github.com/antfriend/Verbalizer), a one-of-a-kind formant instrument originally built on the Parallax Propeller.

Play phonemes, formants and word fragments from the FM-1's keys instead of FM patches.

> **Status: released.** [Verbalizer 1.7.0](https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.7.0) (27 December 2026): install it from [antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/) (see [Install](#install)). The complete firmware source is in [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer); this repository is where the engine is developed. The firmware makes the Verbalizer the whole instrument: four voices in stereo through the original's spatializer, with its echo, and Chip Gracey's two singing demos on PLAY. 1.1.0 added an arranger: the hymn's four parts re-voiced (on words or keystrokes too), muted, re-ordered and saved as six arrangements, played over from the keys and kept in time by MIDI clock. 1.2.0 finishes it: REC records your own line into a part, SEL makes the keys sing in a part's voice, the Parts page shows the parts scrolling past a playhead, launch pads land on the bar, and five example arrangements start you off. 1.3.0 gives every knob a popup that names and explains it, makes ALGORITHM the word and PRESETS the song on every page, and turns SELECT into fourteen banks of the four knobs. 1.4.0 lets REC write a part's notes from the keys at a position you scroll to, changes songs on the next bar while one plays, adds FORMANT, a phoneme that glides to the sound the Formant pages make, and shows a title page on SEL. 1.5.0 adds five songs to bend while they play (SHANTY, LOUNGE, CHIP, FOLK and WEAVE), starts SEQ 1–4 as loops with a voice left for you to sing or record, adds six words, and lets the Bluetooth page balance Bluetooth audio against the Verbalizer. 1.6.0 makes the FM-1, as Bluetooth MIDI host, reconnect by itself to the keyboard last used. 1.7.0 says any text a computer sends it as sounds ([docs/midi.md](docs/midi.md#speech)); the [personal grimoire](https://antfriend.github.io/personal_grimoire/index.html?store=examples/fm1_ttdb.md) reads its answers aloud with it. The vocal tract and the spatializer match the Propeller original sample for sample. It has been tested on one FM-1 since 10 December 2026, by ear and with the device's own audio counters: it plays four voices and the demos without dropping audio (1.5.0's new songs were checked by ear only), and the install page has taken it from M-VAVE's V15 to the Verbalizer and back again. SAVE keeps the knobs on the device's flash across a power cycle with only a tiny dropout in the sound as it saves. Known issue: hundreds of notes a second over USB MIDI, far beyond playing by hand, can restart the FM-1; it comes back by itself. Bluetooth MIDI and Bluetooth audio from a computer work, so does DIN MIDI from a keyboard, and it plays cleanly on battery (battery life not measured yet). On an FM-1 that has had M-VAVE's V15 on it, the first SAVE asks "STOCK DATA THERE - SAVE TO REPLACE", because V15's factory sample bank reaches the sector it uses: a second SAVE replaces that data (1.0.0 refused instead). The mod wheel adds vibrato. The words and consonants added to the original have not been tuned by ear yet. It also runs in a browser through the SDK's simulator ([firmware/README.md](firmware/README.md)), and renders WAV files on a PC. Sections marked *planned* are not implemented.

> **Not affiliated with M-VAVE.** Custom firmware is installed at your own risk. See [Safety](#safety-and-recovery).

## What it is

The original Verbalizer drives four copies of Chip Gracey's `VocalTract` object, a real-time model of a human vocal tract controlled by 13 parameters:

| Parameter | Meaning |
|---|---|
| `aa` | aspiration (breath) amplitude |
| `ga`, `gp` | glottal (voice) amplitude and pitch |
| `vp`, `vr` | vibrato depth and rate |
| `f1`–`f4` | the four formant resonator frequencies |
| `na`, `nf` | nasal anti-resonator amplitude and frequency |
| `fa`, `ff` | frication (noise) amplitude and frequency |

Each keystroke moves through three phases (trigger, sustain, release), and each phase has its own phoneme and duration. That is what makes it speak rather than just sing a vowel.

This project moves that engine onto the FM-1, which adds a screen, patch storage and MIDI over USB, DIN and Bluetooth.

## Install

The Verbalizer replaces the FM-1's own firmware: while it is installed, the FM-1 is the Verbalizer and nothing else. You can go back to M-VAVE's firmware at any time with the same page (see [Going back to M-VAVE's firmware](#going-back-to-m-vaves-firmware)). This is unofficial firmware, not made or supported by M-VAVE, and you install it at your own risk.

### What you need

- An M-VAVE FM-1, charged or on USB power.
- A USB cable that carries data (not a charge-only cable), plugged straight into the computer rather than through a hub.
- A computer with Microsoft Edge or Google Chrome. The page talks to the FM-1 over USB MIDI from the browser; we have tested Edge on Windows.
- The install page: [antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/). It is a copy of M-VAVE's own update page with the Verbalizer inside, and it also carries M-VAVE's original V15 firmware for going back. Nothing is downloaded separately. The same page is attached to each [release](https://github.com/antfriend/fm1-verbalizer/releases) as `FM1-Verbalizer-Install.html`, to save and open locally, with the firmware package (`.fwsc`) and its checksums.

### Before you start

- **Back up anything you want to keep.** Installing replaces the FM-1's voices, and the Verbalizer does not use projects or samples. Use M-VAVE's tools to save them first.
- **Find out which firmware your FM-1 has.** The page can install the Verbalizer over M-VAVE's own firmware (the stock V15, or M-VAVE's open firmware) and over an earlier Verbalizer. It cannot install over other custom firmware such as Felucca or the firmwares built on it (on a computer they show up as "Felucca" or "Felucca Update"): the update stops with "The device stopped requesting data". Go back to M-VAVE's V15 with that firmware's own installer first, then come back here.
- **Keep the FM-1 connected and powered until the page says it has finished.** The FM-1 holds one copy of its firmware, so an update cut short can leave it unable to start (see [Safety and recovery](#safety-and-recovery)).
- Close other programs that use the FM-1's MIDI port, and other copies of the page.

### Installing the Verbalizer

The page may show Chinese; the Chinese labels are given in brackets.

1. Open the install page and click the **Device update** tab (设备更新). Under it, the firmware should be the Verbalizer's open build, not "Original V15". If it says Original V15, open **Recovery & force update** (恢复与强制更新) and click **Switch to Official Open firmware** (切回官方 Open 固件).
2. Tick **I have backed up the sounds, projects and samples I want to keep** (已保存需要保留的音色、工程和采样).
3. Click **Connect device** (连接设备), choose the FM-1, and allow MIDI access when the browser asks.
4. What happens next depends on the firmware the FM-1 has now:
   - **M-VAVE's stock V15**, or any firmware the page reports as different: the page says *"Different firmware detected. Click Enable force flash and reconnect to migrate."* Click **Enable force flash and reconnect** (启用强制烧录并重新连接); this only reconnects and writes nothing yet. Then click **Force flash** (强制烧录) and accept the compatibility warning.
   - **M-VAVE's open firmware or an earlier Verbalizer**: click **Start update** (开始更新).
5. Wait until the page says the update is complete. If it stops partway, do not unplug: reconnect on the same page and try again.
6. Close the page. The FM-1 starts on the Verbalizer's page, with the green screen and the eye in its corner. Play a key.

On a computer the FM-1 now appears as "USB-Midi" and "USB-Audio" instead of "FM-1 Midi". If you have never pressed SAVE on the Verbalizer, it starts with its built-in sound; SAVE keeps your knobs for the next start. How to play it is in [firmware/README.md](firmware/README.md) and [docs/controls.md](docs/controls.md): HOME and the top row of buttons open the pages, PLAY and REC sing Chip Gracey's demos, and ARP opens Bluetooth.

### Going back to M-VAVE's firmware

1. Open the install page, click **Device update** (设备更新), and open **Recovery & force update** (恢复与强制更新).
2. Click **Restore original V15** (刷回原厂 V15). It is greyed out for a moment while the page checks its contents.
3. Tick the backup box, click **Connect device** (连接设备) and choose the FM-1.
4. Click **Install original V15** (刷入原厂 V15) and accept the warning: the four voice banks are replaced.
5. Wait for *"Original V15 and all 128 factory voices restored."* The page installs V15 first and then the voices; do not unplug in between.
6. Close the page. The FM-1 is back on M-VAVE's firmware with its factory voices, and shows up as "FM-1 Midi" again.

Both directions, Verbalizer to V15 and V15 to Verbalizer, have been tested on a real FM-1.

### If something goes wrong

- **The page shows an error or stops:** keep the FM-1 connected, reload the same page and repeat the steps. An interrupted update can be retried.
- **The page cannot find the FM-1:** check the cable carries data, close other programs using MIDI and other copies of the page, and allow MIDI access in the browser's site settings.
- **The FM-1 does not start at all:** see [Safety and recovery](#safety-and-recovery) and the community recovery guide linked there.

## Why the FM-1

- The FM-1's JieLi AC791N runs at 240 MHz and already renders 12 voices of 6-operator FM. One vocal tract needs a single 80 MHz Propeller cog.
- The tract is integer-only DSP (shift-add multiply and CORDIC), so it needs no FPU.
- M-VAVE publishes an open firmware and SDK for the FM-1, with the hardware code in source, an installer and a route back to the official firmware. There is an active custom-firmware scene around it.

## Planned design

### Modes

The original's three-position mode switch becomes three modes:

| Mode | What it does |
|---|---|
| **Words** | Each key triggers a word; a knob sets its duration. |
| **Trigger / Sustain / Release** | The main mode. Key down, hold and key up each play their own phoneme. |
| **Formants** | Direct control of all 13 tract parameters for building new sounds. |

### Controls

The original has about sixteen dedicated knobs. The FM-1 has seven endless encoders and one analogue knob, plus 27 note keys (F3 to G5), 14 buttons and a 240 × 240 screen, so parameters are paged across the encoders.

Two encoders do the same thing everywhere: **PRESETS picks the song** PLAY plays (another song while one plays takes over on the next bar) and **ALGORITHM picks the word**: T/S/R first, which opens the Trigger / Sustain / Release pages, then the words of Words mode, which open the Words page. On Parts and Sequence, ALGORITHM is SINGS, and on a template's pages LEAD. The four KNOB encoders are a bank, and the SELECT encoder turns the banks (pages); the buttons open them too: HOME opens Words; **ENV** steps through Trigger, Sustain and Release; LFO opens Vibrato; **EDIT** steps through Formant 1–4; FX opens Space (echo, stereo, crackle); GLO opens Clock (the arranger's tempo, how it follows MIDI clock, and the stagger); SEQ steps through Parts, Mix and Song, where the hymn's four parts are re-voiced (on its vowels, "seven", any word of Words mode or a Trigger/Sustain/Release keystroke), muted, re-ordered and saved as one of six arrangements; there the keys sing the part shown, REC (from any page) lets them write its notes at POSITION on KNOB 4 or record a phrase live, and with SEQ held the keys mute parts and launch phrases on the next bar. A button with several pages goes back to the one last used there, and steps on when pressed again. SEL (SCL in the code) opens a title page: the eye, THE VERBALIZER in green, and the start of this README, which KNOB 1 scrolls; SEL again goes back. The page's button lights up. The page also sets the mode, except Space, Clock, Parts, Mix and Song, which work on the mode you were in. Turning any encoder opens a **knob popup** for two seconds (MASTER opens none: its level shows on the bottom line): the eye, three times its usual size, looks where the knob would point on a dial drawn round it, a window beside it rolls through the value before, the value and the value after, and below it the knob is named and explained.

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| Words | length | | | |
| Trigger | phoneme (FORMANT last) | time | volume | vibrato depth |
| Sustain | phoneme | time | volume | vibrato depth |
| Release | phoneme | time | volume | vibrato depth |
| Vibrato | trigger rate | sustain rate | release rate | |
| Formant 1 | `f1` | `f2` | `f3` | `f4` |
| Formant 2 | voice `ga` | breath `aa` | pitch offset | glide time |
| Formant 3 | nasal `na` | `nf` | frication `fa` | `ff` |
| Formant 4 | `vp` | `vr` | | |
| Space | echo | stereo | crackle | |
| Clock | tempo | sync | MIDI clock in (shown) | stagger |
| Sequence (SEQ 1–4 only) | track | bars | note length | tempo (position with REC on) |
| Template (SHANTY, LOUNGE, CHIP, FOLK, WEAVE) | key | chords | groove | tempo |
| Voices (SHANTY, LOUNGE, CHIP, FOLK, WEAVE) | lead words | backing words | lead/backing balance | echo |
| Parts | part | sings | transpose | position (REC on) |
| Mix | part | level | pan | plays |
| Song | chain slot | phrase | fermata hold | fermata rest |

**SHANTY is a song already written, to bend** (new in 1.5.0), and what PLAY plays on a fresh FM-1: a sea shanty, with an oom-pah bass, a crew of two voices chanting HO on the off-beats, and a lead that calls HEAVE HO, AWAY while the crew answers with a long HO. Eight settings on two pages (SEQ) change its key, chords and tune, groove, tempo, words, balance and echo while it plays; the keys sing the lead over it, REC records a lead of your own, and SEQ held with REC puts it back as written. **LOUNGE**, the song after it, works the same way: a swung tune in seventh chords with a walking bass, a soft choir and a crooning lead that slides into its notes. **CHIP** is chiptune, as an old games console played it: quick, with a bouncing octave bass, the backing voices running arpeggios and a busy lead. **FOLK** is American folk as early radio played it: a boom-chick bass, a close-harmony trio and a held chord at the end of each line. **WEAVE** brings the four together: slow threads in a deep echo, with chords from each song, the backing voices turning CHIP's arpeggios slowly, a sliding lead that sings a line from each, and FOLK's held chord at the end of each line.

**SEQ 1–4, the first songs on PRESETS, are loops with a place for you** (new in 1.5.0). They start as the first four bars of SHANTY, LOUNGE, CHIP and FOLK, with the bass and both backing voices written and track 4 left empty. Press PLAY, open Sequence with SEQ, and the keys sing track 4 over them; REC records it. SEQ held with REC clears a track, so you can also start from nothing: with REC on, each key writes a note and moves on; a tap on SEQ is a rest; REC again goes to the next of the four tracks, and PLAY loops them. With REC on while the loop plays, the keys are recorded in time. Each track sings a word, the hymn's vowel or a keystroke, chosen with ALGORITHM. See [firmware/README.md](firmware/README.md).

Each phase of a keystroke has a page to itself, with the same four controls in the same places, and the three vibrato rates share the Vibrato page. Every control the engine has is on a page. The echo picks one of the original's eight echo settings, and each voice is placed in the stereo field by its key, low keys to the left. In Formants mode the pitch `gp` comes from the key plus the pitch offset. The analogue knob stays the master volume. **PLAY** plays the song PRESETS has chosen: at first SHANTY; at the end of the list Chip Gracey's 2006 "singing monks" demo, a 16th-century hymn in four parts, live on the four voices; or an arrangement, which the keys play over. PRESETS also chooses his "Seven", the same hymn on the word "seven". PLAY again stops them, and any key stops the demos. A phoneme control's last choice, FORMANT, glides to the sound the Formant pages make. Holding SEQ turns the lowest keys into launch pads that mute parts and cue phrases. [docs/controls.md](docs/controls.md) says what each control does.

This is built and plays on a device: the firmware opens on it, and it can be played in a browser ([firmware/README.md](firmware/README.md)). The layout has only had a first try and will change with use.

### New on the FM-1 (*planned*)

- Save Formants-mode creations as user phonemes, usable in the Trigger / Sustain / Release mode.
- An on-screen vocal-tract diagram showing the live parameter values.
- An articulatory layer (Tract mode): move a virtual tongue, jaw, lips and velum, and the formants follow the way a mouth moves them.
- MIDI clock out, from a switch on the Clock page, and MIDI control changes for the arrangement.

Done since this list was written: MIDI controllers 102–117 set the sixteen knobs (in Formants mode, the tract's parameters), with velocity, pitch bend, the mod wheel and the sustain pedal ([docs/midi.md](docs/midi.md)); overdriven voices clip by default, with the original's crackle as a setting; and the FORMANT phoneme lets a keystroke glide to a sound made on the Formant pages.

## Porting plan

1. **`VocalTract` in C.** *Done.* The Propeller assembly is translated to portable integer C. Its output matches the original assembly sample for sample, checked by running that assembly in an emulator. Comparing against recordings of the original hardware is still to do.
2. **Sample rate.** *Done.* Everything in the tract depends on its 20 kHz rate, so the engine keeps running at 20 kHz and stays bit-exact. A resampler converts its output to the FM-1's fixed 44.1 kHz and delivers it in the FM-1's block format (128 stereo frames, 24-bit).
3. **Voice logic.** *Done.* `Voice.spin` and the key handling are ported: the phonemes, the three modes and four-voice allocation. The engine takes MIDI messages (notes with velocity, pitch bend, sustain pedal, controllers for every knob). The desktop build plays it from a text score; it does not read MIDI files or ports.
4. **FM-1 integration.** *Done.* The firmware builds on M-VAVE's official firmware (fm1_open V14) and makes the Verbalizer the whole instrument: the stock instrument and its screens are gone, leaving the Verbalizer, the Bluetooth page and about 1.8 KB of free program flash. It plays from the keys and from USB, DIN and Bluetooth MIDI, has fifteen pages of controls with a popup that explains each knob, keeps its sound, four sequences and six arrangements with SAVE, and adds twenty-three words, fourteen consonants and the FORMANT phoneme to the original's sounds. The arranger plays Chip Gracey's singing demos on a beat grid, to its own clock or MIDI clock.
5. **Hardware testing.** *Done for each release; ongoing.* Four voices play in stereo through the spatializer with no dropped audio blocks, as do the demos and arrangements. Getting there took skipping silent tracts and a branch-free CORDIC: the first build ran all four tracts all the time and dropped every block. Every release has been installed from its own install page, taken back to M-VAVE's V15 and installed again. SAVE, battery play, and Bluetooth and DIN MIDI work on the device. What is still untested is listed in [firmware/README.md](firmware/README.md) ("Not checked yet").

The stereo spatializer, which also gave the original its echo, is ported to C, checked bit-exact against the original's assembly, and plays on the device.

[docs/porting-notes.md](docs/porting-notes.md) has the details, including where the C code differs from the original on purpose.

## Repository layout

```
engine/     portable C vocal tract, voice logic and resampler, no hardware dependencies
host/       desktop tools: render scores and tract scripts to WAV files
tests/      engine tests and the reference hashes from the original assembly
tools/      table generators and the reference emulator for VocalTract.spin
docs/       control map, phoneme table, MIDI map, porting notes, FM-1 platform notes
firmware/   glue, patch and install script that put the engine into M-VAVE's FM-1 firmware
```

## Building

The engine, the desktop tools and the tests build with CMake and any C99 compiler:

```
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

The FM-1 test firmware needs M-VAVE's SDK and JieLi's Windows toolchain 2.5.3 (PI32v2 clang 4.0.1). [firmware/README.md](firmware/README.md) has the steps.

## Hearing it

`verbalize` plays a text score through the whole instrument and writes a stereo WAV file (`host/scores/space.txt` shows off the stereo field and the echo). The demo score visits all three modes:

```
build/verbalize host/scores/demo.txt demo.wav
build/verbalize host/scores/demo.txt demo-fm1.wav 44100
```

`host/scores/monks.txt` renders the singing monks, and `host/scores/seven.txt` Seven.

The first is the engine's own 20 kHz output. The second goes through the resampler and 24-bit output stage the firmware will use, at the FM-1's 44.1 kHz.

With a multi-configuration generator such as Visual Studio the program is in `build/Debug` or `build/Release`. The score format is described at the top of [host/verbalize.c](host/verbalize.c), and the knobs in [docs/controls.md](docs/controls.md) and [docs/phonemes.md](docs/phonemes.md).

## Safety and recovery

- The FM-1 keeps its firmware in a single flash bank. An interrupted update can leave the device unable to boot.
- Back up your projects, voices and samples before installing any custom firmware.
- The install page carries M-VAVE's original V15 and can put it back (see [Going back to M-VAVE's firmware](#going-back-to-m-vaves-firmware)). If the FM-1 will not start at all, community recovery tools exist, including flash access through a small RP2040 board wired to the USB lines: see the [custom firmware install guide](https://thesynthsource.com/fm1-custom-firmware-install-guide/) at The Synth Source.
- Newer FM-1 units use a different flash chip. Check that your installer supports your unit.

## Credits

- **Dan Ray** — The Verbalizer, original instrument and firmware.
- **Chip Gracey / Parallax, Inc.** — `VocalTract`, `StereoSpatializer` and the singing demos heard on PLAY ("Singing 16th century 4-part harmony" and "Singing (Seven)", 2006; MIT License).
- The FM-1 custom-firmware community, whose reverse engineering and open hardware layers make this possible.

## License

MIT. See [LICENSE](LICENSE). The vocal tract is derived from Chip Gracey's `VocalTract`, which Parallax also released under the MIT License; its notice is kept in [engine/vocal_tract.c](engine/vocal_tract.c).

The FM-1 firmware is built on M-VAVE's official SDK, whose application code is GPL-3.0, so a built firmware and its source are distributed under GPL-3.0. In this repository that applies to `firmware/fm1_open_only.patch`, which modifies M-VAVE's files, and to `firmware/only/app/screen.c`, which is cut down from one of them. The engine, tools and the rest of `firmware/` stay MIT.

## Related

- [antfriend/Verbalizer](https://github.com/antfriend/Verbalizer) — the original Propeller instrument
- [m-vave/fm1_open](https://github.com/m-vave/fm1_open) — M-VAVE's open FM-1 firmware and SDK
- [hugelton/Felucca](https://github.com/hugelton/Felucca) — open multi-engine FM-1 firmware
- [aroum/fm1-custom-fw](https://github.com/aroum/fm1-custom-fw) — FM-1 custom firmware resource hub