/*
 * The arranger: Chip Gracey's singing demos taken apart into four parts and
 * eight-beat phrases, and played again on a beat grid, to a clock. Step 2 of
 * docs/arranger-plan.md.
 *
 * The demos themselves (demo_monks.h) keep their own timing, which came from
 * the Spin loop waiting on full tracts and has no beat. The arranger plays
 * the same score with the same note shapes (monks_hymn_note,
 * monks_seven_note), but each note starts on a tick of a clock, 24 to the
 * beat, and its frames are stretched or squeezed to fill its length:
 *
 *   - a plain note is a beat, a half note half a beat;
 *   - a held note (the Spin's pausenote, which ends each phrase) sounds for
 *     `fermata_hold` beats and rests for `fermata_rest`.
 *
 * The score falls into four phrases of eight beats (the fermata counted as
 * one), the same in every part. A chain of up to 16 phrases, with an
 * optional loop, is what plays. Each part sings its vowel (the hymn) or the
 * word "seven", and can be transposed, made quieter, placed, muted or
 * soloed. The stagger makes the parts enter apart: CANON n starts each part
 * n beats after the one below; ORIGINAL plays every note where the Propeller
 * played it (monks_onset, the whole piece once; chain and fermata settings
 * do not apply).
 *
 * The clock is the arranger's own, at the arrangement's tempo, or MIDI
 * clock (step 3 of the plan): each F8 is a tick, so the notes never drift
 * from the master, and the time between F8s, smoothed over about a beat,
 * only sets how long the glides last. Start, stop, continue and song
 * position work as MIDI has them. With sync AUTO (the default) the MIDI
 * clock takes over when F8s come, and the arranger's own clock carries on
 * at the arrangement's tempo once none has come for 500 ms.
 *
 * The arranger only queues frames into four tracts. engine/verbalizer.c
 * runs it in the instrument's scan, every 2 ms, which is the clock's
 * resolution. Nothing here is per sample. Integer arithmetic only.
 */
#ifndef ARRANGE_H
#define ARRANGE_H

#include "demo_monks.h"
#include "voice.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ARR_PARTS          MONKS_PARTS
#define ARR_TICKS_PER_BEAT MONKS_TICKS_PER_BEAT
#define ARR_PHRASES        4      /* eight beats each */
#define ARR_CHAIN          16
#define ARR_NO_LOOP        255
#define ARR_TEMPO_MIN      20     /* BPM */
#define ARR_TEMPO_MAX      300
#define ARR_HOLD_MAX       8      /* fermata beats */
#define ARR_REST_MAX       4

#define ARR_CLOCK_TIMEOUT  10000  /* tract samples (500 ms) without F8: the MIDI clock has gone */
#define ARR_SPP_TICKS      6      /* a song position step: a sixteenth note */
#define ARR_BAR_TICKS      96     /* four beats: a cue starts on the next bar */

typedef enum {
    ARR_VOWEL,       /* the hymn's vowel, as the demo sings it */
    ARR_SEVEN,       /* "seven", as the Seven demo */
    ARR_WORD,        /* a Words-mode word (arr_part.word), on every note */
    ARR_TSR,         /* a keystroke on the Trigger / Sustain / Release knobs */
    ARR_SINGERS
} arr_singer;
typedef enum {
    ARR_SYNC_AUTO,   /* MIDI clock while it comes, the arranger's own otherwise */
    ARR_SYNC_INT,    /* the arranger's own; MIDI clock and transport ignored */
    ARR_SYNC_EXT     /* MIDI clock only: without it the arrangement waits */
} arr_sync;
typedef enum { ARR_STAGGER_OFF, ARR_STAGGER_ORIGINAL, ARR_STAGGER_CANON } arr_stagger;

typedef struct {
    uint8_t  sings;        /* arr_singer */
    int8_t   transpose;    /* semitones, -24..24 */
    uint8_t  level;        /* 0..255 scales the part's loudness; 255 as written */
    uint8_t  mute, solo;   /* any solo silences the parts without one */
    uint8_t  word;         /* ARR_WORD: 0 "blah", 1..VB_WORDS-1 as Words mode */
    uint16_t angle;        /* the spatializer's: 0 left, 0xFFFF right */
} arr_part;

