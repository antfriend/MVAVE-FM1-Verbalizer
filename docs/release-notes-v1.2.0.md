# Verbalizer 1.2.0 for the M-VAVE FM-1

<!-- Ready to publish, 2026-12-12, as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.2.0 -->

**The arranger, finished.** REC records your own line into any part of an arrangement. SEL makes the keys sing in a part's voice, so you hear exactly what you are recording. The Parts page shows the four parts scrolling past a playhead. The launch pads land on the bar, and five example arrangements show what the arranger can do.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### REC records a part

- **On the Parts or Song page, REC records a phrase of the part Parts shows**, from the keys. You need an arrangement, ARR 1 to ARR 6, with the stagger OFF or CANON.
  - **If nothing is playing,** REC starts the arrangement and records its first phrase at once.
  - **If it is playing,** REC says which phrase it will record ("REC ALTO AT PHRASE 3"). The REC light blinks until that phrase starts, then stays on while it records.
- **While it records:**
  - the part is silent, so you hear only yourself;
  - notes are kept to the nearest sixteenth.
- **The take plays from then on** in place of the hymn's line, wherever that phrase comes round. It moves with the part's transpose.
- **Managing takes:**
  - Parts shows a part with a take as `BASS*2`, meaning it has a take for phrase 2.
  - REC over a take records a new one, which replaces it. Each part keeps one take.
  - REC again while armed or recording calls it off.
  - **SEQ held + REC clears a part's take.**
- **SAVE keeps the takes.** Saves from 1.0 and 1.1 still load.
- On every other page, REC still sings Seven.

### SEL: the keys sing a part

- **SEL makes the keys sing the part shown on Parts, in that part's voice:**
  - its word;
  - your Trigger/Sustain/Release keystroke;
  - or the hymn's vowel or Seven's "seven", held as long as the key.
- SEL lights while it is on, and the screen says what the keys sing ("KEYS SING SOPRANO: YEAH"). Press SEL again and the keys play your mode's sound.
- **While REC is armed or recording, the keys always sing the part being recorded,** so the take sounds as you played it.

### The arranger's screen

- **Parts shows four lanes,** soprano at the top. Each part's notes scroll past a playhead, set higher or lower by pitch.
  - A muted lane is dim.
  - A part a key has taken has its letter boxed.
  - A lit bar marks a part singing its take.
  - An amber frame marks the part being recorded.
- **Song shows the chain** as numbered slots, the playing one lit, with the loop marked.
- **The header shows the tempo** while an arrangement plays, and on the arranger pages. It also shows INT or EXT, depending on whose clock is in charge.

### Launch pads on the bar

- **With SEQ held, A3 to C4 now start phrase 1 to 4 on the next bar** (four beats), instead of when the playing phrase ends. In a canon, each part takes it on its own bar.
- With the stagger ORIG (Seven's drift, a fixed score), the pads and REC say they need OFF or CANON instead of doing nothing.

### Examples to start from

- **Until you SAVE an arrangement,** ARR 1 is the hymn as written, and ARR 2–6 are looping examples:
  - **ARR 2:** the parts on AMEN, OH, LA and YEAH.
  - **ARR 3:** Seven in canon.
  - **ARR 4:** the phrases backwards, slow, with long fermatas.
  - **ARR 5:** quick, on ROBOT, WOW and HELLO, with the tenor muted.
  - **ARR 6:** phrase 1 alone, a place to practise REC.
- **An FM-1 updated from 1.1 keeps its saved arrangements** and does not get the examples.

### The install page

- **After an update, the page now gives a short Verbalizer quick start.** It no longer says "sample initialization is incomplete" and sends you to write a sample bank. The Verbalizer has no sampler, and a sample bank can overwrite the place where it keeps its SAVE.

**Played from the keys in your mode, the sound is unchanged:** a key on any page plays as in 1.1.0.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0 and 1.1 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **A take covers the first eight beats of its phrase.** The part is silent for the rest of that phrase.
- **REC from a stop records the first phrase straight away,** with no count-in.
- **With the stagger ORIG,** neither REC nor the launch pads work: ORIG plays Seven's fixed score.
- **Keys singing the hymn's vowel or Seven's "seven" ignore velocity.**
- **SAVE while an arrangement plays** can drop one audio block: at most a click.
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

- **On a PC:** the engine's desktop tests, including the sample-for-sample comparison with the original Propeller code. They also cover:
  - phrase cues landing on the bar, in step and in canon;
  - a take recorded from the keys, with its notes, ties and transpose;
  - the part silent while it records, and the take played back on its beats;
  - REC refused under ORIG;
  - keys singing each kind of part;
  - REC switching the keys to the part recorded;
  - the five examples looping.
- **In the browser simulator:** the firmware's test covers:
  - REC armed from a stop and while playing;
  - three keys recorded, the take saved, recorded over and cleared;
  - REC refused on HYMN and under ORIG;
  - SEL and its light;
  - an example looping;
  - a 1.1 save loading into the new record.
- **On one FM-1, logged with the device's audio counters:**
  - the lanes and chain screens;
  - recording takes on a one-phrase loop and hearing them back;
  - recording over a take, and clearing one with SEQ + REC;
  - SEL switching the keys to a part and back;
  - the new install message.

  No audio blocks were dropped in any 5-minute log.
- This release installed on the FM-1 from its own install page, over a test build with saved arrangements and takes, which came back. From it, *Restore original V15* went back to M-VAVE's firmware, and the page installed 1.2.0 again. A 1.1 save loading into 1.2 is tested in the simulator only.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.2.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT). The arranger's plan is [docs/arranger-plan.md](https://github.com/antfriend/MVAVE-FM1-Verbalizer/blob/main/docs/arranger-plan.md).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and the singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
