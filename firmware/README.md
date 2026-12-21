# FM-1 firmware

This folder holds what turns M-VAVE's open FM-1 firmware into the Verbalizer firmware. In it the Verbalizer is the whole instrument: the stock sound, sequencer and screens are gone, and it plays all four voices cleanly.

**It has run on one FM-1.** "What has been checked" at the end says how far.

An earlier combined build, with the Verbalizer playing beside the stock instrument, had processor time for only three voices and almost no flash to spare. It has been removed; it is in this repository's history up to commit `3d49915`.

## What it does

- **It starts on the Verbalizer's page.** PRESETS is SONG and ALGORITHM is WORD on every page (on Parts and Sequence, ALGORITHM is SINGS, and on a template's pages LEAD). The SELECT encoder turns through the banks of KNOB 1–4, and the buttons open them: HOME opens Words; **ENV** steps through Trigger, Sustain and Release; LFO opens Vibrato; **EDIT** steps through Formant 1–4; FX opens Space (echo, stereo, crackle); GLO opens Clock (the arranger's tempo, MIDI sync and stagger); **SEQ** steps through Parts, Mix and Song (the arranger, [docs/arranger-plan.md](../docs/arranger-plan.md)), or Sequence and Mix when the song is a sequence, or Template and Voices when it is a template. A button with several pages goes back to the one last used there, and steps on when pressed again. On Parts and Sequence the keys sing the part or track shown, in its SINGS voice, and on Template and Voices the song's lead; elsewhere they sing the mode, except while REC is armed or recording, when they sing the part recorded. **SEL** (SCL in the code) opens a title page over whatever shows: the eye, three times its size, THE VERBALIZER in green, and a few paragraphs from the start of the README that KNOB 1 scrolls; SEL lights while it shows, and SEL again (or a page button, ARP or REC) closes it. A button lights up while one of its pages shows. Turning any encoder opens the knob popup (below). See "The Verbalizer page" below.
- **The keys play the Verbalizer**, from F below middle C as on the stock firmware. OCT − and OCT + shift them by up to two octaves.
- **MIDI start and clock play the arrangement in time** with a DAW or drum machine, on any input: start plays the arrangement chosen on the Song page (the hymn as written unless one has been chosen) from the top, each clock moves it on, stop fades it out, continue goes on from there and song position moves it. Without clock it plays at the Clock page's tempo. The Clock page shows the tempo of the clock coming in.
- **MIDI from DIN, USB and Bluetooth plays it, on every channel**, with velocity, pitch bend, the mod wheel (vibrato) and the sustain pedal. MIDI controllers 102–119 work too (see [docs/midi.md](../docs/midi.md)), and the page shows what they set.
- **SAVE keeps the knobs** so that the next start-up comes back with them. Until the first save it starts in Trigger / Sustain / Release mode with trigger "boot", sustain "a", release "oh". See "Where the knobs are kept" below.
- **MASTER is the volume.** USB audio and Bluetooth audio from a computer or phone are still mixed into the output.
- **PLAY is the transport:** it plays the song PRESETS has chosen, and stops it. At first that is SHANTY, a song template (below). The last on the list is HYMN, Chip Gracey's 2006 singing monks demo as he wrote it: a hymn in four parts on the four voices, bass on the left to soprano on the right, with its own echo. The page shows each part's note and loudness, and PLAY lights up. PLAY again or any key (or MIDI note) stops the hymn; it ends by itself after about 30 seconds. PRESETS turns through, in this order, four sequences, SEQ 1–4, backings to sing over and record on the Sequence page, or loops of your own; SHANTY, LOUNGE, CHIP, FOLK and WEAVE, songs already written; six arrangements, ARR 1–6, built from the hymn on the Parts, Mix and Song pages; SEVEN; and HYMN, the last. Choosing another song while one plays changes over without stopping: over an arrangement on its next bar (four beats), over a demo after 0.4 s, so that turning through several songs lands on the last; the voices glide from one into the other.
- **An arrangement plays under the keys.** While one plays, PLAY stays lit, the page stays where it is, and a key takes a tract from it: a muted part's first, otherwise the part nearest the key's pitch, which falls silent until the key is let go and then rejoins on its next note. Four keys can take all four. A mode change does not stop it.
- **Hold SEQ for launch pads.** While SEQ is held, the four lowest keys (F3 to G♯3) mute and unmute the bass, tenor, alto and soprano, and the next four (A3 to C4) choose phrase 1 to 4: each part starts it at its next bar (four beats), then carries on through the song from where it was. The screen says what changed ("TENOR MUTED", "PHRASE 2 NEXT"). Releasing SEQ gives the keys back; a tap on SEQ that played no pad turns the page. Phrase launching needs the stagger OFF or CANON: the original's stagger plays a fixed score.
- **SEVEN, the second song,** is the same hymn with every note sung as the word "seven", the phrase Chip Gracey tuned the vocal tract on. Each sung word is longer than a voice's queue, so the parts drift apart as they did on the Propeller, and it runs about 75 seconds. The page title says SEVEN. PLAY stops it, as does any key. (Before 1.4 REC sang it.)
- **REC opens the Parts page and writes notes** (see below); it lights while it does.
- **The battery** shows as four bars beside the eye, on every page: green, amber at one bar, a red outline when nearly empty. Full and empty are measured; the steps between are an estimate (see "Not checked yet").
- **ARP opens the Bluetooth page** (ARP again goes back, and HOME or a page button opens that page). KNOB 1 turns Bluetooth on and off, KNOB 2 Bluetooth audio, KNOB 3 chooses whether the FM-1 is a Bluetooth MIDI device or host. KNOB 4 is BALANCE, Bluetooth audio against the Verbalizer: in the middle (EVEN) both are at full level; right (BT +1 to +9, then BT ONLY) turns the Verbalizer down, left (VB +1 to +9, then VB ONLY) turns Bluetooth down. MASTER still sets both, and USB audio is not affected. PRESETS picks an action and SAVE confirms it, as on the stock page. These settings are stored a moment after they change.
- **The screen is in green CRT colours.**
- **The Toot Toot Engineering eye watches from the header.** A white eyeball with a red iris, the symbol of antfriend.github.io, sits right of the page title on every page. Its iris and pupil glance to a new spot every 1.5 to 3 seconds, and the screen repaints only that small square each time.
- **Turning a knob opens the knob popup.** Any encoder covers the page for two seconds after its last turn (a button closes it at once). POSITION is the exception: it only scrolls the lanes, and closes a popup that is open. MASTER opens none: its level shows on the bottom line for a moment ("MASTER 50 / 100"). The eye, three times the header's size, looks where the knob would point on a dial of 28 ticks drawn round it (lowest at the lower left, highest at the lower right; the ticks up to the value are lit and a red pointer marks it). Right of it, a rounded window set into the panel with an inner shadow lists the value before, the value and the value after, blank past either end; a new value rolls in from below as the knob rises and from above as it falls. Below, the encoder and page, the knob's full name and a few lines on what it does. SELECT's popup lists the banks and the four knobs of the one chosen.
- **It has twenty-four words and fourteen more phonemes** than the original instrument. ALGORITHM picks the word, on every page, and the PHONEME controls of the Trigger, Sustain and Release pages go on past NOISE through M, N, NG, W, Y, H, F, S, SH, V, Z, B, D and G, and end with FORMANT: the tract as the Formant 1–4 pages set it, at the phase's pitch and volume. [docs/controls.md](../docs/controls.md) and [docs/phonemes.md](../docs/phonemes.md) list them.

What is gone:

- Every stock sound, the sequencer and arpeggiator, the effects, projects, samples and the DX7 library, and all their screens.
- **MIDI out.** The keys are not sent to DIN, USB or Bluetooth, and there is no thru or clock. The stock router did that for its tracks.
- **The web tool's transfers.** Requests for projects, samples and DX7 banks are ignored, so after an update the workbench reports that sample initialization is incomplete; nothing has been written. The one request answered is the audio statistics (see "Measuring on a device"). Firmware updates do not go through the application, and M-VAVE's updater still reaches the device: the install page connects to this build and offers the update.

What to know:

- **The stock sound code is still in the image, but never runs.** It is inside M-VAVE's closed library, and the SDK's build refuses an image without it. The audio interrupt no longer calls it, so its processor time goes to the Verbalizer. On the device the library runs without complaint.
- **The image is 450 KB of the 454 KB allowed, so 3.6 KB are free** (450,336 bytes, 2026-12-17; the knob popup's descriptions take about 7 KB of it).
- **It plays in stereo, through a port of the original's spatializer.** Each voice is placed by its key, low keys to the left, and the ECHO control picks one of the original's eight echo settings.

## The Verbalizer page

On every page **PRESETS is SONG**: what PLAY plays (SEQ 1–4, SHANTY, LOUNGE, CHIP, FOLK, WEAVE, ARR 1–6, SEVEN, HYMN), and the sequence, template or arrangement the Sequence, Template, Voices, Parts, Mix, Song and Clock pages edit; and **ALGORITHM is WORD**: T/S/R, then the twenty-four words of Words mode. T/S/R opens the Trigger, Sustain and Release pages (the one last used), so the keys play the keystroke; a word opens the Words page, so the keys say it. On Parts, ALGORITHM is SINGS, the same control as KNOB 2, and on Sequence too; on Template and Voices it is LEAD. SELECT turns through the banks of KNOB 1–4: fourteen, or thirteen when the song is a sequence, which has the Sequence page in place of Parts and Song, or a template, which has Template and Voices in place of Parts, Mix and Song. Only the Words page shows SONG and WORD, as two panels, SONG first, with its one knob in the strip at the foot; every other page gives the screen to its four knobs, a panel each, and Clock, Sequence, Parts, Mix and Song name the song they edit in the header ("ARR 2", the tempo small beside it). SONG and WORD still turn on every page, and show in the knob popup.

| Page | Button | Mode | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|---|---|
| 1 Words | HOME | Words | length | | | |
| 2 Trigger | ENV | Trigger / Sustain / Release | phoneme | time | volume | vibrato depth |
| 3 Sustain | ENV | Trigger / Sustain / Release | phoneme | time | volume | vibrato depth |
| 4 Release | ENV | Trigger / Sustain / Release | phoneme | time | volume | vibrato depth |
| 5 Vibrato | LFO | Trigger / Sustain / Release | trigger rate | sustain rate | release rate | |
| 6 Formant 1 | EDIT | Formants | `f1` | `f2` | `f3` | `f4` |
| 7 Formant 2 | EDIT | Formants | voice (`ga`) | breath (`aa`) | pitch offset | glide time |
| 8 Formant 3 | EDIT | Formants | nasal (`na`) | nasal frequency (`nf`) | frication (`fa`) | frication frequency (`ff`) |
| 9 Formant 4 | EDIT | Formants | vibrato depth (`vp`) | vibrato rate (`vr`) | | |
| 10 Space | FX | unchanged | echo | stereo | crackle | |
| 11 Clock | GLO | unchanged | tempo | sync | MIDI clock's tempo (shown only) | stagger (OFF, ORIG, CANON 1–8) |
| 12 Sequence (SEQ 1–4) | SEQ, REC | unchanged | track, and what it sings | bars in the loop (1–4) | note length (1/16, 1/8, 1/4, 1/2, BAR) | tempo (position with REC on) |
| 12 Parts (other songs) | SEQ, REC | unchanged | part (bass, tenor, alto, soprano) | sings (VOWEL, SEVEN, a word, T/S/R) | transpose (semitones) | position (with REC on) |
| 13 Mix | SEQ | unchanged | part | level (%) | pan (−50 left to +50 right) | plays (ON, MUTE, SOLO) |
| 12 Template (SHANTY, LOUNGE, CHIP, FOLK, WEAVE) | SEQ | unchanged | key | chords, and the tune on them | groove, sparse to busy | tempo |
| 13 Voices (SHANTY, LOUNGE, CHIP, FOLK, WEAVE) | SEQ, REC | unchanged | what the lead sings | what the backing voices sing | lead against backing (−10 to +10; note length with REC on) | echo (0–7; position with REC on) |
| 14 Song (not SEQ 1–4) | SEQ | unchanged | chain slot | phrase in that slot (1–4, END, LOOP) | fermata hold (beats) | fermata rest (beats) |

The page you are on sets the engine's mode, except Space, Clock, Sequence, Template, Voices, Parts, Mix and Song.

The Clock page belongs to the arranger. TEMPO (20–300 BPM) is the arrangement's own, used when no MIDI clock comes in. SYNC is AUTO (follow MIDI clock while it comes, the arranger's own clock 500 ms after it stops), INT (ignore MIDI clock and transport) or EXT (MIDI clock only: without it the arrangement waits). MIDI shows the tempo measured from the clock coming in, or NONE. Both are kept by SAVE; the FM-1 starts at 86 BPM, AUTO. The tempo belongs to the arrangement chosen. Each mode has its own set of the sixteen knobs, so visiting the Formants pages does not disturb the Trigger / Sustain / Release sounds; Formants starts as the vowel "a". The vibrato depths are on the Trigger, Sustain and Release pages, and their three rates side by side on the Vibrato page. The stagger, which was on the Song page, is on Clock, beside the tempo: both belong to the arrangement chosen.

**Sequence** is the quickest way to a song of your own: a loop of one to four bars for four tracks. SEQ 1–4 start as backings to sing over: the first four bars of SHANTY, LOUNGE, CHIP and FOLK as written (`tpl_sequence`), the bass and the two backing voices on tracks 1 to 3, and track 4 empty and selected. Press PLAY, and on this page the keys sing track 4; REC records it, and REC again is off. Choosing a sequence, or starting on one, selects its first empty track, or track 4 if none is. Choose SEQ 1–4 with PRESETS and press REC, which opens the page. Each key then writes a note of NOTE's length in the track shown and moves on; a tap on SEQ writes a rest. A red box in the lanes shows where the next key writes, and KNOB 4, POSITION (`bar:beat.sixteenth`), moves it. A track that is full says so and starts again from its beginning. REC goes on to the next track, and after the fourth it is off; leaving the page turns it off too. SEQ held + REC clears the track; with all four cleared the loop is blank (two bars at 100 BPM, no swing), and once more brings the backing back. A save from an earlier build keeps the sequences that have notes, and its empty ones become backings. PLAY loops all four tracks, and with REC on while it plays the keys (and MIDI notes) are recorded in time instead: each note lands on the nearest sixteenth, lasts as long as it was held, and stays for the next time round, over whatever was there. ALGORITHM is what the track sings, as on Parts; a blank loop's tracks are DOO, the hymn's VOWEL, LA and YEAH, spread from left to right. The lanes show the whole loop, track 1 at the top. Mix sets each track's level, place, mute and solo; with SEQ held, F3 to G♯3 mute the tracks (a sequence has no phrases to cue). Shortening the loop keeps the notes past its end. Each track sings one note at a time.

**SHANTY** is a song template (`engine/song_template.c`): a sea shanty already written, an eight-bar loop with eight settings. The bass is a low voice on DOO, going oom-pah; two voices, the crew, sing HO on the chord's off-beats, left and right; the lead calls for three bars (the first lyric is HEAVE, HO, AWAY and a few others), and in bars 4 and 8 it sings one note and the crew answers with a long chord. The lanes show the whole loop, the lead (L) at the top, the bass (B) at the bottom. On Template, KEY moves everything; CHORDS picks one of six progressions, each with its own tune: BOSUN (in A: Am Am G G, Am Am Em Am), TIDE (Am C G Am), ANCHOR (Am D Am G, Am D Em Am), HARBOR (A D A E, A D E A), GALE (Am F G Am, Am F G E) and LANTERN (A F♯m D E); GROOVE goes from sparse to busy, DRIFT, CAPSTAN, JIG (swung), HAUL, STORM, changing the bass line and the crew's chops; and TEMPO starts at 100 BPM. On Voices, LEAD is OFF, LYRIC 1–3 (written words, a word a note) or one sound on every note (VOWEL, SEVEN, a word, T/S/R), and ALGORITHM turns it too; BACKING is what the chops and answers sing; BALANCE turns the backing down to the right and the lead down to the left; ECHO is the song's own. All of it can be turned while the song plays. The keys sing the lead on these two pages, taking its voice while one is held.

**LOUNGE** is the second template, with the same pages and controls: 88 BPM, in F. The bass walks through seventh chords; the two backing voices are a soft choir (the hymn's VOWEL) on each chord's third and seventh; and the lead croons: each note slides in, from the note before if that was near and ran into it, else from a little below, then holds its pitch with a wide vibrato. GROOVE is first of all the swing: STRAIGHT (none), EASY (light, the bass in two), SWING (a triplet feel, the bass in four), SHUFFLE (the same, busier) and HARD. CHORDS, in F: MOON (FM7 Dm7 Gm7 C7), VELVET (Gm7 C7 FM7 FM7, then C7 at the end), SMOKE (minor: Fm7 B♭m7 E♭7 A♭M7, D♭M7 B♭m7 C7 Fm7), NEON (FM7 E♭7 FM7 D7, Gm7 C7 FM7 C7), MARTINI (FM7 B♭M7 twice, Am7 D7 Gm7 C7) and RAIN (FM7 Am7 B♭M7 B♭m7, FM7 Dm7 Gm7 C7). Notes recorded with REC are written straight and swing as the song does. The keys sing words as they are spoken, without the slides.

**CHIP** is the third template, chiptune: 150 BPM, in C, nearly dry. The bass bounces between the root and its octave; the two backing voices (VOWEL) run arpeggios up and down the chord, the same note an octave or a unison apart; the lead holds its notes steady with a little vibrato, singing LA and DOO at first. CHORDS: LEVEL 1 (C Am F G), CASTLE (Am F G E), SPACE (Cm E♭ Fm G), BOSS (Cm Cm D♭ D♭, Cm Cm B G), VICTORY (C A♭ B♭ C) and PIXEL (C Em F G). GROOVE: BLIP, ARP, BOUNCE, SHUFFLE (swung), TURBO (an arpeggio every sixteenth).

**FOLK** is the fourth, American folk as early radio played it: 112 BPM, in G, no echo. The bass goes boom-chick from root to fifth and walks into the next chord; the backing voices are a close-harmony trio with the lead, warm and a little wavering; in bars 4 and 8 the lead ends its line and the trio holds the chord. The first lyric is OH MAMA, AMEN and the like. CHORDS: CABIN (G G C G, G G D G), RAILWAY (G C G D7), RAGTIME (G E7 A7 D7), HOLLOW (Em D Em Em, G D Em Em), GOSPEL (G G7 C C, G D7 G G) and SWEETIE (G Em C D). GROOVE: PORCH, RADIO (lightly swung), HOEDOWN, TRAIN, REEL.

**WEAVE** is the fifth, slow threads that bring the four together: 66 BPM, in A, in the deepest echo. Its chords take something from each song (SHANTY's minor, LOUNGE's sevenths, FOLK's major); the backing voices (VOWEL, with vibrato) turn the chord's arpeggio a quarter note at a time, as CHIP does quickly; the lead slides into its notes as LOUNGE's does, and its first lyric sings a line from each song: HEAVE HO AWAY, YOU OH NOW, LA DOO LA, OH MAMA, AMEN; in bars 4 and 8 the voices hold the chord, as in FOLK. CHORDS: WARP (Am FM7 C G, Am Dm7 E7 Am: a chord from each), WEFT (AM7 F♯m7 DM7 E7), SHUTTLE (Am G F E), LOOM (A C♯m DM7 Dm7, AM7 Bm7 E7 A), SKEIN (Am7 D7 FM7 E7) and QUILT (A E F♯m D, A E D A). GROOVE: THREAD (whole notes, the chord held), BRAID (the slow arpeggio), SWAY (lightly swung, in threes and twos), KNOT (a walking bass, chords on the off-beats) and LACE (a jig, quicker arpeggios).

REC opens Voices and writes a lead of your own in place of the tune, from its first note on: key by key with nothing playing (KNOB 3 is NOTE, KNOB 4 POSITION, a tap on SEQ a rest, as on Sequence), or in time while the song plays. It stays your lead when CHORDS changes, and moves with KEY. SEQ held + REC brings the written tune back; the same again within three seconds puts the whole song back as written, tempo and all. With SEQ held, F3 to G♯3 mute the bass, the two backing voices and the lead (not saved).

The Parts, Mix and Song pages build arrangements from the hymn. On Parts, four lanes show the parts' notes scrolling past a playhead, soprano at the top, each note higher or lower by its pitch: a muted lane is dim, the part edited has its letter lit, and a part a key has taken has its letter boxed. On Song, the chain shows as numbered slots, the playing one lit and the one edited underlined, with the loop marked. Mix shows the same lanes as Parts. On these pages, the Clock page, and on any page while an arrangement plays, the header shows the tempo and INT or EXT (whose clock moves it) in place of VERBALIZER. HYMN and SEVEN on SONG play the demos as sung and cannot be changed; choosing ARR 1 to 6 shows that arrangement, and the Parts, Mix and Song pages edit it, live while it plays. It starts as the hymn on the arranger's beat grid. On Parts and Mix, KNOB 1 picks the part; Parts sets what it sings (the hymn's VOWEL, Seven's SEVEN, any Words-mode word, or T/S/R: a whole keystroke on the Trigger, Sustain and Release knobs as they are set, every time a note starts) and its transpose; Mix its level, place in the stereo field and whether it plays (MUTE, or SOLO, which silences the parts that are not soloed). On Song, KNOB 1 moves along the chain of up to 16 slots ("2/4" is slot 2 of 4), KNOB 2 sets the phrase in that slot (END there shortens the chain, LOOP makes it go back to the start), and KNOB 3 and KNOB 4 set how long the fermatas hold and rest. The stagger, on Clock, is OFF (all four parts on the beat), ORIG (Seven's drift, as on the Propeller) or CANON 1 to 8 (each part a number of beats behind the one below).

**REC** opens Parts from any page (Sequence when the song is SEQ 1–4, Voices when it is a template) and turns on writing notes, lit; on Parts it turns it off and on again (leaving Parts turns it off). With REC on and nothing playing, KNOB 4 is **POSITION**, `phrase:beat.sixteenth` from 1:1.1 to 4:8.4, and the lanes become the score: each part's line as it sings, a sixteenth six pixels wide, scrolling past a red playhead in the middle as POSITION turns, the part shown in red. A key gives the part's note at POSITION the key's pitch (a note keeps its length; on a rest a note of up to a beat starts) and moves POSITION on to the part's next note, so a line can be re-pitched key by key. The edit goes into the part's take: a part keeps one take, so writing in another phrase moves the take there, starting from that phrase as it sings, and the screen says so ("BASS TAKE NOW PHRASE 2"). The playhead is in the middle of the lanes whenever they show, red while REC is on.

With REC on, the part shown can also be recorded live. Choose ARR 1–6 first, with the stagger OFF or CANON (under ORIG, Seven's fixed drift, there are no phrases to record into, and the screen says so). PLAY with REC on starts the arrangement and its first phrase records at once; REC turned on while it plays arms the part's next phrase, the REC light blinking until it starts, then steady while it records, the part's notes red in its lane. Play the keys in that phrase: they are kept to the nearest sixteenth, and the part is silent meanwhile so that you hear only yourself. When the phrase ends the light goes out and the take plays in place of the hymn's line wherever that phrase comes round in the chain, transposed with the part. Parts shows a part with a take as `BASS*2` (its take is of phrase 2). Recording over a part's take records a new one, which replaces it (a part keeps one take). While an arrangement plays, REC says which phrase it will record ("REC ALTO AT PHRASE 3, OVER TAKE 1"). REC off while armed or recording calls it off; SEQ held + REC clears the part's take. On Parts, a lit bar at the start of a lane means that part is singing its take, and an amber frame that it is being recorded. SAVE keeps the takes.

Until the first SAVE of 1.2, the six arrangements start as examples: ARR 1 the hymn as written, ARR 2 the parts on AMEN, OH, LA and YEAH, ARR 3 Seven in canon, ARR 4 the phrases backwards and slow, ARR 5 quick, on ROBOT, WOW and HELLO with the tenor muted, ARR 6 phrase 1 alone, a place to try REC. All but ARR 1 loop.

SAVE keeps everything in one record: the knobs, stereo, crackle, sync, the four sequences, the four templates' settings and your leads, the six arrangements with their takes and the song chosen. A SAVE while an arrangement plays writes straight away. A record saved by any earlier version still loads; a 1.0.x one's arrangements start as the hymn, and its song is SHANTY. An earlier version does not read a record saved by this one, and its SAVE asks before replacing it.

The echo is on the Space page, and it is the echo of the mode you were in: each mode keeps its own. It is shown as the original's setting, 0 to 7. Even at 0 the original's echo is not quite off: each repeat is 42 dB down. STEREO off plays a plain mono mix; CRACKLE on brings back the original's overflow noise (MIDI controller 119 sets it too). Stereo and crackle are for the whole instrument, and SAVE keeps them; before a save the FM-1 starts in stereo with the crackle off.

Phonemes are shown by name (the control is PHONEME, spelled out), times in milliseconds and formant frequencies in hertz. The phoneme control steps one phoneme at a time and passes over the fourteen identical noise phonemes as one.

[fm1_verbalizer_ui.c](fm1_verbalizer_ui.c) holds this table and the value formats; the drawing is in the patch to `app/screen.c`.

## Where the knobs are kept

The stock firmware uses all of the user flash: projects, one sample bank, four DX7 banks and a tuning sector. The Verbalizer takes the 4 KB sector just before the DX7 banks, which was the end of the sample area, and its Bluetooth settings take the sector before that.

One save stores the mode and all three modes' knobs, 60 bytes with a check value. What to know:

- **It asks before it overwrites anything else.** If the sector holds data that is neither blank nor an earlier save, which can only be a stock sample bank that reaches the very end of the sample area, SAVE answers "STOCK DATA THERE - SAVE TO REPLACE" and writes nothing. A second SAVE within 3 seconds erases the sector and saves, and the Bluetooth settings' sector, the other end of the same stretch, is written over at the same moment. The stock bank's last 8 KB are then gone; the Verbalizer never reads them, and "Restore original V15" on the install page writes the factory bank again. Restoring V15 does write a bank that reaches these sectors: after the v1.0.0 round trip on 2026-12-11, v1.0.0 (which only refused, "NO ROOM - STOCK SAMPLES ARE THERE") could no longer save on Dan's FM-1, so a player coming from V15 can meet the question on their first SAVE.
- **A save erases the sector and then writes it.** Power lost in between loses the saved knobs; the next start-up uses the built-in ones. A record that fails its check is ignored in the same way.
- **A save makes a tiny dropout in the sound.** The engine runs from RAM, so the audio interrupt carries on while the sector is erased and written, and on the device the counters showed no dropped or missed block; but a brief, tiny dropout is heard as SAVE is pressed. Its cause is not known (it is shorter than the counters can show).
- **It is one set of sounds for the device.**
- **Stock data in flash is left alone**, apart from what a second SAVE replaces. Projects, the sample bank and the DX7 banks are neither read nor written, and are still there on going back to the stock firmware. Until a second SAVE gives the stock data up, the Bluetooth settings are refused in the same way as the knobs if a stock sample bank reaches into their sector (the Bluetooth page shows "SETTINGS NOT SAVED - RETRY").
- Going back to stock firmware leaves the 60 bytes where they are. Stock firmware would only notice if a sample bank grew into that sector, and it would then overwrite them.

## Files

| File | What it is | Licence |
|---|---|---|
| `fm1_verbalizer.c`, `fm1_verbalizer.h` | Glue between the SDK and the engine: a queue filled by the firmware's tasks, the render call for the audio interrupt, a set of knobs for each mode, and saving them to flash | MIT |
| `fm1_verbalizer_ui.c`, `fm1_verbalizer_ui.h` | The Verbalizer page's contents: which control is on which encoder, how it steps and how its value reads. No drawing | MIT |
| `fm1_open_only.patch` | Changes to four of M-VAVE's files (audio interrupt, flash layout, update identity, browser simulator) | GPL-3.0, as a derivative of them |
| `only/app/screen.c` | The screen and panel handling, cut down from M-VAVE's `app/screen.c` | GPL-3.0, as a derivative of it |
| `only/app/project.c`, `midi_router.c`, `transfer.c` | The Bluetooth settings, MIDI in, and the entry points M-VAVE's library still calls, which answer only the audio statistics request | MIT |
| `only/web/engine/only_stubs.c` | Browser only: answers for the simulator page's stock tabs | MIT |
| `install.py` | Puts the Verbalizer into an `fm1_open` checkout: copies the engine and glue, replaces the stock sources with `only/`, applies the patch | MIT |

The firmware built from this is a modified version of M-VAVE's application and is under GPL-3.0 with their SDK linking exception. Anyone you give a build to must also be able to get this source.

## Building

You need:

- a checkout of [m-vave/fm1_open](https://github.com/m-vave/fm1_open) at commit `4c7496d` (V14), for example in `C:\git\fm1_open_only`;
- the JieLi toolchain 2.5.3 `pi32` folder, for example `C:\JL\pi32`. JieLi's installer wants the Code::Blocks editor; the folder can instead be unpacked from the installer with `innoextract`. The SDK build verifies the toolchain's files by hash.

Then:

```
python firmware\install.py C:\git\fm1_open_only
cd C:\git\fm1_open_only
powershell -ExecutionPolicy Bypass -File sdk\Build.ps1 -FirmwareOnly -Toolchain C:\JL\pi32
```

The update file is `build\dx7\generated\FM1_OFFICIAL_OPEN.fwsc`.

Run `install.py` again after changing the engine; it refreshes the copy in the checkout. Use a checkout of its own: `install.py` deletes stock sources from it.

## Installing it on an FM-1

M-VAVE's workbench website installs only M-VAVE's own builds. For your own, the SDK makes a copy of the workbench page with the firmware inside it:

```
set FM1_WASI_SDK=C:\git\fm1_open_only\build\tools\wasi-sdk-27.0-x86_64-windows
powershell -ExecutionPolicy Bypass -File sdk\Build.ps1 -Package -Toolchain C:\JL\pi32 -SourceUrl <https URL of the matching source>
python <this repository>\firmware\finish_install_page.py build\official-web\FM1-Official-Open-Source.html
```

This writes `build\official-web\FM1-Official-Open-Source.html`. `finish_install_page.py` replaces the page's last step, a check of the stock sample bank that always fails here and then tells the player to write one ("sample initialization is incomplete"), with a Verbalizer quick start. The Verbalizer has no sampler, and a sample bank can reach the sector its SAVE uses. The page's source is one of the SDK files `Build.ps1` checks by hash, so the change is made to the built page; the script refuses to change anything it does not recognise. Open it in Chrome or Edge, allow MIDI, connect and update. It installs over any build with a different build ID, including an official V14 with the same version number, and it also carries the stock V15 firmware for going back. Close it afterwards: it holds the FM-1's MIDI port.

The source URL is printed in the page's licence notice; a GPL build has to point at its source.

Things seen on the first installs:

- On the open firmware the FM-1 appears on USB as `USB-Midi` and `USB-Audio` (3654:7756), not the stock `FM-1 Midi` (4C4A:C755).
- After installing, the page says sample initialization is incomplete, because that build ignores the page's sample requests. Nothing has been written; it can be ignored.

## Measuring on a device

`tools\fm1_stats.ps1` in this repository asks a connected FM-1 for its audio counters over USB MIDI (close the workbench page first). The firmware answers command 19:

| Counter | Meaning |
|---|---|
| `blocks` | audio blocks rendered, about 345 a second |
| `overruns` | blocks dropped because the audio interrupt was late. **This is the one to watch**: each is a click. One is normal, at start-up. Each one also switches the Verbalizer to mono until every voice is silent, so too much work cannot starve the firmware into a restart. |
| `short_intervals` | interrupts that came too soon and were skipped; also one at start-up |
| `peak_ticks` | the longest interrupt since the last request, in 24 MHz ticks. **Not reliable on the device**: it reads longer than a whole block (69,659 ticks) while nothing is dropped. |

To test a change, read the counters, play, and read them again: if `overruns` has not moved, nothing was dropped. Better, read them every few seconds while playing: `blocks` should rise at real time (about 345 a second), and a drop shows a restart that two reads would miss.

### MIDI clock (steps 0 and 3 of the arranger plan)

Builds from 2026-12-11 count the MIDI system messages that arrive on each input, DIN, USB and Bluetooth: clock, start, continue, stop, song position and active sensing. From step 3 on, clock and transport also play the arranger (see "What it does"); active sensing is only counted. `tools\fm1_stats.ps1 -Commands 20` reads the counts, with the shortest and longest gap between two clocks since the previous read. `tools\fm1_clock_send.ps1 -Bpm 120 -Seconds 10` sends a start, clock, a stop, a song position, a continue and a last stop over USB, and prints what it sent, so the two can be compared. The screen also says what arrives: "CLOCK IN - USB - 120 BPM" while clock comes in, and "MIDI START - DIN", "MIDI STOP …", "MIDI CONTINUE …" or "SONG POSITION …" for a moment when one of those does. That's how to check DIN and Bluetooth from any drum machine or DAW, without a computer reading counters.

## Playing it in a browser

The SDK can also compile the application to WebAssembly and wrap it in a page with the device's panel, screen and keys. The patch puts the Verbalizer into that build the same way as into the firmware, so the same glue runs there.

```
cd C:\git\fm1_open_only
powershell -ExecutionPolicy Bypass -File tools\Build-Web.ps1 -LocalPreview
```

The first run downloads the WASI SDK (518 MB) into `build\tools`. Open `build\preview\index.html` in Chrome or Edge. The page's keys and a connected MIDI keyboard play the Verbalizer. SAVE works there too: the page keeps its copy of the flash in the browser, so a saved sound is still there after a reload. A copy runs at [antfriend.github.io/verbalizer](https://antfriend.github.io/verbalizer/).

`node tests/web_only_smoke.mjs`, run from this repository, checks the compiled simulator without a browser.

The page around the device is M-VAVE's and cannot be changed without failing the SDK's build checks, so its tabs for projects, samples, DX7 voices and MIDI routing are still shown and do nothing.

## Before flashing

Do not flash this until:

- you have a recovery route ready that does not depend on the firmware working (the main README lists the RP2040 method), and the stock firmware file to hand;
- your projects, voices and samples are backed up.

The build has its own update identity, `FM-1_8410001` (set in `app/version.h` by the patch; checked free with the hub's identity check, 2026-12-10). It still reports release version V14, and the install page accepts it over M-VAVE's open V14 or any `FM-1_8` build, as before.

## What has been checked, and what has not

Checked on one FM-1, by ear and with `tools\fm1_stats.ps1`:

- It installs from the page `Build.ps1 -Package` makes, starts, and plays from the keys.
- Four held keys and fast chords drop no audio blocks over several minutes. M-VAVE's library runs without its instrument being rendered, USB MIDI and audio work, and the install page still connects and offers an update.
- **Stereo, 2026-12-10:** four held keys through the spatializer with ECHO at its deepest preset dropped no blocks over 2.6 minutes (`overruns` stayed at the start-up 1). The spread from left to right is clearly heard. The first stereo build, before the spatializer was made cheaper, played three voices and restarted the device on the fourth.
- **The singing monks, 2026-12-10:** PLAY sang the whole demo cleanly, and PLAY or a key stopped it. Over 7.4 minutes of that and normal play `overruns` stayed at the start-up 1, so four voices plus the spatializer all the time fit.
- **Seven, 2026-12-10:** REC sang it cleanly to the end, and PLAY or a key stopped it. Logged every 3 seconds through the test, `blocks` rose at exactly real time and `overruns` stayed at 1. (An earlier check with only two reads showed fewer blocks than the test could have taken, as if the device had restarted unseen; it did not happen again while logged and is not explained.)
- **Page buttons, 2026-12-10:** HOME and the top row FX, SCL, ENV, LFO, EDIT and GLO open their pages and light up, ARP opens the Bluetooth page, FX leaves the colours alone, and the word "seven" plays. `overruns` stayed at 1 throughout (logged every 3 seconds).
- **Back to stock, 2026-12-10:** from this build (`338708b`), the install page's Device update tab, Recovery & force update, Restore original V15, installed M-VAVE's V15 and its 128 factory voices. The FM-1 came back as stock firmware (USB 4C4A:C755 "FM-1 Midi") and plays.
- **SAVE on real flash, 2026-12-10:** with the Trigger page's knobs changed and SEVEN chosen on Words, SAVE answered "VERBALIZER SAVED", and after a power cycle the knobs came back. Logged every 4 seconds from two minutes before the save to the power cycle, `blocks` rose at real time in every interval (within 8 blocks, about 25 ms) and `overruns` did not move. A brief, tiny dropout was heard at the save; it is shorter than the 25 ms the log can resolve, and its cause is not known. The sector had held M-VAVE's V15 a few hours before, and SAVE found it free.
- **MIDI stress over USB, 2026-12-10** (`tools/fm1_midi_flood.ps1`, 15 runs of 20 to 60 seconds, counters read before and after each). Pitch bend alone, up to 1,000 messages a second, never caused a problem (over 100,000 messages). **Very dense notes can restart the FM-1:** four-note chords changing every 5 to 20 ms (400 to 1,600 note messages a second, with or without bend) restarted it in 5 of 12 runs, 5 to 20 seconds in; the other runs of the same streams, on the Trigger and on the Words page, went a full minute without trouble. It comes back by itself with the saved sound. A flood of 24,000 messages a second, mostly lost from the full queue, did not restart it but dropped 1,143 audio blocks; the overload guard held. The cause is not known: the engine replays the same streams cleanly on a PC with checks for out-of-range indexes and undefined arithmetic, the screen does not read the engine's state, the device records no reset reason, and the USB MIDI path is in M-VAVE's closed library. Rates like these are far beyond playing by hand; a very dense MIDI file could reach them.
- **Bluetooth MIDI, 2026-12-10:** with Bluetooth on and the FM-1 as the MIDI device (peripheral), it shows up on a Windows 11 PC as two Bluetooth devices: "FM1 Community" (audio, which Windows lists as headphones) and "FM1 Community_BLE" (MIDI). Once "FM1 Community_BLE" was paired, Windows offered "FM1 Community_BLE (Bluetooth MIDI OUT)" to programs; Windows connects to it only while a program has the port open. Notes sent over it (a scale, held chords, all notes off) played cleanly with nothing left sounding, and pitch bend slid smoothly up and down on the Trigger page, on single notes and chords. No blocks were dropped while it played; one block was dropped earlier, probably while Bluetooth was switched on or paired.
- **Bluetooth audio, 2026-12-10:** with Bluetooth audio on (KNOB 2 on the Bluetooth page), Windows played music to "Headphones (FM1 Community)". It came out of the FM-1 cleanly and in stereo, and four-note chords and the monks played normally over it. There was one moment of stutter in the music, which recovered by itself. Logged every few seconds for four minutes, `overruns` and `short_intervals` did not move and `blocks` kept real time, so the FM-1 did not miss an audio deadline; the stutter was most likely in the Bluetooth stream itself, which the counters do not see.
- **On battery, 2026-12-10:** with the USB cable out, single notes, four-note chords on Trigger and Words, ECHO at its deepest, the monks and MASTER turned up and down all sounded clean, as on USB, and it did not restart. Read over Bluetooth every 3 seconds for 4 minutes, `blocks` rose at 344 a second and `overruns` stayed at 1; the battery reading went from 632 to 629. Battery life is not measured.
- **Interrupted update, 2026-12-10:** a test build of this firmware (one comment added in `app/version.h`, so a different build ID; not committed) installed from the install page over this build. While the page showed Writing firmware, about a third of the way, the USB cable was pulled; the FM-1 stayed on its battery in M-VAVE's update loader. After plugging back in, Connect on the same page found it in update mode, Update resumed and finished, and the Verbalizer started. The install page's code (`sdk/WebUpdate.js`) explains it: the running firmware first hands over to the loader (Preparing the updater), then the loader asks for the firmware piece by piece; a loader found on Connect is resumed. An interruption during Preparing the updater, or a power-off rather than a cable pull, has not been tried. Afterwards the real build (`ff4b269` in the fork) installed over the test build normally, and the Verbalizer started.
- **Own update identity, 2026-12-10:** the build with `FM-1_8410001` (fork `eff940d`) installed from the install page over the `FM-1_8000014` build without force flash; the page finished with "Update complete", which it says only after the FM-1 comes back reporting the new identity and build, and the Verbalizer started.
- **Release v1.0.0, 2026-12-11** (fork tag `v1.0.0` at `eff940d`; `.fwsc` SHA-256 `fba5aa657fc84f5a1ac6b499842da3f8f35406e5ecf18fd0cf7feb713063d60c`): from the release's own install page, Restore original V15 put back M-VAVE's V15 and its factory voices; then force flash from V15 put the Verbalizer back, and the page finished with "Update complete" (the device reported `FM-1_8410001` and this build).
- **Battery icon, 2026-12-10** (`a2b1727`): fully charged, with USB plugged in, it shows four green bars.
- **The battery run down, 2026-12-17:** logged every 2 seconds over Bluetooth (about 7 minutes in all), the reading stayed at 516-520 until the FM-1 switched itself off, and again after it was switched back on for its last 20 seconds (524 at first, then 517-518). It had read 515-518 on USB just before. So the reading stops falling at about 517, some time before the battery is empty, and cannot say how many minutes are left once it is there.
- **From stock V15, 2026-12-10:** a fresh install page, Connect, Enable force flash and reconnect, Force flash, put this build back on (3654:7756 "USB-Midi"). The first start-up after it counted 2 overruns and 3 short intervals instead of the usual 1 and 1; they did not move over 3 minutes of chords and the monks (logged every 3 seconds), so they belong to that first start-up.
- Getting there took three fixes, made when the first build on a device ran all four tracts all the time and missed every block's deadline: a tract that has settled is not run; the CORDIC chooses its direction with a sign mask instead of a branch the processor mispredicts half the time (fully unrolled where flash allows); and the Verbalizer renders after the block has been handed to the output, so it has the whole block to run in.

Checked on a PC:

- The SDK's own build checks pass, including its checks on which code sits in RAM.
- In the linked image, all of the engine's code is in the RAM code section, and its disassembly shows no calls or jumps into flash and no C library calls. This matters because the audio interrupt keeps running during flash writes, when flash cannot be reached.
- The engine code that is compiled here is the same source that passes the desktop tests, including the bit-exact comparison with the original.

- In the browser simulator: it starts on the Verbalizer page; keys and MIDI on any channel play it, the lowest key on the left and the highest on the right; with its volume knobs at zero a key is silent, so nothing else sounds underneath; the octave buttons, the pages, the page buttons (ENV and EDIT stepping through their pages and coming back to the one last used) and SAVE work; STEREO off on the Space page centres a low key, and on puts it back on the left; ARP opens the Bluetooth page, a changed setting is stored and comes back after a restart; stock data in either sector is left alone after one SAVE, and after a second SAVE more than 3 seconds later, and replaced in both sectors by a second SAVE straight away, with the DX7 banks after them untouched; SEQ opens Parts, Mix and Song, PLAY plays ARR 1 with the page kept, a key plays over it without stopping it, SEQ held makes F3 mute the bass without playing a note, and SAVE keeps the song chosen and the mute across a restart; a bass set to "yeah" and a tenor to T/S/R sing, and SAVE keeps them; WORD turned on Trigger changes the Words mode's word and not the trigger phoneme; the knob popup opens on a turn, rolls to the new value and settles, and closes on a button or 2 s after the last turn, and MASTER opens none but names its level on the bottom line (`tests/web_only_smoke.mjs`).
- **New pages and buttons, 2026-12-11:** installed from a local install page, the nine pages, ENV and EDIT stepping through theirs, LFO's Vibrato page and FX's Space page (echo, stereo, crackle) work on the FM-1.
- **MIDI clock over USB, 2026-12-11** (`tools\fm1_clock_send.ps1`, counts read with `tools\fm1_stats.ps1 -Commands 20`): a start, 528 clocks at 120 BPM, a stop, a song position, a continue and a last stop all arrived and were counted exactly; then 10 s of clock alone at 120, 180 and 60 BPM (480, 721, 241 clocks), also exact. The FM-1 timed the gaps between clocks at 20–22 ms (20.83 sent), 12–15 (13.89) and 40–43 (41.67): its timer counts whole milliseconds. The screen showed CLOCK IN - USB with the tempo. `overruns` stayed at 1. DIN and Bluetooth clock not tried yet. (`fm1_stats.ps1` run with `-File` takes one command at a time: `-Commands 19,20` arrives as 1920.)
- **The arranger on MIDI clock over USB, 2026-12-11** (`tools\fm1_clock_send.ps1 -Bpm 120 -Seconds 10`): the hymn sang in time from MIDI start, faded at stop, and after song position (beat 16) and continue sang on from there. All 528 clocks and the transport messages were counted; `overruns` stayed at 1. The shortest gap between clocks timed on the FM-1 was 8 ms against 20.8 sent: some arrive bunched over USB. DIN and Bluetooth not tried yet.
- **SAVE over stock data, 2026-12-11:** on Dan's FM-1, where v1.0.0 answered "NO ROOM - STOCK SAMPLES ARE THERE" after the V15 round trip, the build with the question (`461b00f`, from a local install page) saved: saving works on the device again.
- **DIN MIDI, 2026-12-11:** another keyboard on the DIN input played the Verbalizer, and its pitch wheel bent the notes.
- **The arranger's pages, 2026-12-11:** ARR 1 from the Song page played under held keys with the echo at 7; the SEQ pads muted parts and cued phrases; a SAVE during playback kept the arrangement and the song chosen across a power cycle. Logged every 3 seconds for 5 minutes: one audio block dropped, at the SAVE (a flash erase and write while four voices sing; the SAVE of 2026-12-10, with nothing playing, dropped none), and `blocks` kept real time.
- **The arranger's screen, 2026-12-12:** the Parts lanes, the Song chain and the tempo in the header worked on the FM-1 while it played. Logged every 3 seconds for 5 minutes: no block dropped, `blocks` at real time.
- **Parts on words and keystrokes, 2026-12-11:** arrangements with parts singing words and T/S/R played on the FM-1, keys over them too. Logged every 3 seconds for 5 minutes: no block dropped (`overruns` stayed at the start-up 1), `blocks` at real time.

- **The mono fallback, 2026-12-14:** every late or dropped block calls it (`app/board/audio.c`), so it ran on each of the blocks the first song-change version dropped; the FM-1 carried on in mono and came back to stereo, with no restart. The one block dropped at start-up, probably the first block building the lookup tables, triggers it too; it is inaudible and not worth chasing.
- **SONG changes while one plays, 2026-12-14:** the first version started the new song over the four sounding voices, and each change dropped an audio block (`overruns` 1 to 5 over three or four changes; no restart). Now the old song fades out for about 21 ms and the new one starts from silence: three changes (hymn to an arrangement, arrangement to arrangement, back to a demo), logged every 3 seconds, left `overruns` at the start-up 1, and `blocks` kept real time.
- **MASTER without the popup, 2026-12-17:** installed from a local install page (the firmware of `60d37d6`), turning MASTER no longer opens the knob popup on the FM-1, and its level shows on the bottom line.
- **Sequences, 2026-12-17:** with the same build, the sequences play on the FM-1. A new sequence is all rests, so they held notes written on the device.
- **REGGAE and LOUNGE, 2026-12-17:** with the same build, both play on the FM-1. On 2026-12-20 SHANTY took REGGAE's place, with the words HEAVE, HO and AWAY in place of JAH, RASTA and BABYLON; SHANTY plays on the FM-1.
- **BALANCE, 2026-12-17:** with the same build, BALANCE on the Bluetooth page works on the FM-1. That it is kept across a restart is checked in the simulator.
- **The six words, 2026-12-17:** with the same build, JAH, DOO, SOUND-SYSTEM, RASTA, CHANT and BABYLON sound right on the FM-1. (JAH, RASTA and BABYLON were taken out on 2026-12-20, with REGGAE.)
- **The song order, 2026-12-17:** with the same build, SONG's whole order (SEQ 1–4, REGGAE (now SHANTY), LOUNGE, ARR 1–6, SEVEN, HYMN) plays on the FM-1.
- **The REGGAE (now SHANTY) and LOUNGE pages, 2026-12-17:** with the same build, their Template and Voices pages work on the FM-1.

Not checked yet:

- **The rest of the 2026-12-14 controls on the device**: SEL's title page, REC opening Parts and writing notes at POSITION, the keys singing the part on Parts, ALGORITHM as T/S/R and as SINGS, and the FORMANT phoneme. They are installed on Dan's FM-1 but have only been tested in the simulator.
- **How the sequences' notes were written on the device** (2026-12-17): only their playing has been reported, not which way their notes were written (key by key while stopped, or in time while playing).
- **The sequences as backings** (2026-12-20): checked in the desktop tests and the simulator, not yet played on the device.
- **CHIP, FOLK and WEAVE** (2026-12-20): checked in the desktop tests and the simulator (saves from the builds with two and four templates load them, the new ones as written), not yet played on the device. Their levels were set by measurement, as the others'.
- **SHANTY and LOUNGE's own lead** (2026-12-17): REC writing the player's own lead, and SEQ held with REC bringing it back, are checked in the simulator only. Their levels were set by measurement, not by ear: about as loud as the hymn, the bass over the other voices.
- **The battery icon's middle steps.** The raw reading (0..1023, from the battery divider; `battery_adc` in `tools/fm1_stats.ps1`) is 632-633 fully charged on battery, 636-637 with USB plugged in, and 516-520 when the battery is nearly empty. The thresholds for four, three, two and one bars (601, 579, 564, 533; going down, each bar goes out 6 lower) are estimates from a typical lithium cell, meant to fall at about 75%, 50%, 25% and 5% of the charge. A log of one whole run-down would check them, and would also measure the battery life, expected to be about 10 hours.

- The FM-1 as the Bluetooth MIDI host (central).
- Whether switching Bluetooth on or pairing always drops one audio block (it did once).
- Whether masking interrupts in the MIDI queue is the right lock on this processor, and why very dense notes over USB can restart the device (above). Finding out needs a diagnostic that survives a restart, which needs hardware facts not yet known.
