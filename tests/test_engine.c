/*
 * Engine tests.
 *
 *   test_engine <path to tests/golden>
 *
 * The golden tests compare the C vocal tract and spatializer, sample for
 * sample, against hashes produced by running the original Propeller assembly
 * (tools/pasm_ref.py). The rest check the queue, the voice logic and the
 * instrument's key handling.
 */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hostlib.h"
#include "resampler.h"
#include "song_template.h"
#include "spatializer.h"
#include "verbalizer.h"
#include "vt_tables.h"

static int failures;
static int checks;

#define CHECK(cond)                                                        \
    do {                                                                   \
        checks++;                                                          \
        if (!(cond)) {                                                     \
            failures++;                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                  \
    } while (0)

/* ---- helpers ------------------------------------------------------------ */

static int32_t peak(const int32_t *s, size_t n)
{
    int64_t best = 0;
    size_t i;

    for (i = 0; i < n; i++) {
        int64_t a = s[i] < 0 ? -(int64_t)s[i] : s[i];

        if (a > best)
            best = a;
    }
    return best > INT32_MAX ? INT32_MAX : (int32_t)best;
}

/* Render `n` samples in pieces of `chunk` and append them to `out`. */
static void render(verbalizer *vb, samples *out, size_t n, size_t chunk)
{
    while (n) {
        size_t c = n < chunk ? n : chunk;
        int32_t *dst = samples_reserve(out, c);

        if (!dst) {
            printf("out of memory\n");
            exit(1);
        }
        vb_render(vb, dst, c);
        samples_commit(out, c);
        n -= c;
    }
}

/* trigger "boot", sustain "a" with vibrato, release "oh" */
static const uint8_t tsr_patch[VB_NUM_POTS] = {
    115, 20, 90, 0, 0, 87, 60, 90, 12, 150, 101, 40, 0, 60, 0, 0
};

static void load_patch(verbalizer *vb, const uint8_t *patch)
{
    memcpy(vb->pot, patch, VB_NUM_POTS);
}

static unsigned total_dropped(const verbalizer *vb)
{
    unsigned n = 0;
    int i;

    for (i = 0; i < VB_VOICES; i++)
        n += vb->voice[i].dropped;
    return n;
}

static int voices_busy(const verbalizer *vb)
{
    int n = 0, i;

    for (i = 0; i < VB_VOICES; i++)
        n += !vb_voice_done(&vb->voice[i]);
    return n;
}

static bool some_voice_has_key(const verbalizer *vb, int key)
{
    int i;

    for (i = 0; i < VB_VOICES; i++) {
        if (vb->voice_key[i] == key)
            return true;
    }
    return false;
}

/* ---- tests -------------------------------------------------------------- */

static void test_tables(void)
{
    vt_tables_init(); /* only does anything when built with VT_TABLES_IN_RAM */
    CHECK(vt_antilog_table[0] == 0);
    CHECK(vt_antilog_table[1] == 22);
    CHECK(vt_antilog_table[2047] == 65492);
    CHECK(vt_sine_table[0] == 0);
    CHECK(vt_sine_table[1] == 50);
    CHECK(vt_sine_table[2048] == 65535);

    /* the start-up generator used on the FM-1 gives the same tables exactly */
    {
        static uint16_t antilog[2048], sine[2049];

        vt_tables_generate(antilog, sine);
        CHECK(memcmp(antilog, vt_antilog_table, sizeof antilog) == 0);
        CHECK(memcmp(sine, vt_sine_table, sizeof sine) == 0);
        /* and the spatializer's log table: antilog is free again to hold it */
        vt_log_table_generate(antilog);
        CHECK(memcmp(antilog, sp_log_table, sizeof antilog) == 0);
    }
}

static bool file_exists(const char *path)
{
    FILE *f = fopen(path, "r");

    if (f)
        fclose(f);
    return f != NULL;
}

static void test_golden(const char *dir)
{
    char path[1024], line[256], err[256];
    FILE *f;
    int rows = 0;

    snprintf(path, sizeof path, "%s/hashes.txt", dir);
    f = fopen(path, "r");
    CHECK(f != NULL);
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        char name[128];
        unsigned long count;
        uint64_t want, got;
        samples s = { 0 };

        if (line[0] == '#' || sscanf(line, "%127s %lu %" SCNx64, name, &count, &want) != 3)
            continue;
        rows++;
        /* a tract script, or else a spatializer script */
        snprintf(path, sizeof path, "%s/%s.vts", dir, name);
        if (!(file_exists(path) ? vts_play(path, &s, err, sizeof err)
                                : (snprintf(path, sizeof path, "%s/%s.vss", dir, name),
                                   vss_play(path, &s, err, sizeof err)))) {
            printf("FAIL %s\n", err);
            failures++;
            continue;
        }
        got = samples_hash(&s);
        if (s.count != count || got != want) {
            printf("FAIL golden %s: got %zu %016" PRIx64 ", want %lu %016" PRIx64 "\n",
                   name, s.count, got, count, want);
            failures++;
        } else {
            printf("  golden %-12s %6zu samples, bit-exact, peak %d\n",
                   name, s.count, peak(s.data, s.count));
        }
        checks++;
        CHECK(peak(s.data, s.count) > 0);
        samples_free(&s);
    }
    fclose(f);
    CHECK(rows >= 8);
}

static void test_tract_queue(void)
{
    static vocal_tract vt;
    vt_params p;
    int i;

    memset(&p, 0, sizeof p);
    vt_init(&vt);
    CHECK(vt_empty(&vt));
    CHECK(!vt_full(&vt));

    /* a silent tract stays at exactly zero */
    for (i = 0; i < 1000; i++)
        CHECK(vt_tick(&vt) == 0);

    /* the queue reports "full" at the original's 8 and refuses past 32 */
    for (i = 0; i < VT_QUEUE_FRAMES; i++) {
        CHECK(vt_full(&vt) == (i >= VT_ORIGINAL_FRAMES));
        CHECK(vt_go(&vt, &p, 2));
    }
    CHECK(!vt_go(&vt, &p, 2));
    CHECK(vt_queued(&vt) == VT_QUEUE_FRAMES);
}

static void test_tract_timing(void)
{
    static vocal_tract vt;
    vt_params p;
    int i;

    /* A frame of `time` steps lasts time * 14 samples, after the one sample
     * the tract spends starting up. */
    memset(&p, 0, sizeof p);
    p.f1 = 200;
    p.gp = 100;
    vt_init(&vt);
    CHECK(vt_go(&vt, &p, 10));
    for (i = 0; i < 10 * VT_SAMPLES_PER_STEP; i++)
        vt_tick(&vt);
    CHECK(!vt_empty(&vt));
    vt_tick(&vt);
    CHECK(vt_empty(&vt));

    /* once the queue runs dry, parameters land exactly on the frame's values */
    for (i = 0; i < 2 * VT_SAMPLES_PER_STEP; i++)
        vt_tick(&vt);
    CHECK(vt.cur[5] == (uint32_t)200 << 24); /* f1 */
    CHECK(vt.cur[2] == (uint32_t)100 << 24); /* gp */

    /* gp = 100 is tuned to 110.00 Hz */
    {
        uint32_t before = vt.gphase;
        double hz;

        vt_tick(&vt);
        hz = (double)(uint32_t)(vt.gphase - before) * VT_SAMPLE_RATE / 4294967296.0;
        CHECK(hz > 109.9 && hz < 110.1);
    }

    /* time is clamped to at least 2 steps, and pace scales it */
    vt_init(&vt);
    vt_go(&vt, &p, 0);
    CHECK(vt.queue[0].step == 0x01000000u / 2);
    vt_set_pace(&vt, 50);
    vt_go(&vt, &p, 10);
    CHECK(vt.queue[1].step == 0x01000000u / 20);
    vt_set_pace(&vt, 0); /* ignored */
    CHECK(vt.pace == 50);
}

/* Play a steady "ah" at the given glottal amplitude and report the largest
 * step between neighbouring samples; a wrap shows up as a step near 2^32. */
static int64_t ah_max_step(int ga, bool saturate, uint64_t *hash)
{
    static vocal_tract vt;
    samples s = { 0 };
    vt_params p;
    int64_t worst = 0;
    int32_t *dst;
    size_t i;

    memset(&p, 0, sizeof p);
    p.gp = 100;
    p.f1 = 37;
    p.f2 = 54;
    p.f3 = 128;
    p.f4 = 178;
    vt_init(&vt);
    vt_set_saturate(&vt, saturate);
    vt_go(&vt, &p, 1);
    p.ga = (uint8_t)ga;
    vt_go(&vt, &p, 20);
    dst = samples_reserve(&s, 8000);
    if (!dst) {
        printf("out of memory\n");
        exit(1);
    }
    vt_render(&vt, dst, 8000);
    samples_commit(&s, 8000);
    for (i = 1; i < s.count; i++) {
        int64_t step = (int64_t)s.data[i] - s.data[i - 1];

        if (step < 0)
            step = -step;
        if (step > worst)
            worst = step;
    }
    *hash = samples_hash(&s);
    samples_free(&s);
    return worst;
}

static void test_tract_saturate(void)
{
    const int64_t full_scale = (int64_t)1 << 31;
    uint64_t wrap_hash, sat_hash;
    int64_t wrap_step, sat_step;

    /* a sound that does not overflow is the same either way, bit for bit */
    ah_max_step(40, false, &wrap_hash);
    ah_max_step(40, true, &sat_hash);
    CHECK(wrap_hash == sat_hash);

    /* overdriven, the original wraps from rail to rail; saturating clips */
    wrap_step = ah_max_step(150, false, &wrap_hash);
    sat_step = ah_max_step(150, true, &sat_hash);
    CHECK(wrap_hash != sat_hash);
    CHECK(wrap_step > full_scale + full_scale / 2);
    CHECK(sat_step < full_scale);
}

static void test_voice(void)
{
    static vb_voice v;
    uint8_t pot[VB_NUM_POTS];

    memset(pot, 0, sizeof pot);
    vb_voice_start(&v, pot);
    CHECK(v.p.gp == 52); /* key 1 */
    CHECK(v.p.ga == 0);
    CHECK(v.p.f1 == 25 && v.p.f2 == 76 && v.p.f3 == 128 && v.p.f4 == 179);
    CHECK(vt_queued(&v.vt) == 1);

    /* key 13 is A2, the tract's gp = 100 */
    pot[VB_POT_TRIG_PHONEME] = VB_PH_EE * 7;
    pot[VB_POT_TRIG_VOLUME] = 90;
    pot[VB_POT_TRIG_VIB_DEPTH] = 30;
    pot[VB_POT_TRIG_VIB_RATE] = 156;
    vb_voice_trigger(&v, 13);
    CHECK(v.p.gp == 100);
    CHECK(v.p.vp == 10);
    CHECK(v.p.vr == 52);
    CHECK(v.p.f1 == 14);     /* 280 Hz in 19.53 Hz units */
    CHECK(v.p.f2 == 104);
    CHECK(v.p.f3 == 155);
    CHECK(v.p.f4 == 184);    /* 3600 Hz; the original wrapped this to 44 */
    CHECK(v.p.ga == 30 - 6); /* volume 30, backed off by key / 2 */
    CHECK(vt_queued(&v.vt) == 1 + 7);

    /* the formula phonemes use 19.53 Hz units */
    pot[VB_POT_SUS_PHONEME] = VB_PH_BEET * 7;
    pot[VB_POT_SUS_VOLUME] = 9;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.f1 == 15 && v.p.f2 == 102 && v.p.f3 == 158 && v.p.f4 == 189);
    CHECK(v.p.aa == 3);
    CHECK(v.p.ga == 0); /* volume 3 is below the back-off of 6: silent */
    while (!vb_voice_done(&v)) /* make room in the queue */
        vt_tick(&v.vt);
    pot[VB_POT_SUS_VOLUME] = 21;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.ga == 1); /* 7 - 6: just above it */
    vb_voice_sustain(&v, 1);
    CHECK(v.p.ga == 7); /* no back-off on the lowest key */

    /* release ends silent */
    vb_voice_release(&v, 13);
    CHECK(v.p.ga == 0 && v.p.aa == 0);
    CHECK(vt_queued(&v.vt) == 7 + 7 + 8);
    CHECK(v.dropped == 0);

    /* keys beyond the original keyboard clamp instead of wrapping */
    vb_voice_start(&v, pot);
    vb_voice_trigger(&v, 60);
    CHECK(v.p.gp == 255);
    vb_voice_trigger(&v, -20);
    CHECK(v.p.gp == 0);
    vb_voice_null(&v);
    CHECK(v.p.ga == 0);

    /* frication and nasal do not carry over from one phoneme to the next */
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);
    pot[VB_POT_SUS_VOLUME] = 90;
    pot[VB_POT_SUS_PHONEME] = VB_PH_NOISE * 7;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.fa == 40 && v.p.ff == 200);
    pot[VB_POT_SUS_PHONEME] = VB_PH_SUSTAIN_AH * 7;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.fa == 0 && v.p.na == 20);
    pot[VB_POT_SUS_PHONEME] = VB_PH_HAT * 7;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.fa == 0 && v.p.na == 0);
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);
    /* ...and a release ends with frication off */
    pot[VB_POT_REL_PHONEME] = VB_PH_NOISE * 7;
    vb_voice_release(&v, 13);
    CHECK(v.p.fa == 0 && v.p.ga == 0 && v.p.aa == 0);
    pot[VB_POT_REL_PHONEME] = 0;
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);

    /* velocity scales the amplitudes that are queued; bend shifts the pitch */
    pot[VB_POT_SUS_PHONEME] = VB_PH_BEET * 7;
    v.velocity = 64;
    v.bend = 8;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.gp == 108);
    CHECK(v.p.ga == 24); /* the back-off still goes by the key, not the bend */
    CHECK(v.vt.queue[v.vt.head].par[1] == 24 * 64 / 127);
    CHECK(v.vt.queue[v.vt.head].par[0] == 3 * 64 / 127);
    v.velocity = 127;
    v.bend = 0;
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);

    /* the mod wheel raises the queued vibrato depth, never lowers it, and
     * gives a rate only where the knobs set none */
    pot[VB_POT_SUS_VIB_DEPTH] = 2 * 3;
    pot[VB_POT_SUS_VIB_RATE] = 0;
    v.mod = 5;
    vb_voice_sustain(&v, 13);
    CHECK(v.p.vp == 2 && v.p.vr == 0); /* the staged frame is the knobs' */
    CHECK(v.vt.queue[v.vt.head].par[3] == 5);
    CHECK(v.vt.queue[v.vt.head].par[4] == VB_MOD_VIBRATO_RATE);
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);
    pot[VB_POT_SUS_VIB_DEPTH] = 9 * 3;
    pot[VB_POT_SUS_VIB_RATE] = 40 * 3;
    vb_voice_sustain(&v, 13);
    CHECK(v.vt.queue[v.vt.head].par[3] == 9);
    CHECK(v.vt.queue[v.vt.head].par[4] == 40);
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);
    v.mod = 0;
    pot[VB_POT_SUS_VIB_DEPTH] = 0;
    vb_voice_sustain(&v, 13);
    CHECK(v.vt.queue[v.vt.head].par[3] == 0);
    CHECK(v.vt.queue[v.vt.head].par[4] == 40);
    pot[VB_POT_SUS_VIB_RATE] = 0;
    while (!vb_voice_done(&v))
        vt_tick(&v.vt);

    /* the closing fade leaves the formants alone whatever the knobs say */
    pot[VB_POT_REL_TIME] = VB_PH_HAT * 7;
    vb_voice_sustain(&v, 13);
    vb_voice_null(&v);
    CHECK(v.p.f1 == 15 && v.p.f2 == 102);
    CHECK(v.p.gp == 52 && v.p.ga == 0);
}

static void test_instrument_silence(void)
{
    static verbalizer vb;
    samples s = { 0 };

    vb_init(&vb);
    CHECK(vb.mode == VB_MODE_TSR);
    CHECK(vb.voice[0].vt.saturate && vb.voice[3].vt.saturate);
    vb_set_crackle(&vb, true);
    CHECK(!vb.voice[0].vt.saturate && !vb.voice[3].vt.saturate);
    vb_set_crackle(&vb, false);
    CHECK(vb.voice[0].vt.saturate && vb.voice[3].vt.saturate);
    render(&vb, &s, 4000, 256);
    CHECK(peak(s.data, s.count) == 0);
    CHECK(vb_idle(&vb));
    CHECK(!vb_note_on(&vb, 19));
    CHECK(!vb_note_on(&vb, 84));
    CHECK(!vb_note_off(&vb, 200));
    samples_free(&s);
}

static void test_instrument_tsr(void)
{
    static verbalizer vb;
    samples s = { 0 };
    int32_t loud, quiet;

    vb_init(&vb);
    load_patch(&vb, tsr_patch);

    CHECK(vb_note_on(&vb, 45));
    render(&vb, &s, 10000, 256);
    loud = peak(s.data + 6000, 4000);
    CHECK(loud > (1 << 24)); /* sustaining */
    CHECK(!vb_idle(&vb));
    CHECK(vb.voice_key[0] == 45 - VB_MIDI_OFFSET);
    CHECK(vb.voice[0].p.gp == 100);

    CHECK(vb_note_off(&vb, 45));
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));
    quiet = peak(s.data + s.count - 2000, 2000);
    CHECK(quiet < loud / 1000);
    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

