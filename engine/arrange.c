/*
 * The arranger: see arrange.h. The notes are shaped by demo_monks.c, from
 * Chip Gracey's singing demos (MIT; notice there).
 */
#include "arrange.h"

#include <stddef.h>

#define PAUSE_NOTE 1u   /* the Spin's pausenote */
#define HALF_NOTE  2u   /* the Spin's halfnote */

/* One tick of the clock is 1/24 beat. At T BPM that is 50000/T tract
 * samples, and 25000/(7 T) steps of 700 us. */
#define SAMPLES_PER_TICK_T 50000u
#define STEPS_PER_TICK_T   25000u    /* over 7 T */
#define FADE_STEPS         100       /* a muted part's fade: 70 ms */
#define SLIDE_STEPS        150       /* a crooned note's slide: 105 ms */
#define END_STEPS          200       /* the end, and a phrase over early: the hymn's closing fade */

VB_COLD_CODE unsigned arr_native_tempo(monks_piece piece)
{
    unsigned beat = piece == MONKS_SEVEN ? SEVEN_BEAT_STEPS : MONKS_BEAT_STEPS;

    /* a beat of `beat` steps: 60 s / 700 us = 85714 steps a minute */
    return (85714u + beat / 2) / beat;
}

VB_COLD_CODE void arr_default(arrangement *a, monks_piece piece)
{
    int i;

    vb_fill(a, 0, sizeof *a);
    a->piece = (uint8_t)piece;
    for (i = 0; i < ARR_PARTS; i++) {
        a->part[i].sings = piece == MONKS_SEVEN ? ARR_SEVEN : ARR_VOWEL;
        a->part[i].level = 255;
        a->part[i].angle = monks_angle(piece, i);
    }
    for (i = 0; i < ARR_PHRASES; i++)
        a->chain[i] = (uint8_t)i;
    a->chain_length = ARR_PHRASES;
    a->loop_start = 0;
    a->loop_end = ARR_NO_LOOP;
    a->tempo = (uint16_t)arr_native_tempo(piece);
    a->fermata_hold = 1;
    a->fermata_rest = 1;
    a->stagger = ARR_STAGGER_OFF;
    a->canon_beats = 8;
    a->knobs = MONKS_KNOBS;
}

/* Words-mode words by number, as voice.c lists them. */
enum { W_YEAH = 1, W_WOW = 2, W_OH = 5, W_LA = 6, W_AMEN = 13, W_HELLO = 15, W_ROBOT = 16, W_DOO = 19 };

VB_COLD_CODE static void loop_all(arrangement *a)
{
    a->loop_start = 0;
    a->loop_end = (uint8_t)(a->chain_length - 1u);
}

VB_COLD_CODE static void sing_word(arrangement *a, int part, unsigned word)
{
    a->part[part].sings = ARR_WORD;
    a->part[part].word = (uint8_t)word;
}

VB_COLD_CODE void arr_example(arrangement *a, unsigned n)
{
    int i;

    switch (n) {
    case 1:     /* a choir on words */
        arr_default(a, MONKS_HYMN);
        sing_word(a, 0, W_AMEN);
        sing_word(a, 1, W_OH);
        sing_word(a, 2, W_LA);
        sing_word(a, 3, W_YEAH);
        loop_all(a);
        break;
    case 2:     /* Seven in canon */
        arr_default(a, MONKS_SEVEN);
        a->stagger = ARR_STAGGER_CANON;
        a->canon_beats = 2;
        loop_all(a);
        break;
    case 3:     /* backwards, slow, long holds */
        arr_default(a, MONKS_HYMN);
        for (i = 0; i < ARR_PHRASES; i++)
            a->chain[i] = (uint8_t)(ARR_PHRASES - 1 - i);
        a->tempo = 60;
        a->fermata_hold = 4;
        a->fermata_rest = 2;
        loop_all(a);
        break;
    case 4:     /* quick, on words, the tenor out */
        arr_default(a, MONKS_HYMN);
        sing_word(a, 0, W_ROBOT);
        sing_word(a, 2, W_WOW);
        sing_word(a, 3, W_HELLO);
        a->part[1].mute = 1;
        a->tempo = 132;
        a->fermata_hold = 1;
        a->fermata_rest = 0;
        loop_all(a);
        break;
    case 5:     /* phrase 1 again and again: try REC here */
        arr_default(a, MONKS_HYMN);
        a->chain_length = 1;
        loop_all(a);
        break;
    default:
        arr_default(a, MONKS_HYMN);
        break;
    }
}

/* ---- sequences -------------------------------------------------------- */

VB_COLD_CODE void arr_sequence_default(arrangement *a, arr_pattern *pat)
{
    arr_default(a, MONKS_HYMN);
    a->chain_length = 1;
    loop_all(a);
    a->tempo = 100;
    sing_word(a, 0, W_DOO);
    sing_word(a, 2, W_LA);
    sing_word(a, 3, W_YEAH);
    vb_fill(pat, 0, sizeof *pat);    /* all rests */
    pat->bars = 2;
}

VB_COLD_CODE void arr_pattern_clamp(arr_pattern *pat)
{
    if (pat->bars < 1)
        pat->bars = 1;
    if (pat->bars > ARR_PATTERN_BARS)
        pat->bars = ARR_PATTERN_BARS;
    if (pat->swing > ARR_SWING_MAX)
        pat->swing = ARR_SWING_MAX;
}

/* Where step `s` starts in the loop, in ticks: swung, if the pattern is. */
VB_COLD_CODE static int32_t step_tick(const arr_pattern *pat, unsigned s)
{
    unsigned in_beat = s & 3u, w = pat->bars ? pat->swing : 0;

    return (int32_t)(s * ARR_STEP_TICKS + (in_beat == 2 ? w : in_beat ? w / 2u : 0));
}

VB_COLD_CODE bool arr_pattern_empty(const arr_pattern *pat)
{
    unsigned part, k;

    for (part = 0; part < ARR_PARTS; part++)
        for (k = 0; k < ARR_PATTERN_STEPS; k++)
            if (pat->step[part][k] != ARR_TAKE_REST)
                return false;
    return true;
}

