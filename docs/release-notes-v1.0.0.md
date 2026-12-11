# Verbalizer 1.0.0 for the M-VAVE FM-1

<!-- DRAFT for the GitHub release on antfriend/fm1-verbalizer. The tag name and
     date are not decided yet; check every "tested" line again on the tagged build. -->

The Verbalizer turns the M-VAVE FM-1 into a four-voice vocal-tract synthesizer. It speaks phonemes and words from the keys instead of playing FM patches. It is a port of [The Verbalizer](https://github.com/antfriend/Verbalizer), an instrument first built on the Parallax Propeller, and its sound engine is Chip Gracey's `VocalTract`, carried over to C sample for sample.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## Install

Open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the steps in the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). The page is M-VAVE's own update page with the Verbalizer inside. It also carries M-VAVE's original V15 firmware for going back, and it lets you play the Verbalizer in the browser before installing.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The same install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001` |

**Before you install:**
- Back up the voices, projects and samples you want to keep.
- The page installs over M-VAVE's stock V15, M-VAVE's open firmware and earlier Verbalizer builds. It cannot install over Felucca or firmwares built on it: go back to V15 with that firmware's own installer first.
- Keep the FM-1 connected until the page says it has finished. If an update is cut off while the page shows *Writing firmware*, plug back in, press Connect on the same page and update again: it carries on where it stopped.

**Going back:** the same page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices. Steps are in the [README](https://github.com/antfriend/MVAVE-FM1-Verbalizer#going-back-to-m-vaves-firmware); for an FM-1 that will not start at all, see [Safety and recovery](https://github.com/antfriend/MVAVE-FM1-Verbalizer#safety-and-recovery).

## What it does

- **Four voices in stereo.** Each voice is placed by its key, low on the left and high on the right, through a port of Chip Gracey's `StereoSpatializer`, with the original's eight echo settings on ECHO.
- **The original's modes.** Words, and Trigger / Sustain / Release, where key down, hold and key up each have their own phoneme and timing; three Formant pages give direct control of the tract's 13 parameters. HOME and the top row of buttons open the pages. The controls are in [docs/controls.md](https://github.com/antfriend/MVAVE-FM1-Verbalizer/blob/main/docs/controls.md).
- **PLAY sings the monks:** Chip Gracey's 2006 demo, a 16th-century hymn in four parts, sung live by the four voices. **REC sings "Seven"**, the same hymn on the word "seven". Press either again, or any key, to stop.
- **SAVE keeps your knobs** across a power cycle.
- **MIDI** over USB and Bluetooth (notes on any channel, velocity, pitch bend, sustain pedal). USB audio and Bluetooth audio from a computer or phone are mixed into the output. ARP opens the Bluetooth page.
- A battery icon beside the eye on the screen.

## Known issues

- **The added words and consonants are rough.** The phonemes from the original instrument are kept as they were; the words and consonants added for the FM-1 have not been tuned by ear yet.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs; it comes back by itself. Normal playing, chords, pitch bend and Bluetooth MIDI were clean. The cause is not known yet.
- **SAVE makes a tiny dropout** in the sound as it writes. No audio was lost by the device's own counters; the cause is not known.
- **The battery icon's lower steps are estimates.** Full charge is measured; the steps below it are guesses to be tuned. Battery life has not been measured.
- **Not tested yet:** DIN MIDI, and the FM-1 as a Bluetooth MIDI host.
- **Newer FM-1 units** (sold since autumn 2026) have a different flash chip. This release has been tested on one FM-1 only, and not on a unit with the newer chip.
- **The Firmware Hub's own Install button** has not been tried with this firmware. The install page above has been.

## How it was tested

On one FM-1, by ear and with the device's own audio counters:
- installed from M-VAVE's stock V15, from M-VAVE's open V14 and over earlier builds, and back to V15 with the install page's Restore original V15;
- an update interrupted by pulling the USB cable resumed and finished;
- four voices with the deepest echo, and both demos to the end, dropped no audio;
- SAVE on the device's flash, kept across a power cycle;
- Bluetooth MIDI and Bluetooth audio from a Windows PC, and playing on battery.

The vocal tract and the spatializer are checked sample for sample against the original Propeller code, run in an emulator.

## Source and licences

- Complete firmware source: this repository at this release's tag. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 (`4c7496d`) with the Verbalizer added. The firmware is **GPL-3.0** with M-VAVE's SDK linking exception; M-VAVE's closed sound library is still linked, as the SDK requires, but never runs.
- Engine development, desktop tools and tests: [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).
- M-VAVE's update loader and the V15 recovery firmware on the install page: Apache-2.0, from fm1_open.

## Credits

- **Dan Ray**: The Verbalizer, the original instrument and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract` and `StereoSpatializer`, and the singing demos "Singing 16th century 4-part harmony" (OBEX 2237) and "Singing (Seven)" (OBEX 2229), 2006, MIT License.
- **M-VAVE**: the FM-1 and its open firmware, fm1_open.
- The FM-1 custom-firmware community, whose tools and notes made this easier.