/*
 * A part's recorded phrase (REC): eight beats in sixteenths. Each step is a
 * pitch in gp as written (the part's transpose is added when it plays), or
 * ARR_TAKE_REST, or ARR_TAKE_TIE to hold the note before. It replaces the
 * part's line in `phrase` (1..ARR_PHRASES; 0: no take) wherever that phrase
 * plays; the rest of the phrase past eight beats is silent for the part.
 */
#define ARR_TAKE_STEPS 32
#define ARR_STEP_TICKS 6
#define ARR_TAKE_REST  0
#define ARR_TAKE_TIE   0xFF
typedef struct {
    uint8_t phrase;
    uint8_t step[ARR_TAKE_STEPS];
} arr_take;

/* About 200 bytes, 132 of them the takes: six fit one flash sector. */
typedef struct {
    uint8_t  piece;                       /* monks_piece: native tempo, ORIGINAL timing */
    arr_part part[ARR_PARTS];
    uint8_t  chain[ARR_CHAIN];            /* phrases, 0..ARR_PHRASES-1 */
    uint8_t  chain_length;                /* 1..ARR_CHAIN */
    uint8_t  loop_start, loop_end;        /* chain slots repeated; loop_end ARR_NO_LOOP: none */
    uint16_t tempo;                       /* BPM, ARR_TEMPO_MIN..ARR_TEMPO_MAX */
    uint8_t  fermata_hold, fermata_rest;  /* beats, 1..ARR_HOLD_MAX, 0..ARR_REST_MAX */
    uint8_t  stagger;                     /* arr_stagger */
    uint8_t  canon_beats;                 /* CANON: each part this many beats after the one below */
    uint16_t knobs;                       /* the spatializer's knobs word: the echo */
    arr_take take[ARR_PARTS];             /* recorded phrases, one a part */
} arrangement;

/*
 * A pattern: one loop of one to eight bars for four tracks, which are the
 * arrangement's parts. A step is a sixteenth note and holds what a take's
 * does: a pitch in gp, ARR_TAKE_REST or ARR_TAKE_TIE. While a player has a
 * pattern (bars is not 0) it plays instead of the hymn's score, round and
 * round; the arrangement's parts, tempo and echo still count, its chain,
 * fermata, stagger and takes do not. It is either a sequence, written note
 * by note, of up to ARR_SEQ_BARS, or a song template worked out
 * (song_template.h).
 *
 * `say` is a lyric for part ARR_SAY_PART, for a template's lead: where a
 * note starts, the word it says + 1 in place of the part's own, or 0. It
 * counts only while the part's SINGS is a word.
 *
 * `lift` makes a part's words and keystrokes louder than a key sings them,
 * which a level (255 at most) cannot: the amplitude x lift / 16, 0 as it is.
 *
 * `swing` makes the off-beat eighths late by so many ticks, 0..ARR_SWING_MAX
 * (4 is a triplet's feel), the sixteenths between them in proportion.
 *
 * `croon` has a part's words held at the note's pitch, instead of falling as
 * spoken, with vibrato of this depth (vp units) growing once the vowel is
 * reached; with ARR_SLIDE each note also slides in, from the note before if
 * it was near and ran into this one, else from a little below.
 */
#define ARR_BAR_STEPS     16
#define ARR_SEQ_BARS      4
#define ARR_SEQ_STEPS     (ARR_SEQ_BARS * ARR_BAR_STEPS)
#define ARR_PATTERN_BARS  8
#define ARR_PATTERN_STEPS (ARR_PATTERN_BARS * ARR_BAR_STEPS)
#define ARR_SAY_PART      3
#define ARR_SWING_MAX     8
#define ARR_SLIDE         0x80
typedef struct {
    uint8_t bars;                             /* 1..ARR_PATTERN_BARS; 0: no pattern */
    uint8_t step[ARR_PARTS][ARR_PATTERN_STEPS];
    uint8_t say[ARR_PATTERN_STEPS];
    uint8_t lift[ARR_PARTS];
    uint8_t croon[ARR_PARTS];
    uint8_t swing;
} arr_pattern;

/* A note a part has reached, for a display: when, how long it sounds (0 if
 * not known: under ORIGINAL timing it lasts until the next), its pitch as
 * written, and whether it was sung (not muted, soloed away or lent). */
