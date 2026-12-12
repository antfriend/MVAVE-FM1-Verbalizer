/* SPDX-License-Identifier: MIT */
/* The Verbalizer's pages and controls. See fm1_verbalizer_ui.h. */
#include "fm1_verbalizer_ui.h"

#include "fm1_verbalizer.h"
#include "verbalizer.h"

/* The firmware's program flash is nearly full and none of this runs in the
 * audio interrupt, so on the device it is compiled for size. */
#ifdef __GCC_PI32V2__
#define UI_CODE __attribute__((minsize))
#else
#define UI_CODE
#endif

/* How a knob's 0..255 is stepped and shown. Shown value = knob * mul / div
 * + offset. */
enum { RAW, THIRD, TIME, HZ, HZ2, PITCH, PHONEME, WORD_NAME, ECHO, SWITCH, TEMPO, SYNC, CLOCK_IN,
       ARRANGER, KINDS };

static const struct {
    uint8_t step;      /* knob units per detent */
    uint16_t mul, div;
    int8_t offset;
} kinds[KINDS] = {
    [RAW]     = {1, 1, 1, 0},
    [THIRD]   = {3, 1, 3, 0},        /* the engine divides these by 3 */
    [TIME]    = {1, 7, 5, 0},        /* x2 steps of 700 us, in ms */
    [HZ]      = {1, 1953, 100, 0},   /* 19.53 Hz units */
    [HZ2]     = {1, 3906, 100, 0},   /* 39.06 Hz units */
    [PITCH]   = {21, 1, 21, -6},     /* keys up or down */
    [PHONEME] = {7, 1, 7, 0},
    [WORD_NAME] = {15, 1, 15, 0},
    [ECHO]    = {1, 1, 1, 0},        /* shown and stepped as the original's 8 settings */
    [SWITCH]  = {1, 1, 1, 0},        /* a setting, not a knob: ON or OFF */
    [TEMPO]   = {1, 1, 1, 0},        /* settings: the arranger's BPM, */
    [SYNC]    = {1, 1, 1, 0},        /* AUTO / INT / EXT, */
    [CLOCK_IN] = {1, 1, 1, 0},       /* and the MIDI clock's tempo, shown only */
    [ARRANGER] = {1, 1, 1, 0}        /* the arrangement's: see arranger_value() */
};

/* Settings that are not one of the sixteen knobs, in the slot's knob field. */
enum { SET_STEREO = 240, SET_CRACKLE = 241, SET_TEMPO = 242, SET_SYNC = 243, SET_CLOCK_IN = 244 };

/* The arrangement's controls, in the knob field of an ARRANGER slot. */
enum { A_PART, A_SINGS, A_TRANSPOSE, A_LEVEL, A_PAN, A_PLAYS,
       A_SONG, A_CHAIN, A_PHRASE, A_HOLD, A_REST, A_STAGGER };

enum { L_PHONE, L_TIME, L_VOLUME, L_VIB, L_RATE, L_VOICE, L_F1, L_F2, L_F3, L_F4, L_GLIDE,
       L_BREATH, L_NASAL, L_NFREQ, L_FRIC, L_FFREQ, L_PITCH, L_LENGTH, L_WORD, L_ECHO,
       L_T_VIB, L_T_RATE, L_S_VIB, L_S_RATE, L_R_VIB, L_R_RATE, L_STEREO, L_CRACKLE,
       L_TEMPO, L_SYNC, L_CLOCK_IN, L_PART, L_SINGS, L_TRANSPOSE, L_LEVEL, L_PAN, L_PLAYS,
       L_SONG, L_CHAIN, L_PHRASE, L_HOLD, L_REST, L_STAGGER };

static const char labels[][7] = {
    "PHONE", "TIME", "VOLUME", "VIB", "RATE", "VOICE", "F1", "F2", "F3", "F4", "GLIDE",
    "BREATH", "NASAL", "N FREQ", "FRIC", "F FREQ", "PITCH", "LENGTH", "WORD", "ECHO",
    "T VIB", "T RATE", "S VIB", "S RATE", "R VIB", "R RATE", "STEREO", "CRACK",
    "TEMPO", "SYNC", "MIDI", "PART", "SINGS", "TRANSP", "LEVEL", "PAN", "PLAYS",
    "SONG", "SLOT", "PHRASE", "HOLD", "REST", "STAGGR"
};

