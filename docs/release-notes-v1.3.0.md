# Verbalizer 1.3.0 for the M-VAVE FM-1

<!-- Ready to publish, 2026-12-13, as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.3.0 -->

**New controls, and a knob popup.** ALGORITHM is now WORD and PRESETS is now SONG, on every page. SELECT turns through fourteen banks of the four KNOB encoders, and each page gives the screen to its knobs. Turning any knob opens a popup: the eye, three times its size, looks along a dial at the value, a window rolls through the values either side, and the knob is named and explained.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### WORD and SONG

- **ALGORITHM is WORD:** it picks the word Words mode says, one of eighteen. Turning it from any page opens the Words page, so the keys say the word you chose.
- **PRESETS is SONG:** it picks what PLAY plays (HYMN, SEVEN, ARR 1–6) and the arrangement the Clock, Parts, Mix and Song pages edit.
- **The Words page shows both** as two large panels, with its LENGTH knob in the strip at the foot.

### Fourteen banks of four knobs

- **SELECT turns the banks:** Words, Trigger, Sustain, Release, Vibrato, Formant 1–4, Space, Clock, Parts, Mix, Song. The buttons still open them (HOME, ENV, LFO, EDIT, FX, GLO, SEQ), and a button with several pages goes back to the one last used.
- **Every page but Words shows its four knobs** as four panels, each with the knob's number, name and value in large type.
- **Some controls moved:**
  - **Echo** is on Space (KNOB 1). Before, it was on PRESETS on most pages.
  - **Each vibrato depth** is on its own phase's page (Trigger, Sustain, Release KNOB 4). The three rates share the Vibrato page.
  - **The Formants pages are now four:** the four formants on Formant 1; voice, breath, pitch offset and glide on Formant 2; nasal and frication on Formant 3; the tract's own vibrato on Formant 4.
  - **Stagger** is on Clock (KNOB 4).
  - **A new Mix page** holds each part's level, pan and ON/MUTE/SOLO. Parts keeps part, sings and transpose.
- **Clock, Parts, Mix and Song name the song they edit** in the header ("ARR 2"), with the tempo beside it.

### The knob popup

- **Turning any encoder, or MASTER, opens it.** It closes two seconds after the last turn, or at once when you press a button.
- **The eye** looks where the knob would point on a dial drawn round it. The ticks up to the value are lit, and a red pointer marks it.
- **The window beside it** lists the value before, the value and the value after (blank past either end), and rolls smoothly as you turn.
- **Below,** the knob is named in full and described. For SELECT it names the bank and its four knobs.

**The sound is unchanged:** every control does what it did in 1.2.0, and saved sounds and arrangements load as they were.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0, 1.1 and 1.2 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **The popup covers the page while it is open,** so the lanes and chain are hidden for two seconds after a turn. A button closes it.
- **A take covers the first eight beats of its phrase.** The part is silent for the rest of that phrase.
- **REC from a stop records the first phrase straight away,** with no count-in.
- **With the stagger ORIG,** neither REC nor the launch pads work: ORIG plays Seven's fixed score.
- **The added words and consonants are rough.** They have not been tuned by ear yet.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs. It comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's lower steps are estimates**, and battery life has not been measured.
- **Not tested yet:**
  - MIDI clock over DIN and Bluetooth (USB clock is tested);
  - the FM-1 as a Bluetooth MIDI host;
  - a newer FM-1 unit with the different flash chip;
  - the Firmware Hub's own Install button.

## How it was tested

- **On a PC:** the engine's desktop tests, including the sample-for-sample comparison with the original Propeller code (unchanged in this release).
- **In the browser simulator:** the firmware's test covers:
  - every page's controls in their new places;
  - WORD changing the Words mode's word from Trigger, leaving the trigger phoneme alone, and opening Words;
  - SONG choosing what PLAY plays;
  - the popup opening on a turn, rolling to the new value and settling, closing on a button and after two seconds;
  - SELECT turning the bank, with the popup.
- **On one FM-1:** development builds with the popup and with the knob panels, played from the install page.
- This release installed on the FM-1 from its own install page, over 1.2.0 with a saved sound and takes, which came back. WORD opened the Words page from another page, and Clock named the song. From it, *Restore original V15* went back to M-VAVE's firmware, and the page installed 1.3.0 again.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.3.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and two singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