VB_COLD_CODE unsigned arr_pattern_write(arr_pattern *pat, unsigned track, unsigned at, unsigned gp,
                                        unsigned length)
{
    uint8_t *step = pat->step[track & (ARR_PARTS - 1u)];
    unsigned end = (unsigned)pat->bars * ARR_BAR_STEPS, to, k;

    if (!end || at >= end)
        return 0;
    to = at + (length ? length : 1u);
    if (to > end)
        to = end;
    if (gp != ARR_TAKE_REST) {
        /* a whole number of semitones that can be played back */
        gp = (gp > 228u ? 228u : gp) & 0xFCu;
        if (gp < 4u)
            gp = 4u;
    }
    step[at] = (uint8_t)gp;
    for (k = at + 1u; k < to; k++)
        step[k] = gp == ARR_TAKE_REST ? ARR_TAKE_REST : ARR_TAKE_TIE;
    /* the rest of a note that reached past here */
    for (k = to; k < ARR_PATTERN_STEPS && step[k] == ARR_TAKE_TIE; k++)
        step[k] = ARR_TAKE_REST;
    return to < end ? to : 0;
}

VB_COLD_CODE int32_t arr_pattern_tick(const arr_player *pl)
{
    const arr_voice *v = &pl->v[0];
    int32_t length = (int32_t)v->end * ARR_STEP_TICKS, at;

    if (!pl->run || !pl->pat.bars || length <= 0)
        return -1;
    at = (int32_t)pl->clock - (v->slot_end - length);
    at = at < 0 ? 0 : at % length;
    if (pl->pat.swing) {
        /* back to straight time: the beat's halves as long as each other */
        int32_t t = at % ARR_TICKS_PER_BEAT, half = ARR_TICKS_PER_BEAT / 2, split = half + pl->pat.swing;

        at += (t < split ? t * half / split : half + (t - split) * half / (ARR_TICKS_PER_BEAT - split)) - t;
    }
    return at;
}

VB_COLD_CODE void arr_clamp(arrangement *a)
{
    int i;

    if (a->piece > MONKS_SEVEN)
        a->piece = MONKS_HYMN;
    for (i = 0; i < ARR_PARTS; i++) {
        arr_part *p = &a->part[i];

        if (p->sings >= ARR_SINGERS)
            p->sings = ARR_VOWEL;
        if (p->word >= VB_WORDS)
            p->word = 0;
        if (p->transpose < -24)
            p->transpose = -24;
        if (p->transpose > 24)
            p->transpose = 24;
        p->mute = p->mute ? 1 : 0;
        p->solo = p->solo ? 1 : 0;
        /* a take for a phrase that does not exist is no take (its steps
         * need no clamping: any pitch byte sings) */
        if (a->take[i].phrase > ARR_PHRASES)
            a->take[i].phrase = 0;
    }
    if (a->chain_length < 1)
        a->chain_length = 1;
    if (a->chain_length > ARR_CHAIN)
        a->chain_length = ARR_CHAIN;
    for (i = 0; i < ARR_CHAIN; i++)
        a->chain[i] &= ARR_PHRASES - 1;
    if (a->loop_end != ARR_NO_LOOP) {
        if (a->loop_end >= a->chain_length)
            a->loop_end = (uint8_t)(a->chain_length - 1);
        if (a->loop_start > a->loop_end)
            a->loop_start = a->loop_end;
    }
    if (a->tempo < ARR_TEMPO_MIN)
        a->tempo = ARR_TEMPO_MIN;
    if (a->tempo > ARR_TEMPO_MAX)
        a->tempo = ARR_TEMPO_MAX;
    if (a->fermata_hold < 1)
        a->fermata_hold = 1;
    if (a->fermata_hold > ARR_HOLD_MAX)
        a->fermata_hold = ARR_HOLD_MAX;
    if (a->fermata_rest > ARR_REST_MAX)
        a->fermata_rest = ARR_REST_MAX;
    if (a->stagger > ARR_STAGGER_CANON)
        a->stagger = ARR_STAGGER_OFF;
    if (a->canon_beats > 32)
        a->canon_beats = 32;
}

/* A note's place on the grid: half-beats it fills in its phrase (a held
 * note counts as one beat), and ticks it lasts. */
VB_COLD_CODE static unsigned half_beats(unsigned note)
{
    return (note & HALF_NOTE) ? 1u : 2u;
}

VB_COLD_CODE static unsigned note_ticks(const arrangement *a, unsigned note)
{
    if (note & PAUSE_NOTE)
        return (unsigned)(a->fermata_hold + a->fermata_rest) * ARR_TICKS_PER_BEAT;
    return half_beats(note) * (ARR_TICKS_PER_BEAT / 2);
}

/* Where each phrase starts in each part, and how long the longest part's
 * phrase lasts with the arrangement's fermata. */
VB_COLD_CODE static void measure(arr_player *pl)
{
    int part, j;

    pl->hold = pl->a.fermata_hold;
    pl->rest = pl->a.fermata_rest;
    vb_fill(pl->phrase_ticks, 0, sizeof pl->phrase_ticks);
    for (part = 0; part < ARR_PARTS; part++) {
        const uint8_t *s = monks_part[part];
        unsigned i = 0, half = 0, ticks = 0;

        for (j = 0; j < ARR_PHRASES; j++) {
            pl->first[part][j] = (uint8_t)i;
            ticks = 0;
            while (s[i] && half < (unsigned)(j + 1) * 16u) {
                half += half_beats(s[i]);
                ticks += note_ticks(&pl->a, s[i]);
                i++;
            }
            if (ticks > pl->phrase_ticks[j])
                pl->phrase_ticks[j] = (uint16_t)ticks;
        }
        pl->first[part][ARR_PHRASES] = (uint8_t)i;
    }
}

VB_COLD_CODE static bool audible(const arrangement *a, int part)
{
    int i;

    if (a->part[part].mute)
        return false;
    for (i = 0; i < ARR_PARTS; i++) {
        if (a->part[i].solo)
            return a->part[part].solo != 0;
    }
    return true;
}

/* Heard, as the arrangement has it, and not being recorded: while REC
 * records a part, the part is silent and a key sings its line. */
VB_COLD_CODE static bool hears(const arr_player *pl, int part)
{
    if (pl->rec_state == ARR_REC_ON && pl->rec_part == part)
        return false;
    return audible(&pl->a, part);
}

VB_COLD_CODE static uint8_t scale(unsigned x, unsigned level)
{
    return (uint8_t)((x * level + 127u) / 255u);
}

/* Queue one frame as the arrangement has it: transposed, at its level. */
VB_COLD_CODE static void put(vocal_tract *vt, const arr_part *ap, const vt_params *p, uint32_t steps)
{
    vt_params q = *p;
    int gp = (int)q.gp + 4 * ap->transpose;

    if (gp < 0)
        gp = 0;
    if (gp > 255)
        gp = 255;
    q.gp = (uint8_t)gp;
    q.ga = scale(q.ga, ap->level);
    q.aa = scale(q.aa, ap->level);
    q.fa = scale(q.fa, ap->level);
    if (steps < 2)
        steps = 2;
    (void)vt_go(vt, &q, steps);
}