static void test_instrument_polyphony(void)
{
    static verbalizer vb;
    samples s = { 0 };
    int note;

    vb_init(&vb);
    load_patch(&vb, tsr_patch);

    /* five keys, four voices: the fifth waits */
    for (note = 40; note < 45; note++)
        vb_note_on(&vb, note);
    render(&vb, &s, 4000, 256);
    for (note = 40; note < 44; note++)
        CHECK(some_voice_has_key(&vb, note - VB_MIDI_OFFSET));
    CHECK(!some_voice_has_key(&vb, 44 - VB_MIDI_OFFSET));

    /* ...and takes over the first voice to come free */
    vb_note_off(&vb, 41);
    render(&vb, &s, 20000, 256);
    CHECK(some_voice_has_key(&vb, 44 - VB_MIDI_OFFSET));
    CHECK(!some_voice_has_key(&vb, 41 - VB_MIDI_OFFSET));

    vb_all_keys_up(&vb);
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));
    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

static void test_instrument_words(void)
{
    static verbalizer vb;
    samples s = { 0 };

    vb_init(&vb);
    vb_set_mode(&vb, VB_MODE_WORDS);
    vb.pot[VB_POT_WORD_TIME] = 60;
    vb_note_on(&vb, 45);
    render(&vb, &s, 12000, 256);
    CHECK(peak(s.data, 8000) > (1 << 24));
    /* the word ends by itself while the key is still down */
    CHECK(voices_busy(&vb) == 0);
    CHECK(!vb_idle(&vb));
    CHECK(peak(s.data + 11000, 1000) < (1 << 16));
    vb_note_off(&vb, 45);
    render(&vb, &s, 200, 256);
    CHECK(vb_idle(&vb));
    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

#ifndef VB_NO_EXTRAS
/* The words and consonants added to the original's. */
static void test_instrument_extras(void)
{
    static verbalizer vb;
    static const uint8_t lengths[] = { 0, 40, 255 };
    uint64_t seen[VB_WORDS];
    int word, i, j;

    /* every word, at the shortest, the usual and the longest LENGTH */
    for (word = 1; word < VB_WORDS; word++) {
        for (i = 0; i < 3; i++) {
            samples s = { 0 };

            vb_init(&vb);
            vb_set_mode(&vb, VB_MODE_WORDS);
            vb.pot[VB_POT_WORD] = VB_WORD_POT(word);
            vb.pot[VB_POT_WORD_TIME] = lengths[i];
            vb_note_on(&vb, 45);
            render(&vb, &s, 140000, 256);
            CHECK(peak(s.data, 140000) > (1 << 23));
            /* well short of the overflow at 1 << 31 */
            CHECK(peak(s.data, 140000) < (1 << 30));
            /* it ends by itself, and fits the tract's queue */
            CHECK(voices_busy(&vb) == 0);
            CHECK(peak(s.data + 139000, 1000) < (1 << 16));
            CHECK(total_dropped(&vb) == 0);
            if (i == 1)
                seen[word] = samples_hash(&s);
            samples_free(&s);
        }
    }
    for (i = 1; i < VB_WORDS; i++)
        for (j = 1; j < i; j++)
            CHECK(seen[i] != seen[j]);

    /* the knob's top value says the last word */
    {
        samples s = { 0 };

        vb_init(&vb);
        vb_set_mode(&vb, VB_MODE_WORDS);
        vb.pot[VB_POT_WORD] = 255;
        vb.pot[VB_POT_WORD_TIME] = 40;
        vb_note_on(&vb, 45);
        render(&vb, &s, 140000, 256);
        CHECK(samples_hash(&s) == seen[VB_WORDS - 1]);
        samples_free(&s);
    }

    /* every consonant as the sustained phoneme: it sounds, follows its
     * volume knob down to silence, and stops on release */
    for (i = VB_PH_M; i <= VB_PH_G; i++) {
        samples s = { 0 };

        if (i == VB_PH_BLAH || i == VB_PH_SUSTAIN_AH)
            continue;
        vb_init(&vb);
        vb.pot[VB_POT_TRIG_PHONEME] = 0;
        vb.pot[VB_POT_TRIG_TIME] = 5;
        vb.pot[VB_POT_SUS_PHONEME] = (uint8_t)(i * 7 + 3);
        vb.pot[VB_POT_SUS_TIME] = 20;
        vb.pot[VB_POT_SUS_VOLUME] = 90;
        vb.pot[VB_POT_REL_PHONEME] = 0;
        vb.pot[VB_POT_REL_TIME] = 10;
        vb_note_on(&vb, 45);
        render(&vb, &s, 8000, 256);
        CHECK(peak(s.data + 4000, 4000) > (1 << 21));
        CHECK(peak(s.data + 4000, 4000) < (1 << 30));
        vb_note_off(&vb, 45);
        render(&vb, &s, 8000, 256);
        CHECK(peak(s.data + 15000, 1000) < (1 << 16));
        CHECK(total_dropped(&vb) == 0);
        samples_free(&s);

        memset(&s, 0, sizeof s);
        vb_init(&vb);
        vb.pot[VB_POT_TRIG_PHONEME] = 0;
        vb.pot[VB_POT_SUS_PHONEME] = (uint8_t)(i * 7 + 3);
        vb.pot[VB_POT_SUS_TIME] = 20;
        vb.pot[VB_POT_SUS_VOLUME] = 0;
        vb.pot[VB_POT_REL_PHONEME] = 0;
        vb_note_on(&vb, 45);
        render(&vb, &s, 8000, 256);
        CHECK(peak(s.data + 4000, 4000) < (1 << 16));
        samples_free(&s);
    }
}
/* Speech sent as steps (vb_say): longer than the tract's queue, beside the
 * keys, over an arrangement, and stopped. */
static void test_instrument_say(void)
{
    static verbalizer vb;
    static uint8_t steps[336 * VB_SAY_STEP];
    samples s = { 0 }, t = { 0 };
    unsigned i, total = 0;

    /* every sound, soft and full, and numbers that are no sound */
    for (i = 0; i < 336; i++) {
        steps[3 * i] = (uint8_t)(i * 7 % 128);
        steps[3 * i + 1] = (uint8_t)(1 + i * 5 % 40);
        steps[3 * i + 2] = (uint8_t)(VB_SAY_LEVEL + (int)(i % 17) - 8);
        total += steps[3 * i + 1] * (unsigned)VB_SAY_UNIT;
    }
    vb_init(&vb);
    CHECK(!vb_saying(&vb) && vb_voice_sounds() == 34);
    vb_say(&vb, steps, 336, 16);
    CHECK(vb_saying(&vb) && !vb_idle(&vb));
    /* 700 us a tract step is 14 samples; the frames set_sound adds and the
     * fade are at most two more a step */
    render(&vb, &s, total * 14, 256);
    CHECK(!vb_idle(&vb));
    CHECK(peak(s.data, total * 14) > (1 << 23) && peak(s.data, total * 14) < (1 << 30));
    render(&vb, &s, 336 * 28 + 4000, 256);
    CHECK(vb_idle(&vb) && total_dropped(&vb) == 0);

    /* at the shortest times the queue never runs dry or over */
    for (i = 0; i < 336; i++)
        steps[3 * i + 1] = 1;
    vb_say(&vb, steps, 336, 16);
    for (i = 0; i < 600 && vb_saying(&vb); i++) {
        render(&vb, &t, 40, 40);
        CHECK(!vb_saying(&vb) || voices_busy(&vb) == 1);
    }
    CHECK(!vb_saying(&vb) && total_dropped(&vb) == 0);

    /* three keys play beside it, a fourth waits; stopping it lets that in */
    for (i = 0; i < 336; i++) {
        steps[3 * i] = 20;
        steps[3 * i + 1] = 40;
    }
    vb_init(&vb);
    vb.pot[VB_POT_TRIG_TIME] = vb.pot[VB_POT_SUS_TIME] = 20;
    vb_say(&vb, steps, 336, 16);
    render(&vb, &t, 400, 40);
    for (i = 0; i < 4; i++)
        vb_note_on(&vb, 50 + (int)i);
    render(&vb, &t, 4000, 40);
    CHECK(voices_busy(&vb) == 4 && some_voice_has_key(&vb, 52 - VB_MIDI_OFFSET) &&
          !some_voice_has_key(&vb, 53 - VB_MIDI_OFFSET));
    vb_say(&vb, steps, 0, 16);
    CHECK(!vb_saying(&vb));
    render(&vb, &t, 4000, 40);
    CHECK(some_voice_has_key(&vb, 53 - VB_MIDI_OFFSET));

    /* its last steps, queued ahead, are stopped too */
    vb_init(&vb);
    vb_say(&vb, steps, 4, 16);
    render(&vb, &t, 1000, 40);
    CHECK(!vb_saying(&vb) && !vb_idle(&vb));
    vb_say(&vb, steps, 0, 16);
    render(&vb, &t, 1000, 40);
    CHECK(vb_idle(&vb));

    /* a mode change stops it, and a demo gives way to it */
    vb_say(&vb, steps, 336, 16);
    vb_set_mode(&vb, VB_MODE_WORDS);
    CHECK(!vb_saying(&vb));
    vb_demo_start(&vb, MONKS_HYMN);
    render(&vb, &t, 4000, 40);
    vb_say(&vb, steps, 8, 16);
    render(&vb, &t, 60000, 40);
    CHECK(!vb_demo_playing(&vb) && !vb_saying(&vb) && vb_idle(&vb));

    /* an arrangement lends it a voice and gets it back; a song that starts
     * takes it */
    vb_arrange_start(&vb, &vb.arr.a);
    render(&vb, &t, 40000, 40);
    vb_say(&vb, steps, 8, 16);
    render(&vb, &t, 400, 40);
    CHECK(vb.lent != 0 && vb_arrange_playing(&vb));
    render(&vb, &t, 20000, 40);
    CHECK(vb.lent == 0 && vb_arrange_playing(&vb) && total_dropped(&vb) == 0);
    vb_say(&vb, steps, 336, 16);
    render(&vb, &t, 400, 40);
    vb_arrange_start(&vb, &vb.arr.a);
    CHECK(!vb_saying(&vb));
    samples_free(&s);
    samples_free(&t);
}

#endif

static void test_instrument_formants(void)
{
    static verbalizer vb;
    samples s = { 0 };

    vb_init(&vb);
    vb_set_mode(&vb, VB_MODE_FORMANTS);
    vb.pot[VB_POT_FM_F1] = 37;
    vb.pot[VB_POT_FM_F2] = 54;
    vb.pot[VB_POT_FM_F3] = 128;
    vb.pot[VB_POT_FM_F4] = 179;
    vb.pot[VB_POT_FM_PITCH] = 128; /* no transpose */
    vb.pot[VB_POT_FM_TIME] = 10;
    vb.pot[VB_POT_FM_GA] = 90;

    vb_note_on(&vb, 45);
    render(&vb, &s, 8000, 256);
    CHECK(peak(s.data + 4000, 4000) > (1 << 24));
    CHECK(vb.voice[0].p.gp == 100);
    CHECK(vb.voice[0].p.f1 == 37);
    /* only voice 0 plays in this mode */
    CHECK(vb_voice_done(&vb.voice[1]) && vb_voice_done(&vb.voice[2]) && vb_voice_done(&vb.voice[3]));

    /* knob changes are picked up while the key is held */
    vb.pot[VB_POT_FM_F1] = 14;
    render(&vb, &s, 2000, 256);
    CHECK(vb.voice[0].p.f1 == 14);

    vb_note_off(&vb, 45);
    render(&vb, &s, 8000, 256);
    CHECK(vb_idle(&vb));
    CHECK(peak(s.data + s.count - 2000, 2000) < (1 << 16));

    /* a release that lands just after the queue was refilled still fades */
    vb_note_on(&vb, 45);
    do {
        render(&vb, &s, 1, 1);
    } while (vt_queued(&vb.voice[0].vt) < VT_ORIGINAL_FRAMES);
    vb_note_off(&vb, 45);
    render(&vb, &s, 8000, 256);
    CHECK(vb_idle(&vb));
    CHECK(vb.voice[0].p.ga == 0);
    CHECK(peak(s.data + s.count - 2000, 2000) < (1 << 16));

    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

static void test_instrument_first_note(void)
{
    uint64_t hash[2];
    int crackle;

    /* A fresh voice's first note must not overload: with and without the
     * crackle it has to come out the same, which it only does if nothing
     * overflowed. Four notes, so all four voices are fresh. In mono, because
     * the crackle also changes how the voices enter the spatializer. */
    for (crackle = 0; crackle < 2; crackle++) {
        static verbalizer vb;
        samples s = { 0 };
        int note;

        vb_init(&vb);
        vb_set_stereo(&vb, false);
        vb_set_crackle(&vb, crackle != 0);
        load_patch(&vb, tsr_patch);
        for (note = 45; note < 49; note++) {
            vb_note_on(&vb, note);
            render(&vb, &s, 3000, 256);
        }
        hash[crackle] = samples_hash(&s);
        samples_free(&s);
    }
    CHECK(hash[0] == hash[1]);
}

static void test_instrument_rest(void)
{
    static verbalizer vb;
    samples s = { 0 };
    size_t i;
    bool all_zero = true;

    /* after a note the output comes back to exactly zero */
    vb_init(&vb);
    load_patch(&vb, tsr_patch);
    vb.pot[VB_POT_SUS_PHONEME] = VB_PH_NOISE * 7; /* used to hiss for ever */
    vb_note_on(&vb, 45);
    render(&vb, &s, 6000, 256);
    vb_note_off(&vb, 45);
    render(&vb, &s, 30000, 256);
    for (i = s.count - 10000; i < s.count; i++)
        all_zero = all_zero && s.data[i] == 0;
    CHECK(all_zero);
    CHECK(vb_idle(&vb));
    samples_free(&s);
}

static void test_instrument_midi(void)
{
    static verbalizer vb;
    samples s = { 0 };
    int32_t loud, soft;

    vb_init(&vb);
    load_patch(&vb, tsr_patch);

    /* a note on and off inside one 2 ms scan still sounds, then ends */
    CHECK(vb_midi(&vb, 0x90, 45, 127));
    CHECK(vb_midi(&vb, 0x80, 45, 0));
    render(&vb, &s, 2000, 256);
    CHECK(peak(s.data, s.count) > (1 << 24));
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));
    s.count = 0;

    /* velocity: a soft note is quieter than a hard one */
    vb_midi(&vb, 0x93, 45, 127);
    render(&vb, &s, 8000, 256);
    loud = peak(s.data + 4000, 4000);
    vb_midi(&vb, 0x93, 45, 0); /* note on with velocity 0 is a note off */
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));
    s.count = 0;
    vb_midi(&vb, 0x90, 45, 40);
    render(&vb, &s, 8000, 256);
    soft = peak(s.data + 4000, 4000);
    CHECK(soft > 0 && soft < loud / 2);

    /* pedal: the note outlives its key, until the pedal comes up */
    CHECK(vb_midi(&vb, 0xB0, VB_CC_PEDAL, 127));
    vb_midi(&vb, 0x80, 45, 0);
    render(&vb, &s, 20000, 256);
    CHECK(!vb_idle(&vb));
    CHECK(peak(s.data + s.count - 4000, 4000) > soft / 2);
    vb_midi(&vb, 0xB0, VB_CC_PEDAL, 0);
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));

    /* pitch bend in quarter-semitone steps: the wheel spans -8..+7 of them */
    CHECK(vb_midi(&vb, 0xE0, 0x7F, 0x7F));
    vb_midi(&vb, 0x90, 45, 127);
    render(&vb, &s, 2000, 256);
    CHECK(vb.voice[0].p.gp == 107);
    vb_midi(&vb, 0xE0, 0, 0); /* fully down */
    render(&vb, &s, 4000, 256);
    CHECK(vb.voice[0].p.gp == 92);
    vb_midi(&vb, 0xE0, 0, 0x40); /* centre */
    render(&vb, &s, 4000, 256);
    CHECK(vb.voice[0].p.gp == 100);

    /* controllers: knobs, mode, crackle, all notes off */
    CHECK(vb_midi(&vb, 0xB0, VB_CC_KNOB_FIRST + 7, 127));
    CHECK(vb.pot[7] == 255);
    vb_midi(&vb, 0xB0, VB_CC_KNOB_FIRST + 7, 0);
    CHECK(vb.pot[7] == 0);
    vb_midi(&vb, 0xB0, VB_CC_KNOB_FIRST + 15, 64);
    CHECK(vb.pot[15] == 129);
    CHECK(vb_midi(&vb, 0xB0, VB_CC_CRACKLE, 127));
    CHECK(!vb.voice[0].vt.saturate);
    vb_midi(&vb, 0xB0, VB_CC_CRACKLE, 0);
    CHECK(vb.voice[0].vt.saturate);
    CHECK(vb_midi(&vb, 0xB0, VB_CC_ALL_NOTES_OFF, 0));
    render(&vb, &s, 20000, 256);
    CHECK(vb_idle(&vb));
    CHECK(vb_midi(&vb, 0xB0, VB_CC_MODE, 0));
    CHECK(vb.mode == VB_MODE_WORDS);
    vb_midi(&vb, 0xB0, VB_CC_MODE, 127);
    CHECK(vb.mode == VB_MODE_FORMANTS);
    vb_midi(&vb, 0xB0, VB_CC_MODE, 64);
    CHECK(vb.mode == VB_MODE_TSR);
    /* mod wheel: 0..127 gives every voice 0..VB_MOD_DEPTH of vibrato */
    CHECK(vb_midi(&vb, 0xB0, VB_CC_MOD, 127));
    CHECK(vb.voice[0].mod == VB_MOD_DEPTH && vb.voice[VB_VOICES - 1].mod == VB_MOD_DEPTH);
    vb_midi(&vb, 0xB0, VB_CC_MOD, 64);
    CHECK(vb.voice[0].mod == 4);
    vb_midi(&vb, 0xB0, VB_CC_MOD, 0);
    CHECK(vb.voice[0].mod == 0);
    CHECK(!vb_midi(&vb, 0xB0, 2, 64));  /* breath controller: not used */
    CHECK(!vb_midi(&vb, 0xC0, 5, 0));   /* program change: not used */
    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

