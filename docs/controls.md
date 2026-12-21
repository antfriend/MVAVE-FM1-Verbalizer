# Controls of the original, as the engine sees them

The engine keeps the original Verbalizer's control model: sixteen knobs with values 0–255 (`verbalizer.pot[]`), a three-way mode switch and a keyboard. The FM-1 firmware will page its seven encoders onto these sixteen. The names in the tables are the `VB_POT_*` constants in [engine/voice.h](../engine/voice.h).

## Keys and pitch

Keys use the original's numbering. Key 1 is A1 (55 Hz) and each key is one semitone, so `key = MIDI note − 32`. The original keyboard had keys 1–37 (A1 to A4). The engine accepts keys −12 to 51 (MIDI 20 to 83), which is the range the tract's pitch byte can hold.

Notes can also carry a velocity, bend in pitch and be held by a sustain pedal. Those arrive over MIDI and are described in [midi.md](midi.md).

Glottal volume is backed off as keys go up: `key / 2` is subtracted from the requested amplitude, stopping at silence. On the top key of the original keyboard (37) that is 18, so a volume knob below about 57 is silent there, and below about 21 at key 13.

## Trigger / Sustain / Release mode

Each phase of a keystroke has five knobs.

| Knob | Trigger | Sustain | Release | Scaling |
|---|---|---|---|---|
| Phoneme | 0 | 5 | 10 | value / 7 picks a phoneme, see [phonemes.md](phonemes.md); 1 (7–13) is FORMANT, the Formants mode's knobs |
| Time | 1 | 6 | 11 | value × 2 glide steps of 700 µs (0 to 357 ms) |
| Volume | 2 | 7 | 13 | value / 3 becomes the glottal amplitude |
| Vibrato depth | 3 | 8 | 14 | value / 3, in 1/48 octave |
| Vibrato rate | 4 | 9 | 15 | value / 3, in 0.0763 Hz steps |

Knob 12 is the echo, as on the original: it picks one of the spatializer's eight settings. It works in every mode.

| Knob 12 | Setting | Echo (parallel, cross) | Depth decay |
|---|---|---|---|
| 0–4 | 0 | −48 dB, −48 dB | slowest |
| 5–9 | 1 | −42 dB, −30 dB | |
| 10–29 | 2 | −36 dB, −30 dB | |
| 30–59 | 3 | −36 dB, −30 dB | |
| 60–99 | 4 | −24 dB, −30 dB | |
| 100–160 | 5 | −18 dB, −36 dB | |
| 161–249 | 6 | −12 dB, −30 dB | |
| 250–255 | 7 | −6 dB, −24 dB | fastest |

Each repeat comes 204 ms after the last. Parallel echo returns each side to itself, cross echo to the other side. The levels are per repeat; the depth decay hardly matters here, because every voice sits at the nearest depth.

Voices are placed in the stereo field by their key: F#4, the middle of the FM-1's keyboard, is in the centre, and each key moves 1771 / 65536 of the way across, so F3 is well to the left and G5 well to the right.

What a keystroke does:

1. **Key down.** A free voice glides to the trigger phoneme over the trigger time.
2. **Key held.** Whenever the voice runs out of queued frames it glides to the sustain phoneme over the sustain time, again and again, so sustain knob changes are heard while a key is down.
3. **Key up.** The voice glides to the release phoneme over the release time, then fades to silence in 7 ms.

There are four voices. A fifth key waits until a voice has finished. A key that is struck again while its own release is still sounding also waits for that release to end.

## Words mode

| Knob | Use |
|---|---|
| 0 | Which word (value / 10) |
| 1 | Word duration |

Each key says the chosen word at its pitch. The word ends on its own; holding the key does nothing more. The falling tail comes from the closing fade gliding to key 1's pitch.

| Knob 0 | Word | | Knob 0 | Word |
|---|---|---|---|---|
| 0–9 | blah | | 120–129 | one |
| 10–19 | yeah | | 130–139 | amen |
| 20–29 | wow | | 140–149 | yes |
| 30–39 | why | | 150–159 | hello |
| 40–49 | you | | 160–169 | robot |
| 50–59 | oh | | 170–179 | seven |
| 60–69 | la | | 180–189 | doo |
| 70–79 | ah-oo | | 190–199 | sound-system (SND-SYS on the screen) |
| 80–89 | really | | 200–209 | chant |
| 90–99 | mama | | 210–219 | heave |
| 100–109 | no | | 220–229 | ho |
| 110–119 | now | | 230–255 | away |

Up to 1.4.0 there were eighteen words, each 15 of the knob wide. A sound saved by those versions keeps its word, but a score's `pot 0` or a MIDI controller 102 set for them now picks another one.

"blah" is the original's one word, and knob 0 did nothing in the original. The other twenty-three are additions; "seven" is the word Chip Gracey tuned the vocal tract on. In them the duration knob stretches the vowels and glides and leaves the consonants as they are, and each has a small rise or fall of pitch built in. They have been balanced for loudness and checked on spectrograms, but most are **not yet tuned by ear**: expect some to need work. Doo, sound-system and chant have been heard on the FM-1 and sound right; heave, ho and away (2026-12-20, for SHANTY; they replaced jah, rasta and babylon) have not been heard on the FM-1 yet.

A build can leave the additions out (`VB_NO_EXTRAS`, see `engine/vb_platform.h`); then "blah" is the only word. The FM-1 firmware keeps them.

## Formants mode

The knobs set the tract's parameters directly. Only voice 0 plays. While keys are held the knobs are read again every time the voice's queue empties; several held keys take turns.

| Knob | Parameter | Scaling |
|---|---|---|
| 0 | `aa` aspiration amplitude | direct |
| 1 | `f4` | direct, 19.53 Hz units |
| 2 | `f3` | direct |
| 3 | `f1` | direct |
| 4 | `f2` | direct |
| 5 | pitch offset | value / 21 − 6 keys (128 is no offset) |
| 6 | glide time | value × 2 steps of 700 µs |
| 7 | `ga` glottal amplitude | value / 3 |
| 8 | `vp` vibrato depth | value / 3 |
| 9 | `vr` vibrato rate | value / 3 |
| 10 | `fa` frication amplitude | direct |
| 13 | `ff` frication frequency | direct, 39.06 Hz units |
| 14 | `na` nasal amplitude | direct |
| 15 | `nf` nasal frequency | direct, 19.53 Hz units |

Knobs 11 and 12 do nothing in this mode.