/* Glide the part to silence over `steps`, and leave it silent, so that its
 * next hymn note comes in softly as the demo's first notes do. */
VB_COLD_CODE static void fade(arr_player *pl, int part, vocal_tract *vt, uint32_t steps)
{
    vt_params *p = &pl->v[part].p;

    p->ga = p->aa = p->fa = p->na = 0;
    put(vt, &pl->a.part[part], p, steps);
}

/*
 * Lay `n`'s frames from `from` to `to` over `total` steps, keeping their
 * proportions: each frame ends where its share of the time ends, so the
 * rounding never adds up.
 */
VB_COLD_CODE static void lay(arr_player *pl, int part, vocal_tract *vt, unsigned from, unsigned to,
                             uint32_t total)
{
    const monks_note *n = &pl->n;
    uint32_t sum = 0, run = 0, at = 0;
    unsigned i;

    for (i = from; i < to; i++)
        sum += (uint32_t)n->time[i] * 100u / n->pace;
    if (!sum)
        return;
    for (i = from; i < to; i++) {
        uint32_t end;

        run += (uint32_t)n->time[i] * 100u / n->pace;
        end = run * total / sum;
        put(vt, &pl->a.part[part], &n->p[i], end - at);
        at = end;
    }
}

VB_COLD_CODE bool arr_external(const arr_player *pl)
{
    return pl->clk.sync == ARR_SYNC_EXT || (pl->clk.sync == ARR_SYNC_AUTO && pl->clk.live);
}

VB_COLD_CODE unsigned arr_bpm(const arr_player *pl)
{
    uint32_t q = pl->clk.tick_q8;

    if (!arr_external(pl) || !q)
        return pl->a.tempo;
    return (SAMPLES_PER_TICK_T * 256u + q / 2) / q;
}

/* Ticks to steps at the tempo in use, the remainder carried in the part's
 * own count so its notes add up to its ticks exactly: at the arrangement's
 * tempo 25000 / (7 T) steps a tick, under MIDI clock the measured samples
 * a tick over 14. */
VB_COLD_CODE static uint32_t steps_of(arr_player *pl, int part, uint32_t ticks)
{
    uint32_t d = 7u * pl->a.tempo;
    uint32_t x;

    if (arr_external(pl) && pl->clk.tick_q8) {
        d = 14u * 256u;
        x = ticks * pl->clk.tick_q8 + pl->v[part].frac;
        pl->v[part].frac = x % d;
        return x / d;
    }
    x = ticks * STEPS_PER_TICK_T + pl->v[part].frac;

    pl->v[part].frac = x % d;
    return x / d;
}

/* True if the part's note is sung by the singer's voice (a word or a
 * keystroke), into pl->cap, rather than by a demo's note shape. */
VB_COLD_CODE static bool voiced(const arr_player *pl, int part)
{
    unsigned s = pl->a.part[part].sings;

    return pl->singer && (s == ARR_WORD || (s == ARR_TSR && pl->tsr_pot));
}

/* Note the part's note in its trail, for the screen. */
VB_COLD_CODE static void mark(arr_player *pl, int part, unsigned ticks)
{
    arr_voice *v = &pl->v[part];
    arr_mark *m = &v->trail[v->trail_next];

    m->at = pl->clock;
    m->ticks = (uint16_t)ticks;
    m->gp = v->pitch;
    m->sung = (uint8_t)(v->audible && hears(pl, part) && !v->lent);
    v->trail_next = (uint8_t)((v->trail_next + 1u) % ARR_TRAIL);
}

/* The pitch, in gp, the demos give the note in a score byte (both shift
 * it by half an octave). */
VB_COLD_CODE static uint8_t written_gp(unsigned note)
{
    return (uint8_t)((int)(note & 0xFCu) + MONKS_SHIFT);
}

/* That pitch as voice.c counts keys: gp is (key + 12) x 4. */
VB_COLD_CODE static int note_key(unsigned note)
{
    return (int)written_gp(note) / 4 - 12;
}

VB_COLD_CODE static uint8_t lifted(unsigned x, unsigned lift)
{
    x = x * lift / 16u;
    return (uint8_t)(x > 255u ? 255u : x);
}

/* Croon the note in pl->cap: see arr_pattern.croon. */
VB_COLD_CODE static void croon(arr_player *pl, int part, unsigned gp)
{
    vb_capture *c = &pl->cap;
    unsigned depth = pl->pat.croon[part] & 0x7Fu, from = gp, i, k;
    bool slide = (pl->pat.croon[part] & ARR_SLIDE) != 0;

    for (i = 0; i < c->count && !c->stretch[i]; i++)
        ;
    if (slide) {
        unsigned last = pl->v[part].from;

        from = gp > 8u ? gp - 8u : gp;
        if (last == gp)
            from = gp - 4u;
        else if (last && last + 20u >= gp && gp + 20u >= last)
            from = last;
        if (i < c->count && c->count < VB_CAPTURE_FRAMES) {
            /* arrive at the vowel and the pitch in a fixed time, then hold */
            for (k = c->count; k > i; k--) {
                c->p[k] = c->p[k - 1u];
                c->time[k] = c->time[k - 1u];
                c->stretch[k] = c->stretch[k - 1u];
            }
            c->count++;
            c->time[i] = SLIDE_STEPS;
            c->stretch[i] = 0;
        }
    }
    for (k = 0; k < c->count; k++) {
        vt_params *p = &c->p[k];
        unsigned vp = k <= i ? 0 : k == i + 1u ? depth / 2u : depth;

        p->gp = (uint8_t)(k < i ? from : gp);
        if (p->vp < vp) {
            p->vp = (uint8_t)vp;
            p->vr = VB_MOD_VIBRATO_RATE;
        }
    }
}

/* Sing the part's note into pl->cap with the singer's voice. */
VB_COLD_CODE static void sing(arr_player *pl, int part, unsigned note, vocal_tract *vt)
{
    const arr_part *ap = &pl->a.part[part];

    if (ap->sings == ARR_WORD)
        vb_voice_capture_word(pl->singer, &pl->cap, &pl->v[part].p,
                              pl->v[part].say ? pl->v[part].say - 1u : ap->word, note_key(note));
    else
        vb_voice_capture_tsr(pl->singer, &pl->cap, &pl->v[part].p, pl->tsr_pot, note_key(note));
    if (pl->pat.bars && pl->pat.croon[part])
        croon(pl, part, written_gp(note));
    if (pl->pat.bars && pl->pat.lift[part]) {
        unsigned i, lift = pl->pat.lift[part];

        for (i = 0; i < pl->cap.count; i++) {
            vt_params *p = &pl->cap.p[i];

            p->ga = lifted(p->ga, lift);
            p->aa = lifted(p->aa, lift);
            p->fa = lifted(p->fa, lift);
        }
    }
    vt_set_attenuation(vt, 0);
}