static void test_instrument_mix(void)
{
    static verbalizer vb;
    samples s = { 0 };
    int32_t one, four;
    int note;

    /* the mono mix: one moderate voice is passed through at its own level... */
    vb_init(&vb);
    vb_set_stereo(&vb, false);
    load_patch(&vb, tsr_patch);
    vb_note_on(&vb, 45);
    render(&vb, &s, 8000, 256);
    one = peak(s.data + 4000, 4000);
    CHECK(one > (1 << 24) && one < (1 << 30));

    /* ...and four overdriven ones are squeezed under full scale, not clipped */
    vb.pot[VB_POT_SUS_VOLUME] = 255;
    for (note = 46; note < 49; note++)
        vb_note_on(&vb, note);
    render(&vb, &s, 12000, 256);
    four = peak(s.data + 12000, 8000);
    CHECK(four > (1 << 30));
    CHECK(four < INT32_MAX - (1 << 24));
    samples_free(&s);

    /* stereo: four overdriven voices on one key fill the spatializer's
     * buffer, which clips, and the soft limit keeps that under full scale */
    {
        static int32_t left[20000], right[20000];
        int32_t l, r;

        vb_init(&vb);
        load_patch(&vb, tsr_patch);
        vb.pot[VB_POT_TRIG_VOLUME] = vb.pot[VB_POT_SUS_VOLUME] = 255;
        for (note = 45; note < 49; note++)
            vb_note_on(&vb, note);
        vb_render_stereo(&vb, left, right, 20000);
        l = peak(left + 10000, 10000);
        r = peak(right + 10000, 10000);
        CHECK(l > (1 << 29) && r > (1 << 29));
        CHECK(l < INT32_MAX / 8 * 7 + 1000 && r < INT32_MAX / 8 * 7 + 1000);
    }
}

static void test_instrument_space(void)
{
    static verbalizer vb;
    static int32_t left[100000], right[100000];
    int64_t energy[2] = { 0, 0 };
    int32_t echo[2];
    bool all_zero = true, same = true;
    int i;

    /* the echo knob picks the original's settings */
    CHECK(vb_echo_preset(0) == 0 && vb_echo_preset(4) == 0);
    CHECK(vb_echo_preset(5) == 1 && vb_echo_preset(29) == 2);
    CHECK(vb_echo_preset(160) == 5 && vb_echo_preset(161) == 6);
    CHECK(vb_echo_preset(255) == 7);
    for (i = 0; i < VB_ECHO_PRESETS; i++)
        CHECK(vb_echo_preset(vb_echo_pot(i)) == i);

    /* a low key sounds to the left, a high key to the right */
    for (i = 0; i < 2; i++) {
        int n;

        vb_init(&vb);
        load_patch(&vb, tsr_patch);
        vb_note_on(&vb, i ? 76 : 56);
        vb_render_stereo(&vb, left, right, 8000);
        energy[0] = energy[1] = 0;
        for (n = 2000; n < 8000; n++) {
            energy[0] += (int64_t)(left[n] >> 12) * (left[n] >> 12);
            energy[1] += (int64_t)(right[n] >> 12) * (right[n] >> 12);
        }
        CHECK(i ? energy[1] > 2 * energy[0] : energy[0] > 2 * energy[1]);
    }

    /* the deepest echo goes on after the voice has stopped, and then dies
     * away to exactly zero. With the knob at 0 the original still echoes,
     * but each time 42 dB down. */
    for (i = 0; i < 2; i++) {
        int n;

        vb_init(&vb);
        load_patch(&vb, tsr_patch);
        vb.pot[VB_POT_SPACE] = (uint8_t)(i ? 0 : 255);
        vb_note_on(&vb, 57);
        vb_render_stereo(&vb, left, right, 6000);
        vb_note_off(&vb, 57);
        vb_render_stereo(&vb, left, right, 100000);
        CHECK(vb_idle(&vb));
        /* 0.3 to 0.5 s after the release */
        echo[i] = peak(left + 6000, 4000);
        for (n = 80000; n < 100000; n++)
            all_zero = all_zero && left[n] == 0 && right[n] == 0;
    }
    CHECK(all_zero);
    CHECK(echo[0] > (1 << 24));
    CHECK(echo[0] > 16 * echo[1]);

    /* mono: both channels alike */
    vb_init(&vb);
    vb_set_stereo(&vb, false);
    load_patch(&vb, tsr_patch);
    vb_note_on(&vb, 56);
    vb_render_stereo(&vb, left, right, 8000);
    for (i = 0; i < 8000; i++)
        same = same && left[i] == right[i];
    CHECK(same);
    CHECK(peak(left, 8000) > (1 << 24));
}

/* ---- resampler ---------------------------------------------------------- */

#define RS_TEST_IN  20000 /* one second in */
#define RS_TEST_OUT 44100 /* ...is one second out */

static const double two_pi = 6.283185307179586;

/* Resample one second of a full-ish scale sine at `hz`. */
static void resample_sine(double hz, double *out)
{
    static int32_t in[RS_TEST_IN], raw[RS_TEST_OUT];
    resampler rs;
    int i;

    for (i = 0; i < RS_TEST_IN; i++)
        in[i] = (int32_t)(1.5e9 * sin(two_pi * hz * i / RS_TEST_IN));
    rs_init(&rs);
    rs_process(&rs, in, raw, RS_TEST_OUT);
    for (i = 0; i < RS_TEST_OUT; i++)
        out[i] = raw[i] / 1.5e9;
}

/* Amplitude of the `hz` component of one second at 44.1 kHz, skipping the
 * filter's start-up. Whole cycles fit, so other components do not leak in. */
static double component(const double *x, double hz)
{
    double re = 0, im = 0;
    int i, n = 0;

    for (i = 4410; i < RS_TEST_OUT; i++, n++) {
        re += x[i] * cos(two_pi * hz * i / RS_TEST_OUT);
        im += x[i] * sin(two_pi * hz * i / RS_TEST_OUT);
    }
    return 2 * sqrt(re * re + im * im) / n;
}

static double db(double ratio)
{
    return 20 * log10(ratio > 1e-12 ? ratio : 1e-12);
}

static void test_resampler(void)
{
    static double y[RS_TEST_OUT];
    static int32_t in[1000], a[2205], b[2205];
    resampler rs, rs2;
    size_t used, n;
    int i;
    bool same;

    /* 441 out for every 200 in, however the calls are cut up */
    rs_init(&rs);
    CHECK(rs_input_needed(&rs, 441) == 200);
    CHECK(rs_input_needed(&rs, 44100) == 20000);
    for (i = 0; i < 1000; i++)
        in[i] = (i * 7919 % 2001 - 1000) * 1000000;
    rs_process(&rs, in, a, 2205);
    rs_init(&rs2);
    for (used = 0, n = 0; n < 2205; ) {
        size_t chunk = 1 + (n * 31) % 128;
        size_t need;

        if (chunk > 2205 - n)
            chunk = 2205 - n;
        need = rs_input_needed(&rs2, chunk);
        rs_process(&rs2, in + used, b + n, chunk);
        used += need;
        n += chunk;
    }
    CHECK(used == 1000);
    CHECK(memcmp(a, b, sizeof a) == 0);

    /* a constant comes through exactly, positive or negative */
    for (i = 0; i < 1000; i++)
        in[i] = -123456789;
    rs_init(&rs);
    rs_process(&rs, in, a, 2205);
    same = true;
    for (i = 100; i < 2205; i++)
        same = same && a[i] == -123456789;
    CHECK(same);

    /* passband: level kept, and the image (20 kHz - f) well down */
    resample_sine(1000, y);
    CHECK(fabs(db(component(y, 1000))) < 0.05);
    CHECK(db(component(y, 19000)) < -60);
    resample_sine(5000, y);
    CHECK(fabs(db(component(y, 5000))) < 0.05);
    CHECK(db(component(y, 15000)) < -60);
    resample_sine(7000, y);
    CHECK(fabs(db(component(y, 7000))) < 0.1);
    CHECK(db(component(y, 13000)) < -60);
    resample_sine(8000, y);
    CHECK(db(component(y, 8000)) > -1.2);
    CHECK(db(component(y, 12000)) < -60);

    /* full scale cannot wrap: the rails come through exactly, and the
     * overshoot after a rail-to-rail step is clipped, not folded over */
    for (i = 0; i < 1000; i++)
        in[i] = i < 500 ? INT32_MIN : INT32_MAX;
    rs_init(&rs);
    rs_process(&rs, in, a, 2205);
    same = true;
    for (i = 100; i < 1050; i++)   /* well before the step */
        same = same && a[i] == INT32_MIN;
    for (i = 1150; i < 2205; i++)  /* well after it */
        same = same && a[i] == INT32_MAX;
    CHECK(same);
    same = true;
    for (i = 1125; i < 1150; i++)  /* just after: ringing, but never negative */
        same = same && a[i] > 0;
    CHECK(same);
}

static void test_fm1_output(void)
{
    static verbalizer vb, vb2;
    static vb_output out, out2;
    static int32_t pcm[2 * 128 * 40], pcm2[2 * 128 * 40];
    int32_t biggest = 0;
    int64_t energy[2] = { 0, 0 };
    bool in_range = true, silent = true;
    int i, block;

    /* silence in, silence out */
    vb_init(&vb);
    vb_output_init(&out, &vb);
    for (block = 0; block < 10; block++)
        vb_output_render(&out, pcm + block * 256, 128);
    for (i = 0; i < 10 * 256; i++)
        silent = silent && pcm[i] == 0;
    CHECK(silent);

    /* a note left of centre: louder on the left, inside 24 bits, audible */
    load_patch(&vb, tsr_patch);
    vb_note_on(&vb, 57);
    for (block = 0; block < 40; block++)
        vb_output_render(&out, pcm + block * 256, 128);
    for (i = 0; i < 40 * 128; i++) {
        int32_t l = pcm[2 * i], r = pcm[2 * i + 1];

        energy[0] += (int64_t)(l >> 4) * (l >> 4);
        energy[1] += (int64_t)(r >> 4) * (r >> 4);
        in_range = in_range && l >= -8388608 && l <= 8388607 && r >= -8388608 && r <= 8388607;
        if (l > biggest)
            biggest = l;
    }
    CHECK(energy[0] > energy[1]);
    CHECK(in_range);
    CHECK(biggest > (1 << 16));

    /* the block size does not change the audio */
    vb_init(&vb2);
    vb_output_init(&out2, &vb2);
    for (block = 0; block < 10; block++)
        vb_output_render(&out2, pcm2, 128);
    load_patch(&vb2, tsr_patch);
    vb_note_on(&vb2, 57);
    for (i = 0; i < 40 * 128; ) {
        size_t frames = 1 + (size_t)(i * 13) % 100;

        if (frames > (size_t)(40 * 128 - i))
            frames = (size_t)(40 * 128 - i);
        vb_output_render(&out2, pcm2 + 2 * i, frames);
        i += (int)frames;
    }
    CHECK(memcmp(pcm, pcm2, sizeof pcm) == 0);
}

/* Play a fixed pseudo-random performance; events land every `step` samples. */
static uint64_t performance(size_t chunk, unsigned *dropped)
{
    static verbalizer vb;
    samples s = { 0 };
    uint32_t rng = 12345;
    uint64_t hash;
    int i;

    vb_init(&vb);
    load_patch(&vb, tsr_patch);
    for (i = 0; i < 400; i++) {
        int note, r;

        rng = rng * 1664525u + 1013904223u;
        r = (int)(rng >> 16);
        note = 33 + r % 37;
        if (r & 0x1000)
            vb_note_on_velocity(&vb, note, 1 + (r & 127));
        else
            vb_note_off(&vb, note);
        if (i % 37 == 0)
            vb_set_pedal(&vb, (i / 37) & 1);
        if (i % 11 == 0)
            vb_set_pitch_bend(&vb, (int)(rng >> 18) - 8192);
        if (i == 150)
            vb_set_mode(&vb, VB_MODE_WORDS);
        if (i == 250)
            vb_set_mode(&vb, VB_MODE_FORMANTS);
        if (i == 320)
            vb_set_mode(&vb, VB_MODE_TSR);
        vb.pot[(r >> 4) & 15] = (uint8_t)(rng >> 8);
        render(&vb, &s, 500, chunk);
    }
    vb_set_pedal(&vb, false);
    vb_all_keys_up(&vb);
    render(&vb, &s, 40000, chunk);
    CHECK(vb_idle(&vb));
    *dropped = total_dropped(&vb);
    hash = samples_hash(&s);
    samples_free(&s);
    return hash;
}

/* ---- the singing monks --------------------------------------------------- */

#define MONKS_GOLDEN_MAX 4096

typedef struct {
    int part;
    uint32_t time;
    uint8_t par[VT_NUM_PARAMS];
} monks_frame;

static int monks_load(const char *dir, const char *name, monks_frame *frames)
{
    char path[1024], line[256];
    FILE *f;
    int n = 0;

    snprintf(path, sizeof path, "%s/%s", dir, name);
    f = fopen(path, "r");
    if (!f)
        return -1;
    while (fgets(line, sizeof line, f) && n < MONKS_GOLDEN_MAX) {
        unsigned v[2 + VT_NUM_PARAMS];
        int i;

        if (line[0] == '#')
            continue;
        if (sscanf(line, "%u %u %u %u %u %u %u %u %u %u %u %u %u %u %u",
                   &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8],
                   &v[9], &v[10], &v[11], &v[12], &v[13], &v[14]) != 2 + VT_NUM_PARAMS)
            continue;
        frames[n].part = (int)v[0];
        frames[n].time = v[1];
        for (i = 0; i < VT_NUM_PARAMS; i++)
            frames[n].par[i] = (uint8_t)v[2 + i];
        n++;
    }
    fclose(f);
    return n;
}

/* Frames part `part` queued since `seen`, checked against the golden list.
 * `next` is where the search for the part's next golden frame starts. */
static void monks_compare(const monks *m, const vocal_tract *vt, int part, uint32_t *seen,
                          int *next, const monks_frame *golden, int golden_count,
                          int *mismatches)
{
    while (*seen < m->frames[part]) {
        uint32_t back = m->frames[part] - *seen;
        const vt_frame *f = &vt->queue[(vt->head + vt->count - back) & (VT_QUEUE_FRAMES - 1)];
        int g;

        for (g = *next; g < golden_count && golden[g].part != part; g++)
            ;
        *next = g + 1;
        if (g == golden_count ||
            f->step != 0x01000000u / (golden[g].time < 2 ? 2 : golden[g].time) ||
            memcmp(f->par, golden[g].par, VT_NUM_PARAMS) != 0)
            (*mismatches)++;
        (*seen)++;
    }
}

/* Play a piece on four bare tracts and check it against its golden list.
 * Returns the sample at which it ended. */
