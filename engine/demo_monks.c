/*
 * The singing monks.
 *
 * A C port of "Singing Demo v1.0" and "Singing Demo (Seven) v1.0" by Chip
 * Gracey, Copyright (c) 2006 Parallax, Inc. (SingingDemo.spin and
 * SingingDemoSeven.spin; reference/monks and reference/seven), which carry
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

VB_COLD_CODE static int32_t next_random(uint32_t *rnd)
{
    *rnd = monks_random(*rnd);
    return (int32_t)*rnd;
}

/* go(tract, time): the parameters as they are now, kept in the note until
 * there is room to queue them (see flush) */
VB_COLD_CODE static void go(monks_note *n, const vt_params *p, int32_t time)
{
    n->time[n->count] = (uint16_t)time;
    vb_copy(&n->p[n->count], p, sizeof *p);
    n->count++;
}

/* Queue the turn's waiting frames while the tract has fewer than eight, as
 * go() did. Returns false where the Spin would still be waiting. */
VB_COLD_CODE static bool flush(monks *m, vocal_tract *vt)
{
    while (m->pending_next < m->pending.count) {
        if (vt_full(vt))
            return false;
        (void)vt_go(vt, &m->pending.p[m->pending_next], m->pending.time[m->pending_next]);
        m->pending_next++;
        m->frames[m->turn]++;
    }
    m->pending.count = m->pending_next = 0;
    return true;
}

/* The hymn's part setup, as its start() leaves it: the part's vowel and
 * vibrato, and nothing else sounding. Set again on every note, which in the
 * hymn itself changes nothing. */
VB_COLD_CODE static void hymn_voice(vt_params *p, int part)
{
    p->aa = 0;
    p->vp = MONKS_VIBRATO_DEPTH;
    p->vr = monks_vibrato_rate[part];
    p->f1 = monks_formants[part][0];
    p->f2 = monks_formants[part][1];
    p->f3 = monks_formants[part][2];
    p->f4 = monks_formants[part][3];
    p->na = p->nf = p->fa = p->ff = 0;
}

/* PRI advance(tract), one note */
VB_COLD_CODE void monks_hymn_note(vt_params *p, int part, unsigned note, uint32_t *rnd, monks_note *n)
{
    uint8_t vol = monks_volume[part];

    n->count = 0;
    n->pace = 100;
    hymn_voice(p, part);
    if (note) {
        p->gp = (uint8_t)((int)(note & 0xFCu) + MONKS_SHIFT);
        if (note & PAUSE_NOTE) {
            p->ga = vol;
            go(n, p, 200);
            go(n, p, 1000);
            p->ga = 0;
            go(n, p, 500);
            go(n, p, 750);
            n->rest_from = 2;
            return;
        } else if (note & HALF_NOTE) {
            p->ga = vol;
            go(n, p, 200);
            go(n, p, 50);
            go(n, p, 200);
            go(n, p, 50);
        } else {
            int32_t time = 200;

            if (!p->ga) {
                go(n, p, 2);
                time = 500;
            }
            p->ga = vol;
            go(n, p, time);
            go(n, p, 1000 - time + sar((uint32_t)next_random(rnd), 27));
        }
    } else {
        p->ga = 0;
        go(n, p, 200);
        go(n, p, 2000);
    }
    n->rest_from = n->count;
}

/* PRI advance(tract) */
VB_COLD_CODE static void advance(monks *m, vocal_tract *vt, int part)
{
    unsigned note = monks_part[part][m->at[part]++];

    (void)vt;
    monks_hymn_note(&m->p[part], part, note, &m->rnd, &m->pending);
    if (!note)
        m->at[part] = -1;
}

/* Seven: PRI set_formants, which scales them up for the higher parts */
VB_COLD_CODE static void seven_formants(vt_params *p, int part, unsigned f1, unsigned f2,
                                        unsigned f3, unsigned f4)
{
    unsigned d = 19u - (unsigned)part;

    p->f1 = (uint8_t)(f1 / d);
    p->f2 = (uint8_t)(f2 / d);
    p->f3 = (uint8_t)(f3 / d);
    p->f4 = (uint8_t)(f4 / d);
}

/* Seven: PRI seven(pace), one sung "seven". The pace is the note's, set on
 * the tract before its frames are queued. */