/*
 * Lay the sung note in pl->cap over `total` steps. Frames that do not
 * stretch keep their times, and the stretching ones share what is left in
 * proportion; if the note is too short even for the fixed frames, all of
 * them are squeezed in proportion. A note with nothing to stretch that is
 * shorter than the note leaves the tract where its last frame ends (silent,
 * after a word's fade or a release) until the next note.
 */
VB_COLD_CODE static void fit(arr_player *pl, int part, vocal_tract *vt, uint32_t total)
{
    const vb_capture *c = &pl->cap;
    uint32_t fixed = 0, flex = 0, run = 0, at = 0, spare;
    unsigned i;

    for (i = 0; i < c->count; i++) {
        if (c->stretch[i])
            flex += c->time[i];
        else
            fixed += c->time[i];
    }
    if (!c->count || !(fixed + flex))
        return;
    if (fixed > total || !flex) {
        /* squeezed in proportion, or laid as they are */
        uint32_t sum = fixed + flex;
        uint32_t span = fixed > total ? total : sum;

        for (i = 0; i < c->count; i++) {
            uint32_t end;

            run += c->time[i];
            end = run * span / sum;
            put(vt, &pl->a.part[part], &c->p[i], end - at);
            at = end;
        }
        return;
    }
    spare = total - fixed;
    for (i = 0; i < c->count; i++) {
        uint32_t steps = c->time[i];

        if (c->stretch[i]) {
            uint32_t end;

            run += c->time[i];
            end = run * spare / flex;
            steps = end - at;
            at = end;
        }
        put(vt, &pl->a.part[part], &c->p[i], steps);
    }
}

/* Shape the part's note in pl->n, from its score byte, as its singer sings it. */
VB_COLD_CODE static void shape(arr_player *pl, int part, unsigned note, vocal_tract *vt)
{
    if (pl->a.part[part].sings == ARR_SEVEN) {
        monks_seven_note(&pl->v[part].p, part, note, &pl->n);
        vt_set_attenuation(vt, 0);
    } else {
        monks_hymn_note(&pl->v[part].p, part, note, &pl->rnd, &pl->n);
        vt_set_attenuation(vt, MONKS_ATTENUATION);
    }
}

/* A note on the grid: the sounding frames fill its length, or for a held
 * note the fermata's hold, and its silent frames the fermata's rest. */
/* `ticks` is the note's length for a recorded note, or 0 for a score byte,
 * whose length the score gives. */
VB_COLD_CODE static void grid_note(arr_player *pl, int part, unsigned note, unsigned ticks,
                                   vocal_tract *vt)
{
    const arrangement *a = &pl->a;
    uint32_t hold, rest;

    if (ticks) {
        hold = steps_of(pl, part, ticks);
        rest = 0;
    } else if (note & PAUSE_NOTE) {
        hold = steps_of(pl, part, (uint32_t)a->fermata_hold * ARR_TICKS_PER_BEAT);
        rest = steps_of(pl, part, (uint32_t)a->fermata_rest * ARR_TICKS_PER_BEAT);
        ticks = (unsigned)a->fermata_hold * ARR_TICKS_PER_BEAT;
    } else {
        ticks = note_ticks(a, note);
        hold = steps_of(pl, part, ticks);
        rest = 0;
    }
    pl->v[part].from = pl->v[part].sounding ? pl->v[part].pitch : 0;
    pl->v[part].pitch = written_gp(note);
    mark(pl, part, ticks);
    /* hears(), not v->audible: a recording can begin in this very scan */
    if (!pl->v[part].audible || !hears(pl, part) || pl->v[part].lent) {
        pl->v[part].p.ga = 0;
        return;
    }
    if (voiced(pl, part)) {
        sing(pl, part, note, vt);
        vt_cut(vt);
        fit(pl, part, vt, hold);
        pl->v[part].sounding = 1;
        return;
    }
    shape(pl, part, note, vt);
    /* Start the note on its tick: whatever is left of the one before (no
     * more than a scan's worth) gives way, gliding on without a click. */
    vt_cut(vt);
    lay(pl, part, vt, 0, pl->n.rest_from, hold);
    if (rest)
        lay(pl, part, vt, pl->n.rest_from, pl->n.count, rest);
    pl->v[part].sounding = 1;
}

/* A note where the Propeller played it: its frames as the demo shaped them,
 * stretched from the piece's own tempo to the arrangement's. */
VB_COLD_CODE static void original_note(arr_player *pl, int part, unsigned note, vocal_tract *vt)
{
    uint32_t native = arr_native_tempo((monks_piece)pl->piece);
    uint32_t sum = 0;
    unsigned i;

    pl->v[part].pitch = written_gp(note);
    mark(pl, part, 0);
    if (!pl->v[part].audible || pl->v[part].lent) {
        pl->v[part].p.ga = 0;
        return;
    }
    shape(pl, part, note, vt);
    for (i = 0; i < pl->n.count; i++)
        sum += (uint32_t)pl->n.time[i] * 100u / pl->n.pace;
    if (voiced(pl, part)) {
        /* the demo's note sets the length; the singer fills it, sounding
         * for what the demo sounds (not its silent frames) */
        uint32_t sound = 0;

        for (i = 0; i < pl->n.rest_from; i++)
            sound += (uint32_t)pl->n.time[i] * 100u / pl->n.pace;
        sing(pl, part, note, vt);
        fit(pl, part, vt, sound * native / pl->a.tempo);
        pl->v[part].sounding = 1;
        return;
    }
    lay(pl, part, vt, 0, pl->n.count, sum * native / pl->a.tempo);
    pl->v[part].sounding = 1;
}

VB_COLD_CODE void arr_phrase_steps(const arrangement *a, int part, unsigned phrase,
                                  uint8_t step[ARR_TAKE_STEPS])
{
    const uint8_t *s;
    unsigned i, half = 0, from, k;

    part &= ARR_PARTS - 1;
    phrase &= ARR_PHRASES - 1;
    if (a->take[part].phrase == phrase + 1u) {
        vb_copy(step, a->take[part].step, ARR_TAKE_STEPS);
        return;
    }
    vb_fill(step, ARR_TAKE_REST, ARR_TAKE_STEPS);
    s = monks_part[part];
    from = phrase * 16u;
    for (i = 0; s[i] && half < from + 16u; i++) {
        unsigned n = half_beats(s[i]);

        if (half >= from) {
            unsigned at = (half - from) * 2u;

            step[at] = written_gp(s[i]);
            for (k = 1; k < n * 2u && at + k < ARR_TAKE_STEPS; k++)
                step[at + k] = ARR_TAKE_TIE;
        }
        half += n;
    }
}

