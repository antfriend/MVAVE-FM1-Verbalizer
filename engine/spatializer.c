/*
 * Stereo spatializer.
 *
 * A C port of "Stereo Spatializer v1.0" by Chip Gracey, Copyright (c) 2006
 * Parallax, Inc. (StereoSpatializer.spin, 26 October 2006), which carries
 * these terms:
 *
 * TERMS OF USE: MIT License
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Porting notes
 * -------------
 * As in vocal_tract.c, all state is uint32_t so that it wraps exactly as the
 * Propeller's registers do, and comments quote the original's section names.
 * tools/pasm_ref.py runs the original assembly; tests/golden/sp_*.vss are
 * checked against it sample for sample.
 *
 * Left out, because they only drive the Propeller's pins: the dither noise
 * generators and the delta-modulation duty outputs (frqa/frqb). They never
 * reach the `samples` long, which is the output here.
 *
 * The original's buffer is longs holding the left sample in the top word and
 * the right in the bottom one; here each long is two halfwords, [2k] right
 * and [2k + 1] left, so the layout does not depend on byte order.
 *
 * The original's test-and-shift sequences are written without branches: on
 * the FM-1 a data-dependent branch costs more than the arithmetic around it.
 */
#include "spatializer.h"

#include "vt_tables.h"

#define SAR(v, n) ((uint32_t)((int32_t)(v) >> (n)))

/* 0 or 0xFFFFFFFF, for branch-free selects. */
#define MASK(cond) (0u - (uint32_t)(cond))

VB_COLD_CODE void sp_init(spatializer *sp, uint16_t *buffer, unsigned size)
{
    if (size < SP_SIZE_MIN)
        size = SP_SIZE_MIN;
    if (size > SP_SIZE_MAX)
        size = SP_SIZE_MAX;
    vb_fill(sp, 0, sizeof *sp);
    vb_fill(buffer, 0, (size_t)size * 2u * sizeof *buffer);
    sp->buffer = buffer;
    sp->size = size;
    sp->clamp = (size - 16u) << 8; /* "compute buffer clamp" */
}

VB_COLD_CODE void sp_set_clean(spatializer *sp, bool on)
{
    sp->clean = on;
}

VB_COLD_CODE void sp_jump(spatializer *sp)
{
    int i;

    for (i = 0; i < SP_INPUTS; i++) {
        sp->angle_now[i] = sp->angle[i];
        sp->depth_now[i] = (uint32_t)sp->depth[i] << 15;
        sp->veloc[i] = 0;
    }
}

/* Add the top 16 bits of `value` into a buffer word. */
VB_INLINE void sum_word(const spatializer *sp, uint16_t *word, uint32_t value)
{
    if (sp->clean) {
        int32_t s = (int32_t)(int16_t)*word + (int32_t)(int16_t)(value >> 16);

        if (s > 32767)
            s = 32767;
        if (s < -32768)
            s = -32768;
        *word = (uint16_t)s;
    } else {
        *word = (uint16_t)(*word + (value >> 16));
    }
}

/*
 * ":channel" - turn the log-form sample back into a signed value and sum it
 * into one buffer channel at `place` (ear sine + depth, in 1/256 samples),
 * split between two neighbouring samples by the fraction of `place`.
 * `ch` is 1 for left, 0 for right.
 */
VB_INLINE void sum_channel(spatializer *sp, uint32_t lx, uint32_t sign_mask,
                           uint32_t place, unsigned ch)
{
    uint32_t off, next, r, v, whole, frac, t, t3;

    /* "compute buffer offset for sample summing" */
    off = SAR(place, 8) + 8u + sp->pos;
    if (off >= sp->size)
        off -= sp->size;
    next = off + 1u == sp->size ? 0u : off + 1u;

    /* "use fractional log to lookup antilog", shifted down by the whole log */
    r = (lx << 5) | (lx >> 27);
    whole = r & 31u;
    v = (((uint32_t)vt_antilog_table[r >> 21] << 15) | 0x80000000u) >> (31u - whole);
    v = (v ^ sign_mask) - sign_mask; /* "restore sign" */

    t3 = v; /* "get whole sample" */

    /* "compute fractional sample for precise inter-sample summation":
     * an 8-step shift-add multiply of the sample by the fraction */
    frac = SAR(v, 8) << 7;
    t = place & 0xFFu;
    t = (t >> 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));
    t = SAR(t, 1) + (frac & MASK(t & 1u));

    t3 -= t; /* "get whole-minus-fractional sample" */
    sum_word(sp, &sp->buffer[2u * off + ch], t3);
    sum_word(sp, &sp->buffer[2u * next + ch], t);
}