static long monks_play(const char *dir, const char *name, monks_piece piece, int min_frames)
{
    static monks_frame golden[MONKS_GOLDEN_MAX];
    static vocal_tract vt[MONKS_PARTS];
    vocal_tract *tract[MONKS_PARTS];
    monks m;
    uint32_t seen[MONKS_PARTS] = { 0 };
    int next[MONKS_PARTS] = { 0 };
    int golden_count, mismatches = 0, underruns = 0, i;
    long sample, end = -1;

    golden_count = monks_load(dir, name, golden);
    CHECK(golden_count > min_frames && golden_count < MONKS_GOLDEN_MAX);
    if (golden_count <= 0)
        return -1;

    for (i = 0; i < MONKS_PARTS; i++) {
        vt_init(&vt[i]);
        tract[i] = &vt[i];
    }
    monks_start(&m, tract, piece);
    CHECK(vt[0].attenuation == (piece == MONKS_SEVEN ? 0 : MONKS_ATTENUATION));
    /* The tracts play while the scheduler is called every 2 ms, as in the
     * instrument. Every frame must match the golden list. A part may run dry
     * only where the Spin's loop let it, while waiting on another part. */
    for (sample = 0; sample < 100L * VT_SAMPLE_RATE && end < 0; sample++) {
        if (m.pending.count && !monks_blocked(&m, tract))
            (void)monks_scan(&m, tract);     /* as the instrument: at once */
        if (sample % 40 == 0) {
            if (!monks_scan(&m, tract) && end < 0)
                end = sample;
            for (i = 0; i < MONKS_PARTS; i++) {
                monks_compare(&m, &vt[i], i, &seen[i], &next[i], golden, golden_count,
                              &mismatches);
                if (m.at[i] >= 0 && vt_empty(&vt[i]) && m.turn == i)
                    underruns++;
            }
        }
        for (i = 0; i < MONKS_PARTS; i++)
            (void)vt_tick(&vt[i]);
    }
    CHECK(mismatches == 0);
    CHECK(underruns == 0);
    CHECK((int)(seen[0] + seen[1] + seen[2] + seen[3]) == golden_count);
    return end;
}

/* Where each note started: tools/monks_ref.py models the Spin loop's timing
 * (tests/golden/onsets.txt) and the arranger's ORIGINAL stagger plays from
 * the same numbers (monks_onset). Play the C demo, note the sample at which
 * each frame starts, and check every note against the model to within one
 * of the arranger's ticks, and the table against the model exactly. */
static void monks_onsets(const char *dir, monks_piece piece)
{
    static long frame_start[MONKS_PARTS][700];
    static vocal_tract vt[MONKS_PARTS];
    vocal_tract *tract[MONKS_PARTS];
    monks m;
    char path[1024], line[256];
    FILE *f;
    long sample, worst = 0;
    unsigned beat = piece == MONKS_SEVEN ? SEVEN_BEAT_STEPS : MONKS_BEAT_STEPS;
    long tick = (long)beat * 14 / MONKS_TICKS_PER_BEAT;   /* samples: 14 to the step */
    int i, notes = 0, late = 0, table = 0;
    uint32_t started[MONKS_PARTS] = { 0 };

    for (i = 0; i < MONKS_PARTS; i++) {
        vt_init(&vt[i]);
        tract[i] = &vt[i];
    }
    monks_start(&m, tract, piece);
    for (sample = 0; sample < 100L * VT_SAMPLE_RATE; sample++) {
        bool playing = true;

        if (m.pending.count && !monks_blocked(&m, tract))
            (void)monks_scan(&m, tract);
        if (sample % 40 == 0)
            playing = monks_scan(&m, tract);
        for (i = 0; i < MONKS_PARTS; i++) {
            uint32_t now = m.frames[i] - (vt[i].count ? vt[i].count - 1u : 0u);

            while (started[i] < now && started[i] < 700)
                frame_start[i][started[i]++] = sample;
            (void)vt_tick(&vt[i]);
        }
        if (!playing)
            break;
    }

    snprintf(path, sizeof path, "%s/onsets.txt", dir);
    f = fopen(path, "r");
    CHECK(f != NULL);
    if (!f)
        return;
    while (fgets(line, sizeof line, f)) {
        unsigned p, part, note, frame, steps, ticks;
        long expect, error;

        if (line[0] == '#' ||
            sscanf(line, "%u %u %u %u %u %u", &p, &part, &note, &frame, &steps, &ticks) != 6 ||
            p != (unsigned)piece || part >= MONKS_PARTS || note >= MONKS_MAX_NOTES)
            continue;
        if (monks_onset[p][part][note] != ticks)
            table++;
        if (frame >= started[part])
            continue;   /* Seven's closing note has no frame */
        expect = (long)steps * 14;
        error = labs(frame_start[part][frame] - expect);
        if (error > worst)
            worst = error;
        if (error > tick)
            late++;
        notes++;
    }
    fclose(f);
    CHECK(notes > 120);
    CHECK(late == 0);
    CHECK(table == 0);
    printf("  onsets %-6s %d notes, worst %.1f ms from the model\n",
           piece == MONKS_SEVEN ? "seven" : "hymn", notes, worst * 1000.0 / VT_SAMPLE_RATE);
}

static void test_monks(const char *dir)
{
    long end;

    /* Spin's ?var, from 0: values from tools/monks_ref.py */
    CHECK(monks_random(0) == 0xD0000001u);
    CHECK(monks_random(0xD0000001u) == 0x51000001u);
    CHECK(monks_random(0x51000001u) == 0xB8D00001u);

    /* the hymn: about 29 s, the longest part's frames at 700 us a step */
    end = monks_play(dir, "monks.txt", MONKS_HYMN, 300);
    CHECK(end > 28L * VT_SAMPLE_RATE && end < 30L * VT_SAMPLE_RATE);
    /* Seven: 40 s of notes, but each "seven" is 18 frames and a tract holds
     * 8, so the Spin's loop waits on one part while the others run dry and
     * the parts come out staggered: about 75 s */
    end = monks_play(dir, "seven.txt", MONKS_SEVEN, 2000);
    CHECK(end > 74L * VT_SAMPLE_RATE && end < 77L * VT_SAMPLE_RATE);
    CHECK(monks_angle(MONKS_SEVEN, 1) == 0x5C00 && monks_angle(MONKS_HYMN, 1) == 0x5555);
}

static double channel_energy(const int32_t *x, size_t n)
{
    double e = 0;
    size_t i;

    for (i = 0; i < n; i++)
        e += (double)x[i] * x[i];
    return e;
}