VB_COLD_CODE unsigned arr_edit_note(arrangement *a, int part, unsigned position, unsigned gp)
{
    unsigned phrase = (position / ARR_TAKE_STEPS) & (ARR_PHRASES - 1u);
    unsigned s = position % ARR_TAKE_STEPS, start = s, k;
    arr_take *t;

    part &= ARR_PARTS - 1;
    t = &a->take[part];
    /* a whole number of semitones that the take can play back */
    if (gp > 228u)
        gp = 228u;
    gp &= 0xFCu;
    if (gp < 4u)
        gp = 4u;
    if (t->phrase != phrase + 1u) {
        arr_phrase_steps(a, part, phrase, t->step);
        t->phrase = (uint8_t)(phrase + 1u);
    }
    while (start && t->step[start] == ARR_TAKE_TIE)
        start--;
    if (t->step[start] == ARR_TAKE_REST || t->step[start] == ARR_TAKE_TIE) {
        /* a rest (a tie after one is a rest too): a new note, a beat at most */
        start = s;
        t->step[s] = (uint8_t)gp;
        for (k = s + 1u; k < s + 4u && k < ARR_TAKE_STEPS && t->step[k] == ARR_TAKE_REST; k++)
            t->step[k] = ARR_TAKE_TIE;
    } else {
        t->step[start] = (uint8_t)gp;
    }
    for (k = start + 1u; k < ARR_TAKE_STEPS; k++) {
        if (t->step[k] != ARR_TAKE_TIE && t->step[k] != ARR_TAKE_REST)
            return phrase * ARR_TAKE_STEPS + k;
    }
    return position;
}

/* The chain slot after `slot`, or ARR_CHAIN at the end. */
VB_COLD_CODE static unsigned next_slot(const arrangement *a, unsigned slot)
{
    if (a->loop_end != ARR_NO_LOOP && slot == a->loop_end)
        return a->loop_start;
    slot++;
    return slot < a->chain_length ? slot : ARR_CHAIN;
}

/* REC: a take recorded to its end goes into the arrangement. */
VB_COLD_CODE static void rec_commit(arr_player *pl)
{
    unsigned s;

    if (pl->rec_gp) {
        /* still held: it lasts to the end */
        for (s = pl->rec_from + 1u; s < ARR_TAKE_STEPS; s++)
            if (pl->rec.step[s] == ARR_TAKE_REST)
                pl->rec.step[s] = ARR_TAKE_TIE;
        pl->rec_gp = 0;
    }
    pl->a.take[pl->rec_part] = pl->rec;
    pl->takes++;
    pl->rec_state = ARR_REC_OFF;
}

/* The part has just entered `phrase` at its tick v->next: a take being
 * recorded is finished, an armed one starts, and the phrase plays the
 * part's take if it has one for it. */
VB_COLD_CODE static void entered(arr_player *pl, int part, unsigned phrase)
{
    arr_voice *v = &pl->v[part];

    if (pl->rec_part == part) {
        if (pl->rec_state == ARR_REC_ON)
            rec_commit(pl);
        else if (pl->rec_state == ARR_REC_ARMED) {
            vb_fill(&pl->rec, 0, sizeof pl->rec);
            pl->rec.phrase = (uint8_t)(phrase + 1u);
            pl->rec_start = v->next;
            pl->rec_gp = 0;
            pl->rec_state = ARR_REC_ON;
        }
    }
    v->take = pl->a.take[part].phrase == phrase + 1u;
    if (v->take) {
        v->note = 0;
        v->end = ARR_TAKE_STEPS;
    }
}

VB_COLD_CODE static void enter_phrase(arr_player *pl, int part, unsigned phrase)
{
    arr_voice *v = &pl->v[part];

    if (pl->pat.bars) {
        /* a sequence: the whole loop is the phrase */
        arr_pattern_clamp(&pl->pat);
        v->take = 1;
        v->note = 0;
        v->end = (uint8_t)(pl->pat.bars * ARR_BAR_STEPS);
        v->slot_end = v->next + (int32_t)v->end * ARR_STEP_TICKS;
        return;
    }
    phrase &= ARR_PHRASES - 1;
    v->note = pl->first[part][phrase];
    v->end = pl->first[part][phrase + 1];
    v->slot_end = v->next + pl->phrase_ticks[phrase];
    entered(pl, part, phrase);
}

VB_COLD_CODE static void enter_slot(arr_player *pl, int part, unsigned slot)
{
    pl->v[part].slot = (uint8_t)slot;
    enter_phrase(pl, part, pl->a.chain[slot]);
}

/* The part's last fade: it has nothing more to sing. */
VB_COLD_CODE static void finish(arr_player *pl, int part, vocal_tract *vt)
{
    if (pl->rec_state == ARR_REC_ON && pl->rec_part == part)
        rec_commit(pl);
    if (pl->v[part].sounding && pl->v[part].audible && !pl->v[part].lent)
        fade(pl, part, vt, END_STEPS);
    pl->v[part].done = 1;
}

