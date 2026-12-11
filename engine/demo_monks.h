/*
 * The singing monks: ports of "Singing Demo v1.0" and "Singing Demo (Seven)
 * v1.0" by Chip Gracey, Copyright (c) 2006 Parallax, Inc., released under the
 * MIT License (full notice in demo_monks.c). Four vocal tracts sing a
 * 16th-century hymn in four parts, bass, tenor, alto and soprano: in the
 * first each part holds a vowel of its own; in Seven every note is the word
 * "seven", the phrase Chip tuned the vocal tract on.
 *
 * This is the demo's own control logic: it queues frames into four tracts
 * exactly as the Spin code's start() and advance() do, so the tracts play
 * it live. The score is in demo_monks_score.c, generated from the Spin file
 * by tools/monks_ref.py, which also writes the golden frame list in
 * tests/golden/monks.txt.
 *
 * The Spin loop blocked inside go() whenever a tract already held eight
 * frames. monks_scan() keeps the frames of the note being advanced and
 * stops at the same go(), carrying on from there at the next call. So the
 * parts take their turns in the same order, the random timing draws come
 * out the same, and a part runs dry exactly where the Spin let it: near the
 * end the bass's half notes run out while the loop waits on the tenor's
 * long notes. In Seven, whose notes are 18 frames each, the loop waits on
 * one part most of the time while the others run dry, so the four parts
 * come out staggered (about 75 s instead of 40): that is how the original
 * sounded too. The Spin retried a blocked go() within microseconds, so call
 * monks_scan() again as soon as monks_blocked() turns false; the instrument
 * does so after every sample.
 */
#ifndef DEMO_MONKS_H
#define DEMO_MONKS_H

#include "vocal_tract.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MONKS_PARTS          4      /* bass, tenor, alto, soprano */

/* From SingingDemo.spin (tools/monks_ref.py checks these against it). */
#define MONKS_SHIFT          (-24)  /* pitch shift in 1/48 octave: half an octave down */
#define MONKS_VIBRATO_DEPTH  4
#define MONKS_ATTENUATION    1
#define MONKS_KNOBS          0x1B0  /* %000_110_110_000: cross and parallel echo 6 */
#define MONKS_ANGLE_STEP     0x5555 /* bass hard left ... soprano hard right */
#define MONKS_BUFFER         0x1000 /* longs of echo buffer, as the Verbalizer's */

/* From SingingDemoSeven.spin, which has the same score, knobs and buffer. */
#define SEVEN_SHIFT          (-24)
#define SEVEN_VIBRATO_DEPTH  1
#define SEVEN_VIBRATO_RATE   55     /* + SEVEN_VIBRATO_STEP per part */
#define SEVEN_VIBRATO_STEP   4
#define SEVEN_NORMAL_PACE    100    /* percent: a note is one "seven" */
#define SEVEN_HALF_PACE      200    /* a half note, twice as fast */
#define SEVEN_PAUSE_PACE     50     /* a held note, twice as slow ... */
#define SEVEN_PAUSE_TIME     1000   /* ... then this many steps (at that pace) of rest */

typedef enum {
    MONKS_HYMN,   /* SingingDemo.spin: vowels */
    MONKS_SEVEN   /* SingingDemoSeven.spin: "seven" */
} monks_piece;

extern const uint8_t *const monks_part[MONKS_PARTS];
extern const uint8_t monks_volume[MONKS_PARTS];
extern const uint8_t monks_vibrato_rate[MONKS_PARTS];
extern const uint8_t monks_formants[MONKS_PARTS][4]; /* f1..f4, 19.53 Hz units */
extern const uint8_t seven_hivol[MONKS_PARTS];
extern const uint8_t seven_lowvol[MONKS_PARTS];
extern const uint16_t seven_angle[MONKS_PARTS];

/* For the arranger (engine/arrange.h); tools/monks_ref.py checks these. */
#define MONKS_MAX_NOTES      35     /* the longest part's score bytes, its closing 0 too */
#define MONKS_TICKS_PER_BEAT 24
#define MONKS_BEAT_STEPS     1000   /* a plain hymn note, 700 us steps */
#define SEVEN_BEAT_STEPS     1375   /* one "seven" at pace 100 */

/* Where each note started when the Propeller played the piece (each score
 * byte, the closing 0 too): ticks at the piece's own tempo, [piece][part]. */
extern const uint16_t monks_onset[2][MONKS_PARTS][MONKS_MAX_NOTES];

#define MONKS_NOTE_FRAMES    19     /* the most go() calls one advance() makes */

/* One note's frames, as a demo shapes it: what its go() calls queue. Times
 * are in 700 us steps before the pace; frames from `rest_from` on are the
 * silence after a held note (count if there is none). */
typedef struct {
    vt_params p[MONKS_NOTE_FRAMES];
    uint16_t  time[MONKS_NOTE_FRAMES];
    uint8_t   count, rest_from;
    uint8_t   pace;                  /* percent: Seven's set_pace for this note */
} monks_note;

/*
 * Shape one note of a part, from its score byte (monks_part[part][i]), into
 * `out`. `p` is the part's running parameters, which the note changes, as
 * the Spin's vt[] did. The hymn's notes are its vowels; `rnd` is the Spin's
 * random variable, which a normal note draws on. Seven's are the word
 * "seven". A 0 byte (the end) gives the hymn's closing fade, and nothing
 * for Seven. Each sets the part's own vowel or vibrato too, so a part can
 * change from one to the other; the demos never do, and sound as before.
 */
void monks_hymn_note(vt_params *p, int part, unsigned note, uint32_t *rnd, monks_note *out);
void monks_seven_note(vt_params *p, int part, unsigned note, monks_note *out);

typedef struct {
    uint8_t   piece;                 /* monks_piece */
    vt_params p[MONKS_PARTS];        /* each part's parameters, as the Spin vt[] */
    int16_t   at[MONKS_PARTS];       /* next note of each part; -1 when finished */
    uint32_t  rnd;                   /* the Spin's rnd variable */
    uint8_t   turn;                  /* the part being advanced, or next to be */
    /* the frames of the turn's note not yet queued: the Spin blocked in go() */
    monks_note pending;
    uint8_t   pending_next;
    uint32_t  frames[MONKS_PARTS];   /* frames queued per part so far */
} monks;

/* Start a piece on four tracts: attenuation and pace as its Spin sets them,
 * and for the hymn each part's first frame queued. The tracts should be
 * freshly reset (vt_init) or at least idle. */
void monks_start(monks *m, vocal_tract *const tract[MONKS_PARTS], monks_piece piece);

/* Where the piece places each part: the spatializer's angle. */
uint16_t monks_angle(monks_piece piece, int part);

/* Queue whatever fits. Call it often enough that no tract runs dry: every
 * 2 ms is ample. Returns false once every part has ended and every tract
 * has played its last frame. */
bool monks_scan(monks *m, vocal_tract *const tract[MONKS_PARTS]);

/* True while a go() is blocked on a tract that is still full. */
VB_INLINE bool monks_blocked(const monks *m, vocal_tract *const tract[MONKS_PARTS])
{
    return m->pending.count && vt_full(tract[m->turn]);
}

/* The Spin's ?var (random forward), exposed for the tests. */
uint32_t monks_random(uint32_t x);

#ifdef __cplusplus
}
#endif

#endif
