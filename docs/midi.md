# MIDI

`vb_midi()` in [engine/verbalizer.h](../engine/verbalizer.h) takes one channel message at a time. The channel is ignored. This is the engine's side only: nothing yet reads a MIDI port or file, and the FM-1 firmware will be what calls it.

## Messages

| Message | Effect |
|---|---|
| Note on, notes 20–83 | Starts the note. Other notes are ignored. Velocity 0 is a note off. |
| Note off | Releases the note. |
| Pitch bend | ±2 semitones, in quarter-semitone steps. |
| CC 1, mod wheel | Vibrato: up to ±1 semitone at full. See below. |
| CC 64, sustain pedal | 64 and above is down. Notes released while it is down keep sounding until it comes up. |
| CC 102–117 | Set knobs 0–15. The value 0–127 is spread over the knob's 0–255. |
| CC 118 | Mode: 0–42 Words, 43–85 Trigger / Sustain / Release, 86–127 Formants. |
| CC 119 | Crackle: 64 and above brings back the original's overflow noise. |
| CC 120, all sound off | Drops every key and fades all voices at once. |
| CC 123, all notes off | Releases every key, pedal or not. |

| F8 clock | Moves the arranger on one tick (24 to the beat), and measures the tempo. |
| FA start | Plays the arrangement from the top, on the next clock. |
| FB continue | Goes on from where it stopped, on the next clock. |
| FC stop | Fades the arrangement out and keeps its place. |
| F2 song position | Moves the arrangement to that sixteenth; each part comes in with its next note. If nothing is playing, it is made ready, stopped. |

Anything else is ignored and `vb_midi()` returns `false`.

The five system messages drive the arranger ([arranger-plan.md](arranger-plan.md), `engine/arrange.h`), which plays the arrangement in the instrument (for now the hymn as written). With sync AUTO, the default, MIDI clock moves it while clock comes, and its own tempo takes over 500 ms after the clock stops; after start or continue with no clock at all it waits 500 ms, then plays at its own tempo. With sync INT (`vb_set_sync`) all five are ignored; with EXT it moves only on clock. Each clock is a tick, so the notes stay on the master's beat; the time between clocks, smoothed over about a beat, sets how long the glides last. A key still stops the arrangement.

In the FM-1 firmware each mode keeps its own set of the sixteen knobs. CC 118 swaps in the new mode's set, and CC 102–117 change the current mode's. The engine on its own has one set, shared by all modes.

What each knob does in each mode is in [controls.md](controls.md). In Formants mode the knobs are the tract's parameters, so CC 102–117 reach all thirteen of them. Three of those (`ga`, `vp`, `vr`) are divided by 3 on the way, as they were on the original, so they stop at a third of the tract's full range, and pitch moves in whole keys.

## Velocity

Velocity scales the loudness of everything the note queues: the glottal, aspiration and frication amplitudes are multiplied by velocity / 127. At 127 the note plays exactly what the volume knobs say. The original had no velocity, so 127 is also what the plain `vb_key_down()` and `vb_note_on()` calls use.

## Pitch bend

The tract's pitch unit is 1/48 octave, a quarter of a semitone, and bend moves in those steps: eight down, seven up.

Bend is applied when frames are queued, not continuously. A held note in Trigger / Sustain / Release mode picks it up each time its sustain phase repeats, so how quickly it follows the wheel depends on the sustain time knob. With a short sustain time it tracks closely; with a long one it lags and glides.

## Mod wheel

The wheel sets a least vibrato depth for every note, from none at 0 to ±1 semitone at 127 (`VB_MOD_DEPTH`, 8 in the tract's vibrato units, where 48 is ±½ octave). Where the patch's own vibrato is deeper, the patch wins; the wheel never takes vibrato away. If the patch sets no vibrato rate, the wheel's vibrato runs at about 5.5 Hz (`VB_MOD_VIBRATO_RATE`); otherwise at the patch's rate.

Like bend, it is applied when frames are queued, so a held note picks it up each time its sustain phase repeats. With the wheel at 0, every frame is exactly what the knobs set. The singing demos do not follow it.

## Very short notes

Keys are looked at every 2 ms. A note that starts and ends inside one of those windows still plays, at the shortest length the patch allows: its trigger phase followed at once by its release. If all four voices are busy it waits up to 100 ms for one, then is dropped. A held key waits for as long as it is held.