/* Everything that falls due for a part on the grid, up to local tick `l`. */
VB_COLD_CODE static void run_grid(arr_player *pl, int part, vocal_tract *vt, int32_t l)
{
    arr_voice *v = &pl->v[part];

    if (pl->cue && v->cue_seen != pl->cue_count && v->cue_noted != pl->cue_count) {
        /* a new cue: it starts on this part's next bar line */
        v->cue_noted = pl->cue_count;
        v->cue_bar = l <= 0 ? 0 : (l + ARR_BAR_TICKS - 1) / ARR_BAR_TICKS * ARR_BAR_TICKS;
    }
    for (;;) {
        if (v->done)
            break;
        if (pl->cue && v->cue_seen != pl->cue_count && l >= v->cue_bar && v->next >= v->cue_bar) {
            /* the bar has come: whatever plays gives way to the cued phrase;
             * the chain goes on afterwards from the slot it was in */
            v->cue_seen = pl->cue_count;
            v->next = v->cue_bar;
            enter_phrase(pl, part, pl->cue - 1u);
            continue;
        }
        if (l < v->next)
            break;
        if (v->note < v->end && v->take) {
            const uint8_t *step = pl->pat.bars ? pl->pat.step[part] : pl->a.take[part].step;
            unsigned s = v->note, n = 1;

            if (!pl->pat.bars && (s >= ARR_TAKE_STEPS || v->end > ARR_TAKE_STEPS)) {
                /* a sequence was taken away under the player (another song
                 * was chosen): silence until that song's bar comes */
                v->note = v->end;
                continue;
            }

            if (step[s] == ARR_TAKE_REST || step[s] == ARR_TAKE_TIE) {
                /* a rest (a tie with nothing before it is one too) */
                while (s + n < v->end &&
                       (step[s + n] == ARR_TAKE_REST || step[s + n] == ARR_TAKE_TIE))
                    n++;
                if (v->sounding && v->audible && !v->lent)
                    fade(pl, part, vt, FADE_STEPS);
                v->sounding = 0;
            } else {
                while (s + n < v->end && step[s + n] == ARR_TAKE_TIE)
                    n++;
                /* sung as a plain score note at that pitch */
                v->say = pl->pat.bars && part == ARR_SAY_PART ? pl->pat.say[s] : 0;
                grid_note(pl, part, (unsigned)(step[s] - MONKS_SHIFT) & 0xFCu,
                          (unsigned)(step_tick(&pl->pat, s + n) - step_tick(&pl->pat, s)), vt);
                pl->notes[part]++;
            }
            v->note = (uint8_t)(s + n);
            v->next += step_tick(&pl->pat, s + n) - step_tick(&pl->pat, s);
        } else if (v->note < v->end) {
            unsigned note = monks_part[part][v->note++];

            v->say = 0;
            grid_note(pl, part, note, 0, vt);
            v->next += (int32_t)note_ticks(&pl->a, note);
            pl->notes[part]++;
        } else if (v->next < v->slot_end) {
            /* the phrase is over before the others' (the bass's last has no
             * fermata): fall silent until they finish it */
            if (v->sounding && v->audible && !v->lent)
                fade(pl, part, vt, END_STEPS);
            v->sounding = 0;
            v->next = v->slot_end;
        } else {
            unsigned slot = pl->pat.bars ? 0 : next_slot(&pl->a, v->slot);

            /* every part starts the next phrase together, even if a fermata
             * changed under one of them */
            v->next = v->slot_end;
            if (slot == ARR_CHAIN)
                finish(pl, part, vt);
            else
                enter_slot(pl, part, slot);
        }
    }
}

/* ORIGINAL: each score byte at its onset, the whole piece once. */
VB_COLD_CODE static void run_original(arr_player *pl, int part, vocal_tract *vt, int32_t l)
{
    arr_voice *v = &pl->v[part];

    while (!v->done && l >= (int32_t)monks_onset[pl->piece & 1][part][v->note]) {
        unsigned note = monks_part[part][v->note++];

        if (!note) {
            finish(pl, part, vt);
            break;
        }
        original_note(pl, part, note, vt);
        pl->notes[part]++;
    }
}

VB_COLD_CODE void arr_init(arr_player *pl)
{
    vb_voice *singer = pl->singer;
    const uint8_t *tsr_pot = pl->tsr_pot;

    vb_fill(pl, 0, sizeof *pl);
    pl->singer = singer;
    pl->tsr_pot = tsr_pot;
    arr_default(&pl->a, MONKS_HYMN);
}

VB_COLD_CODE void arr_start(arr_player *pl, const arrangement *a, vocal_tract *const tract[ARR_PARTS])
{
    arrangement keep = *a;
    arr_midi_clock clk = pl->clk;
    vb_voice *singer = pl->singer;
    const uint8_t *tsr_pot = pl->tsr_pot;
    uint8_t rec = pl->rec_state != ARR_REC_OFF, rec_part = pl->rec_part, takes = pl->takes;
    int i;

    vb_fill(pl, 0, offsetof(arr_player, pat));
    pl->a = keep;
    pl->clk = clk;
    pl->singer = singer;
    pl->tsr_pot = tsr_pot;
    /* REC armed (or recording) before a start records its first phrase */
    pl->rec_state = rec && keep.stagger != ARR_STAGGER_ORIGINAL ? ARR_REC_ARMED : ARR_REC_OFF;
    pl->rec_part = rec_part;
    pl->takes = takes;
    pl->clk.pending = 0;
    pl->run = 1;
    arr_clamp(&pl->a);
    if (pl->pat.bars) {
        arr_pattern_clamp(&pl->pat);
        pl->a.stagger = ARR_STAGGER_OFF;
        pl->rec_state = ARR_REC_OFF;
    }
    pl->piece = pl->a.piece;
    pl->stagger = pl->a.stagger;
    measure(pl);
    for (i = 0; i < ARR_PARTS; i++) {
        arr_voice *v = &pl->v[i];

        vt_set_pace(tract[i], 100);
        v->audible = hears(pl, i) ? 1 : 0;
        if (pl->stagger != ARR_STAGGER_ORIGINAL)
            enter_slot(pl, i, 0);
        /* each part starts silent: its running parameters as the demo's start */
        if (pl->a.part[i].sings == ARR_SEVEN) {
            v->p.vp = SEVEN_VIBRATO_DEPTH;
        } else {
            v->p.f1 = monks_formants[i][0];
            v->p.f2 = monks_formants[i][1];
            v->p.f3 = monks_formants[i][2];
            v->p.f4 = monks_formants[i][3];
            if (pl->a.part[i].sings == ARR_WORD) {
                /* a word sets no vibrato of its own: the monk's */
                v->p.vp = MONKS_VIBRATO_DEPTH;
                v->p.vr = monks_vibrato_rate[i];
            }
        }
    }
}

