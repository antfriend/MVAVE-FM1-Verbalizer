# Verbalizer 1.7.0 for the M-VAVE FM-1

<!-- DRAFT: the TODO under "How it was tested" waits for Dan's checks. Publish as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.7.0 -->

**The FM-1 can say anything.** A computer sends it a sentence over MIDI, and the Verbalizer speaks it.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### It says any text

Until now the Verbalizer could speak its 24 built-in words. Now a computer can send it any sentence, turned into sounds, and it speaks it with one of its four voices.

**To hear it:**

1. Connect the FM-1 by USB, and close the install page: it holds the MIDI port.
2. In Chrome or Edge, open the [personal grimoire's FM-1 store](https://antfriend.github.io/personal_grimoire/index.html?store=examples/fm1_ttdb.md), follow the link to *the scene that reads its answers*, and press play.
3. Say yes when the page asks, and allow MIDI when the browser asks.

The grimoire answers questions from what it has been told, and the FM-1 reads each answer aloud. The grimoire turns English spelling into sounds itself; nothing is sent anywhere but to your FM-1.

- **You can play while it talks.** Speech takes one voice and leaves three for the keys. Your page and knobs stay as they are.
- **It works in any mode,** and over a song, which lends it a voice.
- **A song starting or a mode change stops it.**

**For makers:** speech is one SysEx message of sounds, times and pitches, described in [docs/midi.md](https://github.com/antfriend/MVAVE-FM1-Verbalizer/blob/main/docs/midi.md#speech). The FM-1 answers it, so a program can tell whether the firmware understands it.

**What you already have sounds the same:** the sounds, words and songs are unchanged from 1.6.0. Sounds, sequences and arrangements saved by any earlier release load as they were.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0 to 1.6 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **Some keyboards change their Bluetooth address.** The FM-1 cannot recognise those, so choose them from the list each time.
- **Speech has a strong robot accent.** Common words are usually pronounced right; rarer ones and names often are not. It reads every language as if it were English, and numbers digit by digit.
- **The added words and consonants are rough.** Most have not been tuned by ear.
- **A sequence's track sings one note at a time.**
- **An arrangement's part keeps one take,** which covers the first eight beats of its phrase.
- **A song change has a short gap** at the bar, the old song's fade.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs. It comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's middle steps are estimates**, and battery life has not been measured.
- **Not tested yet:**
  - MIDI clock over DIN and Bluetooth (USB clock is tested);
  - a newer FM-1 unit with the different flash chip;
  - the Firmware Hub's own Install button.

## How it was tested

- **On a PC:** the engine's desktop tests, 5,249 checks, including the sample-for-sample comparison with the original Propeller code.
- **In the browser simulator:** 223 checks of the firmware, including a sentence from the grimoire, damaged and overlong messages, and saves from earlier versions loading.
- **Speech, on one FM-1:** the grimoire's scene played over USB with the build before this one.
- **This release, on one FM-1:** TODO: installed from its own install page over 1.6.0 with a saved sound, which came back; then *Restore original V15*, and 1.7.0 installed again.

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.7.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and two singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