static void test_instrument_monks(void)
{
    static verbalizer vb;
    static int32_t left[VB_SAMPLE_RATE], right[VB_SAMPLE_RATE];
    uint8_t pots[VB_NUM_POTS];
    int i, seconds;

    vb_init(&vb);
    vb.pot[VB_POT_SPACE] = vb_echo_pot(3);
    vb.pot[0] = 77;
    vb_copy(pots, vb.pot, sizeof pots);
    vb_demo_start(&vb, MONKS_HYMN);
    CHECK(vb_demo_playing(&vb));
    CHECK(!vb_idle(&vb));
    CHECK(vb.space.knobs == MONKS_KNOBS);

    /* it sings, and the knobs do not change its echo */
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(channel_energy(left, VB_SAMPLE_RATE) > 0);
    CHECK(vb.space.knobs == MONKS_KNOBS);
    for (i = 0; i < VB_VOICES; i++)
        CHECK(vb.voice[i].vt.attenuation == MONKS_ATTENUATION);

    /* a key stops it, fades the voices and then plays */
    CHECK(vb_note_on(&vb, 60));
    CHECK(!vb_demo_playing(&vb));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.demo_state == VB_DEMO_OFF);
    for (i = 0; i < VB_VOICES; i++)
        CHECK(vb.voice[i].vt.attenuation == 0);
    CHECK(vb.space.knobs == 0x2D3); /* back to the knob's echo, preset 3 */
    vb_note_off(&vb, 60);
    for (seconds = 0; seconds < 10 && !vb_idle(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb_idle(&vb));
    CHECK(memcmp(pots, vb.pot, sizeof pots) == 0);

    /* placed left to right, bass to soprano; played to the end, after which
     * the instrument is idle again */
    vb_demo_start(&vb, MONKS_HYMN);
    for (i = 0; i < VB_VOICES; i++)
        CHECK(vb.space.angle[i] == (uint16_t)(i * MONKS_ANGLE_STEP) && vb.space.depth[i] == 0);
    for (seconds = 0; seconds < 40 && vb_demo_playing(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(!vb_demo_playing(&vb));
    CHECK(seconds >= 28 && seconds <= 31);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_idle(&vb));
    CHECK(memcmp(pots, vb.pot, sizeof pots) == 0);

    /* Seven: its own placement, full-level tracts, and back to normal after */
    vb_demo_start(&vb, MONKS_SEVEN);
    for (i = 0; i < VB_VOICES; i++)
        CHECK(vb.space.angle[i] == seven_angle[i] && vb.voice[i].vt.attenuation == 0);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(channel_energy(left, VB_SAMPLE_RATE) > 0 && channel_energy(right, VB_SAMPLE_RATE) > 0);
    for (seconds = 1; seconds < 90 && vb_demo_playing(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(seconds >= 75 && seconds <= 77);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_idle(&vb));
    CHECK(memcmp(pots, vb.pot, sizeof pots) == 0);
}

/* ---- the arranger ---------------------------------------------------- */

#define ARR_MAX_EVENTS 160

typedef struct {
    arr_player   pl;
    vocal_tract  vt[ARR_PARTS];
    vocal_tract *t[ARR_PARTS];
    uint32_t     sample;                      /* tract samples so far */
    uint32_t     onset[ARR_PARTS][ARR_MAX_EVENTS];  /* clock when each note was reached */
    uint32_t     left[ARR_PARTS];             /* frames left of the last note then */
    int32_t      peak[ARR_PARTS];             /* largest output since the last reset */
    uint32_t     ended;                       /* sample at which arr_scan said done */
    /* MIDI clock sent to it: F8s every `period` samples, each late by up
     * to `jitter` (never out of order), from `next` on; period 0 sends none */
    double       period, jitter, ideal, next;
    uint32_t     rng, sent;
    uint32_t     left_after;                  /* count `left` only from this tick on */
    vb_voice     singer;                      /* lends its code to word and keystroke parts */
    uint8_t      pot[VB_NUM_POTS];            /* the keystroke parts' knobs */
} arr_rig;

/* The firmware's start-up keystroke: trigger "boot", sustain "a", release "oh". */
static const uint8_t rig_tsr[VB_NUM_POTS] = { 115, 20, 90, 0, 0, 87, 60, 90, 12, 150, 101, 40, 0, 60, 0, 0 };

static void rig_clock(arr_rig *r, double bpm, double jitter_ms)
{
    r->period = bpm > 0 ? VT_SAMPLE_RATE * 60.0 / (bpm * 24) : 0;
    r->jitter = jitter_ms * VT_SAMPLE_RATE / 1000;
    r->ideal = r->next = r->sample;
}

static void rig_start(arr_rig *r, const arrangement *a)
{
    int i;

    memset(r, 0, sizeof *r);
    for (i = 0; i < ARR_PARTS; i++) {
        vt_init(&r->vt[i]);
        vt_advance_noise(&r->vt[i], (unsigned)i * 1000u);
        r->t[i] = &r->vt[i];
    }
    memcpy(r->pot, rig_tsr, sizeof r->pot);
    vb_voice_start(&r->singer, r->pot);
    r->pl.singer = &r->singer;
    r->pl.tsr_pot = r->pot;
    arr_start(&r->pl, a, r->t);
}

/* One scan and its 40 samples. Returns what arr_scan returned. */
static bool rig_scan(arr_rig *r)
{
    uint32_t before[ARR_PARTS], queued[ARR_PARTS];
    bool more;
    int i, s;

    arr_clock_time(&r->pl, r->sample);
    while (r->period > 0 && r->next <= r->sample) {
        /* the instrument stamps a message when it handles it: here, at the scan */
        arr_clock_in(&r->pl, r->sample);
        r->sent++;
        r->ideal += r->period;
        r->rng = r->rng * 1664525u + 1013904223u;
        {
            double late = r->ideal + r->jitter * (r->rng >> 8) / 16777216.0;

            r->next = late > r->next ? late : r->next;
        }
    }
    for (i = 0; i < ARR_PARTS; i++) {
        before[i] = r->pl.notes[i];
        queued[i] = vt_queued(&r->vt[i]);
    }
    more = arr_scan(&r->pl, r->t, VB_SCAN_SAMPLES);
    for (i = 0; i < ARR_PARTS; i++) {
        uint32_t n;

        for (n = before[i]; n < r->pl.notes[i] && n < ARR_MAX_EVENTS; n++)
            r->onset[i][n] = r->pl.clock;
        if (r->pl.notes[i] != before[i] && queued[i] > r->left[i] && r->pl.clock >= r->left_after)
            r->left[i] = queued[i];
    }
    for (s = 0; s < VB_SCAN_SAMPLES; s++) {
        for (i = 0; i < ARR_PARTS; i++) {
            int32_t x = vt_tick(&r->vt[i]);

            if (x < 0)
                x = -x;
            if (x > r->peak[i])
                r->peak[i] = x;
        }
    }
    r->sample += VB_SCAN_SAMPLES;
    if (!more && !r->ended)
        r->ended = r->sample;
    return more;
}

/* Run until the arrangement ends or `seconds` pass. */
static void rig_run(arr_rig *r, unsigned seconds)
{
    uint32_t stop = r->sample + seconds * VT_SAMPLE_RATE;

    while (r->sample < stop && rig_scan(r))
        ;
}

/* Where the grid puts a part's notes, worked out here from the score on its
 * own: half-beats to the phrase, every phrase as long as its longest part. */
static unsigned arr_expect(const arrangement *a, int part, uint32_t *tick)
{
    unsigned first[ARR_PARTS][ARR_PHRASES + 1], len[ARR_PHRASES] = { 0 };
    unsigned p, j, s, n = 0, at = 0;

    for (p = 0; p < ARR_PARTS; p++) {
        const uint8_t *x = monks_part[p];
        unsigned i = 0, half = 0;

        for (j = 0; j < ARR_PHRASES; j++) {
            unsigned t = 0;

            first[p][j] = i;
            while (x[i] && half < 16 * (j + 1)) {
                half += (x[i] & 2) ? 1 : 2;
                t += (x[i] & 1) ? 24u * (a->fermata_hold + a->fermata_rest)
                                : (x[i] & 2) ? 12u : 24u;
                i++;
            }
            CHECK(half == 16 * (j + 1));     /* every phrase is eight beats */
            if (t > len[j])
                len[j] = t;
        }
        first[p][ARR_PHRASES] = i;
        CHECK(monks_part[p][i] == 0);
    }
    for (s = 0; s < a->chain_length; s++) {
        unsigned ph = a->chain[s], i, t = at;

        for (i = first[part][ph]; i < first[part][ph + 1] && n < ARR_MAX_EVENTS; i++) {
            uint8_t x = monks_part[part][i];

            tick[n++] = t;
            t += (x & 1) ? 24u * (a->fermata_hold + a->fermata_rest) : (x & 2) ? 12u : 24u;
        }
        at += len[ph];
    }
    return n;
}

static void arr_check_grid(const arrangement *a, const char *label)
{
    static arr_rig r;
    static uint32_t tick[ARR_MAX_EVENTS];
    uint32_t total = 0, worst = 0;
    int part, bad = 0;
    unsigned n = 0, i, notes = 0;

    rig_start(&r, a);
    rig_run(&r, 300);
    for (i = 0; i < ARR_PHRASES; i++)
        CHECK(r.pl.phrase_ticks[i] == 24u * (7 + a->fermata_hold + a->fermata_rest));
    for (i = 0; i < a->chain_length; i++)
        total += r.pl.phrase_ticks[a->chain[i]];
    for (part = 0; part < ARR_PARTS; part++) {
        n = arr_expect(a, part, tick);
        CHECK(r.pl.notes[part] == n);
        for (i = 0; i < n; i++) {
            /* reached at the first scan on or after its tick */
            if (r.onset[part][i] != tick[i])
                bad++;
        }
        notes += n;
        if (r.left[part] > worst)
            worst = r.left[part];
        CHECK(r.pl.v[part].done);
    }
    CHECK(bad == 0);
    /* each note ends where the next begins: no more than the frame in
     * progress is left when the next one starts */
    CHECK(worst <= 1);
    /* it ends after its last tick and the closing fade */
    {
        uint32_t end = total * 50000u / a->tempo;

        CHECK(r.ended >= end && r.ended <= end + 3000u + VB_SCAN_SAMPLES);
        printf("  arrange %-9s %3u BPM  %u notes on their ticks, ends %.2f s\n",
               label, (unsigned)a->tempo, notes, r.ended / (double)VT_SAMPLE_RATE);
    }
}

static void test_arrange(void)
{
    static arrangement a;
    static arr_rig r;
    static uint32_t tick[ARR_MAX_EVENTS];
    int i;
    unsigned n;

    /* the default: the piece as written, at its own tempo */
    arr_default(&a, MONKS_HYMN);
    CHECK(a.tempo == 86 && arr_native_tempo(MONKS_SEVEN) == 62);
    CHECK(a.chain_length == 4 && a.loop_end == ARR_NO_LOOP);
    CHECK(a.fermata_hold == 1 && a.fermata_rest == 1);
    for (i = 0; i < ARR_PARTS; i++)
        CHECK(a.part[i].sings == ARR_VOWEL && a.part[i].level == 255 &&
              a.part[i].angle == monks_angle(MONKS_HYMN, i));
    arr_check_grid(&a, "hymn");
    a.tempo = 140;
    arr_check_grid(&a, "hymn");
    a.tempo = 300;
    arr_check_grid(&a, "hymn");
    a.tempo = 20;
    a.fermata_hold = 3;
    a.fermata_rest = 0;
    arr_check_grid(&a, "hymn");

    arr_default(&a, MONKS_SEVEN);
    arr_check_grid(&a, "seven");
    a.tempo = 160;
    a.chain[0] = 3;
    a.chain[1] = 3;
    a.chain[2] = 0;
    a.chain_length = 3;
    arr_check_grid(&a, "chain");

    /* the clock: 24 ticks to the beat, a tempo change taking hold at once */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    rig_start(&r, &a);
    while (r.sample < 5 * VT_SAMPLE_RATE)
        rig_scan(&r);
    CHECK(r.pl.clock == 5u * 120 * 24 / 60);
    r.pl.a.tempo = 60;
    while (r.sample < 10 * VT_SAMPLE_RATE)
        rig_scan(&r);
    CHECK(r.pl.clock == 5u * 120 * 24 / 60 + 5u * 60 * 24 / 60);
    /* the notes stay on their ticks through the change */
    for (i = 0; i < ARR_PARTS; i++) {
        unsigned k;

        n = arr_expect(&a, i, tick);
        for (k = 0; k < r.pl.notes[i]; k++)
            CHECK(r.onset[i][k] == tick[k]);
    }

    /* mute: the part falls silent but keeps its place; solo silences the rest */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    rig_start(&r, &a);
    rig_run(&r, 3);
    CHECK(r.peak[2] > 1000000);
    r.pl.a.part[2].mute = 1;
    rig_run(&r, 1);
    for (i = 0; i < ARR_PARTS; i++)
        r.peak[i] = 0;
    rig_run(&r, 3);
    CHECK(r.peak[2] < 100000 && r.peak[1] > 1000000);
    CHECK(r.pl.notes[2] >= r.pl.notes[1] - 2);
    r.pl.a.part[2].mute = 0;
    r.pl.a.part[0].solo = 1;
    rig_run(&r, 1);
    for (i = 0; i < ARR_PARTS; i++)
        r.peak[i] = 0;
    rig_run(&r, 3);
    CHECK(r.peak[0] > 1000000);
    CHECK(r.peak[1] < 100000 && r.peak[2] < 100000 && r.peak[3] < 100000);
    r.pl.a.part[0].solo = 0;
    rig_run(&r, 2);
    for (i = 0; i < ARR_PARTS; i++)
        r.peak[i] = 0;
    rig_run(&r, 2);
    for (i = 0; i < ARR_PARTS; i++)
        CHECK(r.peak[i] > 1000000);    /* all back, on the beat */
    for (i = 0; i < ARR_PARTS; i++) {
        unsigned k;

        n = arr_expect(&a, i, tick);
        for (k = 0; k < r.pl.notes[i]; k++)
            CHECK(r.onset[i][k] == tick[k]);
    }

    /* level 0 is silent; transpose moves the pitch by four units a semitone */
    arr_default(&a, MONKS_HYMN);
    a.part[1].level = 0;
    a.part[3].transpose = 12;
    rig_start(&r, &a);
    rig_run(&r, 2);
    CHECK(r.peak[1] < 100000 && r.peak[3] > 1000000);
    CHECK(r.vt[3].queue[r.vt[3].head].par[2] == (uint8_t)(r.pl.v[3].p.gp + 48));

    /* CANON: each part enters two beats after the one below */
    arr_default(&a, MONKS_SEVEN);
    a.stagger = ARR_STAGGER_CANON;
    a.canon_beats = 2;
    rig_start(&r, &a);
    rig_run(&r, 300);
    for (i = 0; i < ARR_PARTS; i++) {
        unsigned k;

        n = arr_expect(&a, i, tick);
        CHECK(r.pl.notes[i] == n);
        for (k = 0; k < n; k++)
            CHECK(r.onset[i][k] == tick[k] + (uint32_t)i * 48u);
    }

    /* ORIGINAL: every note where the Propeller sang it */
    for (i = 0; i < 2; i++) {
        monks_piece piece = i ? MONKS_SEVEN : MONKS_HYMN;
        int part, bad = 0;

        arr_default(&a, piece);
        a.stagger = ARR_STAGGER_ORIGINAL;
        rig_start(&r, &a);
        rig_run(&r, 300);
        for (part = 0; part < ARR_PARTS; part++) {
            unsigned k;

            for (k = 0; monks_part[part][k]; k++) {
                if (r.onset[part][k] != monks_onset[piece][part][k])
                    bad++;
            }
            CHECK(r.pl.notes[part] == k);
        }
        CHECK(bad == 0);
        printf("  arrange original %-5s ends %.2f s\n", i ? "seven" : "hymn",
               r.ended / (double)VT_SAMPLE_RATE);
    }

    /* A cue at tick 100 starts phrase 4 on the next bar, tick 192, cutting
     * the first phrase short (it would end at 216); then the chain carries
     * on with its second slot, at 192 + 216. */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    rig_start(&r, &a);
    while (r.pl.clock < 100)
        rig_scan(&r);
    arr_cue(&r.pl, 3);
    while (r.pl.clock < 192 + 5)
        rig_scan(&r);
    for (i = 0; i < ARR_PARTS; i++) {
        const arr_voice *v = &r.pl.v[i];
        /* its newest note is the cued phrase's first, reached on the bar */
        const arr_mark *m = &v->trail[(v->trail_next + ARR_TRAIL - 1u) % ARR_TRAIL];

        CHECK(v->note > r.pl.first[i][3] && v->note <= r.pl.first[i][4]);
        CHECK(m->at == 192);
    }
    while (r.pl.clock < 192 + 216 + 5)
        rig_scan(&r);
    for (i = 0; i < ARR_PARTS; i++)
        CHECK(r.pl.v[i].slot == 1 && r.pl.v[i].note > r.pl.first[i][1] &&
              r.pl.v[i].note <= r.pl.first[i][2]);
    rig_run(&r, 300);
    /* the bar of the first phrase, the cued phrase, then slots 2 to 4 */
    CHECK(r.ended && r.pl.clock >= 192 + 4 * 216 && r.pl.clock < 192 + 4 * 216 + 24);

    /* In a canon each part takes it on its own bar: two beats apart, the
     * tenor's bars fall 48 ticks after the bass's. */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    a.stagger = ARR_STAGGER_CANON;
    a.canon_beats = 2;
    rig_start(&r, &a);
    while (r.pl.clock < 250)
        rig_scan(&r);
    arr_cue(&r.pl, 2);
    while (r.pl.clock < 400)
        rig_scan(&r);
    for (i = 0; i < ARR_PARTS; i++) {
        const arr_voice *v = &r.pl.v[i];
        unsigned k, hit = 0;

        /* part i's local time is the clock less 48 i: its next bar after
         * the cue is local 250 - 48 i rounded up to a bar */
        int32_t local = 250 - 48 * i, bar = (local + 95) / 96 * 96;

        for (k = 0; k < ARR_TRAIL; k++)
            hit |= v->trail[k].at == (uint32_t)(bar + 48 * i);
        CHECK(v->cue_seen == r.pl.cue_count && hit);
    }

    /* a loop goes on until it is stopped */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 200;
    a.loop_start = 1;
    a.loop_end = 2;
    rig_start(&r, &a);
    rig_run(&r, 60);
    CHECK(!r.ended && r.pl.v[0].slot >= 1 && r.pl.v[0].slot <= 2);
    CHECK(r.pl.notes[0] > 60);
}


/* Notes reached at most `slack` ticks after where the grid puts them. */
static int arr_off_grid(const arr_rig *r, const arrangement *a, unsigned slack, uint32_t offset)
{
    static uint32_t tick[ARR_MAX_EVENTS];
    int part, bad = 0;

    for (part = 0; part < ARR_PARTS; part++) {
        unsigned n = arr_expect(a, part, tick), k;

        for (k = 0; k < r->pl.notes[part] && k < n; k++) {
            uint32_t want = tick[k] + offset;

            if (r->onset[part][k] < want || r->onset[part][k] > want + slack)
                bad++;
        }
    }
    return bad;
}

static void test_arrange_clock(void)
{
    static arrangement a;
    static arr_rig r;
    static uint32_t tick[ARR_MAX_EVENTS];
    int i;
    unsigned bpm, worst;

    /* MIDI clock at 120 BPM, 3 ms of jitter (USB or DIN): the arrangement
     * waits for the first F8, then every note is on its tick */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 60;                     /* its own tempo: not the one heard */
    rig_start(&r, &a);
    arr_continue(&r.pl);              /* as MIDI start does */
    while (r.sample < 8000)           /* 0.4 s: less than AUTO's 500 ms wait */
        rig_scan(&r);
    CHECK(r.pl.wait && r.pl.clock == 0 && r.pl.notes[0] == 0);
    rig_clock(&r, 120, 3);
    r.left_after = 48;                /* once the tempo is measured: two beats */
    rig_run(&r, 300);
    CHECK(arr_off_grid(&r, &a, 0, 0) == 0);
    CHECK(r.pl.notes[0] == arr_expect(&a, 0, tick));
    CHECK(r.ended > 0);
    bpm = arr_bpm(&r.pl);
    CHECK(bpm >= 119 && bpm <= 121);
    worst = 0;
    for (i = 0; i < ARR_PARTS; i++)
        worst = r.left[i] > worst ? r.left[i] : worst;
    CHECK(worst <= 1);                /* the glides fit the measured beat */
    printf("  clock 120 BPM, 3 ms jitter: measured %u BPM, notes on their ticks\n", bpm);

    /* Bluetooth's 15 ms: within a tick, and the tempo still close */
    rig_start(&r, &a);
    arr_continue(&r.pl);
    rig_clock(&r, 120, 15);
    rig_run(&r, 300);
    CHECK(arr_off_grid(&r, &a, 1, 0) == 0);
    bpm = arr_bpm(&r.pl);
    CHECK(bpm >= 116 && bpm <= 124);
    worst = 0;
    for (i = 0; i < ARR_PARTS; i++)
        worst = r.left[i] > worst ? r.left[i] : worst;
    CHECK(worst <= 2);
    printf("  clock 120 BPM, 15 ms jitter: measured %u BPM, notes within a tick\n", bpm);

    /* the master slows from 120 to 90: within two beats the glides follow */
    rig_start(&r, &a);
    arr_continue(&r.pl);
    rig_clock(&r, 120, 2);
    rig_run(&r, 5);
    r.period = VT_SAMPLE_RATE * 60.0 / (90 * 24);
    while (r.sample < 5 * VT_SAMPLE_RATE + 2 * 13333)
        rig_scan(&r);
    bpm = arr_bpm(&r.pl);
    CHECK(bpm >= 87 && bpm <= 93);
    rig_run(&r, 300);
    CHECK(arr_off_grid(&r, &a, 0, 0) == 0);
    CHECK(r.pl.clock + 1 == r.sent || r.pl.clock == r.sent);

    /* stop and continue: silent while stopped, its place kept */
    rig_start(&r, &a);
    arr_continue(&r.pl);
    rig_clock(&r, 120, 2);
    rig_run(&r, 4);
    arr_pause(&r.pl, r.t);
    {
        uint32_t at = r.pl.clock;

        rig_run(&r, 1);
        for (i = 0; i < ARR_PARTS; i++)
            r.peak[i] = 0;
        rig_run(&r, 2);
        CHECK(r.pl.clock == at);
        for (i = 0; i < ARR_PARTS; i++)
            CHECK(r.peak[i] < 100000);
        arr_continue(&r.pl);
        rig_run(&r, 300);
        CHECK(arr_off_grid(&r, &a, 0, 0) == 0);
        CHECK(r.pl.notes[3] == arr_expect(&a, 3, tick));
    }

    /* song position: 40 sixteenths is beat 10, a beat into the second
     * phrase (9 beats each): every part comes in with its next note there */
    rig_start(&r, &a);
    arr_pause(&r.pl, r.t);
    arr_locate(&r.pl, 40 * ARR_SPP_TICKS);
    arr_continue(&r.pl);
    rig_clock(&r, 120, 0);
    rig_run(&r, 3);
    for (i = 0; i < ARR_PARTS; i++) {
        unsigned n = arr_expect(&a, i, tick), k = 0;

        while (k < n && tick[k] < 240)
            k++;
        CHECK(r.pl.notes[i] >= 1);
        CHECK(r.onset[i][0] == tick[k]);
    }

    /* AUTO: when the clock stops, the arrangement's own tempo carries on
     * after 500 ms; EXT waits for it */
    for (i = 0; i < 2; i++) {
        uint32_t at;

        rig_start(&r, &a);
        r.pl.clk.sync = i ? ARR_SYNC_EXT : ARR_SYNC_AUTO;
        arr_continue(&r.pl);
        rig_clock(&r, 120, 0);
        rig_run(&r, 2);
        CHECK(arr_external(&r.pl));
        r.period = 0;
        at = r.pl.clock;
        rig_run(&r, 3);              /* 0.5 s silent, then 2.5 s at 60 BPM */
        if (i)
            CHECK(r.pl.clock == at && arr_external(&r.pl));
        else
            CHECK(!arr_external(&r.pl) && r.pl.clock >= at + 58 && r.pl.clock <= at + 62);
    }

    /* AUTO with no clock at all: start waits 500 ms, then plays on its own */
    rig_start(&r, &a);
    arr_continue(&r.pl);
    rig_run(&r, 1);
    CHECK(!r.pl.wait && r.pl.clock >= 11 && r.pl.clock <= 13);

    /* INT: clock ignored */
    rig_start(&r, &a);
    r.pl.clk.sync = ARR_SYNC_INT;
    rig_clock(&r, 200, 0);
    rig_run(&r, 2);
    CHECK(!arr_external(&r.pl) && r.pl.clock == 48 && arr_bpm(&r.pl) == 60);
}

static void test_instrument_clock(void)
{
    static verbalizer vb;
    static int32_t left[VB_SAMPLE_RATE], right[VB_SAMPLE_RATE];
    unsigned i;
    uint32_t at;

    /* send clock at 125 BPM, 400 samples a tick, while rendering */
#define CLOCKED(seconds)                                                     \
    for (i = 0; i < (seconds) * 50u; i++) {                                    \
        vb_midi(&vb, 0xF8, 0, 0);                                               \
        vb_render_stereo(&vb, left, right, 400);                                \
    }

    vb_init(&vb);
    CHECK(vb.arr.clk.sync == ARR_SYNC_AUTO && vb.arr.a.piece == MONKS_HYMN);
    CLOCKED(1);
    CHECK(!vb_arrange_playing(&vb) && vb_idle(&vb));
    CHECK(vb_midi(&vb, 0xFA, 0, 0));
    CHECK(vb_arrange_playing(&vb) && vb.arr.wait);
    CLOCKED(2);
    CHECK(vb.arr.clock == 99 && arr_bpm(&vb.arr) == 125);
    CHECK(channel_energy(left, 400) > 0);

    /* stop: fades, keeps its place, and the instrument goes idle */
    CHECK(vb_midi(&vb, 0xFC, 0, 0));
    at = vb.arr.clock;
    CLOCKED(1);
    CHECK(vb_arrange_playing(&vb) && vb.arr.paused && vb_idle(&vb) && vb.arr.clock == at);
    /* continue */
    CHECK(vb_midi(&vb, 0xFB, 0, 0));
    CLOCKED(1);
    CHECK(!vb.arr.paused && vb.arr.clock == at + 49);
    CHECK(!vb_idle(&vb));

    /* stopped for good (PLAY), continue then starts from the top */
    vb_arrange_stop(&vb);
    CHECK(!vb_arrange_playing(&vb) && !vb.arr.run);
    CLOCKED(1);
    CHECK(vb_midi(&vb, 0xFB, 0, 0) && vb_arrange_playing(&vb));
    CLOCKED(1);
    CHECK(vb.arr.clock == 49);

    /* song position while nothing plays: ready, silent, there */
    CHECK(vb_midi(&vb, 0xFC, 0, 0));
    vb_demo_stop(&vb);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_midi(&vb, 0xF2, 40, 0));
    CHECK(vb_arrange_playing(&vb) && vb.arr.paused && vb.arr.clock == 240);
    CHECK(vb_midi(&vb, 0xFB, 0, 0));
    CLOCKED(1);
    CHECK(vb.arr.clock == 240 + 49);

    /* INT ignores all of it */
    vb_set_sync(&vb, ARR_SYNC_INT);
    CHECK(vb_midi(&vb, 0xFC, 0, 0) == false);
    CHECK(!vb.arr.paused);
#undef CLOCKED
}

#define NO_KEY_TEST (-1000)  /* verbalizer.c's NO_KEY */

/* The trail of notes each part keeps for the screen's lanes: its last
 * ARR_TRAIL notes, where they were reached, how long they sound and whether
 * they were sung. */
static void test_arrange_trail(void)
{
    static arrangement a;
    static arr_rig r;
    int part, bad = 0;
    unsigned k;

    arr_default(&a, MONKS_HYMN);
    a.tempo = 160;
    a.fermata_hold = 3;
    a.part[1].mute = 1;
    rig_start(&r, &a);
    rig_run(&r, 12);
    for (part = 0; part < ARR_PARTS; part++) {
        const arr_voice *v = &r.pl.v[part];
        uint32_t n = r.pl.notes[part];

        CHECK(n > ARR_TRAIL);
        for (k = 0; k < ARR_TRAIL; k++) {
            /* the k-th newest mark is note n - 1 - k */
            const arr_mark *m = &v->trail[(v->trail_next + ARR_TRAIL - 1u - k) % ARR_TRAIL];
            uint32_t note = n - 1u - k;

            if (note < ARR_MAX_EVENTS && m->at != r.onset[part][note])
                bad++;
            /* a plain note a beat, a half note half, a held note its hold */
            if (m->ticks != 12 && m->ticks != 24 && m->ticks != 3 * 24)
                bad++;
            if (m->sung != (part != 1))
                bad++;
            if (m->gp < 60 || m->gp > 200)
                bad++;
            /* each ends no later than the next begins */
            if (k && m->at + m->ticks > v->trail[(v->trail_next + ARR_TRAIL - k) % ARR_TRAIL].at)
                bad++;
        }
    }
    CHECK(bad == 0);
}

/* REC: the keys recorded into a part's phrase, quantised to sixteenths,
 * then played in place of the part's line wherever that phrase plays. */
static void rig_until(arr_rig *r, uint32_t tick)
{
    while (r->pl.clock < tick)
        rig_scan(r);
}

static void test_arrange_record(void)
{
    static arrangement a, with;
    static arr_rig r;
    static const uint8_t want[16] = {
        160, ARR_TAKE_TIE, ARR_TAKE_TIE, ARR_TAKE_TIE, 0, 0, 0, 0,
        172 - 8, ARR_TAKE_TIE, 176 - 8, ARR_TAKE_TIE, ARR_TAKE_TIE, ARR_TAKE_TIE, ARR_TAKE_TIE, ARR_TAKE_TIE
    };
    unsigned k, sung = 0;
    int bad = 0;

    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    rig_start(&r, &a);
    rig_until(&r, 10);
    /* armed in the first phrase: it records the soprano's second, from 216 */
    arr_record(&r.pl, 3);
    CHECK(r.pl.rec_state == ARR_REC_ARMED);
    rig_until(&r, 216);
    CHECK(r.pl.rec_state == ARR_REC_ON && r.pl.rec.phrase == 2 && r.pl.rec_start == 216);
    arr_record_key(&r.pl, 160, true);
    rig_until(&r, 216 + 23);                  /* 23 ticks: to the nearest sixteenth, 4 */
    arr_record_key(&r.pl, 160, false);
    r.pl.a.part[3].transpose = 2;             /* recorded as written: 8 below */
    rig_until(&r, 216 + 49);
    arr_record_key(&r.pl, 172, true);
    rig_until(&r, 216 + 60);
    arr_record_key(&r.pl, 176, true);         /* legato: the first lasts until it */
    arr_record_key(&r.pl, 172, false);        /* not the key recorded now: ignored */
    rig_until(&r, 216 + 96);
    arr_record_key(&r.pl, 176, false);
    /* meanwhile the soprano is silent, so a key would take its voice */
    CHECK(!r.pl.v[3].audible);
    for (k = 0; k < ARR_TRAIL; k++) {
        const arr_mark *m = &r.pl.v[3].trail[k];
        if (m->at >= 216 && m->sung)
            sung++;
    }
    CHECK(sung == 0);
    rig_until(&r, 432 + 1);
    CHECK(r.pl.rec_state == ARR_REC_OFF && r.pl.takes == 1);
    CHECK(r.pl.a.take[3].phrase == 2);
    for (k = 0; k < ARR_TAKE_STEPS; k++) {
        uint8_t w = k < 16 ? want[k] : ARR_TAKE_REST;
        if (r.pl.a.take[3].step[k] != w)
            bad++;
    }
    CHECK(bad == 0);
    rig_scan(&r);
    CHECK(r.pl.v[3].audible);                 /* heard again once it is recorded */

    /* Played back: the soprano's second phrase is the take, on its ticks,
     * at its pitches plus the transpose, and the other phrases as written. */
    with = a;
    with.take[3] = r.pl.a.take[3];
    with.part[3].transpose = 2;
    rig_start(&r, &with);
    rig_until(&r, 216 + 100);
    {
        const arr_voice *v = &r.pl.v[3];
        const arr_mark *m1 = &v->trail[(v->trail_next + ARR_TRAIL - 3u) % ARR_TRAIL];
        const arr_mark *m2 = &v->trail[(v->trail_next + ARR_TRAIL - 2u) % ARR_TRAIL];
        const arr_mark *m3 = &v->trail[(v->trail_next + ARR_TRAIL - 1u) % ARR_TRAIL];

        CHECK(v->take && m1->at == 216 && m1->ticks == 24 && m1->gp == 160);
        CHECK(m2->at == 216 + 48 && m2->ticks == 12 && m2->gp == 164);
        CHECK(m3->at == 216 + 60 && m3->ticks == 36 && m3->gp == 168);
        CHECK(m1->sung && m2->sung && m3->sung);
    }
    rig_until(&r, 432 + 30);
    CHECK(!r.pl.v[3].take && r.pl.v[3].note > r.pl.first[3][2]);
    rig_run(&r, 300);
    CHECK(r.ended);
    /* the grid still adds up: the phrases end where they did */
    CHECK(r.pl.clock >= 4 * 216 && r.pl.clock < 4 * 216 + 24);

    /* disarmed, nothing is recorded */
    rig_start(&r, &a);
    arr_record(&r.pl, 1);
    arr_record(&r.pl, -1);
    rig_until(&r, 300);
    CHECK(r.pl.rec_state == ARR_REC_OFF && r.pl.takes == 0 && !r.pl.a.take[1].phrase);

    /* ORIGINAL's fixed score has no phrases to record into: REC is not
     * kept armed, before the start or while it plays */
    {
        static arrangement orig;

        orig = a;
        orig.stagger = ARR_STAGGER_ORIGINAL;
        arr_record(&r.pl, 1);
        rig_start(&r, &orig);
        CHECK(r.pl.rec_state == ARR_REC_OFF);
        arr_record(&r.pl, 1);
        CHECK(r.pl.rec_state == ARR_REC_OFF);
    }

    /* In the instrument: armed before the start, the first phrase is
     * recorded from the keys, which take the recorded part's voice. */
    {
        static verbalizer vb;
        static int32_t left[VB_SAMPLE_RATE / 10], right[VB_SAMPLE_RATE / 10];

        vb_init(&vb);
        arr_record(&vb.arr, 0);
        vb_arrange_start(&vb, &a);
        CHECK(vb.arr.rec_state == ARR_REC_ON && vb.arr.rec_part == 0);
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 20);
        vb_key_down(&vb, 10);
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
        CHECK(vb.lent & 1);
        vb_key_up(&vb, 10);
        while (vb.arr.rec_state == ARR_REC_ON)
            vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
        CHECK(vb.arr.takes == 1 && vb.arr.a.take[0].phrase == 1);
        for (k = 0, sung = 0; k < ARR_TAKE_STEPS; k++)
            sung += vb.arr.a.take[0].step[k] == (10 + 12) * 4;
        CHECK(sung == 1);
        vb_arrange_stop(&vb);
    }
}

