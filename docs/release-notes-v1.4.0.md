# Verbalizer 1.4.0 for the M-VAVE FM-1

<!-- Tested 2026-12-14. Publish as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.4.0 -->

**Write notes from the keys, change songs while one plays, and a new phoneme.** REC opens the Parts page and lets the keys re-pitch a part's notes, one by one, at a position you scroll to. Choosing another song while one plays takes over on the next bar. FORMANT, the new last phoneme, glides a keystroke to the sound the Formant pages make. SEL shows a title page about the Verbalizer.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### REC writes notes

- **REC opens the Parts page from any page**, with writing switched on and REC lit. On Parts, REC switches it off and on again. Leaving Parts switches it off.
- **KNOB 4 becomes POSITION** while REC is on: a place in the score, shown as phrase:beat.sixteenth, from 1:1.1 to 4:8.4.
- **The lanes become the score**, scrolling past a red line in the middle as POSITION turns. POSITION opens no popup, so the score stays in view. The part you are editing is red.
- **A key gives the part's note at POSITION the key's pitch,** keeps the note's length, and moves POSITION on to the part's next note, so you can re-pitch a line key by key. On a rest, a key starts a note up to a beat long.
- **Live recording still works:** press PLAY with REC on to record the part's first phrase, or turn REC on while an arrangement plays to record its next phrase, as REC did in 1.2 and 1.3.

### Song changes while playing

- **Turn SONG (PRESETS) while a song plays,** and the new one takes over without a stop: on the next bar over an arrangement, or 0.4 s later over HYMN or SEVEN.
- **The old song fades out** for about 21 ms, and the new one starts from its beginning.
- **Turning through several songs** lands on the last one you choose.

### FORMANT

- **FORMANT is the last choice on every PHONEME knob** (Trigger, Sustain, Release). It glides to the tract as the Formant 1–4 pages set it: the four formants, breath, nose and hiss.
- **Pitch, vibrato and volume** still come from that phase's own knobs.
- **It also works** in arrangement parts that sing T/S/R.

### The title page

- **SEL opens it,** over whatever is showing: the eye, three times its size, THE VERBALIZER in green, and a few paragraphs about the instrument.
- **KNOB 1 scrolls** the text.
- **SEL again goes back,** as does any page button, ARP or REC.

### Smaller changes

- **On the Parts page the keys sing the part shown,** in its SINGS voice. Elsewhere they play the mode.
- **ALGORITHM is SINGS on the Parts page,** the same control as KNOB 2.
- **WORD's list starts with T/S/R.** Choosing it opens the Trigger, Sustain and Release pages; choosing a word opens Words.
- **The HOME page shows SONG first, then WORD.**
- **The phoneme knobs are labelled PHONEME,** spelled out.
- **The playhead is in the middle of the Parts lanes,** red while REC is on.
- **PLAY lights for any song playing,** SEVEN included. REC lights while it records or writes notes.

### Changes you may notice

- **REC no longer sings Seven.** Choose SEVEN on SONG and press PLAY.
- **SEL no longer makes the keys sing a part.** The keys sing the part shown whenever the Parts page is open.

**The sound is otherwise unchanged:** the vocal tract and spatializer still match the Propeller sample for sample, and saved sounds and arrangements load as they were. FORMANT uses a knob position that was a second silence in the original, which nothing on the FM-1 has saved.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0 to 1.3 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **A part keeps one take.** Writing notes in another phrase moves the take there, starting from that phrase as it sings; the screen says so ("BASS TAKE NOW PHRASE 2").
- **A take covers the first eight beats of its phrase.** The part is silent for the rest of that phrase.
- **Keys write notes only while nothing plays.** While an arrangement plays, REC records live instead.
- **A song change has a short gap** at the bar, the old song's fade.
- **The popup covers the page while it is open,** so the lanes and chain are hidden for two seconds after a turn (except POSITION's). A button closes it.
- **With the stagger ORIG,** neither live recording nor the launch pads work: ORIG plays Seven's fixed score.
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

- **On a PC:** the engine's desktop tests, 4,640 checks, including the sample-for-sample comparison with the original Propeller code (unchanged in this release), and new tests of FORMANT, song changes (on the bar, after a fade, the last choice winning, cancelled by a stop) and writing notes into a take.
- **In the browser simulator:** the firmware's test covers:
  - SEL's title page, its text scrolling and SEL going back;
  - REC opening Parts from another page, switching on and off, and leaving Parts switching it off;
  - a key writing the note at POSITION and the take moving to phrase 2;
  - PLAY with REC on recording the first phrase, and REC while it plays arming the next;
  - the keys singing the part on Parts, and ALGORITHM turning SINGS there;
  - WORD from T/S/R to a word and back opening Words and Trigger;
  - SONG changing from the hymn to ARR 1 and to ARR 2 while playing;
  - FORMANT at the end of the phoneme list, sounding.
- **On one FM-1:** a development build. Three song changes while playing (hymn to an arrangement, one arrangement to another, back to a demo), with the audio counters logged every 3 seconds for 9½ minutes: no audio block dropped beyond the usual one at start-up, and no restart. A first version, which started the new song without the fade, dropped a block at each change.
- On a development build of the FM-1, KNOB 4 (POSITION) scrolls the score without the knob popup.
- **This release's features, on the FM-1:** SEL's title page and its scrolling; REC writing notes at POSITION, kept by SAVE through a power cycle; PLAY with REC on recording a phrase, and REC arming the next while an arrangement plays; the keys on Parts singing in the SINGS voice, and ALGORITHM changing it; WORD turning to T/S/R and back to a word; FORMANT gliding to the sound set on the Formant pages.
- **This release, on one FM-1:** installed from its own install page over 1.3.0 with a saved sound and takes, which came back; then *Restore original V15*, and 1.4.0 installed again.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.4.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and two singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
