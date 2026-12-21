/*
 * Stereo spatializer: a bit-exact C port of Chip Gracey's StereoSpatializer
 * (Parallax, 2006), the stage that spread the original Verbalizer's four
 * voices across a stereo field.
 *
 * Four mono inputs, each with an angle (left..right) and a depth (near..far),
 * are summed into a stereo delay buffer:
 *
 *  - Angle: a level difference of up to 6 dB between the ears (3 dB down at
 *    the centre) and a delay of up to 7 samples either side of the centre of
 *    the head (700 us ear to ear at 20 kHz). The spatializer's own angle
 *    chases the target by 32 units per sample, so moving a voice never jumps.
 *  - Depth: a logarithmic level decay and a delay of depth / 16 samples, with
 *    1/256-sample resolution. The depth chases its target with a damped
 *    spring, so moving it bends the pitch (doppler).
 *  - knobs, %NNN_XXX_PPP_DDD: dither (NNN, only for the Propeller's pin
 *    output, unused here), cross echo (XXX), parallel echo (PPP) and the
 *    depth decay rate (DDD). Each echo field sets a shift: 0 is 8 (almost
 *    silent), 1..7 are 7..1. Echoes come round once per buffer length.
 *
 * It runs at the tract's 20 kHz. The output is 16 bits per channel, the top
 * 16 bits of the inputs' scale. Like the original, sums in the buffer wrap
 * at 16 bits, and a dying echo stops at -1 or -2 instead of 0 (an arithmetic
 * shift of a negative number never reaches 0). sp_set_clean() changes both.
 *
 * The buffer belongs to the caller: 2 * size halfwords, zeroed by sp_init().
 * The original allowed 16 to 4096 longs; the Verbalizer used 4096 (204 ms of
 * depth delay and echo).
 */
#ifndef SPATIALIZER_H
#define SPATIALIZER_H

#include <stdbool.h>
#include <stdint.h>

#include "vb_platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SP_INPUTS      4
#define SP_SIZE_MIN    16
#define SP_SIZE_MAX    4096

#define SP_ANGLE_LEFT   0
#define SP_ANGLE_CENTRE 32768
#define SP_ANGLE_RIGHT  65535

/* Propeller ROM log table ($C000): round(log2(1 + i/2048) * 65536). A
 * constant (sp_log_table.c), or with VT_TABLES_IN_RAM built at start-up by
 * vt_tables_init() (vt_tables_gen.c), which sp_init() calls. */
#ifdef VT_TABLES_IN_RAM
extern uint16_t sp_log_table[2048];
#else
extern const uint16_t sp_log_table[2048];
#endif

/* Where an input currently sits, worked out from its angle and depth. */
typedef struct {
    uint32_t depth;     /* attenuation by depth, before the decay rate */
    uint32_t ear[2];    /* [0] right, [1] left: ear attenuation, log units */
    uint32_t step[2];   /* whole samples ahead in the buffer, 1..size - 1 */
    uint32_t frac[2];   /* and the fraction, in 1/256 */
} sp_place;

typedef struct {
    /* Targets: write these at any time; the spatializer glides to them. */
    uint16_t angle[SP_INPUTS];  /* 0 left .. 32768 centre .. 65535 right */
    uint16_t depth[SP_INPUTS];  /* 0 near .. 65535 far */
    uint16_t knobs;             /* %NNN_XXX_PPP_DDD */

    /* Internal state. */
    uint32_t angle_now[SP_INPUTS];
    uint32_t depth_now[SP_INPUTS];  /* depth << 15 when settled */
    uint32_t veloc[SP_INPUTS];
    uint16_t *buffer;               /* [2k] right, [2k + 1] left */
    uint32_t size;                  /* in stereo pairs (the original's longs) */
    uint32_t clamp;                 /* largest depth offset, 1/256 samples */
    uint32_t pos;                   /* read position, in pairs */
    sp_place place[SP_INPUTS];
    uint8_t  placed[SP_INPUTS];     /* place[] matches the current angle and depth */
    uint8_t  clean;
} spatializer;

/*
 * Start with every angle, depth and the knobs at 0 (all inputs hard left and
 * near, no echo) and the buffer cleared. `size` is in stereo pairs,
 * SP_SIZE_MIN..SP_SIZE_MAX; `buffer` must hold 2 * size halfwords.
 */
void sp_init(spatializer *sp, uint16_t *buffer, unsigned size);

/*
 * false (the default) is the original, bit for bit. true clips the sums in
 * the buffer instead of wrapping them, and rounds the echoes towards zero so
 * that they die away to exactly 0. Until something overflows or an echo
 * fades out, the two sound the same.
 */
void sp_set_clean(spatializer *sp, bool on);

/* Move every input to its target angle and depth at once, without gliding
 * (not something the original could do; for start-up). */
void sp_jump(spatializer *sp);

/*
 * One 20 kHz sample period: take one sample from each input (full-scale
 * 32-bit; 0 for an unused input) and return the output pair, left in the top
 * 16 bits and right in the bottom 16, as the original's `samples` long.
 */
uint32_t sp_tick(spatializer *sp, const int32_t in[SP_INPUTS]);

#ifdef __cplusplus
}
#endif

#endif