/* The example arrangements: each sings, every unmuted part is heard, and
 * the loops keep going past what a single pass of the chain would take. */
static void test_arrange_examples(void)
{
    static arrangement a;
    static arr_rig r;
    unsigned n;
    int i;

    printf("example arrangements\n");
    for (n = 0; n < ARR_EXAMPLES; n++) {
        uint32_t until;
        bool heard = true;

        arr_example(&a, n);
        arr_clamp(&a);
        rig_start(&r, &a);
        /* past twice the chain at its tempo, or to its end for the one that ends */
        until = n == 0 ? 2000u : 2u * a.chain_length * 400u + 8u * 24u;
        while (r.pl.clock < until && !r.ended)
            rig_scan(&r);
        for (i = 0; i < ARR_PARTS; i++)
            if (!a.part[i].mute)
                heard = heard && r.peak[i] > 0 && r.pl.notes[i] > 0;
        CHECK(heard);
        CHECK(n == 0 ? r.ended != 0 : !r.ended && r.pl.clock >= until);
        printf("  ARR %u: %u bpm, chain %u, notes %u/%u/%u/%u%s\n", n + 1, a.tempo, a.chain_length,
               r.pl.notes[0], r.pl.notes[1], r.pl.notes[2], r.pl.notes[3], r.ended ? ", ends" : ", loops");
    }
}

/* Keys that sing a part (vb_set_key_part, and REC): each SINGS sounds and
 * falls silent after the key; the mode is back after -1; REC switches the
 * keys to the part it records. */
static void test_keys_part(void)
{
    static verbalizer vb;
    static int32_t left[VB_SAMPLE_RATE / 5], right[VB_SAMPLE_RATE / 5];
    static const uint8_t sings[4] = {ARR_VOWEL, ARR_SEVEN, ARR_WORD, ARR_TSR};
    unsigned s;

    printf("keys that sing a part\n");
    for (s = 0; s < 4; s++) {
        int32_t held, after;
        int n;

        vb_init(&vb);
        vb.mode = VB_MODE_FORMANTS;           /* not what the keys sing */
        vb.arr.a.part[3].sings = sings[s];
        vb.arr.a.part[3].word = 3;
        vb.arr.a.part[3].transpose = 12;       /* a key sings untransposed */
        /* the keystroke's knobs: "a" held, then "oh" */
        vb.pot[VB_POT_TRIG_PHONEME] = vb.pot[VB_POT_SUS_PHONEME] = 87;
        vb.pot[VB_POT_REL_PHONEME] = 101;
        vb.pot[VB_POT_TRIG_TIME] = vb.pot[VB_POT_SUS_TIME] = vb.pot[VB_POT_REL_TIME] = 20;
        vb.pot[VB_POT_TRIG_VOLUME] = vb.pot[VB_POT_SUS_VOLUME] = 200;
        vb.pot[VB_POT_REL_VOLUME] = 0;
        vb_set_key_part(&vb, 3);
        CHECK(vb_keys_part(&vb) == 3);
        vb_key_down(&vb, 14);
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
        held = peak(left, VB_SAMPLE_RATE / 5);
        CHECK(held > 1000);
        if (sings[s] == ARR_VOWEL)
            CHECK(vb.voice[0].vt.attenuation == MONKS_ATTENUATION);
        if (sings[s] == ARR_WORD)
            CHECK(vb.voice[0].pot == vb.word_pot && vb.word_pot[VB_POT_WORD] == VB_WORD_POT(3));
        /* held on: the vowel keeps sounding while the key is down */
        if (sings[s] <= ARR_SEVEN) {
            for (n = 0; n < 10; n++)
                vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
            CHECK(peak(left, VB_SAMPLE_RATE / 5) > 1000);
            CHECK(vb.voice[0].p.gp == (14 + 12) * 4);
        }
        vb_key_up(&vb, 14);
        for (n = 0; n < 25; n++)
            vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
        after = peak(left, VB_SAMPLE_RATE / 5);
        CHECK(after < 50);
        printf("  %s: %ld held, %ld after\n",
               s == 0 ? "vowel" : s == 1 ? "seven" : s == 2 ? "word" : "t/s/r", (long)held, (long)after);
    }
    /* back to the mode */
    vb_set_key_part(&vb, -1);
    vb_key_down(&vb, 14);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
    CHECK(vb_keys_part(&vb) == -1 && vb.voice[0].pot == vb.pot);
    vb_key_up(&vb, 14);
    /* REC armed: the keys sing the part it records, and a key held when
     * that changes is let go */
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
    vb_key_down(&vb, 20);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 5);
    CHECK(vb.key_state[20 - VB_KEY_MIN] != 0);
    arr_record(&vb.arr, 1);
    CHECK(vb_keys_part(&vb) == 1);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 20);
    CHECK(vb.key_state[20 - VB_KEY_MIN] == 0);
    arr_record(&vb.arr, -1);
    CHECK(vb_keys_part(&vb) == -1);
}

/* Parts that sing words and keystrokes (step 5 of docs/arranger-plan.md). */
static void test_arrange_singers(void)
{
    static arrangement a;
    static arr_rig r;
    static vb_voice v;
    static vb_capture c;
    uint8_t pot[VB_NUM_POTS];
    vt_params p, keep;
    unsigned w, i, stretch, total, worst = 0;
    int part;

    /* Capture writes the note down and leaves the voice as it was. */
    memcpy(pot, rig_tsr, sizeof pot);
    vb_voice_start(&v, pot);
    v.bend = 7;
    v.velocity = 50;
    v.mod = 9;
    v.p.f1 = 99;
    keep = v.p;
    memset(&p, 0, sizeof p);
    for (w = 0; w < VB_WORDS; w++) {
        vb_voice_capture_word(&v, &c, &p, w, 20);
        stretch = total = 0;
        for (i = 0; i < c.count; i++) {
            stretch += c.stretch[i];
            total += c.time[i];
        }
        CHECK(c.count >= 2 && c.lost == 0 && stretch >= 1);
        if (c.count > worst)
            worst = c.count;
        /* a word ends in its fade */
        CHECK(c.p[c.count - 1].ga == 0 && p.ga == 0);
        CHECK(total > 30 && total < 2000);
    }
    vb_voice_capture_tsr(&v, &c, &p, rig_tsr, 20);
    stretch = 0;
    for (i = 0; i < c.count; i++)
        stretch += c.stretch[i];
    CHECK(c.count >= 3 && c.lost == 0 && stretch == 1);
    if (c.count > worst)
        worst = c.count;
    /* the trigger is at the key's pitch, (key + 12) x 4, unbent */
    CHECK(c.p[0].gp == (20 + 12) * 4);
    CHECK(v.bend == 7 && v.velocity == 50 && v.mod == 9 && v.pot == pot && !v.capture);
    CHECK(memcmp(&v.p, &keep, sizeof keep) == 0);
    CHECK(vt_queued(&v.vt) == 1);    /* only vb_voice_start's frame */
    printf("  capture: at most %u of %d frames\n", worst, VB_CAPTURE_FRAMES);

    /* On the grid: every note on its tick and filling its length, whatever
     * the part sings, from 20 to 300 BPM, fermatas long and short. */
    {
        static const uint16_t tempos[] = { 20, 86, 140, 300 };
        static const uint8_t words[] = { 1, 13, 0, 15 };

        for (i = 0; i < 4; i++) {
            arr_default(&a, MONKS_HYMN);
            a.tempo = tempos[i];
            a.fermata_hold = (uint8_t)(i == 0 ? 8 : 1 + i);
            a.fermata_rest = (uint8_t)(i & 1);
            a.part[0].sings = ARR_TSR;
            for (part = 1; part < ARR_PARTS; part++) {
                a.part[part].sings = ARR_WORD;
                a.part[part].word = words[(i + (unsigned)part) & 3];
            }
            arr_check_grid(&a, "sung");
        }
    }

    /* and they sound */
    arr_default(&a, MONKS_HYMN);
    a.part[0].sings = ARR_TSR;
    a.part[1].sings = ARR_WORD;
    a.part[1].word = 1;
    a.part[2].sings = ARR_WORD;
    a.part[2].word = 0;
    a.part[3].sings = ARR_WORD;
    a.part[3].word = 16;
    rig_start(&r, &a);
    rig_run(&r, 4);
    for (part = 0; part < ARR_PARTS; part++)
        CHECK(r.peak[part] > 1000);

    /* a keystroke part follows the knobs as they change */
    arr_default(&a, MONKS_HYMN);
    a.part[0].sings = ARR_TSR;
    rig_start(&r, &a);
    r.pot[VB_POT_TRIG_VOLUME] = r.pot[VB_POT_SUS_VOLUME] = r.pot[VB_POT_REL_VOLUME] = 0;
    rig_run(&r, 4);
    CHECK(r.peak[0] < 100);

    /* without a singer they sing the vowel, as before */
    arr_default(&a, MONKS_HYMN);
    a.part[2].sings = ARR_WORD;
    rig_start(&r, &a);
    r.pl.singer = NULL;
    rig_run(&r, 2);
    CHECK(r.peak[2] > 1000);

    /* In the instrument: the parts borrow voice 0's code while a key plays
     * on it, and leave the key's voice as it was. */
    {
        static verbalizer vb;
        static int32_t left[VB_SAMPLE_RATE / 2], right[VB_SAMPLE_RATE / 2];
        vt_params staged;

        vb_init(&vb);
        CHECK(vb.arr.singer == &vb.voice[0] && vb.arr.tsr_pot == vb.pot);
        vb.pot[VB_POT_TRIG_VOLUME] = vb.pot[VB_POT_SUS_VOLUME] = vb.pot[VB_POT_REL_VOLUME] = 150;
        vb.pot[VB_POT_SUS_TIME] = 30;
        arr_default(&a, MONKS_HYMN);
        a.part[0].sings = ARR_TSR;
        a.part[1].sings = a.part[2].sings = ARR_WORD;
        a.part[1].word = 3;
        a.part[2].word = 12;
        a.part[3].sings = ARR_WORD;
        vb_arrange_start(&vb, &a);
        vb_midi(&vb, 0xE0, 0, 0x50);    /* bend up */
        vb_midi(&vb, 0x90, 36, 100);    /* key 4: takes the bass, voice 0 */
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 2);
        CHECK(channel_energy(left, VB_SAMPLE_RATE / 2) > 0);
        for (i = 0; i < VB_VOICES; i++) {
            if (vb.voice_key[i] == 4)
                break;
        }
        CHECK(i == 0);
        if (i < VB_VOICES) {
            staged = vb.voice[i].p;
            vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 2);
            CHECK(vb.voice[i].bend != 0 && !vb.voice[0].capture);
            CHECK(memcmp(&staged, &vb.voice[i].p, sizeof staged) == 0);
        }
        vb_midi(&vb, 0x80, 36, 0);
        vb_arrange_stop(&vb);
    }
}

