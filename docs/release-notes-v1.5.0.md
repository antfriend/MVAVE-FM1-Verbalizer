# Verbalizer 1.5.0 for the M-VAVE FM-1

<!-- DRAFT, 2026-12-20. Before publishing, do the checks marked TODO under "How it was tested" on this exact build, and remove this line.
     Publish as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.5.0 -->

**Five songs to bend, and four loops with a voice left for you.** SHANTY, LOUNGE, CHIP, FOLK and WEAVE are new songs whose key, chords, groove, words and echo you turn while they play. SEQ 1 to 4 are loops with three voices written and the fourth empty: sing it on the keys, or record it. The Bluetooth page can now balance Bluetooth audio against the Verbalizer.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### Five songs

Choose one with SONG (PRESETS) and press PLAY. An FM-1 with nothing saved starts on SHANTY.

- **SHANTY:** a sea shanty, with an oom-pah bass and a crew chanting HO.
- **LOUNGE:** a swung tune with a walking bass, a soft choir and a crooning lead.
- **CHIP:** chiptune, quick, with arpeggios and a bouncing bass.
- **FOLK:** American folk as early radio played it, in close harmony.
- **WEAVE:** slow threads from the other four, in a deep echo.

Each has two pages, which SEQ opens:

- **Template:** key, chords (six progressions, each with its own tune), groove (five, sparse to busy) and tempo.
- **Voices:** what the lead sings, what the backing voices sing, the balance between them, and echo.

On these pages the keys sing the lead over the song. **REC records a lead of your own.** SEQ held with REC brings the written lead back, and again within three seconds the whole song as written.

### SEQ 1 to 4: a voice left for you

- **They start as backings:** the first four bars of SHANTY, LOUNGE, CHIP and FOLK. Tracks 1 to 3 are written; track 4 is empty and selected.
- **To sing along,** press PLAY, then SEQ to open the Sequence page, and play the keys.
- **To record it,** press REC while it plays. Press REC again to stop recording.
- **To write it note by note,** press REC with nothing playing. Each key writes a note and moves on, and a tap on SEQ writes a rest.
- **To start from nothing,** SEQ held with REC clears the track shown. With all four cleared the loop is blank; once more brings the backing back.

### Smaller changes

- **BALANCE on the Bluetooth page** (ARP, KNOB 4) sets Bluetooth audio against the Verbalizer.
- **Six new words:** DOO, SOUND-SYSTEM, CHANT, HEAVE, HO and AWAY, for 24 in all.
- **MASTER no longer opens the knob popup.** Its level shows on the bottom line.
- **The battery icon's empty level is now measured.**

### Changes you may notice

- **SONG's order is new:** SEQ 1 to 4, SHANTY, LOUNGE, CHIP, FOLK, WEAVE, ARR 1 to 6, SEVEN, HYMN.
- **MIDI controller 102 picks different words than before,** because each word now takes 10 steps of it, not 15. A saved sound keeps its word.

**The voice itself is unchanged:** the vocal tract and spatializer still match the Propeller sample for sample. Sounds and arrangements saved by any earlier release load as they were.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0 to 1.4 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **The added words and consonants are rough.** Most have not been tuned by ear, HEAVE, HO and AWAY among them.
- **A sequence's track sings one note at a time.**
- **An arrangement's part keeps one take,** which covers the first eight beats of its phrase.
- **A song change has a short gap** at the bar, the old song's fade.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs. It comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's middle steps are estimates**, and battery life has not been measured.
- **Not tested yet:**
  - MIDI clock over DIN and Bluetooth (USB clock is tested);
  - the FM-1 as a Bluetooth MIDI host;
  - a newer FM-1 unit with the different flash chip;
  - the Firmware Hub's own Install button.

## How it was tested

- **On a PC:** the engine's desktop tests, 4,954 checks, including the sample-for-sample comparison with the original Propeller code, and every key, progression and groove of the five songs.
- **In the browser simulator:** 208 checks of the firmware, including the songs' pages, recording a lead and a sequence's last track, and saves from earlier versions loading.
- **On one FM-1, with development builds:** SHANTY and LOUNGE, LOUNGE's two pages, sequences, DOO, SOUND-SYSTEM and CHANT, BALANCE, and MASTER without the popup.
- **TODO, on one FM-1:** CHIP, FOLK and WEAVE play; a SEQ backing plays, and track 4 is sung and recorded over it; no audio blocks dropped.
- **TODO, this release, on one FM-1:** installed from its own install page over 1.4.0 or a development build with a saved sound, which came back; then *Restore original V15*, and 1.5.0 installed again.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.5.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and two singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