#define ARR_TRAIL 8
typedef struct {
    uint32_t at;           /* pl->clock, in ticks, when it was reached */
    uint16_t ticks;
    uint8_t  gp;
    uint8_t  sung;
} arr_mark;

/* A part's place in the score, as the arranger plays it. */
typedef struct {
    vt_params p;           /* the part's running parameters, as the demos keep them */
    int32_t   next;        /* local tick of the part's next note or phrase */
    int32_t   slot_end;    /* local tick where its chain slot ends */
    uint32_t  frac;        /* steps carried over from its last note, over 7 x tempo */
    uint8_t   slot;        /* chain slot */
    uint8_t   note, end;   /* next score byte, and one past the phrase's last */
    uint8_t   done;        /* finished: the chain has ended for it */
    uint8_t   sounding;    /* its last frame is voiced */
    uint8_t   audible;     /* not muted or soloed away, as last seen */
    uint8_t   lent;        /* its tract is lent to a key: it sings nothing */
    uint8_t   say;         /* the word the note being started says + 1; 0 the part's */
    uint8_t   from;        /* the pitch of the note it runs on from; 0 none */
    uint8_t   take;        /* this phrase plays its take: note and end are steps */
    uint8_t   cue_seen;    /* the cue it has played (pl->cue_count) */
    uint8_t   cue_noted;   /* the cue its bar was worked out for */
    int32_t   cue_bar;     /* local tick of the bar where it takes that cue */
    uint8_t   pitch;       /* gp of its last note as written; a word's fade
                              falls away from it, so p.gp will not do */
    uint8_t   trail_next;  /* where the next mark goes in trail[] */
    arr_mark  trail[ARR_TRAIL];  /* its last notes, a ring */
} arr_voice;

/* MIDI clock as it comes in. Kept when an arrangement starts or stops. */
typedef struct {
    uint32_t now;          /* tract samples, from the caller: arr_clock_time() */
    uint32_t last;         /* when the last F8 came */
    uint32_t tick_q8;      /* samples between F8s, smoothed, x 256; 0 not known yet */
    uint16_t pending;      /* F8s the next scan plays */
    uint8_t  sync;         /* arr_sync */
    uint8_t  live;         /* F8s are coming (within ARR_CLOCK_TIMEOUT) */
    uint8_t  seen;         /* an F8 has come before, to measure from */
} arr_midi_clock;

typedef struct {
    arrangement a;         /* what plays; edits take effect from the next scan,
                              except piece and stagger, fixed at the start */
    uint8_t     piece, stagger;
    uint8_t     hold, rest;  /* the fermata phrase_ticks was measured with */
    arr_voice   v[ARR_PARTS];
    uint32_t    clock;     /* ticks since the start */
    uint32_t    acc;       /* the internal clock's remainder */
    uint32_t    rnd;       /* the hymn's random timing, as the demo's */
    uint32_t    notes[ARR_PARTS];  /* notes each part has reached, sung or not */
    uint8_t     first[ARR_PARTS][ARR_PHRASES + 1];  /* each phrase's first score byte */
    uint16_t    phrase_ticks[ARR_PHRASES];          /* the longest part's phrase */
    monks_note  n;         /* scratch: the note being queued */
    arr_midi_clock clk;
    uint8_t     run;       /* started, and not stopped for good */
    uint8_t     paused;    /* MIDI stop: silent, its place kept */
    uint8_t     wait;      /* MIDI start or continue: waiting for the first F8 */
    uint32_t    wait_since;  /* when it began waiting: AUTO gives up after the timeout */
    uint8_t     cue;         /* phrase + 1 to play next, or 0 */
    uint8_t     cue_count;   /* cues given so far */
    /* Set by the caller, kept across starts. ARR_WORD and ARR_TSR parts
     * borrow `singer`'s code (never its tract) to shape their notes, and
     * ARR_TSR parts sing the knobs at `tsr_pot`. Without a singer they sing
     * the vowel. */
    vb_voice      *singer;
    const uint8_t *tsr_pot;
    vb_capture     cap;      /* scratch: the note being sung by a singer */
    /* REC (arr_record): armed, it records the part's next phrase from the
     * keys; done, the take is in a.take[] and `takes` counts up */
    uint8_t     rec_state;   /* ARR_REC_* */
    uint8_t     rec_part;
    uint8_t     rec_gp;      /* the key held, as written; 0 none */
    uint8_t     rec_from;    /* the step it started on */
    uint8_t     takes;       /* takes finished so far */
    int32_t     rec_start;   /* local tick where the recorded phrase began */
    arr_take    rec;         /* the take being recorded */
    /* Set by the caller, kept across starts. Last, so that arr_start() can
     * clear everything before it. */
    arr_pattern pat;         /* a sequence, played instead of the score */
} arr_player;