#define NONE {255, 0, 0}
/* The page leaves the engine's mode as it is. */
#define KEEP_MODE 255
#ifndef VB_NO_EXTRAS
#define WORD_SLOT {VB_POT_WORD, WORD_NAME, L_WORD}
#else
#define WORD_SLOT NONE /* the one word needs no choosing */
#endif

static const struct {
    char name[10];
    uint8_t mode;
    struct { uint8_t knob, kind, label; } slot[FM1_VB_SLOTS];
} pages[FM1_VB_PAGES] = {
    {"WORDS", VB_MODE_WORDS,
        {WORD_SLOT, {VB_POT_WORD_TIME, TIME, L_LENGTH}, NONE, NONE, NONE, NONE}},
    {"TRIGGER", VB_MODE_TSR,
        {{VB_POT_TRIG_PHONEME, PHONEME, L_PHONE}, {VB_POT_TRIG_TIME, TIME, L_TIME},
         {VB_POT_TRIG_VOLUME, THIRD, L_VOLUME}, {VB_POT_TRIG_VIB_DEPTH, THIRD, L_VIB},
         {VB_POT_TRIG_VIB_RATE, THIRD, L_RATE}, NONE}},
    {"SUSTAIN", VB_MODE_TSR,
        {{VB_POT_SUS_PHONEME, PHONEME, L_PHONE}, {VB_POT_SUS_TIME, TIME, L_TIME},
         {VB_POT_SUS_VOLUME, THIRD, L_VOLUME}, {VB_POT_SUS_VIB_DEPTH, THIRD, L_VIB},
         {VB_POT_SUS_VIB_RATE, THIRD, L_RATE}, NONE}},
    {"RELEASE", VB_MODE_TSR,
        {{VB_POT_REL_PHONEME, PHONEME, L_PHONE}, {VB_POT_REL_TIME, TIME, L_TIME},
         {VB_POT_REL_VOLUME, THIRD, L_VOLUME}, {VB_POT_REL_VIB_DEPTH, THIRD, L_VIB},
         {VB_POT_REL_VIB_RATE, THIRD, L_RATE}, NONE}},
    /* The vibrato of all three phases side by side: the same knobs as on
     * the three pages before. */
    {"VIBRATO", VB_MODE_TSR,
        {{VB_POT_TRIG_VIB_DEPTH, THIRD, L_T_VIB}, {VB_POT_TRIG_VIB_RATE, THIRD, L_T_RATE},
         {VB_POT_SUS_VIB_DEPTH, THIRD, L_S_VIB}, {VB_POT_SUS_VIB_RATE, THIRD, L_S_RATE},
         {VB_POT_REL_VIB_DEPTH, THIRD, L_R_VIB}, {VB_POT_REL_VIB_RATE, THIRD, L_R_RATE}}},
    {"FORMANT 1", VB_MODE_FORMANTS,
        {{VB_POT_FM_GA, THIRD, L_VOICE}, {VB_POT_FM_F1, HZ, L_F1}, {VB_POT_FM_F2, HZ, L_F2},
         {VB_POT_FM_F3, HZ, L_F3}, {VB_POT_FM_F4, HZ, L_F4}, {VB_POT_FM_TIME, TIME, L_GLIDE}}},
    {"FORMANT 2", VB_MODE_FORMANTS,
        {{VB_POT_FM_AA, RAW, L_BREATH}, {VB_POT_FM_NA, RAW, L_NASAL}, {VB_POT_FM_NF, HZ, L_NFREQ},
         {VB_POT_FM_FA, RAW, L_FRIC}, {VB_POT_FM_FF, HZ2, L_FFREQ}, {VB_POT_FM_PITCH, PITCH, L_PITCH}}},
    {"FORMANT 3", VB_MODE_FORMANTS,
        {NONE, {VB_POT_FM_VP, THIRD, L_VIB}, {VB_POT_FM_VR, THIRD, L_RATE}, NONE, NONE, NONE}},
    /* The echo is the current mode's: each mode keeps its own. Stereo and
     * crackle are the instrument's, and are not saved. */
    {"SPACE", KEEP_MODE,
        {{VB_POT_SPACE, ECHO, L_ECHO}, {SET_STEREO, SWITCH, L_STEREO}, {SET_CRACKLE, SWITCH, L_CRACKLE},
         NONE, NONE, NONE}},
    /* The arranger's clock (docs/arranger-plan.md): its own tempo, whether
     * it follows MIDI clock, and the tempo of the MIDI clock coming in. */
    {"CLOCK", KEEP_MODE,
        {{SET_TEMPO, TEMPO, L_TEMPO}, {SET_SYNC, SYNC, L_SYNC}, {SET_CLOCK_IN, CLOCK_IN, L_CLOCK_IN},
         NONE, NONE, NONE}},
    /* The arranger (docs/arranger-plan.md): one part of the arrangement at a
     * time, then the song: which plays, its chain of phrases, the fermata
     * and the stagger. Both edit the arrangement last chosen on SONG. */
    {"PARTS", KEEP_MODE,
        {{A_PART, ARRANGER, L_PART}, {A_SINGS, ARRANGER, L_SINGS},
         {A_TRANSPOSE, ARRANGER, L_TRANSPOSE}, {A_LEVEL, ARRANGER, L_LEVEL},
         {A_PAN, ARRANGER, L_PAN}, {A_PLAYS, ARRANGER, L_PLAYS}}},
    {"SONG", KEEP_MODE,
        {{A_SONG, ARRANGER, L_SONG}, {A_CHAIN, ARRANGER, L_CHAIN},
         {A_PHRASE, ARRANGER, L_PHRASE}, {A_HOLD, ARRANGER, L_HOLD},
         {A_REST, ARRANGER, L_REST}, {A_STAGGER, ARRANGER, L_STAGGER}}}
};