static void test_instrument_arrange(void)
{
    static verbalizer vb;
    static int32_t left[VB_SAMPLE_RATE], right[VB_SAMPLE_RATE];
    static arrangement a;
    int i, seconds;

    vb_init(&vb);
    arr_default(&a, MONKS_SEVEN);
    a.tempo = 180;
    a.part[0].angle = 0x8000;
    a.knobs = 0;
    vb_arrange_start(&vb, &a);
    CHECK(vb_arrange_playing(&vb) && !vb_demo_playing(&vb) && !vb_idle(&vb));
    CHECK(vb.space.angle[0] == 0x8000 && vb.space.knobs == 0);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(channel_energy(left, VB_SAMPLE_RATE) > 0);

    /* its placement follows edits while it plays */
    vb.arr.a.part[3].angle = 0x1234;
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.space.angle[3] == 0x1234);

    /* a demo replaces it, and it replaces a demo */
    vb_demo_start(&vb, MONKS_HYMN);
    CHECK(vb_demo_playing(&vb) && !vb_arrange_playing(&vb));
    vb_arrange_start(&vb, &a);
    CHECK(!vb_demo_playing(&vb) && vb_arrange_playing(&vb));

    /* stopping it fades the parts and frees the voices */
    vb_arrange_stop(&vb);
    CHECK(!vb_arrange_playing(&vb));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.demo_state == VB_DEMO_OFF);
    for (seconds = 0; seconds < 10 && !vb_idle(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb_idle(&vb));

    /* Keys play over it. The hymn's parts sing about gp 116, 132, 144 and
     * 164; MIDI 60 (key 28, gp 160) borrows the soprano's voice, which comes
     * back once the key is released and silent. */
    arr_default(&a, MONKS_HYMN);
    a.tempo = 120;
    vb_arrange_start(&vb, &a);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb_note_on(&vb, 60));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_arrange_playing(&vb));
    CHECK(vb.lent == 8 && vb.arr.v[3].lent && vb.voice_key[3] == 28);
    CHECK(vb.voice[3].vt.attenuation == 0);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb.lent == 8);                       /* still held: still the key's */
    {
        uint32_t n = vb.arr.notes[3];

        vb_note_off(&vb, 60);
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
        CHECK(vb.lent == 0 && !vb.arr.v[3].lent && vb.voice_key[3] == NO_KEY_TEST);
        CHECK(vb.arr.notes[3] > n);            /* it kept its place meanwhile */
    }
    /* a low key borrows the bass; with the tenor muted, the tenor first */
    CHECK(vb_note_on(&vb, 36));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.lent == 1);
    vb_note_off(&vb, 36);
    vb.arr.a.part[1].mute = 1;
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb.lent == 0);
    CHECK(vb_note_on(&vb, 70));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.lent == 2);
    /* five keys: four voices, the fifth waits */
    CHECK(vb_note_on(&vb, 50) && vb_note_on(&vb, 55) && vb_note_on(&vb, 62) && vb_note_on(&vb, 66));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.lent == 15 && vb_arrange_playing(&vb));
    vb_all_keys_up(&vb);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb.lent == 0);
    vb.arr.a.part[1].mute = 0;

    /* a mode change keeps it playing; Formants mode borrows the bass */
    vb_set_mode(&vb, VB_MODE_FORMANTS);
    CHECK(vb_arrange_playing(&vb));
    CHECK(vb_note_on(&vb, 60));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.lent == 1 && vb.arr.v[0].lent);
    vb_note_off(&vb, 60);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 2);
    CHECK(vb.lent == 0);
    vb_set_mode(&vb, VB_MODE_TSR);

    /* stopping it under a held key leaves the key sounding */
    CHECK(vb_note_on(&vb, 60));
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    vb_arrange_stop(&vb);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 2);
    CHECK(vb.demo_state == VB_DEMO_OFF && vb.lent == 0);
    CHECK(!vb_voice_done(&vb.voice[3]) && vb.voice_key[3] == 28);
    vb_note_off(&vb, 60);
    for (seconds = 0; seconds < 10 && !vb_idle(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(vb_idle(&vb));

    /* a key still stops a demo */
    vb_demo_start(&vb, MONKS_HYMN);
    CHECK(vb_note_on(&vb, 60) && !vb_demo_playing(&vb));
    vb_note_off(&vb, 60);
    for (seconds = 0; seconds < 10 && !vb_idle(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    arr_default(&a, MONKS_SEVEN);
    a.tempo = 180;

    /* and it ends by itself: 4 phrases of 9 beats at 180 BPM is 12 s */
    vb_arrange_start(&vb, &a);
    for (seconds = 0; seconds < 30 && vb_arrange_playing(&vb); seconds++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE);
    CHECK(seconds == 13);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_idle(&vb));
    for (i = 0; i < VB_VOICES; i++)
        CHECK(vb.voice[i].vt.attenuation == 0);
}

static void test_instrument_determinism(void)
{
    unsigned dropped;
    uint64_t a = performance(1, &dropped);

    /* knobs are random here, so word phonemes pile up frames; still no loss */
    CHECK(dropped == 0);
    /* the audio must not depend on how the caller slices its render calls */
    CHECK(performance(7, &dropped) == a);
    CHECK(performance(64, &dropped) == a);
    CHECK(performance(4096, &dropped) == a);
    printf("  performance hash %016" PRIx64 "\n", a);
}

static uint32_t sp_run(spatializer *sp, int32_t value, int n)
{
    int32_t in[SP_INPUTS];
    uint32_t out = 0;
    int i;

    for (i = 0; i < SP_INPUTS; i++)
        in[i] = value;
    while (n--)
        out = sp_tick(sp, in);
    return out;
}

#define SP_LEFT(pair)  ((int16_t)((pair) >> 16))
#define SP_RIGHT(pair) ((int16_t)((pair) & 0xFFFFu))

static void test_spatializer(void)
{
    static uint16_t buffer[2 * SP_SIZE_MAX];
    static spatializer sp;
    int32_t in[SP_INPUTS] = { 0x40000000, 0, 0, 0 };
    uint32_t out = 0;
    int i, nonzero = 0;

    /* the ROM log table ($C000) */
    CHECK(sp_log_table[0] == 0);
    CHECK(sp_log_table[1] == 46);
    CHECK(sp_log_table[2047] == 65513);

    /* silent inputs leave the buffer untouched while angles and depths move */
    sp_init(&sp, buffer, 256);
    sp.knobs = 0x0FFF;
    for (i = 0; i < SP_INPUTS; i++) {
        sp.angle[i] = (uint16_t)(20000 * i);
        sp.depth[i] = (uint16_t)(3000 + 9000 * i);
    }
    for (i = 0; i < 3000; i++)
        nonzero += sp_run(&sp, 0, 1) != 0;
    CHECK(nonzero == 0);
    for (i = 0; i < 2 * 256; i++)
        nonzero += buffer[i] != 0;
    CHECK(nonzero == 0);
    CHECK(sp.angle_now[2] == 40000);

    /* a centred input reaches both ears equally, about 3 dB down */
    sp_init(&sp, buffer, 64);
    sp.angle[0] = SP_ANGLE_CENTRE;
    for (i = 0; i < 2000; i++)
        out = sp_tick(&sp, in);
    CHECK(SP_LEFT(out) == SP_RIGHT(out));
    CHECK(SP_LEFT(out) > 11000 && SP_LEFT(out) < 12500); /* 16384 * 0.71, plus echo */

    /* hard left: the left ear is louder */
    sp_init(&sp, buffer, 64);
    for (i = 0; i < 2000; i++)
        out = sp_tick(&sp, in);
    CHECK(SP_LEFT(out) > SP_RIGHT(out) + 4000);

    /* four full-scale negative voices in one place overflow 16 bits: the
     * original wraps, the saturating mode clips */
    sp_init(&sp, buffer, 64);
    for (i = 0; i < SP_INPUTS; i++)
        sp.angle[i] = SP_ANGLE_CENTRE;
    out = sp_run(&sp, INT32_MIN, 2000);
    CHECK(SP_LEFT(out) != -32768);
    sp_init(&sp, buffer, 64);
    sp_set_clean(&sp, true);
    for (i = 0; i < SP_INPUTS; i++)
        sp.angle[i] = SP_ANGLE_CENTRE;
    out = sp_run(&sp, INT32_MIN, 2000);
    CHECK(SP_LEFT(out) == -32768);
    CHECK(SP_RIGHT(out) == -32768);
}

/* The FORMANT phoneme: a keystroke phase glides to the Formants mode's
 * knobs, at the phase's own pitch and volume; without them, a vowel. */
static void test_formant_phoneme(void)
{
    static verbalizer vb;
    static uint8_t fm[VB_NUM_POTS];
    samples s = { 0 };

    vb_init(&vb);
    load_patch(&vb, tsr_patch);
    vb.pot[VB_POT_SUS_PHONEME] = VB_PH_FORMANT * 7 + 3;
    vb.pot[VB_POT_SUS_VOLUME] = 150;
    fm[VB_POT_FM_F1] = 37;
    fm[VB_POT_FM_F2] = 54;
    fm[VB_POT_FM_F3] = 128;
    fm[VB_POT_FM_F4] = 179;
    fm[VB_POT_FM_NA] = 0;
    fm[VB_POT_FM_FA] = 0;
    vb_set_formant_pot(&vb, fm);
    vb_note_on(&vb, 45);
    render(&vb, &s, 12000, 256);
    CHECK(vb.voice[0].p.f1 == 37 && vb.voice[0].p.f2 == 54 && vb.voice[0].p.f4 == 179);
    CHECK(vb.voice[0].p.gp == 100 && vb.voice[0].p.ga > 0);
    CHECK(peak(s.data + 8000, 4000) > (1 << 24));
    /* the knobs are read again as the sustain repeats */
    fm[VB_POT_FM_F1] = 20;
    render(&vb, &s, 12000, 256);
    CHECK(vb.voice[0].p.f1 == 20);
    vb_note_off(&vb, 45);
    render(&vb, &s, 8000, 256);
    CHECK(vb_idle(&vb));

    /* with no Formants knobs it still sounds */
    vb_set_formant_pot(&vb, 0);
    vb_note_on(&vb, 45);
    render(&vb, &s, 12000, 256);
    CHECK(peak(s.data + s.count - 4000, 4000) > (1 << 20));
    vb_note_off(&vb, 45);
    render(&vb, &s, 8000, 256);
    CHECK(total_dropped(&vb) == 0);
    samples_free(&s);
}

/* A part's phrase as sixteenths, and step entry into its take. */
static void test_arrange_steps(void)
{
    static arrangement a;
    uint8_t step[ARR_TAKE_STEPS];
    unsigned part, phrase, k, notes, next, at;

    arr_default(&a, MONKS_HYMN);
    for (part = 0; part < ARR_PARTS; part++) {
        for (phrase = 0; phrase < ARR_PHRASES; phrase++) {
            arr_phrase_steps(&a, (int)part, phrase, step);
            CHECK(step[0] != ARR_TAKE_REST && step[0] != ARR_TAKE_TIE);
            for (k = 0, notes = 0; k < ARR_TAKE_STEPS; k++)
                notes += step[k] != ARR_TAKE_REST && step[k] != ARR_TAKE_TIE;
            CHECK(notes >= 4 && notes <= 16);
        }
    }
    /* re-pitch the soprano's second note of phrase 2: the take moves there,
     * the note keeps its length, and the next note's position comes back */
    arr_phrase_steps(&a, 3, 1, step);
    for (at = 1; step[at] == ARR_TAKE_TIE; at++)
        ;
    next = arr_edit_note(&a, 3, ARR_TAKE_STEPS + at + 1u, 160);
    CHECK(a.take[3].phrase == 2);
    CHECK(a.take[3].step[at] == 160);
    CHECK(a.take[3].step[at + 1] == step[at + 1]);
    CHECK(next > ARR_TAKE_STEPS + at && next < 2u * ARR_TAKE_STEPS);
    CHECK(a.take[3].step[next - ARR_TAKE_STEPS] == step[next - ARR_TAKE_STEPS]);
    arr_phrase_steps(&a, 3, 1, step);
    CHECK(step[at] == 160);
    /* the other phrases still sing the score */
    arr_phrase_steps(&a, 3, 0, step);
    CHECK(step[0] != 160 || a.take[3].phrase != 1);
    /* on a rest: a new note, a beat long at most */
    vb_fill(a.take[2].step, ARR_TAKE_REST, ARR_TAKE_STEPS);
    a.take[2].phrase = 4;
    a.take[2].step[6] = 120;
    next = arr_edit_note(&a, 2, 3u * ARR_TAKE_STEPS + 4u, 401);
    CHECK(a.take[2].step[4] == 228 && a.take[2].step[5] == ARR_TAKE_TIE && a.take[2].step[6] == 120);
    CHECK(next == 3u * ARR_TAKE_STEPS + 6u);
    next = arr_edit_note(&a, 2, 3u * ARR_TAKE_STEPS + 10u, 100);
    CHECK(a.take[2].step[10] == 100 && a.take[2].step[13] == ARR_TAKE_TIE &&
          a.take[2].step[14] == ARR_TAKE_REST);
    CHECK(next == 3u * ARR_TAKE_STEPS + 10u);
    arr_clamp(&a);
    CHECK(a.take[2].phrase == 4);
}

/* Changing the song while one plays: over an arrangement on its next bar,
 * over a demo after a short wait, without a stop between. */
static void test_instrument_switch(void)
{
    static verbalizer vb;
    static int32_t left[VB_SAMPLE_RATE / 10], right[VB_SAMPLE_RATE / 10];
    static arrangement a;
    uint32_t bar;
    int i;

    vb_init(&vb);
    vb_switch(&vb, VB_PLAY_HYMN);           /* nothing plays: nothing happens */
    CHECK(!vb_demo_playing(&vb) && !vb.switch_to);
    arr_default(&a, MONKS_HYMN);
    a.tempo = 200;
    vb_arrange_start(&vb, &a);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    vb_switch(&vb, VB_PLAY_SEVEN);
    bar = vb.switch_bar;
    CHECK(bar % ARR_BAR_TICKS == 0 && bar > arr_clock(&vb.arr));
    for (i = 0; i < 4000 && vb_arrange_playing(&vb); i++) {
        CHECK(arr_clock(&vb.arr) < bar + 2u);
        vb_render_stereo(&vb, left, right, VB_SCAN_SAMPLES);
    }
    /* on the bar it fades out, and Seven starts from silence */
    CHECK(vb.demo_state == VB_DEMO_FADING && vb.switch_to == VB_PLAY_SEVEN);
    for (i = 0; i < 100 && vb.demo_state == VB_DEMO_FADING; i++)
        vb_render_stereo(&vb, left, right, VB_SCAN_SAMPLES);
    CHECK(i > 2 && i < 30);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_demo_playing(&vb) && vb.demo.piece == MONKS_SEVEN && !vb.switch_to);
    /* over a demo: a turn through two songs lands on the last */
    vb_switch(&vb, VB_PLAY_HYMN);
    vb_switch(&vb, VB_PLAY_ARRANGEMENT);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_demo_playing(&vb));
    for (i = 0; i < 10; i++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb_arrange_playing(&vb) && arr_clock(&vb.arr) > 0);
    CHECK(channel_energy(left, VB_SAMPLE_RATE / 10) > 0);
    /* stopping calls a switch off */
    vb_switch(&vb, VB_PLAY_HYMN);
    vb_arrange_stop(&vb);
    CHECK(!vb.switch_to);
    for (i = 0; i < 20; i++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(!vb_demo_playing(&vb) && !vb_arrange_playing(&vb));
}

/* Sequences: writing them, and the loop playing. */
static void test_sequence(void)
{
    static verbalizer vb;
    static arrangement a;
    static arr_pattern pat;
    static int32_t left[VB_SAMPLE_RATE / 10], right[VB_SAMPLE_RATE / 10];
    unsigned at = 0, i, round;
    uint32_t notes;

    arr_sequence_default(&a, &pat);
    CHECK(pat.bars == 2 && arr_pattern_empty(&pat) && a.tempo == 100);
    /* key by key: each note moves on, and the loop's end comes round to 0 */
    for (i = 0; i < 16; i++) {
        CHECK(at == i * 2u);
        at = arr_pattern_write(&pat, 0, at, 100u + 4u * (i % 4u), 2);
    }
    CHECK(at == 0 && pat.step[0][0] == 100 && pat.step[0][1] == ARR_TAKE_TIE && pat.step[0][31] == ARR_TAKE_TIE);
    CHECK(pat.step[0][32] == ARR_TAKE_REST && !arr_pattern_empty(&pat));
    /* a note cut into by a shorter one: its tail goes silent */
    (void)arr_pattern_write(&pat, 1, 0, 120, 8);
    CHECK(arr_pattern_write(&pat, 1, 2, 130, 2) == 4);
    CHECK(pat.step[1][0] == 120 && pat.step[1][1] == ARR_TAKE_TIE && pat.step[1][2] == 128 &&
          pat.step[1][3] == ARR_TAKE_TIE && pat.step[1][4] == ARR_TAKE_REST && pat.step[1][7] == ARR_TAKE_REST);
    /* a rest, the end of the loop, and places outside it */
    CHECK(arr_pattern_write(&pat, 1, 0, ARR_TAKE_REST, 4) == 4 && pat.step[1][2] == ARR_TAKE_REST);
    CHECK(arr_pattern_write(&pat, 1, 30, 120, 16) == 0 && pat.step[1][31] == ARR_TAKE_TIE &&
          pat.step[1][32] == ARR_TAKE_REST);
    CHECK(arr_pattern_write(&pat, 1, 32, 120, 1) == 0 && pat.step[1][32] == ARR_TAKE_REST);
    (void)arr_pattern_write(&pat, 1, 30, ARR_TAKE_REST, 2);

    /* 100 BPM: two bars are 4.8 s and sixteen notes, again and again */
    vb_init(&vb);
    vb.arr.pat = pat;
    vb_arrange_start(&vb, &a);
    for (round = 1; round <= 3; round++) {
        for (i = 0; i < 48; i++)
            vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
        notes = vb.arr.notes[0];
        CHECK(vb_arrange_playing(&vb) && notes >= round * 16 && notes <= round * 16 + 1);
        CHECK(vb.arr.notes[1] == 0);
    }
    CHECK(arr_pattern_tick(&vb.arr) >= 0 && arr_pattern_tick(&vb.arr) < 32 * ARR_STEP_TICKS);
    CHECK(total_dropped(&vb) == 0);
    /* a key for track 3 takes that track's voice, not the bass's */
    vb_set_key_part(&vb, 2);
    vb_note_on(&vb, 60);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.lent == 1u << 2);
    vb_note_off(&vb, 60);
    /* REC's takes and cues are the arrangements' */
    arr_record(&vb.arr, 1);
    arr_cue(&vb.arr, 1);
    CHECK(vb.arr.rec_state == ARR_REC_OFF && vb.arr.cue == 0);
    /* a longer loop from the next time round */
    vb.arr.pat.bars = 4;
    for (i = 0; i < 60; i++)
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.arr.v[0].end == 64);
    /* taken away while it plays: silent, nothing read past a take */
    vb.arr.pat.bars = 0;
    notes = vb.arr.notes[0];
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    CHECK(vb.arr.notes[0] == notes);
    vb_arrange_stop(&vb);
}

