/* SPDX-License-Identifier: MIT */
/*
 * The Verbalizer's engine for the site: the same C the FM-1 runs, through the
 * same 44.1 kHz output stage, with the user bank (engine/voice.h). Compiled to
 * WebAssembly by site/build.py; site/synth.js calls it.
 *
 * Packs and songs go through io(). A song there is
 *   0 bars  1 swing  2 tempo (16 bits)  4 echo setting  5-7 spare
 *   8 12 bytes a part: sings, transpose, level, mute, solo, word,
 *     angle (16 bits), lift, croon, 2 spare
 *   56 the parts' steps, ARR_PATTERN_STEPS each, as arr_pattern.step
 *   568 the lead's lyric, as arr_pattern.say
 */
#include "resampler.h"
#include "song_template.h"

#define API(name) __attribute__((export_name(#name)))
#define IO_BYTES 8192
#define BLOCK VB_OUTPUT_MAX_FRAMES

static verbalizer vb;
static vb_output output;
static uint8_t io_bytes[IO_BYTES];
static int32_t pcm[2 * BLOCK];
static float samples[2][BLOCK];

/* the compiler may call these, and there is no C library */
void *memset(void *to, int value, size_t n) { uint8_t *d = to; while (n--) *d++ = (uint8_t)value; return to; }
void *memcpy(void *to, const void *from, size_t n)
{ uint8_t *d = to; const uint8_t *s = from; while (n--) *d++ = *s++; return to; }

API(io) uint8_t *st_io(void) { return io_bytes; }
API(io_size) unsigned st_io_size(void) { return IO_BYTES; }
API(channel) float *st_channel(unsigned n) { return samples[n & 1u]; }

API(init) void st_init(void)
{
    vb_init(&vb);
    vb_output_init(&output, &vb);
}

API(bank_load) unsigned st_bank_load(unsigned n) { return n > IO_BYTES ? VB_BANK_BAD_SIZE : (unsigned)vb_bank_load(io_bytes, n); }
API(bank_select) void st_bank_select(unsigned bank) { vb_bank_select(bank); }

API(mode) void st_mode(unsigned mode) { if (mode <= VB_MODE_FORMANTS) vb_set_mode(&vb, (vb_mode)mode); }
API(pot) void st_pot(unsigned i, unsigned value) { if (i < VB_NUM_POTS) vb.pot[i] = (uint8_t)value; }
API(midi) unsigned st_midi(unsigned status, unsigned a, unsigned b) { return vb_midi(&vb, (uint8_t)status, (uint8_t)a, (uint8_t)b); }
API(key_part) void st_key_part(int part) { vb_set_key_part(&vb, part); }

static void read_song(arrangement *a, arr_pattern *pat)
{
    const uint8_t *p = io_bytes + 8;
    unsigned i;

    pat->bars = io_bytes[0];
    pat->swing = io_bytes[1];
    arr_pattern_clamp(pat);
    a->tempo = (uint16_t)(io_bytes[2] | io_bytes[3] << 8);
    a->knobs = vb_echo_knobs(io_bytes[4] < VB_ECHO_PRESETS ? io_bytes[4] : 0);
    for (i = 0; i < ARR_PARTS; i++, p += 12) {
        arr_part *part = &a->part[i];

        part->sings = p[0]; part->transpose = (int8_t)p[1]; part->level = p[2];
        part->mute = p[3]; part->solo = p[4]; part->word = p[5];
        part->angle = (uint16_t)(p[6] | p[7] << 8);
        pat->lift[i] = p[8]; pat->croon[i] = p[9];
    }
    arr_clamp(a);
    vb_copy(pat->step, io_bytes + 56, sizeof pat->step);
    vb_copy(pat->say, io_bytes + 568, sizeof pat->say);
    for (i = 0; i < ARR_PATTERN_STEPS; i++)
        if (pat->say[i] > VB_WORDS)
            pat->say[i] = 0;
}

/* The song in io(): heard at once if one plays. */
API(song) void st_song(void) { read_song(&vb.arr.a, &vb.arr.pat); }

API(play) void st_play(void)
{
    static arrangement a;
    static arr_pattern pat;

    arr_sequence_default(&a, &pat);
    read_song(&a, &pat);
    vb.arr.pat = pat;
    vb_arrange_start(&vb, &a);
}
API(stop) void st_stop(void) { vb_arrange_stop(&vb); }
/* Ticks into the loop (6 a sixteenth), or -1. */
API(tick) int st_tick(void) { return vb_arrange_playing(&vb) ? (int)arr_pattern_tick(&vb.arr) : -1; }
API(idle) unsigned st_idle(void) { return vb_idle(&vb); }

/* One of the firmware's own songs, into io(). */
API(template) void st_template(unsigned kind, unsigned key, unsigned chords, unsigned groove, unsigned lead)
{
    static arrangement a;
    static arr_pattern pat;
    song_template t;
    uint8_t *p = io_bytes + 8;
    unsigned i;

    tpl_default(&t, &a, (tpl_kind)(kind % TPL_KINDS));
    t.key = (uint8_t)key; t.chords = (uint8_t)chords; t.groove = (uint8_t)groove; t.lead = (uint8_t)lead;
    tpl_clamp(&t);
    tpl_expand(&t, &a, &pat);
    vb_fill(io_bytes, 0, 696);
    io_bytes[0] = pat.bars; io_bytes[1] = pat.swing;
    io_bytes[2] = (uint8_t)a.tempo; io_bytes[3] = (uint8_t)(a.tempo >> 8);
    io_bytes[4] = t.echo;
    for (i = 0; i < ARR_PARTS; i++, p += 12) {
        p[0] = a.part[i].sings; p[1] = (uint8_t)a.part[i].transpose; p[2] = a.part[i].level;
        p[3] = a.part[i].mute; p[4] = a.part[i].solo; p[5] = a.part[i].word;
        p[6] = (uint8_t)a.part[i].angle; p[7] = (uint8_t)(a.part[i].angle >> 8);
        p[8] = pat.lift[i]; p[9] = pat.croon[i];
    }
    vb_copy(io_bytes + 56, pat.step, sizeof pat.step);
    vb_copy(io_bytes + 568, pat.say, sizeof pat.say);
}
/* What tpl_default() picks: chords, groove << 8, key << 16, lead << 24. */
API(template_default) unsigned st_template_default(unsigned kind)
{
    static arrangement a;
    song_template t;

    tpl_default(&t, &a, (tpl_kind)(kind % TPL_KINDS));
    return t.chords | (unsigned)t.groove << 8 | (unsigned)t.key << 16 | (unsigned)t.lead << 24;
}

/* Up to BLOCK frames at 44.1 kHz into channel(0) and channel(1). */
API(render) void st_render(unsigned frames)
{
    unsigned i;

    if (frames > BLOCK) frames = BLOCK;
    vb_output_render(&output, pcm, frames);
    for (i = 0; i < frames; i++) {
        samples[0][i] = (float)pcm[2 * i] * (1.0f / 8388608.0f);
        samples[1][i] = (float)pcm[2 * i + 1] * (1.0f / 8388608.0f);
    }
}