static const char sync_names[3][5] = {"AUTO", "INT", "EXT"};

/* Phonemes by name (docs/phonemes.md), five characters each. Below 3 is
 * silence. Without the extras 20..33 and 36 are all the same noise, so only
 * 3..20, the word (34) and the nasal "ah" (35) are named and offered. */
#ifndef VB_NO_EXTRAS
enum { FIRST_NAMED = 3, LAST_PHONEME = 36, OFF = 2 };
#else
enum { FIRST_NAMED = 3, NOISE = 20, WORD = 34, LAST_PHONEME = 35, OFF = 2 };
#endif
static const char phonemes[] =
    "SOAP\0BEET\0HAT\0\0HOT\0\0RR\0\0\0BALL\0EE\0\0\0I\0\0\0\0E\0\0\0\0A\0\0\0\0"
    "O\0\0\0\0OH\0\0\0FOOT\0BOOT\0R\0\0\0\0L\0\0\0\0UH\0\0\0"
    "NOISE"
#ifndef VB_NO_EXTRAS
    "M\0\0\0\0N\0\0\0\0NG\0\0\0W\0\0\0\0Y\0\0\0\0H\0\0\0\0F\0\0\0\0"
    "S\0\0\0\0SH\0\0\0V\0\0\0\0Z\0\0\0\0B\0\0\0\0D\0\0\0\0"
    "BLAH\0AH\0\0\0G\0\0\0";

/* The words of Words mode, seven characters each. */
static const char words[VB_WORDS][7] = {
    "BLAH", "YEAH", "WOW", "WHY", "YOU", "OH", "LA", "AH-OO", "REALLY",
    "MAMA", "NO", "NOW", "ONE", "AMEN", "YES", "HELLO", "ROBOT", "SEVEN"
};
#else
    "BLAH\0AH\0\0\0";
#endif

UI_CODE static void copy(char *out, const char *from, unsigned most)
{
    while (most-- && *from)
        *out++ = *from++;
    *out = 0;
}

