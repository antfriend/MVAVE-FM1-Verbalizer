# Verbalizer 1.1.0 for the M-VAVE FM-1

<!-- Ready to publish, 2026-12-11, as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.1.0 -->

**The arranger.** Chip Gracey's singing monks hymn, taken apart into its four parts and four phrases, and put back together your way. You can re-voice the parts on words or your own keystroke sound, mute them, re-order the phrases, play over them from the keys, and keep it in time with a DAW or drum machine over MIDI clock. Six arrangements are kept by SAVE.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### The arranger: SEQ

- **SEQ opens two pages, Parts and Song.**
  - **Parts:** ALGORITHM picks the bass, tenor, alto or soprano. The other encoders set:
    - what it sings: the hymn's VOWEL, Seven's SEVEN, any Words-mode word from BLAH to ROBOT, or T/S/R, a whole keystroke on your Trigger, Sustain and Release knobs;
    - its transpose;
    - its level;
    - its place from left to right;
    - whether it plays: ON, MUTE or SOLO.
  - **Song:** ALGORITHM picks what PLAY plays: HYMN and SEVEN as Chip Gracey wrote them, or arrangements ARR 1 to ARR 6. The other encoders set:
    - the chain of up to 16 phrases, with END and LOOP;
    - how long the phrase-ending fermatas hold and rest;
    - the stagger: OFF, ORIG (Seven's drift, as on the Propeller) or CANON 1–8.
- **Edits are heard as it plays.** Each arrangement starts as the hymn.
- **PLAY is the transport:** it plays what the Song page has chosen and stops it. With HYMN chosen, the default, PLAY sings the monks exactly as in 1.0.
- **The keys play over an arrangement.**
  - A key takes a muted part's voice first, otherwise the part nearest in pitch. That part rests while you hold the key and comes back on its next note.
  - Mute the soprano, and you sing its line yourself.
- **Hold SEQ for launch pads:**
  - F3 to G♯3 mute and unmute the four parts;
  - A3 to C4 send the song to phrase 1 to 4 when the phrase playing ends.
- **Words and keystrokes on the beat.** A word's vowels stretch to fill each note while its consonants keep their snap. A T/S/R part follows your Trigger/Sustain/Release knobs as you turn them.

### MIDI clock: GLO

- **The arrangement follows MIDI clock** from USB, DIN or Bluetooth.
  - Start plays it from the top, on the beat.
  - Stop pauses it, and continue carries on.
  - Song position moves it.
- **GLO opens the Clock page:**
  - TEMPO, used when no clock comes in;
  - SYNC: AUTO follows clock while it comes, INT ignores it, EXT waits for it;
  - the tempo of the clock coming in.

### The pages, rearranged

- **ENV steps through Trigger, Sustain and Release.** Each of them is one page now.
- **EDIT steps through Formant 1, 2 and 3.**
- **LFO opens Vibrato:** the three phases' vibrato side by side.
- **FX opens Space: echo, stereo and crackle.** **The echo has moved here** from PRESETS on each page. Each mode still keeps its own echo.
- **FX no longer swaps the screen's colours.**
- A button with several pages returns to the one last used, and lights while one of its pages shows.

### SAVE keeps more

- **One SAVE keeps everything:** the knobs, stereo, crackle, sync, the six arrangements and the song chosen.
- **A save from 1.0 still loads**, and its arrangements start as the hymn.
- A SAVE while an arrangement plays writes straight away.

**The sound is otherwise unchanged:** a key on any page plays exactly as in 1.0.1.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0.0 and 1.0.1 directly, and keeps your saved sound.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **SAVE while an arrangement plays** can drop one audio block: at most a click.
- **The arranger's screen** shows each part's note and loudness, not yet the scrolling lanes of the plan. The Song page shows the chain one slot at a time.
- **REC still sings Seven:** recording into a part is planned.
- **The added words and consonants are rough.** They have not been tuned by ear yet.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs; it comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's lower steps are estimates**, and battery life has not been measured.
- **Not tested yet:**
  - MIDI clock over DIN and Bluetooth (USB clock is tested);
  - the FM-1 as a Bluetooth MIDI host;
  - a newer FM-1 unit with the different flash chip;
  - the Firmware Hub's own Install button.

## How it was tested

- **On a PC:** the engine's desktop tests, including the sample-for-sample comparison with the original Propeller code. They also cover:
  - every arranged note landing on its beat from 20 to 300 BPM;
  - MIDI clock with up to 15 ms of jitter;
  - start, stop, continue and song position;
  - keys borrowing and returning parts;
  - phrase cues;
  - words and keystrokes fitted to the beat.
- **In the browser simulator:** the firmware's test covers:
  - the pages and button cycling;
  - MIDI clock and transport;
  - PLAY and playing over an arrangement;
  - the launch pads;
  - SAVE of the arrangements across a restart;
  - a 1.0 save loading.
- **On one FM-1, logged with the device's audio counters:**
  - the new pages and buttons;
  - USB MIDI clock at 120 BPM: in time from the start, through stop, song position and continue;
  - arrangements played with four keys held over them and the echo at its deepest;
  - the launch pads;
  - parts on words and T/S/R;
  - SAVE during playback, kept across a power cycle.

  No audio blocks were dropped, apart from the one at that SAVE.
- This release installed on the FM-1 from its own install page, over 1.0.1 with a saved sound, which came back. From it, *Restore original V15* went back to M-VAVE's firmware, and the page installed 1.1.0 again.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.1.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT). The arranger's plan is [docs/arranger-plan.md](https://github.com/antfriend/MVAVE-FM1-Verbalizer/blob/main/docs/arranger-plan.md).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and the singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