enum { ARR_REC_OFF, ARR_REC_ARMED, ARR_REC_ON };

/* The piece as written: every part sings it as the demo does, the four
 * phrases in order once, at the piece's own tempo, no stagger. */
void arr_default(arrangement *a, monks_piece piece);

/*
 * Example arrangement n (0..5), for a first start, to show what the
 * arranger does: 0 the hymn as written; 1 the four parts on words (AMEN,
 * OH, LA, YEAH), looping; 2 Seven in canon, two beats apart, looping; 3 the
 * phrases backwards (4 3 2 1), slower, with long fermatas, looping; 4 a
 * quicker one on ROBOT, WOW and HELLO with the tenor muted, looping; 5 phrase
 * 1 alone, looping: a place to try REC. Others give the hymn.
 */
#define ARR_EXAMPLES 6
void arr_example(arrangement *a, unsigned n);

/* The piece's own tempo, in BPM, rounded: the hymn's 86, Seven's 62. */
unsigned arr_native_tempo(monks_piece piece);

/* Keep an arrangement's numbers in their ranges. */
void arr_clamp(arrangement *a);

/* Reset a player: nothing playing, the hymn as written in pl->a, sync AUTO. */
void arr_init(arr_player *pl);

/* Start playing `a` (which may be pl->a) on four tracts, from the
 * beginning. The tracts should be cut or idle; the first notes glide in from
 * wherever they are. The MIDI clock's state is kept. */
void arr_start(arr_player *pl, const arrangement *a, vocal_tract *const tract[ARR_PARTS]);

/* Stopped for good: what a key does for now. */
VB_INLINE void arr_end(arr_player *pl) { pl->run = 0; }

/* The time, in tract samples, as the caller counts them. Call it at least
 * every scan, playing or not; it notices the MIDI clock going away. */
void arr_clock_time(arr_player *pl, uint32_t now);

/* An F8, at `now` tract samples. Call it whether or not anything plays: it
 * keeps the tempo estimate up. */
void arr_clock_in(arr_player *pl, uint32_t now);

/* True while MIDI clock, not the arranger's own, moves the arrangement. */
bool arr_external(const arr_player *pl);

/* The tempo in use, in BPM: the arrangement's, or the MIDI clock's. */
unsigned arr_bpm(const arr_player *pl);

/* MIDI stop: fade every part out and keep the place. */
void arr_pause(arr_player *pl, vocal_tract *const tract[ARR_PARTS]);

/* MIDI start (after arr_start) or continue: wait for the next F8, which
 * plays the tick the arrangement is on. Under sync AUTO, if none comes
 * within ARR_CLOCK_TIMEOUT it goes on on its own clock. */
void arr_continue(arr_player *pl);

/*
 * Keys playing over the arrangement. arr_lend() gives a key a part's tract:
 * a part that is muted, soloed away, finished, or (while stopped) any part,
 * first; otherwise the sounding part whose pitch is nearest `gp` (1/48
 * octave, as the tract's). The tract is cut, and the part sings nothing
 * until arr_return(), after which it comes back in with its next note.
 * Returns the part, or -1 if every part is lent. arr_lend_part() lends a
 * given part, if it is not lent already.
 */
int arr_lend(arr_player *pl, vocal_tract *const tract[ARR_PARTS], unsigned gp);
int arr_lend_part(arr_player *pl, vocal_tract *const tract[ARR_PARTS], int part);
void arr_return(arr_player *pl, int part);

/*
 * Keys that sing a part (vb_set_key_part, and REC): for a part on the
 * hymn's VOWEL or SEVEN, its note shape at the key's pitch on a key's tract,
 * at the part's level and untransposed (a take keeps the key's pitch).
 * _attack lays the note's sounding frames; _hold, called whenever the tract
 * has run dry while the key is down, holds its last sound a little longer;
 * _release fades it. `p` is the key voice's running parameters.
 */