VB_COLD_CODE bool arr_scan(arr_player *pl, vocal_tract *const tract[ARR_PARTS], unsigned samples)
{
    arrangement *a = &pl->a;
    int i, playing = 0;

    arr_clamp(a);
    if (pl->wait && pl->clk.sync == ARR_SYNC_AUTO && !pl->clk.live &&
        pl->clk.now - pl->wait_since >= ARR_CLOCK_TIMEOUT)
        pl->wait = 0;    /* no MIDI clock came: go on at the arrangement's tempo */
    if (pl->paused || pl->wait) {
        /* nothing moves until MIDI continue, or its first F8 */
        pl->clk.pending = 0;
        for (i = 0; i < ARR_PARTS; i++) {
            if (!pl->v[i].done || (!pl->v[i].lent && !vt_empty(tract[i])))
                return true;
        }
        return !pl->paused;
    }
    if (arr_external(pl)) {
        /* MIDI clock: a tick for each F8 since the last scan */
        pl->clock += pl->clk.pending;
        pl->acc = 0;
    } else {
        pl->acc += samples * a->tempo;
        while (pl->acc >= SAMPLES_PER_TICK_T) {
            pl->acc -= SAMPLES_PER_TICK_T;
            pl->clock++;
        }
    }
    pl->clk.pending = 0;
    /* a held note's length depends on the fermata: the phrases from the
     * next one on follow a change */
    if (a->fermata_hold != pl->hold || a->fermata_rest != pl->rest)
        measure(pl);
    for (i = 0; i < ARR_PARTS; i++) {
        arr_voice *v = &pl->v[i];
        int32_t l = (int32_t)pl->clock;
        bool hear = hears(pl, i);

        if (v->audible && !hear && !v->lent) {
            /* muted or soloed away: fall silent now, keep its place */
            vt_cut(tract[i]);
            if (v->sounding)
                fade(pl, i, tract[i], FADE_STEPS);
            v->sounding = 0;
        }
        v->audible = hear ? 1 : 0;
        if (pl->stagger == ARR_STAGGER_ORIGINAL) {
            run_original(pl, i, tract[i], l);
        } else {
            if (pl->stagger == ARR_STAGGER_CANON)
                l -= (int32_t)i * a->canon_beats * ARR_TICKS_PER_BEAT;
            run_grid(pl, i, tract[i], l);
        }
        /* a lent tract is the key's: the arrangement can end under it */
        if (!v->done || (!v->lent && !vt_empty(tract[i])))
            playing = 1;
    }
    return playing != 0;
}

/* ---- MIDI clock and transport ---------------------------------------- */

VB_COLD_CODE void arr_clock_time(arr_player *pl, uint32_t now)
{
    pl->clk.now = now;
    if (pl->clk.live && now - pl->clk.last >= ARR_CLOCK_TIMEOUT)
        pl->clk.live = 0;
}

VB_COLD_CODE void arr_clock_in(arr_player *pl, uint32_t now)
{
    arr_midi_clock *k = &pl->clk;
    uint32_t gap = now - k->last;

    if (k->seen && gap < ARR_CLOCK_TIMEOUT) {
        /* 300 BPM is 167 samples a tick, 20 BPM 2500 */
        uint32_t q = (gap < 167u ? 167u : gap > 2500u ? 2500u : gap) << 8;

        if (!k->tick_q8)
            k->tick_q8 = q;
        else    /* one-pole smoothing over a beat: the jitter averages out */
            k->tick_q8 = (uint32_t)((int32_t)k->tick_q8 + ((int32_t)q - (int32_t)k->tick_q8) / 24);
    }
    k->seen = 1;
    k->last = now;
    k->now = now;
    if (k->sync == ARR_SYNC_INT)
        return;
    k->live = 1;
    if (!pl->run || pl->paused)
        return;
    if (pl->wait)
        pl->wait = 0;   /* this F8 plays the tick the arrangement is on */
    else if (k->pending < 0xFFFF)
        k->pending++;
}

VB_COLD_CODE void arr_pause(arr_player *pl, vocal_tract *const tract[ARR_PARTS])
{
    int i;

    if (!pl->run || pl->paused)
        return;
    for (i = 0; i < ARR_PARTS; i++) {
        arr_voice *v = &pl->v[i];

        if (v->lent)
            continue;
        vt_cut(tract[i]);
        if (v->sounding && v->audible)
            fade(pl, i, tract[i], FADE_STEPS);
        v->sounding = 0;
    }
    pl->paused = 1;
    pl->clk.pending = 0;
}

VB_COLD_CODE void arr_continue(arr_player *pl)
{
    if (!pl->run)
        return;
    pl->paused = 0;
    pl->clk.pending = 0;
    pl->acc = 0;
    pl->wait = pl->clk.sync != ARR_SYNC_INT;
    pl->wait_since = pl->clk.now;
}

VB_COLD_CODE void arr_locate(arr_player *pl, uint32_t tick)
{
    int i;

    pl->clock = tick;
    pl->acc = 0;
    pl->clk.pending = 0;
    for (i = 0; i < ARR_PARTS; i++) {
        arr_voice *v = &pl->v[i];
        int32_t l = (int32_t)tick;
        unsigned guard;

        v->done = 0;
        v->sounding = 0;
        v->frac = 0;
        v->p.ga = 0;           /* the next hymn note comes in softly */
        if (pl->stagger == ARR_STAGGER_ORIGINAL) {
            for (v->note = 0; monks_part[i][v->note] &&
                              (uint32_t)monks_onset[pl->piece & 1][i][v->note] < tick; v->note++)
                ;
            continue;
        }
        if (pl->stagger == ARR_STAGGER_CANON)
            l -= (int32_t)i * pl->a.canon_beats * ARR_TICKS_PER_BEAT;
        /* the chain slot the tick falls in; a loop is followed round */
        v->next = 0;
        enter_slot(pl, i, 0);
        for (guard = 0; l >= v->slot_end && guard < 0xFFFF; guard++) {
            unsigned slot = pl->pat.bars ? 0 : next_slot(&pl->a, v->slot);

            v->next = v->slot_end;
            if (slot == ARR_CHAIN) {
                v->done = 1;
                break;
            }
            enter_slot(pl, i, slot);
        }
        /* and the first note in it that starts on or after the tick */
        while (!v->done && v->note < v->end && v->next < l) {
            v->next += v->take ? step_tick(&pl->pat, v->note + 1u) - step_tick(&pl->pat, v->note) : (int32_t)note_ticks(&pl->a, monks_part[i][v->note]);
            v->note++;
        }
    }
}

/* ---- keys playing over it ------------------------------------------- */

VB_COLD_CODE static int take(arr_player *pl, vocal_tract *const tract[ARR_PARTS], int part)
{
    arr_voice *v = &pl->v[part];

    vt_cut(tract[part]);
    v->lent = 1;
    v->sounding = 0;
    return part;
}

