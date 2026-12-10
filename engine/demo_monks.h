/*
 * The singing monks: a port of "Singing Demo v1.0" by Chip Gracey,
 * Copyright (c) 2006 Parallax, Inc., released under the MIT License (full
 * notice in demo_monks.c). Four vocal tracts sing a 16th-century hymn in
 * four parts, bass, tenor, alto and soprano, each on a vowel of its own.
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
 * long notes. The one difference is that the
 * Spin noticed a free slot within microseconds and this notices it at the
 * next call, so such a gap can come out up to one call interval longer.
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

extern const uint8_t *const monks_part[MONKS_PARTS];
extern const uint8_t monks_volume[MONKS_PARTS];
extern const uint8_t monks_vibrato_rate[MONKS_PARTS];
extern const uint8_t monks_formants[MONKS_PARTS][4]; /* f1..f4, 19.53 Hz units */

#define MONKS_NOTE_FRAMES    4      /* the most go() calls one advance() makes */

typedef struct {
    vt_params p[MONKS_PARTS];        /* each part's parameters, as the Spin vt[] */
    int16_t   at[MONKS_PARTS];       /* next note of each part; -1 when finished */
    uint32_t  rnd;                   /* the Spin's rnd variable */
    uint8_t   turn;                  /* the part being advanced, or next to be */
    /* the frames of the turn's note not yet queued: the Spin blocked in go() */
    uint8_t   pending, pending_next;
    uint16_t  pending_time[MONKS_NOTE_FRAMES];
    vt_params pending_p[MONKS_NOTE_FRAMES];
    uint32_t  frames[MONKS_PARTS];   /* frames queued per part so far */
} monks;

/* Start the demo on four tracts: attenuation and pace as the Spin sets them,
 * and each part's first frame queued. The tracts should be freshly reset
 * (vt_init) or at least idle. */
void monks_start(monks *m, vocal_tract *const tract[MONKS_PARTS]);

/* Queue whatever fits. Call it often enough that no tract runs dry: every
 * 2 ms is ample. Returns false once every part has ended and every tract
 * has played its last frame. */
bool monks_scan(monks *m, vocal_tract *const tract[MONKS_PARTS]);

/* The Spin's ?var (random forward), exposed for the tests. */
uint32_t monks_random(uint32_t x);

#ifdef __cplusplus
}
#endif

#endif