VB_CODE uint32_t sp_tick(spatializer *sp, const int32_t in[SP_INPUTS])
{
    uint32_t knobs = sp->knobs;
    uint32_t decay, pecho, xecho, out, left, right, lx, rx;
    uint16_t *pair;
    int i;

    /* "get knob settings" */
    decay = knobs & 7u;
    pecho = (0u - (knobs >> 3)) & 7u;
    if (!pecho)
        pecho = 8;
    xecho = (0u - (knobs >> 6)) & 7u;
    if (!xecho)
        xecho = 8;

    for (i = 0; i < SP_INPUTS; i++) {
        uint32_t x = (uint32_t)in[i];
        uint32_t sign_mask = MASK(x >> 31);
        uint32_t whole, s, a, target, diff, d, v, dep, ang, t;

        /* The angle and depth chases come first here (the original does them
         * after the log conversion; neither depends on the sample), so that a
         * silent input can stop after them: its log form is 0, the ear
         * attenuation (at least $400) keeps it 0, and the antilog of 0 sums 0
         * into both buffer words. Settled tracts output exactly 0. */

        /* "Process angle": chase the target by at most $20 per sample */
        a = sp->angle_now[i];
        target = sp->angle[i];
        diff = target - a;
        diff = (diff ^ MASK(diff >> 31)) - MASK(diff >> 31);
        if (diff > 0x20u)
            diff = 0x20u;
        a = target < a ? a - diff : a + diff;
        sp->angle_now[i] = a;

        /* "Process depth": damped chase of the target */
        d = sp->depth_now[i];
        v = sp->veloc[i] + SAR(((uint32_t)sp->depth[i] << 15) - d, 19);
        d += v;
        d &= ~MASK(d >> 31); /* "insure current depth doesn't go negative" */
        sp->depth_now[i] = d;
        sp->veloc[i] = v - SAR(v, 8);

        if (x == 0)
            continue;

        /* "Get sample into log form": msb-justify, tracking the exponent */
        x = (x ^ sign_mask) - sign_mask;
        s = (uint32_t)((x >> 16) == 0) << 4;
        x <<= s;
        whole = s ^ 16u;
        s = (uint32_t)((x >> 24) == 0) << 3;
        x <<= s;
        whole |= s ^ 8u;
        s = (uint32_t)((x >> 28) == 0) << 2;
        x <<= s;
        whole |= s ^ 4u;
        s = (uint32_t)((x >> 30) == 0) << 1;
        x <<= s;
        whole |= s ^ 2u;
        s = (uint32_t)((x >> 31) == 0);
        x <<= s;
        whole |= s ^ 1u;
        x <<= 1;
        lx = (whole << 27) | ((uint32_t)sp_log_table[x >> 21] << 11);

        /* sine of the angle within quadrants 1|4; a stays in 0..65535 */
        a >>= 16 - 12;
        t = MASK(a < 0x800u);
        a = ((a - 0x800u) ^ t) - t;
        ang = vt_sine_table[a];
        ang = (ang ^ t) - t;

        dep = d >> (19 - 16);
        t = dep << decay; /* "attenuate sample by depth and decay rate" */
        lx = lx < t ? 0u : lx - t;
        dep >>= 16 - 8;
        if (dep > sp->clamp)
            dep = sp->clamp;

        /* "Compute left and right samples with unique ear attenuations" */
        rx = lx;
        ang <<= 10;
        t = 0x04000000u + ang;
        lx = lx < t ? 0u : lx - t;
        t = 0x04000000u - ang;
        rx = rx < t ? 0u : rx - t;

        /* ear sine * 7/8 as a signed 3.8 sample offset */
        ang -= SAR(ang, 3);
        ang = SAR(ang, 10 + 5);

        sum_channel(sp, lx, sign_mask, ang + dep, 1);
        sum_channel(sp, rx, sign_mask, (0u - ang) + dep, 0);
    }

    /* "Read output samples from buffer and write echoes back" */
    pair = &sp->buffer[2u * sp->pos];
    out = ((uint32_t)pair[1] << 16) | pair[0];
    sp->pos = sp->pos + 1u == sp->size ? 0u : sp->pos + 1u;

    left = out & 0xFFFF0000u;
    right = out << 16;
    lx = SAR(left, pecho) + SAR(right, xecho);
    rx = SAR(right, pecho) + SAR(left, xecho);
    if (sp->clean) {
        /* round the top word towards zero, not down, so echoes reach 0 */
        lx += 0xFFFFu & MASK(lx >> 31);
        rx += 0xFFFFu & MASK(rx >> 31);
    }
    pair[1] = (uint16_t)(lx >> 16);
    pair[0] = (uint16_t)(rx >> 16);
    return out;
}
