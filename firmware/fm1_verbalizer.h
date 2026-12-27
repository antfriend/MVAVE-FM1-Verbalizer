/* SPDX-License-Identifier: MIT */
/*
 * The Verbalizer inside M-VAVE's open FM-1 firmware.
 *
 * Two entry points, one for each side of the firmware:
 *
 *  - fm1_verbalizer_midi() is called from the firmware's tasks with each
 *    complete MIDI message (panel keys and DIN/USB/Bluetooth input). It only
 *    queues the message.
 *  - fm1_verbalizer_render() is called from the audio interrupt once per
 *    block. It applies the queued messages and renders the block.
 *
 * The engine itself is only ever touched from the audio interrupt.
 */
#ifndef FM1_VERBALIZER_H
#define FM1_VERBALIZER_H

#include "fm1.h"
#include "arrange.h"
#include "song_template.h"

/* Any task. Returns 0 if queued, -1 if the message is not a complete short
 * channel message or the queue is full (the message is then dropped). */
int fm1_verbalizer_midi(const uint8_t *message, size_t bytes);

/*
 * Speech (vb_say), from any task: `count` steps of three bytes at MIDI note
 * `note`; 0 steps stop what is being said. The steps are copied. Returns 0,
 * or -1 if there are too many or the last request has not been taken yet
 * (the audio interrupt takes one every block).
 */
#define FM1_VERBALIZER_SAY_STEPS 336U
int fm1_verbalizer_say(const uint8_t *steps, size_t count, unsigned note);

/* Audio interrupt only. Writes `frames` interleaved stereo Q23 frames
 * (frames must be FM1_BLOCK_FRAMES or fewer). */
FM1_AUDIO_CODE void fm1_verbalizer_render(int32_t *output, unsigned frames);

/* Audio interrupt only: a block was late or dropped. Too much work in the
 * render starves the rest of the firmware and the device restarts, so the
 * Verbalizer drops the stereo spatializer and plays mono (which fits) until
 * every voice is silent, then goes back to stereo. */
FM1_AUDIO_CODE void fm1_verbalizer_overloaded(void);

/*
 * The singing monks, Chip Gracey's four-part demo (engine/demo_monks.h).
 * Any task. fm1_verbalizer_demo(1) starts the hymn, (2) Seven, the same
 * hymn sung on the word "seven", and (0) stops it; returns 0,
 * or -1 if the queue is full. Any key or MIDI note also stops it, and it
 * stops by itself at the end. The knobs and the saved sound are untouched.
 *
 * _playing() and _parts() report what the audio interrupt last rendered:
 * which piece is singing (0 none, 1 the hymn, 2 Seven), and each part's (bass, tenor, alto,
 * soprano) pitch in 1/48 octave (100 = A2) and loudness (0 = resting).
 */
int fm1_verbalizer_demo(unsigned on);
unsigned fm1_verbalizer_demo_playing(void);
void fm1_verbalizer_demo_parts(uint8_t pitch[4], uint8_t level[4]);

/* Messages dropped because the queue was full. Any context. */
uint32_t fm1_verbalizer_dropped(void);

/*
 * The knobs, for a screen. Any task.
 *
 * The engine's sixteen knobs mean different things in each of its three modes
 * (VB_MODE_*), so the firmware keeps a set of sixteen per mode and gives the
 * engine the current mode's set. Changing mode swaps the set. Controllers
 * 102-117 and 118 arriving over MIDI go through the same calls, so a screen
 * that reads these always shows what the engine is playing.
 *
 * The set calls return 0, or -1 if the queue to the audio interrupt is full,
 * in which case nothing has changed.
 */
unsigned fm1_verbalizer_mode(void);
int fm1_verbalizer_set_mode(unsigned mode);

/* The Space page's settings, 0 or 1, for the whole instrument and not saved:
 * stereo through the spatializer (on at start-up; off is a plain mono mix)
 * and the original's crackle (off at start-up; controller 119 over MIDI
 * sets it too). */