/* Song templates: every setting gives a loop that can be sung, the own lead
 * follows the key, and the reset brings the tune back. */
static void test_template(void)
{
    static verbalizer vb;
    static arrangement a;
    static arr_pattern pat, first;
    static song_template t, u;
    unsigned kind;
    static int32_t left[VB_SAMPLE_RATE / 10], right[VB_SAMPLE_RATE / 10];
    unsigned key, chords, groove, i, k, part, bad = 0;
    int32_t loudest = 0;

    tpl_default(&t, &a, TPL_SHANTY);
    tpl_expand(&t, &a, &first);
    CHECK(a.tempo == 100 && first.bars == 8 && a.part[0].sings == ARR_WORD && a.part[3].level == 255);
    /* A minor: the bass on A1, the crew on C4 and E4, the lead from A3 */
    CHECK(first.step[0][0] == (33 - 20) * 4 && first.step[1][4] == (60 - 20) * 4 &&
          first.step[2][4] == (64 - 20) * 4 && first.step[3][0] == (57 - 20) * 4);
    /* a word a note: HEAVE, HO; none elsewhere */
    CHECK(first.say[0] == 21 + 1 && first.say[4] == 22 + 1 && first.say[2] == 0);
    /* bar four: the lead calls once, then rests while the crew holds its answer */
    for (k = 52; k < 64; k++)
        bad += first.step[3][k] != ARR_TAKE_REST;
    CHECK(!bad && first.step[3][48] != ARR_TAKE_REST && first.step[3][51] == ARR_TAKE_TIE &&
          first.step[1][52] != ARR_TAKE_TIE && first.step[1][61] == ARR_TAKE_TIE &&
          first.step[1][62] == ARR_TAKE_REST);
    for (kind = 0; kind < TPL_KINDS; kind++)
    for (key = 0; key < 12; key++)
        for (chords = 0; chords < TPL_CHORDS; chords++)
            for (groove = 0; groove < TPL_GROOVES; groove++) {
                tpl_default(&t, &a, (tpl_kind)kind);
                t.key = (uint8_t)key;
                t.chords = (uint8_t)chords;
                t.groove = (uint8_t)groove;
                tpl_expand(&t, &a, &pat);
                for (part = 0; part < ARR_PARTS; part++) {
                    unsigned notes = 0;

                    for (i = 0; i < ARR_PATTERN_STEPS; i++) {
                        uint8_t s = pat.step[part][i];

                        if (s == ARR_TAKE_TIE)
                            bad += !i || pat.step[part][i - 1] == ARR_TAKE_REST;
                        else if (s != ARR_TAKE_REST) {
                            notes++;
                            bad += (s & 3) || s < (28 - 20) * 4 || s > (77 - 20) * 4;
                        }
                    }
                    bad += notes < TPL_BARS;
                }
            }
    CHECK(bad == 0);

    /* the balance takes from one side, never from the bass */
    tpl_default(&t, &a, TPL_SHANTY);
    t.balance = TPL_BALANCE;
    tpl_expand(&t, &a, &pat);
    CHECK(a.part[0].level == 230 && a.part[1].level == 0 && a.part[2].level == 0 && a.part[3].level == 255);
    t.balance = -5;
    tpl_expand(&t, &a, &pat);
    CHECK(a.part[1].level == 200 && a.part[3].level == 127);
    t.lead = TPL_LEAD_OFF;
    tpl_expand(&t, &a, &pat);
    for (i = 0; i < TPL_STEPS; i++)
        bad += pat.step[TPL_LEAD][i] || pat.say[i];
    CHECK(bad == 0);

    /* a lead of one's own: it starts empty, turns the lead on, keeps its
     * place in the loop, and moves with the key */
    tpl_own_begin(&t, &pat);
    (void)arr_pattern_write(&pat, TPL_LEAD, 4, (60 - 20) * 4, 4);
    tpl_own_keep(&t, &pat);
    tpl_expand(&t, &a, &pat);
    CHECK(t.own && t.lead == TPL_LEAD_LYRIC && pat.step[3][4] == (60 - 20) * 4 && pat.step[3][7] == ARR_TAKE_TIE &&
          pat.step[3][2] == ARR_TAKE_REST && pat.say[4] == 21 + 1);
    t.key = 11;
    tpl_expand(&t, &a, &pat);
    CHECK(pat.step[3][4] == (62 - 20) * 4);
    tpl_own_begin(&t, &pat);                    /* already: nothing is lost */
    tpl_own_keep(&t, &pat);
    t.key = 9;
    tpl_expand(&t, &a, &pat);
    CHECK(pat.step[3][4] == (60 - 20) * 4);
    tpl_own_drop(&t);
    t.balance = 0;
    tpl_expand(&t, &a, &pat);
    CHECK(memcmp(&pat, &first, sizeof pat) == 0);
    /* settings out of range come back */
    vb_fill(&t, 0xEE, sizeof t);
    tpl_clamp(&t);
    tpl_expand(&t, &a, &pat);
    CHECK(t.key < 12 && t.chords < TPL_CHORDS && t.groove < TPL_GROOVES && t.lead <= TPL_LEAD_SUNG);

    /* it plays: a loop is 8 bars at 100 BPM, 19.2 s */
    tpl_default(&t, &a, TPL_SHANTY);
    tpl_expand(&t, &a, &pat);
    vb_init(&vb);
    vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
    vb.arr.pat = pat;
    vb_arrange_start(&vb, &a);
    for (i = 0; i < 300; i++) {
        vb_render_stereo(&vb, left, right, VB_SAMPLE_RATE / 10);
        for (k = 0; k < VB_SAMPLE_RATE / 10; k++) {
            if (left[k] > loudest)
                loudest = left[k];
            if (right[k] > loudest)
                loudest = right[k];
        }
        if (i == 12)
            CHECK(vb.arr.v[3].say == 23 + 1 || vb.arr.v[3].say == 11 + 1);
    }
    CHECK(vb_arrange_playing(&vb) && vb.arr.notes[3] > 35 && vb.arr.cap.lost == 0 && total_dropped(&vb) == 0);
    CHECK(loudest > 0x10000000 && loudest < 0x7FFFFFFF);
    vb_arrange_stop(&vb);

    /* CHIP in C: the backing voices run up the chord, C4 C4, E4 E4, G3 G4;
     * the lead starts on C4 */
    tpl_default(&u, &a, TPL_CHIP);
    tpl_expand(&u, &a, &pat);
    CHECK(a.tempo == 150 && pat.swing == 0 && a.part[1].sings == ARR_VOWEL && pat.step[0][0] == (36 - 20) * 4);
    CHECK(pat.step[1][0] == (60 - 20) * 4 && pat.step[2][0] == (60 - 20) * 4 &&
          pat.step[1][2] == (64 - 20) * 4 && pat.step[2][2] == (64 - 20) * 4 &&
          pat.step[1][4] == (55 - 20) * 4 && pat.step[2][4] == (67 - 20) * 4 && pat.step[3][0] == (60 - 20) * 4);
    /* FOLK in G: the bass on G1, the trio's chop on B3 and D4, and in bar
     * four the lead ends its line while the trio holds */
    tpl_default(&u, &a, TPL_FOLK);
    tpl_expand(&u, &a, &pat);
    CHECK(a.tempo == 112 && pat.swing == 2 && pat.step[0][0] == (31 - 20) * 4 &&
          pat.step[1][4] == (59 - 20) * 4 && pat.step[2][4] == (62 - 20) * 4);
    CHECK(pat.step[3][48] != ARR_TAKE_REST && pat.step[3][56] == ARR_TAKE_REST &&
          pat.step[1][56] != ARR_TAKE_TIE && pat.step[1][56] != ARR_TAKE_REST && pat.step[1][63] == ARR_TAKE_TIE);

    /* a sequence to sing over: four bars of each song, its lead's track empty */
    for (kind = 0; kind < TPL_KINDS; kind++) {
        static arr_pattern seq, felt;
        arrangement b;

        tpl_default(&u, &a, (tpl_kind)kind);
        tpl_expand(&u, &a, &pat);
        tpl_sequence(&b, &seq, (tpl_kind)kind);
        CHECK(seq.bars == ARR_SEQ_BARS && b.tempo == a.tempo && b.knobs == a.knobs && b.part[3].sings == ARR_WORD);
        for (i = bad = 0; i < ARR_PATTERN_STEPS; i++) {
            for (part = 0; part < TPL_LEAD; part++)
                bad += seq.step[part][i] != (i < ARR_SEQ_STEPS ? pat.step[part][i] : ARR_TAKE_REST);
            bad += seq.step[TPL_LEAD][i] || seq.say[i];
        }
        CHECK(bad == 0);
        vb_fill(&felt, 0, sizeof felt);
        tpl_feel(&felt, (tpl_kind)kind);
        CHECK(felt.lift[0] && felt.swing == seq.swing && memcmp(felt.lift, seq.lift, sizeof felt.lift) == 0 &&
              memcmp(felt.croon, seq.croon, sizeof felt.croon) == 0);
    }

    /* WEAVE in A: slow, the backing voices turning Am's arpeggio a quarter at
     * a time (A3 A4, then C4 C4), the lead sliding in from E4, and in bar
     * four the lead ends its line while the voices hold */
    tpl_default(&u, &a, TPL_WEAVE);
    tpl_expand(&u, &a, &pat);
    CHECK(a.tempo == 66 && pat.croon[3] == (ARR_SLIDE | 6) && pat.step[0][0] == (33 - 20) * 4);
    CHECK(pat.step[1][0] == (57 - 20) * 4 && pat.step[2][0] == (69 - 20) * 4 &&
          pat.step[1][4] == (60 - 20) * 4 && pat.step[2][4] == (60 - 20) * 4 && pat.step[3][0] == (64 - 20) * 4);
    CHECK(pat.step[3][48] != ARR_TAKE_REST && pat.step[3][56] == ARR_TAKE_REST &&
          pat.step[1][56] != ARR_TAKE_TIE && pat.step[1][63] == ARR_TAKE_TIE);

    /* LOUNGE in F: Gm7 in bar 3 has the choir on Bb3 and F4, the bass walks
     * F A C and leads into Dm's D from a semitone below */
    tpl_default(&u, &a, TPL_LOUNGE);
    tpl_expand(&u, &a, &pat);
    CHECK(a.tempo == 88 && pat.swing == 4 && a.part[1].sings == ARR_VOWEL);
    CHECK(pat.step[1][32] == (58 - 20) * 4 && pat.step[2][32] == (65 - 20) * 4);
    CHECK(pat.step[0][0] == (41 - 20) * 4 && pat.step[0][4] == (45 - 20) * 4 && pat.step[0][8] == (48 - 20) * 4 &&
          pat.step[0][12] == (37 - 20) * 4);
    /* every swing keeps the bars' length, and the loop's place reads straight */
    for (k = 0; k <= ARR_SWING_MAX; k += 2) {
        uint32_t off = 0;
        int last = 0;

        vb_fill(&pat, 0, sizeof pat);
        pat.bars = 1;
        pat.swing = (uint8_t)k;
        pat.croon[3] = ARR_SLIDE | 8;
        for (i = 0; i < 16; i++)
            pat.step[3][i] = (uint8_t)(120 + 4 * (i & 1));
        a.tempo = 60;
        vb_init(&vb);
        vb.arr.pat = pat;
        vb_arrange_start(&vb, &a);
        for (i = 0; i < 1990 && vb_arrange_playing(&vb); i++) {
            uint32_t had = vb.arr.notes[3];
            int tick;

            vb_render_stereo(&vb, left, right, 40);
            tick = arr_pattern_tick(&vb.arr);
            bad += tick < last && last < 90;
            last = tick;
            /* each note is heard where its step reads, swung or not */
            if (vb.arr.notes[3] != had) {
                bad += tick != (int)(had % 16) * ARR_STEP_TICKS;
                if (had == 2)
                    off = vb.arr.clock;
            }
        }
        CHECK(bad == 0 && vb.arr.notes[3] == 16 && off == 12 + k);
        CHECK(vb.arr.clock >= 95 && vb.arr.clock <= 96);
    }
    /* a crooned note: it slides from the note before, then holds its pitch */
    for (i = 0, k = 0; i < vb.arr.cap.count; i++) {
        k += vb.arr.cap.p[i].gp != 124;
        bad += k && vb.arr.cap.p[i].gp != 124 && vb.arr.cap.p[i].gp != 120;
    }
    CHECK(bad == 0 && k >= 1 && k < i && vb.arr.cap.p[0].gp == 120 && vb.arr.cap.p[i - 1].gp == 124 &&
          vb.arr.cap.p[i - 1].vp == 8);
    vb_arrange_stop(&vb);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: test_engine <path to tests/golden>\n");
        return 2;
    }
    test_tables();
    test_golden(argv[1]);
    test_tract_queue();
    test_tract_timing();
    test_tract_saturate();
    test_spatializer();
    test_voice();
    test_instrument_silence();
    test_instrument_tsr();
    test_instrument_polyphony();
    test_instrument_words();
#ifndef VB_NO_EXTRAS
    test_instrument_extras();
    test_instrument_say();
#endif
    test_instrument_formants();
    test_formant_phoneme();
    test_instrument_first_note();
    test_instrument_rest();
    test_instrument_midi();
    test_instrument_mix();
    test_instrument_space();
    test_resampler();
    test_fm1_output();
    test_instrument_determinism();
    test_monks(argv[1]);
    monks_onsets(argv[1], MONKS_HYMN);
    monks_onsets(argv[1], MONKS_SEVEN);
    test_instrument_monks();
    test_arrange();
    test_arrange_singers();
    test_arrange_trail();
    test_arrange_record();
    test_keys_part();
    test_arrange_examples();
    test_instrument_arrange();
    test_instrument_switch();
    test_arrange_steps();
    test_sequence();
    test_template();
    test_arrange_clock();
    test_instrument_clock();

    printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
