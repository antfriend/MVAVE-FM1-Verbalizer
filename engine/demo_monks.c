/*
 * The singing monks.
 *
 * A C port of "Singing Demo v1.0" by Chip Gracey, Copyright (c) 2006
 * Parallax, Inc. (SingingDemo.spin; reference/monks), which carries these
 * terms:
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
 * The comments below quote the Spin each piece comes from.
 */
#include "demo_monks.h"

#define PAUSE_NOTE 1u   /* the Spin's pausenote */
#define HALF_NOTE  2u   /* the Spin's halfnote */

/* x ~> n: arithmetic shift right, written so it does not depend on how the
 * compiler shifts negative numbers. */
VB_COLD_CODE static int32_t sar(uint32_t x, unsigned n)
{
    int32_t top = (int32_t)(x >> n);

    return (x & 0x80000000u) ? top - (int32_t)(1u << (32 - n)) : top;
}

/* ?var, from the Spin interpreter (interpreter.src, :rnd): at least 1, then
 * 32 shifts right, each feeding in the parity of x & %10111 at the top. */
VB_COLD_CODE uint32_t monks_random(uint32_t x)
{
    int i;

    if (x == 0)
        x = 1;
    for (i = 0; i < 32; i++) {
        uint32_t t = x & 0x17u;

        t ^= t >> 4;
        t ^= t >> 2;
        t ^= t >> 1;
        x = (x >> 1) | ((t & 1u) << 31);
    }
    return x;
}

VB_COLD_CODE static int32_t next_random(monks *m)
{
    m->rnd = monks_random(m->rnd);
    return (int32_t)m->rnd;
}

/* go(tract, time): the parameters as they are now, queued when there is
 * room (see flush) */
VB_COLD_CODE static void go(monks *m, vocal_tract *vt, int part, int32_t time)
{
    (void)vt;
    m->pending_time[m->pending] = (uint16_t)time;
    vb_copy(&m->pending_p[m->pending], &m->p[part], sizeof m->p[part]);
    m->pending++;
}

/* Queue the turn's waiting frames while the tract has fewer than eight, as
 * go() did. Returns false where the Spin would still be waiting. */
VB_COLD_CODE static bool flush(monks *m, vocal_tract *vt)
{
    while (m->pending_next < m->pending) {
        if (vt_full(vt))
            return false;
        (void)vt_go(vt, &m->pending_p[m->pending_next], m->pending_time[m->pending_next]);
        m->pending_next++;
        m->frames[m->turn]++;
    }
    m->pending = m->pending_next = 0;
    return true;
}

/* PRI advance(tract) */
VB_COLD_CODE static void advance(monks *m, vocal_tract *vt, int part)
{
    vt_params *p = &m->p[part];
    uint8_t vol = monks_volume[part];
    unsigned note = monks_part[part][m->at[part]++];

    if (note) {
        p->gp = (uint8_t)((int)(note & 0xFCu) + MONKS_SHIFT);
        if (note & PAUSE_NOTE) {
            p->ga = vol;
            go(m, vt, part, 200);
            go(m, vt, part, 1000);
            p->ga = 0;
            go(m, vt, part, 500);
            go(m, vt, part, 750);
        } else if (note & HALF_NOTE) {
            p->ga = vol;
            go(m, vt, part, 200);
            go(m, vt, part, 50);
            go(m, vt, part, 200);
            go(m, vt, part, 50);
        } else {
            int32_t time = 200;

            if (!p->ga) {
                go(m, vt, part, 2);
                time = 500;
            }
            p->ga = vol;
            go(m, vt, part, time);
            go(m, vt, part, 1000 - time + sar((uint32_t)next_random(m), 27));
        }
    } else {
        p->ga = 0;
        go(m, vt, part, 200);
        go(m, vt, part, 2000);
        m->at[part] = -1;
    }
}

VB_COLD_CODE void monks_start(monks *m, vocal_tract *const tract[MONKS_PARTS])
{
    int i;

    vb_fill(m, 0, sizeof *m);
    for (i = 0; i < MONKS_PARTS; i++) {
        vt_set_attenuation(tract[i], MONKS_ATTENUATION);
        vt_set_pace(tract[i], 100);
        m->p[i].f1 = monks_formants[i][0];
        m->p[i].f2 = monks_formants[i][1];
        m->p[i].f3 = monks_formants[i][2];
        m->p[i].f4 = monks_formants[i][3];
    }
    /* set vibrato, then slide to the formants while silent, with randomised
     * start times: go(i, 1000 + ?rnd ~> 24) */
    for (i = 0; i < MONKS_PARTS; i++) {
        m->p[i].vp = MONKS_VIBRATO_DEPTH;
        m->p[i].vr = monks_vibrato_rate[i];
        m->turn = (uint8_t)i;
        go(m, tract[i], i, 1000 + sar((uint32_t)next_random(m), 24));
        (void)flush(m, tract[i]);
    }
    m->turn = 0;
}

VB_COLD_CODE bool monks_scan(monks *m, vocal_tract *const tract[MONKS_PARTS])
{
    int i, waiting = 0;

    /* repeat: advance(0) .. advance(3), stopping wherever go() would block.
     * Ended parts return at once, as in the Spin. */
    for (;;) {
        int part = m->turn;

        if (m->pending) {
            /* this part's note was blocked in go(): finish it, then move on */
            waiting = 0;
            if (!flush(m, tract[part]))
                break;
        } else if (m->at[part] < 0) {
            if (++waiting == MONKS_PARTS)
                break;            /* every part has ended */
        } else {
            waiting = 0;
            advance(m, tract[part], part);
            if (!flush(m, tract[part]))
                break;
        }
        m->turn = (uint8_t)((part + 1) & (MONKS_PARTS - 1));
    }
    for (i = 0; i < MONKS_PARTS; i++) {
        if (m->at[i] >= 0 || !vt_empty(tract[i]))
            return true;
    }
    return false;
}