VB_COLD_CODE static void seven(vt_params *p, monks_note *n, int t, unsigned pace)
{
    unsigned hi = seven_hivol[t], lo = seven_lowvol[t];

    n->pace = (uint8_t)pace;
    seven_formants(p, t, 470, 1650, 2500, 3500);           /* s */
    p->ff = (uint8_t)(165 + (t << 3));
    go(n, p, 10);
    p->fa = (uint8_t)(hi / 3);
    go(n, p, 200);
    p->aa = (uint8_t)(hi / 2);
    go(n, p, 50);
    p->fa = 0;
    go(n, p, 50);
    p->ga = (uint8_t)hi;                                    /* e */
    seven_formants(p, t, 700, 1750, 2500, 3500);
    go(n, p, 70);
    seven_formants(p, t, 700, 1500, 2400, 3400);
    go(n, p, 150);
    seven_formants(p, t, 600, 1440, 2300, 3300);
    go(n, p, 50);
    p->ga = (uint8_t)lo;                                    /* v */
    p->aa = 0;
    p->ff = (uint8_t)(240 + (t << 2));
    go(n, p, 20);
    p->fa = (uint8_t)(hi / 4);
    go(n, p, 20);
    go(n, p, 80);
    p->fa = 0;
    go(n, p, 50);
    p->ga = (uint8_t)hi;                                    /* e */
    p->aa = (uint8_t)(hi >> 2);
    seven_formants(p, t, 500, 1440, 2300, 3300);
    go(n, p, 25);
    seven_formants(p, t, 550, 1750, 2400, 3400);
    go(n, p, 60);
    go(n, p, 50);
    seven_formants(p, t, 250, 1700, 2300, 3400);            /* n */
    p->nf = (uint8_t)(2000 / (19 - t));
    p->na = 0xFF;
    go(n, p, 60);
    p->ga = (uint8_t)hi;
    go(n, p, 150);
    p->ga = 0;
    p->aa = 0;
    go(n, p, 80);
    p->na = 0;
    go(n, p, 200);
}

/* Seven: PRI advance(tractx), one note */
VB_COLD_CODE void monks_seven_note(vt_params *p, int part, unsigned note, monks_note *n)
{
    n->count = 0;
    n->pace = 100;
    /* Seven's start(): only vibrato is set */
    p->vp = SEVEN_VIBRATO_DEPTH;
    p->vr = (uint8_t)(SEVEN_VIBRATO_RATE + part * SEVEN_VIBRATO_STEP);
    if (note) {
        p->gp = (uint8_t)((int)(note & 0xFCu) + SEVEN_SHIFT);
        if (note & PAUSE_NOTE) {
            seven(p, n, part, SEVEN_PAUSE_PACE);
            n->rest_from = n->count;
            go(n, p, SEVEN_PAUSE_TIME);
            return;
        }
        seven(p, n, part, note & HALF_NOTE ? SEVEN_HALF_PACE : SEVEN_NORMAL_PACE);
    }
    n->rest_from = n->count;
}

/* Seven: PRI advance(tractx) */
VB_COLD_CODE static void advance_seven(monks *m, vocal_tract *vt, int part)
{
    unsigned note = monks_part[part][m->at[part]++];

    if (!note) {
        m->at[part] = -1;
        return;
    }
    monks_seven_note(&m->p[part], part, note, &m->pending);
    vt_set_pace(vt, m->pending.pace);
}

VB_COLD_CODE uint16_t monks_angle(monks_piece piece, int part)
{
    return piece == MONKS_SEVEN ? seven_angle[part & 3] : (uint16_t)(part * MONKS_ANGLE_STEP);
}

VB_COLD_CODE void monks_start(monks *m, vocal_tract *const tract[MONKS_PARTS], monks_piece piece)
{
    int i;

    vb_fill(m, 0, sizeof *m);
    m->piece = (uint8_t)piece;
    if (piece == MONKS_SEVEN) {
        /* no attenuation, and only vibrato set: the first note starts at once */
        for (i = 0; i < MONKS_PARTS; i++) {
            vt_set_attenuation(tract[i], 0);
            vt_set_pace(tract[i], 100);
            m->p[i].vp = SEVEN_VIBRATO_DEPTH;
            m->p[i].vr = (uint8_t)(SEVEN_VIBRATO_RATE + i * SEVEN_VIBRATO_STEP);
        }
        return;
    }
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
        go(&m->pending, &m->p[i], 1000 + sar((uint32_t)next_random(&m->rnd), 24));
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

        if (m->pending.count) {
            /* this part's note was blocked in go(): finish it, then move on */
            waiting = 0;
            if (!flush(m, tract[part]))
                break;
        } else if (m->at[part] < 0) {
            if (++waiting == MONKS_PARTS)
                break;            /* every part has ended */
        } else {
            waiting = 0;
            if (m->piece == MONKS_SEVEN)
                advance_seven(m, tract[part], part);
            else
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