VB_COLD_CODE int arr_lend(arr_player *pl, vocal_tract *const tract[ARR_PARTS], unsigned gp)
{
    int i, best = -1;
    unsigned nearest = 0xFFFF;

    /* the part being recorded, then a part that is silent anyway */
    if (pl->rec_state == ARR_REC_ON && !pl->v[pl->rec_part].lent)
        return take(pl, tract, pl->rec_part);
    for (i = 0; i < ARR_PARTS; i++) {
        const arr_voice *v = &pl->v[i];

        if (!v->lent && (!hears(pl, i) || v->done || pl->paused || (pl->pat.bars && !v->sounding)))
            return take(pl, tract, i);
    }
    /* else the one singing nearest the key */
    for (i = 0; i < ARR_PARTS; i++) {
        const arr_voice *v = &pl->v[i];
        int at = (int)v->pitch + 4 * pl->a.part[i].transpose;
        unsigned d = (unsigned)(at > (int)gp ? at - (int)gp : (int)gp - at);

        if (!v->lent && d < nearest) {
            nearest = d;
            best = i;
        }
    }
    return best < 0 ? -1 : take(pl, tract, best);
}

VB_COLD_CODE int arr_lend_part(arr_player *pl, vocal_tract *const tract[ARR_PARTS], int part)
{
    if (part < 0 || part >= ARR_PARTS || pl->v[part].lent)
        return -1;
    return take(pl, tract, part);
}

VB_COLD_CODE void arr_return(arr_player *pl, int part)
{
    arr_voice *v;

    if (part < 0 || part >= ARR_PARTS)
        return;
    v = &pl->v[part];
    v->lent = 0;
    v->sounding = 0;
    v->p.ga = 0;           /* its next hymn note comes in softly */
}

/* ---- keys that sing a part ------------------------------------------ */

#define KEY_HOLD_STEPS 72   /* about 50 ms more of a held key's sound */

/* The part as a key sings it: its level and place, not its transpose. */
VB_COLD_CODE static arr_part key_part(const arr_player *pl, int part)
{
    arr_part ap = pl->a.part[part & (ARR_PARTS - 1)];

    ap.transpose = 0;
    return ap;
}

VB_COLD_CODE void arr_key_attack(arr_player *pl, int part, int key, vt_params *p, vocal_tract *vt)
{
    arr_part ap = key_part(pl, part);
    int gp = (key + 12) * 4 - MONKS_SHIFT;    /* the score byte whose written pitch is the key's */
    unsigned i;

    part &= ARR_PARTS - 1;
    if (gp < 4)
        gp = 4;
    if (gp > 252)
        gp = 252;
    if (ap.sings == ARR_SEVEN) {
        monks_seven_note(p, part, (unsigned)gp & 0xFCu, &pl->n);
        vt_set_attenuation(vt, 0);
    } else {
        monks_hymn_note(p, part, (unsigned)gp & 0xFCu, &pl->rnd, &pl->n);
        vt_set_attenuation(vt, MONKS_ATTENUATION);
    }
    vt_cut(vt);
    for (i = 0; i < pl->n.rest_from; i++)
        put(vt, &ap, &pl->n.p[i], (uint32_t)pl->n.time[i] * 100u / pl->n.pace);
    if (pl->n.rest_from)
        *p = pl->n.p[pl->n.rest_from - 1u];   /* the sound it holds */
}

VB_COLD_CODE void arr_key_hold(const arr_player *pl, int part, const vt_params *p, vocal_tract *vt)
{
    arr_part ap = key_part(pl, part);

    put(vt, &ap, p, KEY_HOLD_STEPS);
}

VB_COLD_CODE void arr_key_release(const arr_player *pl, int part, vt_params *p, vocal_tract *vt)
{
    arr_part ap = key_part(pl, part);

    p->ga = p->aa = p->fa = p->na = 0;
    vt_cut(vt);
    put(vt, &ap, p, FADE_STEPS);
}

VB_COLD_CODE void arr_record(arr_player *pl, int part)
{
    /* ORIGINAL plays a fixed score, with no phrases to record into */
    if (part < 0 || part >= ARR_PARTS || pl->a.stagger == ARR_STAGGER_ORIGINAL || pl->pat.bars) {
        pl->rec_state = ARR_REC_OFF;
        pl->rec_gp = 0;
        return;
    }
    pl->rec_part = (uint8_t)part;
    pl->rec_state = ARR_REC_ARMED;
    pl->rec_gp = 0;
}

VB_COLD_CODE void arr_record_key(arr_player *pl, unsigned gp, bool down)
{
    int part = pl->rec_part;
    int32_t at = (int32_t)pl->clock - pl->rec_start;
    int written, s, k;

    if (pl->rec_state != ARR_REC_ON || !pl->run)
        return;
    if (pl->stagger == ARR_STAGGER_CANON)
        at -= part * pl->a.canon_beats * ARR_TICKS_PER_BEAT;
    /* to the nearest sixteenth */
    s = (int)((at + ARR_STEP_TICKS / 2) / ARR_STEP_TICKS);
    if (at < -ARR_STEP_TICKS / 2)
        s = -1;
    if (!down) {
        if (!pl->rec_gp || gp != pl->rec_gp)
            return;     /* not the key being recorded */
        if (s <= pl->rec_from)
            s = pl->rec_from + 1;    /* at least a sixteenth */
        for (k = pl->rec_from + 1; k < s && k < ARR_TAKE_STEPS; k++)
            if (pl->rec.step[k] == ARR_TAKE_REST)
                pl->rec.step[k] = ARR_TAKE_TIE;
        pl->rec_gp = 0;
        return;
    }
    if (s < 0 || s >= ARR_TAKE_STEPS)
        return;
    if (pl->rec_gp) {
        /* legato: the held note lasts until this one */
        for (k = pl->rec_from + 1; k < s; k++)
            if (pl->rec.step[k] == ARR_TAKE_REST)
                pl->rec.step[k] = ARR_TAKE_TIE;
    }
    /* as written: the part's transpose is added back when it plays */
    written = (int)gp - 4 * pl->a.part[part].transpose;
    if (written < 4)
        written = 4;
    if (written > 248)
        written = 248;
    pl->rec.step[s] = (uint8_t)(written & ~3);
    for (k = s + 1; k < ARR_TAKE_STEPS && pl->rec.step[k] == ARR_TAKE_TIE; k++)
        pl->rec.step[k] = ARR_TAKE_REST;    /* an earlier note's tail, now cut */
    pl->rec_gp = (uint8_t)gp;
    pl->rec_from = (uint8_t)s;
}

VB_COLD_CODE void arr_cue(arr_player *pl, unsigned phrase)
{
    int i;

    if (!pl->run || phrase >= ARR_PHRASES || pl->stagger == ARR_STAGGER_ORIGINAL || pl->pat.bars)
        return;
    /* parts that took the last cue, or were never offered one, take this */
    pl->cue_count++;
    for (i = 0; i < ARR_PARTS; i++) {
        if (pl->v[i].cue_seen == pl->cue_count)
            pl->v[i].cue_seen--;
    }
    pl->cue = (uint8_t)(phrase + 1);
}