unsigned fm1_verbalizer_stereo(void);
int fm1_verbalizer_set_stereo(unsigned on);
unsigned fm1_verbalizer_crackle(void);
int fm1_verbalizer_set_crackle(unsigned on);
/*
 * The arranger (docs/arranger-plan.md). Control task.
 *
 * There are FM1_VERBALIZER_SEQUENCES sequences, loops written from the keys
 * (arr_pattern), empty at first; FM1_VERBALIZER_TEMPLATES song templates
 * (song_template.h), of which the first, SHANTY, is what a fresh FM-1
 * starts with; and FM1_VERBALIZER_SONGS arrangements of
 * the hymn. _song() is what PLAY plays: FM1_SONG_SEQUENCE + n, sequence n;
 * FM1_SONG_TEMPLATE + n, template n;
 * FM1_SONG_ARRANGEMENT + n, arrangement n; or FM1_SONG_SEVEN or
 * FM1_SONG_HYMN, the demos as Chip Gracey's Propeller sang them. Choosing a
 * sequence, a template or an arrangement makes it the one edited (_edit()) and the one
 * the engine holds, which MIDI start plays even while a demo is chosen.
 * A sequence's parts, tempo and echo are an arrangement's too; _pattern()
 * is its notes, or NULL while an arrangement is the one edited.
 * A template is edited through its settings, _template() (NULL for any other
 * song); _commit() works them out into _edit(), whose tempo and mutes are
 * the template's, and _pattern(). _template_reset() puts it back as written,
 * tempo and own lead too.
 *
 * To edit: change what _edit() returns, then call _commit(), which keeps the
 * numbers in range and hands the arrangement to the engine (it takes effect
 * as arr_scan() describes). _poll() retries a hand-over the engine had no
 * room for yet: call it often.
 *
 * Choosing another song while one plays changes over to it without a stop:
 * on the arrangement's next bar, or soon after over a demo (vb_switch).
 *
 * _play() is PLAY: it stops whatever plays, or starts the song chosen. _cue()
 * launches a phrase (0..3) at the end of the current one. _playing() is
 * what the audio interrupt last played: 0, 1 the hymn, 2 Seven (the demos),
 * 3 an arrangement.
 */
enum { FM1_VERBALIZER_SONGS = 6, FM1_VERBALIZER_SEQUENCES = 4, FM1_VERBALIZER_TEMPLATES = TPL_KINDS };
/* In the order SONG turns through them. */
enum { FM1_SONG_SEQUENCE = 0,
       FM1_SONG_TEMPLATE = FM1_SONG_SEQUENCE + FM1_VERBALIZER_SEQUENCES,
       FM1_SONG_ARRANGEMENT = FM1_SONG_TEMPLATE + FM1_VERBALIZER_TEMPLATES,
       FM1_SONG_SEVEN = FM1_SONG_ARRANGEMENT + FM1_VERBALIZER_SONGS,
       FM1_SONG_HYMN, FM1_SONG_COUNT };
unsigned fm1_verbalizer_song(void);
int fm1_verbalizer_set_song(unsigned song);
arr_pattern *fm1_verbalizer_pattern(void);
song_template *fm1_verbalizer_template(void);
void fm1_verbalizer_template_reset(void);
/* The sequence chosen as it starts: its song's backing, track 4 empty. */
void fm1_verbalizer_sequence_reset(void);

/*
 * Writing a sequence. While _note_events(1) is on, every note played, on the
 * keys or over MIDI, is also kept for the control task: its pitch in gp, down
 * or up, and where the loop was, in ticks, or -1 if nothing played.
 * _next_note() takes the oldest; 0 if there is none.
 */
typedef struct {
    uint8_t gp, down;
    int16_t tick;
} fm1_note_event;
void fm1_verbalizer_note_events(int on);
int fm1_verbalizer_next_note(fm1_note_event *out);
arrangement *fm1_verbalizer_edit(void);
int fm1_verbalizer_commit(void);
void fm1_verbalizer_poll(void);
int fm1_verbalizer_play(void);
int fm1_verbalizer_cue(unsigned phrase);
unsigned fm1_verbalizer_playing(void);

/*
 * What the screen shows of the arranger, copied from the audio interrupt's
 * instrument in one piece (with that interrupt held off for the copy). The
 * clock is in ticks, 24 to the beat, since the arrangement started; each
 * part's trail is its last notes (arr_mark), a ring whose newest entry is
 * just before trail_next.
 */
