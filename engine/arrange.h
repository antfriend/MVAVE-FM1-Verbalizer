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
 * The arranger only queues frames into four tracts. engine/verbalizer.c
 * runs it in the instrument's scan, every 2 ms, which is the clock's
 * resolution. Nothing here is per sample. Integer arithmetic only.
 */
#ifndef ARRANGE_H
#define ARRANGE_H

#include "demo_monks.h"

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

typedef enum { ARR_VOWEL, ARR_SEVEN } arr_singer;
typedef enum { ARR_STAGGER_OFF, ARR_STAGGER_ORIGINAL, ARR_STAGGER_CANON } arr_stagger;

typedef struct {
    uint8_t  sings;        /* arr_singer */
    int8_t   transpose;    /* semitones, -24..24 */
    uint8_t  level;        /* 0..255 scales the part's loudness; 255 as written */
    uint8_t  mute, solo;   /* any solo silences the parts without one */
    uint16_t angle;        /* the spatializer's: 0 left, 0xFFFF right */
} arr_part;

/* About 50 bytes: small enough to keep several in flash (step 4). */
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
} arrangement;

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
} arr_voice;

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
} arr_player;

/* The piece as written: every part sings it as the demo does, the four
 * phrases in order once, at the piece's own tempo, no stagger. */
void arr_default(arrangement *a, monks_piece piece);

/* The piece's own tempo, in BPM, rounded: the hymn's 86, Seven's 62. */
unsigned arr_native_tempo(monks_piece piece);

/* Keep an arrangement's numbers in their ranges. */
void arr_clamp(arrangement *a);

/* Start playing `a` on four tracts, from the beginning. The tracts should be
 * cut or idle; the first notes glide in from wherever they are. */
void arr_start(arr_player *pl, const arrangement *a, vocal_tract *const tract[ARR_PARTS]);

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