UI_CODE const char *fm1_vb_page_name(unsigned page)
{
    return page < FM1_VB_PAGES ? pages[page].name : "";
}

UI_CODE unsigned fm1_vb_mode_page(unsigned mode)
{
    return mode == VB_MODE_TSR ? FM1_VB_TRIGGER : mode == VB_MODE_FORMANTS ? FM1_VB_FORMANT1 : FM1_VB_WORDS;
}

UI_CODE void fm1_vb_page_open(unsigned page)
{
    if (page < FM1_VB_PAGES && pages[page].mode != KEEP_MODE)
        (void)fm1_verbalizer_set_mode(pages[page].mode);
}

/* A setting's state, 0 or 1. */
UI_CODE static unsigned setting(unsigned knob)
{
    return knob == SET_STEREO ? fm1_verbalizer_stereo() : fm1_verbalizer_crackle();
}

/* ---- the arranger's pages ------------------------------------------- */

static uint8_t part_shown, chain_shown;   /* PART and SLOT: which one is edited */

UI_CODE unsigned fm1_vb_cursor(unsigned page)
{
    return page == FM1_VB_PARTS ? part_shown : chain_shown;
}

static const char part_names[ARR_PARTS][6] = {"BASS", "TENOR", "ALTO", "SOPR"};

/* `value` as text, with a sign if asked */
UI_CODE static void decimal_text(char *out, int value, int sign)
{
    char digits[6];
    unsigned n = 0, magnitude;

    if (value < 0) {
        *out++ = '-';
        value = -value;
    } else if (sign && value) {
        *out++ = '+';
    }
    magnitude = (unsigned)value;
    do
        digits[n++] = (char)('0' + magnitude % 10U);
    while ((magnitude /= 10U) && n < sizeof digits);
    while (n)
        *out++ = digits[--n];
    *out = 0;
}