typedef struct {
    uint32_t clock;
    uint16_t bpm;           /* the tempo in use */
    uint8_t  running;       /* an arrangement plays (not a demo) */
    uint8_t  paused;        /* stopped by MIDI, or waiting for the first clock */
    uint8_t  external;      /* MIDI clock moves it */
    uint8_t  lent;          /* parts whose voice a key has: bit 0 the bass */
    uint8_t  rec_state;     /* ARR_REC_OFF, _ARMED (waits for the part's next
                               phrase) or _ON (recording it) */
    uint8_t  rec_part, rec_phrase;   /* the part, and the phrase being recorded (1..4) */
    uint8_t  takes_on;      /* parts whose phrase now is their take: bit 0 the bass */
    int16_t  loop_tick;     /* how far into its loop a sequence is, or -1 */
    uint8_t  slot[ARR_PARTS];        /* the chain slot each part is in */
    uint8_t  trail_next[ARR_PARTS];
    arr_mark trail[ARR_PARTS][ARR_TRAIL];
} fm1_arranger_view;
void fm1_verbalizer_view(fm1_arranger_view *out);

/*
 * REC: arm recording of a part's next phrase from the keys (part -1 stops
 * it; see arr_record in arrange.h). A finished take goes into the
 * arrangement that is playing, as _poll() finds it. _recording() is the
 * engine's ARR_REC_ state, with the part and the phrase (1..4) being
 * recorded; _takes() counts the takes finished, with the last one's part
 * and phrase.
 */
int fm1_verbalizer_record(int part);

/* What the keys sing (vb_set_key_part): part 0..3 of the arrangement, or -1
 * the mode. _keys_part() is what they sing now: REC's part while it is
 * armed or recording. */
int fm1_verbalizer_set_key_part(int part);
int fm1_verbalizer_keys_part(void);
unsigned fm1_verbalizer_recording(unsigned *part, unsigned *phrase);
unsigned fm1_verbalizer_takes(unsigned *part, unsigned *phrase);

/*
 * The Clock page: the chosen arrangement's own tempo, 20..300 BPM, and how
 * the arranger follows MIDI clock (ARR_SYNC_AUTO, _INT or _EXT; AUTO at
 * first start-up). MIDI start, stop, continue and song position play the
 * arrangement the engine holds.
 *
 * _clock_bpm() is the tempo the audio interrupt last played at, or 0 when no
 * MIDI clock moves it: the tempo measured from the MIDI clock.
 */
unsigned fm1_verbalizer_tempo(void);
int fm1_verbalizer_set_tempo(unsigned bpm);
unsigned fm1_verbalizer_sync(void);
int fm1_verbalizer_set_sync(unsigned sync);
unsigned fm1_verbalizer_clock_bpm(void);
unsigned fm1_verbalizer_knob(unsigned knob);                 /* 0..255 */
int fm1_verbalizer_set_knob(unsigned knob, unsigned value);  /* 0..255 */
/* The same for one mode's knob set, whichever mode plays: the engine hears
 * it only if that mode is the current one. (The WORD encoder edits the
 * Words mode's word from every page.) */
unsigned fm1_verbalizer_mode_knob(unsigned mode, unsigned knob);
int fm1_verbalizer_set_mode_knob(unsigned mode, unsigned knob, unsigned value);

/*
 * Keeping the knobs across a restart. Control task only, as for all of the
 * SDK's flash calls; a save silences the audio for a moment.
 *
 * `offset` is a whole sector of the user flash partition that is the
 * Verbalizer's alone. It holds one record: the mode, all three sets of
 * knobs, stereo, crackle and sync, the song chosen, the six
 * arrangements, the sequences and the templates. A record from before the arrangements (1.0.x) still loads:
 * its knobs and mode. A save erases the sector and writes the record, so losing power in
 * the middle of one loses the stored sounds, and the next start-up begins
 * with the built-in ones.
 *
 * Load returns 0 and puts the record in force, or -1 if there is no good
 * record, leaving everything as it was.
 *
 * Save returns 0, or FM1_VERBALIZER_SECTOR_IN_USE if the sector holds
 * something that is neither blank nor one of these records, which is then
 * left alone, or -1 if the flash could not be written. With `replace` set it
 * erases whatever the sector holds: only when the player has said so (the
 * screen asks for a second SAVE). Restoring M-VAVE's V15 writes a sample
 * bank that reaches this sector, so after one it is never blank.
 */
enum { FM1_VERBALIZER_SECTOR_IN_USE = -2 };
int fm1_verbalizer_load(uint32_t offset);
int fm1_verbalizer_save(uint32_t offset, int replace);

#endif
