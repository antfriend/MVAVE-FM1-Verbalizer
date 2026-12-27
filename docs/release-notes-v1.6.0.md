# Verbalizer 1.6.0 for the M-VAVE FM-1

<!-- DRAFT 2026-12-26: finish the TODOs before publishing.
     Publish as https://github.com/antfriend/fm1-verbalizer/releases/tag/v1.6.0 -->

**Your Bluetooth MIDI keyboard comes back by itself.** Connect it to the FM-1 once, and from then on the FM-1 looks for it when you switch on.

**Unofficial firmware.** It is not made, supported or endorsed by M-VAVE, and you install it at your own risk. While it is installed the FM-1 is the Verbalizer and nothing else: the stock sounds, sequencer and samples are gone until you go back to M-VAVE's firmware.

## What's new

### It remembers your Bluetooth MIDI keyboard

This is for the FM-1 as the *host*, with a Bluetooth MIDI keyboard connecting to it.

**To set it up:**

1. Press ARP to open the Bluetooth page, and turn KNOB 3 to HOST.
2. Press SAVE to open the MIDI device list, choose your keyboard and connect.

The FM-1 remembers the last keyboard you connected. There is nothing to save.

**It looks for that keyboard** when you switch the FM-1 on, when you turn on Bluetooth or the HOST role, and when the connection is lost. The Bluetooth page shows LOOKING FOR and the keyboard's name.

- **It stops after six tries,** about three minutes. Open the device list and leave it to start again.
- **DISCONNECT keeps it disconnected** until you connect again, turn the role or Bluetooth off and on, or restart the FM-1.
- **FORGET MIDI PAIRS** forgets the keyboard as well.

When the FM-1 is the *device*, connected to a computer or phone, nothing has changed: the computer or phone makes the connection.

**The voice itself is unchanged:** nothing about the sound differs from 1.5.0. Sounds, sequences and arrangements saved by any earlier release load as they were.

## Install

As before: open **[antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/)** in Chrome or Edge and follow the [README's Install section](https://github.com/antfriend/MVAVE-FM1-Verbalizer#install). It installs over 1.0 to 1.5 directly and keeps your saved sound and arrangements.

Attached to this release:

| File | What it is |
|---|---|
| `FM1-Verbalizer-Install.html` | The install page, to save and open locally in Chrome or Edge |
| `FM1_OFFICIAL_OPEN.fwsc` | The firmware package, with M-VAVE's update loader. Update identity `FM-1_8410001`, as 1.0 |
| `SHA256SUMS.txt` | Checksums of the two files |

**Going back:** the install page's *Recovery & force update → Restore original V15* puts back M-VAVE's V15 and its 128 factory voices.

## Known issues

- **Some keyboards change their Bluetooth address.** The FM-1 cannot recognise those, so choose them from the list each time.
- **The added words and consonants are rough.** Most have not been tuned by ear.
- **A sequence's track sings one note at a time.**
- **An arrangement's part keeps one take,** which covers the first eight beats of its phrase.
- **A song change has a short gap** at the bar, the old song's fade.
- **Very dense USB MIDI can restart the FM-1.** Several hundred note messages a second, far beyond playing by hand, restarted it in about a third of test runs. It comes back by itself.
- **SAVE makes a tiny dropout** in the sound as it writes.
- **The battery icon's middle steps are estimates**, and battery life has not been measured.
- **Not tested yet:**
  - Bluetooth audio while the FM-1 is looking for a keyboard; <!-- TODO: Dan's check -->
  - MIDI clock over DIN and Bluetooth (USB clock is tested);
  - a newer FM-1 unit with the different flash chip;
  - the Firmware Hub's own Install button.

## How it was tested

- **On a PC:** the engine's desktop tests, 4,954 checks, including the sample-for-sample comparison with the original Propeller code; and 32 checks of the reconnecting against a simulated radio.
- **In the browser simulator:** 210 checks of the firmware, including saves from earlier versions loading.
- **On one FM-1, with a development build:** the FM-1 connected to a Bluetooth MIDI device from the list and reconnected to it by itself.
- <!-- TODO: Dan's checks: stopping after six tries, DISCONNECT holding, FORGET MIDI PAIRS -->
- <!-- TODO: this release installed from its own page over 1.5.0 with a saved sound, then V15 and back -->

## Source and licences

As for 1.0: the complete firmware source is [antfriend/fm1-verbalizer](https://github.com/antfriend/fm1-verbalizer) at the tag `v1.6.0`. It is M-VAVE's [fm1_open](https://github.com/m-vave/fm1_open) V14 with the Verbalizer added, under GPL-3.0 with M-VAVE's SDK linking exception. The install page is M-VAVE's, finished by `tools/finish_install_page.py` in that repository. Engine development and tests are in [antfriend/MVAVE-FM1-Verbalizer](https://github.com/antfriend/MVAVE-FM1-Verbalizer) (MIT).

## Credits

- **Dan Ray**: The Verbalizer and this firmware.
- **Chip Gracey / Parallax, Inc.**: `VocalTract`, `StereoSpatializer` and two singing demos the arranger is built from (MIT).
- **M-VAVE**: the FM-1 and fm1_open.