UI_CODE static int clampi(int x, int lo, int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

/* What a chain slot holds: its phrase 0..3, or 4 the end there, or 5 a loop
 * back to the start there; 6 past the end. */
enum { CH_END = 4, CH_LOOP = 5, CH_PAST = 6 };

/*
 * What a part sings, as one list for the SINGS control: the hymn's vowel,
 * Seven's "seven", the words of Words mode (all but its own "seven", which
 * would read the same as the demo's), and a keystroke on the Trigger /
 * Sustain / Release knobs.
 */
#ifndef VB_NO_EXTRAS
#define SUNG_WORDS (VB_WORDS - 1)
#else
#define SUNG_WORDS VB_WORDS
#endif
#define SINGS_COUNT (2 + SUNG_WORDS + 1)

UI_CODE static int sings_index(const arr_part *p)
{
    switch (p->sings) {
    case ARR_SEVEN: return 1;
    case ARR_WORD:  return 2 + (p->word < SUNG_WORDS ? p->word : SUNG_WORDS - 1);
    case ARR_TSR:   return SINGS_COUNT - 1;
    default:        return 0;
    }
}

UI_CODE static void set_sings(arr_part *p, int i)
{
    if (i <= 0) {
        p->sings = ARR_VOWEL;
    } else if (i == 1) {
        p->sings = ARR_SEVEN;
    } else if (i >= SINGS_COUNT - 1) {
        p->sings = ARR_TSR;
    } else {
        p->sings = ARR_WORD;
        p->word = (uint8_t)(i - 2);
    }
}

UI_CODE static void sings_text(const arr_part *p, char *out)
{
    int i = sings_index(p);

    if (i == 0)
        copy(out, "VOWEL", 5);
    else if (i == 1)
        copy(out, "SEVEN", 5);
    else if (i == SINGS_COUNT - 1)
        copy(out, "T/S/R", 5);
    else
#ifndef VB_NO_EXTRAS
        copy(out, words[i - 2], 7);
#else
        copy(out, "BLAH", 4);
#endif
}

UI_CODE void fm1_vb_part_sings(unsigned part, char out[FM1_VB_TEXT])
{
    sings_text(&fm1_verbalizer_edit()->part[part & (ARR_PARTS - 1u)], out);
}

UI_CODE static unsigned chain_value(const arrangement *a, unsigned at)
{
    if (at < a->chain_length)
        return a->chain[at];
    if (at > a->chain_length)
        return CH_PAST;
    return a->loop_end != ARR_NO_LOOP ? CH_LOOP : CH_END;
}

UI_CODE static void arranger_value(unsigned control, char *out)
{
    const arrangement *a = fm1_verbalizer_edit();
    const arr_part *p = &a->part[part_shown];
    unsigned v;

    switch (control) {
    case A_PART:
        /* "BASS*2": the bass has a take for phrase 2 (REC) */
        copy(out, part_names[part_shown], 5);
        if (a->take[part_shown].phrase) {
            while (*out)
                out++;
            *out++ = '*';
            *out++ = (char)('0' + a->take[part_shown].phrase);
            *out = 0;
        }
        return;
    case A_SINGS:     sings_text(p, out); return;
    case A_TRANSPOSE: decimal_text(out, p->transpose, 1); return;
    case A_LEVEL:     decimal_text(out, (p->level * 100 + 127) / 255, 0); return;
    case A_PAN:       decimal_text(out, ((int)p->angle * 100 + 32767) / 65535 - 50, 1); return;
    case A_PLAYS:     copy(out, p->solo ? "SOLO" : p->mute ? "MUTE" : "ON", 4); return;
    case A_SONG:
        v = fm1_verbalizer_song();
        if (v < FM1_SONG_ARRANGEMENT) {
            copy(out, v == FM1_SONG_SEVEN ? "SEVEN" : "HYMN", 5);
        } else {
            copy(out, "ARR ", 4);
            decimal_text(out + 4, (int)(v - FM1_SONG_ARRANGEMENT + 1), 0);
        }
        return;
    case A_CHAIN:
        decimal_text(out, chain_shown + 1, 0);
        while (*out)
            out++;
        *out++ = '/';
        decimal_text(out, a->chain_length, 0);
        return;
    case A_PHRASE:
        v = chain_value(a, chain_shown);
        if (v < CH_END)
            decimal_text(out, (int)v + 1, 0);
        else
            copy(out, v == CH_END ? "END" : v == CH_LOOP ? "LOOP" : "-", 4);
        return;
    case A_HOLD:      decimal_text(out, a->fermata_hold, 0); return;
    case A_REST:      decimal_text(out, a->fermata_rest, 0); return;
    case A_STAGGER:
        if (a->stagger == ARR_STAGGER_CANON) {
            copy(out, "CANON", 5);
            decimal_text(out + 5, a->canon_beats, 0);
        } else {
            copy(out, a->stagger == ARR_STAGGER_ORIGINAL ? "ORIG" : "OFF", 4);
        }
        return;
    default:
        out[0] = 0;
    }
}

UI_CODE static void arranger_turn(unsigned control, int detents)
{
    arrangement *a = fm1_verbalizer_edit();
    arr_part *p = &a->part[part_shown];
    int step = detents > 0 ? 1 : -1, v;

    switch (control) {
    case A_PART:
        part_shown = (uint8_t)clampi(part_shown + step, 0, ARR_PARTS - 1);
        return;   /* nothing to hand over */
    case A_SINGS:     set_sings(p, clampi(sings_index(p) + step, 0, SINGS_COUNT - 1)); break;
    case A_TRANSPOSE: p->transpose = (int8_t)clampi(p->transpose + step, -24, 24); break;
    case A_LEVEL:
        v = clampi((p->level * 100 + 127) / 255 + 5 * step, 0, 100);
        p->level = (uint8_t)((v * 255 + 50) / 100);
        break;
    case A_PAN:
        v = clampi(((int)p->angle * 100 + 32767) / 65535 - 50 + 5 * step, -50, 50);
        p->angle = (uint16_t)((v + 50) * 65535 / 100);
        break;
    case A_PLAYS:     /* ON, MUTE, SOLO */
        v = clampi((p->solo ? 2 : p->mute ? 1 : 0) + step, 0, 2);
        p->mute = v == 1;
        p->solo = v == 2;
        break;
    case A_SONG:
        v = clampi((int)fm1_verbalizer_song() + step, 0, FM1_SONG_ARRANGEMENT + FM1_VERBALIZER_SONGS - 1);
        (void)fm1_verbalizer_set_song((unsigned)v);
        return;
    case A_CHAIN:
        chain_shown = (uint8_t)clampi(chain_shown + step, 0, clampi(a->chain_length, 0, ARR_CHAIN - 1));
        return;
    case A_PHRASE:
        /* 1, 2, 3, 4, END, LOOP: END and LOOP make the chain stop or loop
         * here; a phrase past the end lengthens it by this one */
        v = (int)chain_value(a, chain_shown);
        if (v == CH_PAST || (chain_shown == 0 && v + step >= CH_END))
            return;
        v = clampi(v + step, 0, CH_LOOP);
        if (v < CH_END) {
            a->chain[chain_shown] = (uint8_t)v;
            if (chain_shown >= a->chain_length) {
                a->chain_length = (uint8_t)(chain_shown + 1);
                a->loop_end = ARR_NO_LOOP;
            }
        } else {
            a->chain_length = chain_shown;
            a->loop_start = 0;
            a->loop_end = v == CH_LOOP ? (uint8_t)(chain_shown - 1) : ARR_NO_LOOP;
        }
        break;
    case A_HOLD:      a->fermata_hold = (uint8_t)clampi(a->fermata_hold + step, 1, ARR_HOLD_MAX); break;
    case A_REST:      a->fermata_rest = (uint8_t)clampi(a->fermata_rest + step, 0, ARR_REST_MAX); break;
    case A_STAGGER:   /* OFF, ORIG, CANON 1..8 */
        v = a->stagger == ARR_STAGGER_CANON ? 1 + a->canon_beats : a->stagger == ARR_STAGGER_ORIGINAL;
        v = clampi(v + step, 0, 9);
        a->stagger = v == 0 ? ARR_STAGGER_OFF : v == 1 ? ARR_STAGGER_ORIGINAL : ARR_STAGGER_CANON;
        if (v >= 2)
            a->canon_beats = (uint8_t)(v - 1);
        break;
    default:
        return;
    }
    (void)fm1_verbalizer_commit();
}

UI_CODE const char *fm1_vb_label(unsigned page, unsigned slot)
{
    if (page >= FM1_VB_PAGES || slot >= FM1_VB_SLOTS || pages[page].slot[slot].knob == 255)
        return 0;
    return labels[pages[page].slot[slot].label];
}

UI_CODE void fm1_vb_value(unsigned page, unsigned slot, char out[FM1_VB_TEXT])
{
    char digits[FM1_VB_TEXT];
    unsigned kind, n = 0, magnitude;
    int value;

    out[0] = 0;
    if (!fm1_vb_label(page, slot))
        return;
    kind = pages[page].slot[slot].kind;
    if (kind == SWITCH) {
        copy(out, setting(pages[page].slot[slot].knob) ? "ON" : "OFF", 3);
        return;
    }
    if (kind == SYNC) {
        copy(out, sync_names[fm1_verbalizer_sync() % 3U], 4);
        return;
    }
    if (kind == ARRANGER) {
        arranger_value(pages[page].slot[slot].knob, out);
        return;
    }
    if (kind == CLOCK_IN && !fm1_verbalizer_clock_bpm()) {
        copy(out, "NONE", 4);
        return;
    }
    if (kind == TEMPO || kind == CLOCK_IN)
        value = (int)(kind == TEMPO ? fm1_verbalizer_tempo() : fm1_verbalizer_clock_bpm());
    else
        value = (int)fm1_verbalizer_knob(pages[page].slot[slot].knob);
    if (kind == ECHO)
        value = vb_echo_preset((unsigned)value);
    else if (kind < TEMPO)
        value = (int)((unsigned)value * kinds[kind].mul / kinds[kind].div) + kinds[kind].offset;
    if (kind == PHONEME) {
        if (value < FIRST_NAMED)
            copy(out, "OFF", 3);
        else {
#ifdef VB_NO_EXTRAS
            if (value > NOISE)
                value = value == WORD || value == LAST_PHONEME ? value - WORD + NOISE + 1 : NOISE;
#endif
            copy(out, phonemes + (value - FIRST_NAMED) * 5, 5);
        }
        return;
    }
#ifndef VB_NO_EXTRAS
    if (kind == WORD_NAME) {
        copy(out, words[value < VB_WORDS ? value : VB_WORDS - 1], 7);
        return;
    }
#endif
    if (value < 0) {
        *out++ = '-';
        value = -value;
    } else if (kind == PITCH && value) {
        *out++ = '+';
    }
    magnitude = (unsigned)value;
    do
        digits[n++] = (char)('0' + magnitude % 10U);
    while (magnitude /= 10U);
    while (n)
        *out++ = digits[--n];
    *out = 0;
}

UI_CODE void fm1_vb_turn(unsigned page, unsigned slot, int detents)
{
    unsigned kind, knob;
    int step, value, most;

    if (!detents || !fm1_vb_label(page, slot))
        return;
    kind = pages[page].slot[slot].kind;
    knob = pages[page].slot[slot].knob;
    if (kind == CLOCK_IN)
        return;
    if (kind == ARRANGER) {
        arranger_turn(knob, detents);
        return;
    }
    if (kind == TEMPO) {
        /* a BPM a detent; a faster turn five */
        value = (int)fm1_verbalizer_tempo() + (detents == 1 || detents == -1 ? detents : detents * 5);
        if (value < ARR_TEMPO_MIN)
            value = ARR_TEMPO_MIN;
        if (value > ARR_TEMPO_MAX)
            value = ARR_TEMPO_MAX;
        (void)fm1_verbalizer_set_tempo((unsigned)value);
        return;
    }
    if (kind == SYNC) {
        value = (int)fm1_verbalizer_sync() + (detents > 0 ? 1 : -1);
        if (value >= 0 && value <= ARR_SYNC_EXT)
            (void)fm1_verbalizer_set_sync((unsigned)value);
        return;
    }
    if (kind == SWITCH) {
        /* clockwise is on, anticlockwise off */
        unsigned on = detents > 0;
        if (knob == SET_STEREO)
            (void)fm1_verbalizer_set_stereo(on);
        else
            (void)fm1_verbalizer_set_crackle(on);
        return;
    }
    step = kinds[kind].step;
    value = (int)fm1_verbalizer_knob(knob);
    if (kind == ECHO) {
        /* one detent is one of the original's settings */
        value = vb_echo_preset((unsigned)value) + (detents > 0 ? 1 : -1);
        if (value < 0 || value >= VB_ECHO_PRESETS)
            return;
        value = vb_echo_pot(value);
        most = 255;
    } else if (step == 1) {
        /* one detent is one unit; a faster turn covers the range sooner */
        value += detents == 1 || detents == -1 ? detents : detents * 2;
        most = 255;
    } else {
        /* stepped controls move one step at a time, and sit mid-step so
         * that the engine's division lands on the step meant */
        value = value / step + (detents > 0 ? 1 : -1);
        most = 255 / step;
        if (kind == PHONEME) {
#ifdef VB_NO_EXTRAS
            /* skip the run of identical noise phonemes */
            if (value > NOISE && value < WORD)
                value = detents > 0 ? WORD : NOISE;
#endif
            if (value < OFF)
                value = OFF;
            most = LAST_PHONEME;
        }
#ifndef VB_NO_EXTRAS
        if (kind == WORD_NAME)
            most = VB_WORDS - 1;
#endif
        if (value > most)
            value = most;
        value = value < 0 ? 0 : value * step + step / 2;
        most = 255;
    }
    if (value < 0)
        value = 0;
    if (value > most)
        value = most;
    (void)fm1_verbalizer_set_knob(knob, (unsigned)value);
}