void arr_key_attack(arr_player *pl, int part, int key, vt_params *p, vocal_tract *vt);
void arr_key_hold(const arr_player *pl, int part, const vt_params *p, vocal_tract *vt);
void arr_key_release(const arr_player *pl, int part, vt_params *p, vocal_tract *vt);

/*
 * REC. arr_record(pl, part) arms recording for a part (-1 disarms, and
 * drops a take in progress): when the part next enters a phrase, the keys
 * are recorded for eight beats of it, quantised to sixteenths, while the
 * part itself is silent so a key takes its voice. At that phrase's end the
 * take replaces the part's line in that phrase (a.take[part]), pl->takes
 * counts up, and REC is off again. Ignored under ORIGINAL timing.
 * arr_record_key() gives it a key, at the key's pitch in gp, as it goes down
 * or comes up; one note at a time, the newest wins.
 */
void arr_record(arr_player *pl, int part);   /* ignored under ORIGINAL */
void arr_record_key(arr_player *pl, unsigned gp, bool down);

/*
 * The part's line in `phrase` (0..ARR_PHRASES-1) as ARR_TAKE_STEPS
 * sixteenths, as arr_take holds them: its take if it has one for that
 * phrase, otherwise the score's notes (pitch as written, a beat or half a
 * beat long; the held note at the phrase's end counts as a beat).
 */
void arr_phrase_steps(const arrangement *a, int part, unsigned phrase, uint8_t step[ARR_TAKE_STEPS]);

/*
 * Step entry (the Parts page with REC on): the note at `position` (phrase x
 * ARR_TAKE_STEPS + step) of the part's line becomes `gp`. The part's take
 * moves to that phrase first if it is elsewhere, starting from the line as
 * it sings now. A note keeps its length; on a rest a note a beat long starts
 * there, as far as the next note. Returns the position of the part's next
 * note in the phrase, or `position` if there is none.
 */
#define ARR_POSITIONS (ARR_PHRASES * ARR_TAKE_STEPS)
unsigned arr_edit_note(arrangement *a, int part, unsigned position, unsigned gp);

/*
 * An empty sequence of two bars, its four tracks on voices of their own (DOO,
 * the hymn's vowel, LA and YEAH), spread left to right, at 100 BPM.
 * arr_pattern_clamp() keeps one in range. arr_pattern_empty() is true while
 * no track has a note.
 */
void arr_sequence_default(arrangement *a, arr_pattern *pat);
void arr_pattern_clamp(arr_pattern *pat);
bool arr_pattern_empty(const arr_pattern *pat);

/*
 * Write a note of `length` steps at step `at` of a track (or silence, if gp
 * is ARR_TAKE_REST), over whatever is there; what is left of a note it cuts
 * into goes silent, and the loop's end cuts it short. Returns the step after
 * it, which at the loop's end is 0.
 */
unsigned arr_pattern_write(arr_pattern *pat, unsigned track, unsigned at, unsigned gp, unsigned length);

/* How far into its loop the pattern playing is, in ticks (ARR_STEP_TICKS a
 * step, the swing taken out), or -1 if none plays. */
int32_t arr_pattern_tick(const arr_player *pl);

/* Play `phrase` (0..ARR_PHRASES-1) once from the next bar (ARR_BAR_TICKS,
 * counted from the start), cutting off what plays; then the chain carries
 * on with the slot after the one that was cut off. Each part counts bars in
 * its own time, so a canon keeps its offsets. A later cue replaces one not
 * yet taken. */
void arr_cue(arr_player *pl, unsigned phrase);

/* MIDI song position: move to `tick` (ARR_SPP_TICKS a step). Notes that
 * would have started before it stay silent; each part comes in with its
 * next note. */
void arr_locate(arr_player *pl, uint32_t tick);

/*
 * Run the internal clock for `samples` tract samples (the scan's 40) at the
 * arrangement's tempo, and queue whatever falls due. Returns false once the
 * chain has ended and every tract has played its last frame.
 */
bool arr_scan(arr_player *pl, vocal_tract *const tract[ARR_PARTS], unsigned samples);

/* Ticks of the clock so far. */
VB_INLINE uint32_t arr_clock(const arr_player *pl) { return pl->clock; }

#ifdef __cplusplus
}
#endif

#endif
