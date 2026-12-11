# Verbalizer 1.0.1 for the M-VAVE FM-1

<!-- Ready to publish, 2026-12-11, as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.0.1 -->

A small update to [1.0.0](https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.0.0): SAVE works on an FM-1 that has had M-VAVE's V15 on it, and the mod wheel adds vibrato.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What changed

- **SAVE works after V15.** The Verbalizer keeps its knobs in a corner of flash that M-VAVE's factory sample bank also reaches. On an FM-1 that had V15's factory content on it, 1.0.0 answered "NO ROOM - STOCK SAMPLES ARE THERE" and kept nothing. Now SAVE asks: "STOCK DATA THERE - SAVE TO REPLACE". Press SAVE again within 3 seconds and it saves, and the Bluetooth settings are kept from then on too. This replaces the last 8 KB of the stock sample bank, which the Verbalizer never uses; *Restore original V15* on the install page puts the factory content back.
- **The mod wheel adds vibrato** (MIDI CC 1), from none to ±1 semitone. Where the patch's own vibrato is deeper, the patch wins. Like pitch bend, a held note picks it up each time its sustain phase repeats. Details in [docs/midi.md](https://github.com/antfriend/MVAVE-FM1-Verbalizer/blob/main/docs/midi.md#mod-wheel).
- **DIN MIDI has been tested:** a keyboard on the DIN input plays the Verbalizer, with pitch bend.

The sound is otherwise unchanged: with the mod wheel at 0, every note is exactly as in 1.0.0.

## Install

As for 1.0.0: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0.0 directly.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **The added words and consonants are rough.** They have not been tuned by ear yet.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs; it comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's lower steps are estimates**, and battery life has not been measured.
- **Not tested yet:** the FM-1 as a Bluetooth MIDI host; a newer FM-1 unit with the different flash chip; the Firmware Hub's own Install button.

## How it was tested

- The engine's desktop tests, including the sample-for-sample comparison with the original Propeller code, and the firmware's browser simulator test, which now covers SAVE's question and the replace.
- On one FM-1: SAVE over the V15 sample data, kept across a power cycle; DIN MIDI from a keyboard.
- This release installed on the FM-1 from its own install page and works; from it, *Restore original V15* went back to M-VAVE's firmware, and the page installed 1.0.1 again.

## Source and licences

As for 1.0.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.0.1`, M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, GPL-3.0 with M-VAVE's SDK linking exception. Engine development and tests: [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and the singing demos (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
