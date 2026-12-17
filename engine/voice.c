/*
 * One Verbalizer voice. A port of Voice.spin by Dan Ray.
 *
 * This follows the Spin source closely. Function names keep the original's
 * where there is one. These things differ:
 *
 *  - The original's v.go() blocked while the tract's eight frame buffers were
 *    full. Here the tract has a longer queue and go() never waits.
 *  - Keys outside the original keyboard's 1..37 are tolerated: the pitch is
 *    clamped to what gp can hold, and ga_wrapper() clamps its pitch term at
 *    zero so low keys can still be silenced. Keys 1..37 are unchanged.
 *  - Three bugs are corrected. The table vowels (ee .. uh) are converted to
 *    the tract's 19.53 Hz units like every other phoneme; the original divided
 *    by 12 and let the result wrap in a byte. The closing fade no longer looks
 *    up a phoneme with the release time knob. And the volume back-off for
 *    higher keys applies to every volume; the original skipped it for volumes
 *    at or below the back-off, so turning a volume down could make it louder.
 *  - Every phoneme starts from frication and nasal off, and silence turns
 *    frication off. In the original a voice that had played the noise
 *    phoneme hissed until the mode changed, and the "ah" and "blah" phonemes
 *    left the nasal branch on for whatever came next.
 *  - A voice starts with its formants on a neutral vowel instead of 0 Hz, so
 *    its first note does not sweep up through an overload.
 *  - Velocity, pitch bend and the mod wheel, which the original had no notion of.
 *  - Fourteen consonants take the places of repeats of the noise phoneme,
 *    and Words mode has twenty-three more words. See "sounds added" below.
 *  - Phoneme 1, a second silence in the original, is FORMANT: the tract as
 *    the Formants mode's knobs set it, so a keystroke can glide to a sound
 *    made by hand.
 */
#include "voice.h"

/* Spin assigns to byte variables by truncation; keep that explicit. */
#define BYTE(v) ((uint8_t)(v))

VB_COLD_CODE static bool same(const vt_params *a, const vt_params *b)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    unsigned i;

    for (i = 0; i < sizeof *a; i++) {
        if (x[i] != y[i])
            return false;
    }
    return true;
}

VB_COLD_CODE static void go(vb_voice *v, uint32_t time)
{
    vt_params p = v->p;

    if (v->capture) {
        vb_capture *c = v->capture;
        unsigned n = c->count;

        if (n && !v->stretch && !c->stretch[n - 1] &&
            same(&c->p[n - 1], &p) && c->time[n - 1] + time <= 0xFFFFu) {
            c->time[n - 1] = (uint16_t)(c->time[n - 1] + time);
            return;
        }
        if (n >= VB_CAPTURE_FRAMES) {
            c->lost++;
            return;
        }
        c->p[n] = p;
        c->time[n] = (uint16_t)(time > 0xFFFFu ? 0xFFFFu : time);
        c->stretch[n] = v->stretch;
        c->count = (uint8_t)(n + 1);
        return;
    }
    if (v->velocity < 127) {
        p.ga = BYTE(p.ga * v->velocity / 127);
        p.aa = BYTE(p.aa * v->velocity / 127);
        p.fa = BYTE(p.fa * v->velocity / 127);
    }
    /* The mod wheel (new): at least this much vibrato, at a usual rate if
     * the frame has none. At 0 the frame is exactly what the knobs set. */
    if (v->mod > p.vp) {
        p.vp = v->mod;
        if (!p.vr)
            p.vr = VB_MOD_VIBRATO_RATE;
    }
    if (!vt_go(&v->vt, &p, time))
        v->dropped++;
}

VB_COLD_CODE static void setformants(vb_voice *v, int s1, int s2, int s3, int s4)
{
    v->p.f1 = BYTE(s1 * 100 / 1953);
    v->p.f2 = BYTE(s2 * 100 / 1953);
    v->p.f3 = BYTE(s3 * 100 / 1953);
    v->p.f4 = BYTE(s4 * 100 / 1953);
}

VB_COLD_CODE static void set_gp_to_pitch(vb_voice *v, int key)
{
    int gp = (key + 12) * 4 + v->bend;

    /* cannot happen on the original's keys 1..37 without pitch bend */
    if (gp < 0)
        gp = 0;
    if (gp > 255)
        gp = 255;
    v->p.gp = BYTE(gp);
}

/* Set the glottal amplitude, backing it off by key / 2 for higher keys.
 * Always set gp before calling this. */
VB_COLD_CODE static void ga_wrapper(vb_voice *v, int value)
{
    int pitch = ((v->p.gp - v->bend) / 4 - 12) / 2;

    if (pitch < 0)
        pitch = 0;
    v->p.ga = BYTE(value > pitch ? value - pitch : 0);
}

/* ---- phonemes ---------------------------------------------------------- */

VB_COLD_CODE static void bEEt_to_silence(vb_voice *v)
{
    ga_wrapper(v, 0);
    v->p.aa = 0;
    v->p.fa = 0;
}

VB_COLD_CODE static void vowel(vb_voice *v, int s1, int s2, int s3, int s4, uint8_t aa)
{
    setformants(v, s1, s2, s3, s4);
    ga_wrapper(v, 30);
    v->p.aa = aa;
}

/* The values of the phonemes and words: the vowel table f1s-f4s, the other
 * vowels (VB_VOWEL_*), and with the extras the sounds[] and words[] tables.
 * Generated from engine/phonemes.ttdb.md by tools/phonemes.py: change the
 * TTDB, not the header. */
#include "voice_tables.h"

VB_COLD_CODE static void table_vowel(vb_voice *v, int i)
{
    setformants(v, f1s[i], f2s[i], f3s[i], f4s[i]);
    ga_wrapper(v, 30);
    v->p.aa = 0;
    v->p.fa = 0;
}

VB_COLD_CODE static void play_the_key(vb_voice *v)
{
    setformants(v, 400, 850, 2800, 3750);
    v->p.ff = 200;
    v->p.fa = 40;
}

VB_COLD_CODE static void go_blah(vb_voice *v, int key)
{
    unsigned t = v->pot[VB_POT_WORD_TIME];

    setformants(v, 400, 850, 2800, 3750);
    go(v, 1);
    set_gp_to_pitch(v, key);
    setformants(v, 100, 200, 2800, 3750);
    go(v, 50);

    setformants(v, 400, 850, 2800, 3750);
    v->p.aa = 10;
    ga_wrapper(v, 20);
    go(v, 40);

    go(v, t);

    setformants(v, 730, 1050, 2500, 3480);
    v->p.aa = 20;
    ga_wrapper(v, (int)(t / 3));
    v->p.na = 100;
    v->p.nf = 200;
    go(v, 4 * t);
}

VB_COLD_CODE static void go_sustain_ah(vb_voice *v, int key)
{
    set_gp_to_pitch(v, key);
    setformants(v, 730, 1050, 2500, 3480);
    v->p.aa = 2;
    ga_wrapper(v, 30);
    v->p.na = 20;
    v->p.nf = 60;
}

/* The tract shaped as the Formants mode's knobs have it (vb_voice_formants
 * and the FORMANT phoneme): formants, breath, nose and hiss. */
VB_COLD_CODE static void formant_shape(vb_voice *v, const uint8_t *pot)
{
    v->p.f1 = pot[VB_POT_FM_F1];
    v->p.f2 = pot[VB_POT_FM_F2];
    v->p.f3 = pot[VB_POT_FM_F3];
    v->p.f4 = pot[VB_POT_FM_F4];
    v->p.aa = pot[VB_POT_FM_AA];
    v->p.na = pot[VB_POT_FM_NA];
    v->p.nf = pot[VB_POT_FM_NF];
    v->p.fa = pot[VB_POT_FM_FA];
    v->p.ff = pot[VB_POT_FM_FF];
}

VB_COLD_CODE static void Select_Allophone(vb_voice *v, uint8_t pot_value, int key)
{
    set_gp_to_pitch(v, key);

    /* each phoneme says what it needs; nothing carries over from the last */
    v->p.fa = 0;
    v->p.na = 0;

    switch (pot_value / 7) {
    case VB_PH_FORMANT:
        /* the Formants pages' tract at this phase's pitch, vibrato and
         * volume; with no Formants knobs, the neutral vowel */
        if (v->fm_pot)
            formant_shape(v, v->fm_pot);
        else
            play_the_key(v);
        break;
    case 0:
    case 2:  bEEt_to_silence(v); break;
    case VB_PH_SOAP:   vowel(v, VB_VOWEL_SOAP); break;
    case VB_PH_BEET:   vowel(v, VB_VOWEL_BEET); break; /* breathy */
    case VB_PH_HAT:    vowel(v, VB_VOWEL_HAT); break;
    case VB_PH_HOT:    vowel(v, VB_VOWEL_HOT); break;
    case VB_PH_BORROW: vowel(v, VB_VOWEL_BORROW); break;
    case VB_PH_BALL:   vowel(v, VB_VOWEL_BALL); break;
    case VB_PH_EE:
    case VB_PH_I:
    case VB_PH_E:
    case VB_PH_A:
    case VB_PH_O:
    case VB_PH_OH:
    case VB_PH_FOOT:
    case VB_PH_BOOT:
    case VB_PH_R:
    case VB_PH_L:
    case VB_PH_UH:     table_vowel(v, pot_value / 7 - VB_PH_EE); break;
    case VB_PH_BLAH:       go_blah(v, key); break;
    case VB_PH_SUSTAIN_AH: go_sustain_ah(v, key); break;
    default:           play_the_key(v); break;
    }
}

/* ---- sounds added to the original's -------------------------------------
 *
 * The original has vowels, R, L and noise. These add the consonants the
 * tract can make with its nasal branch, frication and aspiration, and the
 * words built from them. Left out with VB_NO_EXTRAS. Their values, the
 * sounds[] and words[] tables, are in voice_tables.h.
 */
#ifndef VB_NO_EXTRAS

VB_COLD_CODE static uint8_t scaled(unsigned amount, int level)
{
    amount = amount * (unsigned)level / 30u;
    return BYTE(amount > 255u ? 255u : amount);
}

/* Stage a sound at `level` (30 is the sound as written). Always set gp
 * before calling this. */
VB_COLD_CODE static void set_sound(vb_voice *v, unsigned id, int level)
{
    const vb_sound *s = &sounds[id];

    /* The hiss and the nasal notch start at their own frequency instead of
     * sweeping to it: move the frequency first, while they are still off. */
    if ((s->fa && !v->p.fa) || (s->na && !v->p.na)) {
        if (s->fa)
            v->p.ff = s->ff;
        if (s->na)
            v->p.nf = s->nf;
        go(v, 1);
    }
    if (s->f1) {
        v->p.f1 = s->f1;
        v->p.f2 = s->f2;
        v->p.f3 = s->f3;
        v->p.f4 = s->f4;
    }
    ga_wrapper(v, s->voice * level / 30);
    v->p.aa = scaled(s->aa, level);
    v->p.fa = scaled(s->fa, level);
    v->p.na = s->na;
}

/*
 * Play word `word`, 1..VB_WORDS - 1, from words[]. Each step is a sound, a
 * time and a pitch: the tract glides to the sound over the time, at the key's
 * pitch plus so many semitones. A time with LEN is in units that the LENGTH
 * knob stretches (3.4 ms each at the knob's usual 40, never less than 0.6 ms,
 * so a glide is never a jump); a plain time is in the tract's 700 us steps
 * and stays as it is, which keeps consonants crisp however long the word is
 * drawn out.
 */
VB_COLD_CODE static void go_word(vb_voice *v, unsigned word, int key)
{
    const uint8_t *step = words;
    unsigned t = v->pot[VB_POT_WORD_TIME];

    /* a pitch byte can equal END, so walk whole steps */
    while (--word) {
        while (step[0] != END)
            step += 3;
        step++;
    }
    for (; step[0] != END; step += 3) {
        unsigned time = step[1] & LEN ? (step[1] & 0x7fu) * (t + 8u) / 10u : step[1];

        set_gp_to_pitch(v, key + (int8_t)step[2]);
        set_sound(v, step[0], 30);
        v->stretch = (step[1] & LEN) != 0;
        go(v, time);
        v->stretch = 0;
    }
}

#endif /* VB_NO_EXTRAS */

/* A phase of a keystroke: the phoneme on its knob at the volume on its knob. */
VB_COLD_CODE static void phoneme(vb_voice *v, uint8_t pot_value, uint8_t volume, int key)
{
#ifndef VB_NO_EXTRAS
    unsigned number = pot_value / 7u;

    if ((number >= VB_PH_M && number <= VB_PH_D) || number == VB_PH_G) {
        set_gp_to_pitch(v, key);
        set_sound(v, number == VB_PH_G ? S_G : number - VB_PH_M, volume / 3);
        return;
    }
#endif
    Select_Allophone(v, pot_value, key);
    ga_wrapper(v, volume / 3);
}

/* ---- public ------------------------------------------------------------ */

VB_COLD_CODE void vb_voice_start(vb_voice *v, const uint8_t *pot)
{
    vt_init(&v->vt);
    vb_fill(&v->p, 0, sizeof v->p);
    v->pot = pot;
    v->fm_pot = 0;
    v->velocity = 127;
    v->bend = 0;
    v->mod = 0;
    v->dropped = 0;
    v->capture = 0;
    v->stretch = 0;
    set_gp_to_pitch(v, 1);
    setformants(v, 500, 1500, 2500, 3500);
    bEEt_to_silence(v);
    go(v, 1);
}

VB_CODE bool vb_voice_done(const vb_voice *v)
{
    return vt_empty(&v->vt);
}

VB_COLD_CODE void vb_voice_trigger(vb_voice *v, int key)
{
    const uint8_t *pot = v->pot;
    int i;

    set_gp_to_pitch(v, key);
    v->p.vp = pot[VB_POT_TRIG_VIB_DEPTH] / 3;
    v->p.vr = pot[VB_POT_TRIG_VIB_RATE] / 3;
    phoneme(v, pot[VB_POT_TRIG_PHONEME], pot[VB_POT_TRIG_VOLUME], key);
    go(v, pot[VB_POT_TRIG_TIME] * 2u);
    for (i = 0; i < 6; i++)
        go(v, 1);
}

VB_COLD_CODE void vb_voice_sustain(vb_voice *v, int key)
{
    const uint8_t *pot = v->pot;
    int i;

    v->p.vp = pot[VB_POT_SUS_VIB_DEPTH] / 3;
    v->p.vr = pot[VB_POT_SUS_VIB_RATE] / 3;
    phoneme(v, pot[VB_POT_SUS_PHONEME], pot[VB_POT_SUS_VOLUME], key);
    go(v, pot[VB_POT_SUS_TIME] * 2u);
    for (i = 0; i < 6; i++)
        go(v, 1);
}

VB_COLD_CODE void vb_voice_release(vb_voice *v, int key)
{
    const uint8_t *pot = v->pot;
    int i;

    v->p.vp = pot[VB_POT_REL_VIB_DEPTH] / 3;
    v->p.vr = pot[VB_POT_REL_VIB_RATE] / 3;
    phoneme(v, pot[VB_POT_REL_PHONEME], pot[VB_POT_REL_VOLUME], key);
    go(v, pot[VB_POT_REL_TIME] * 2u);

    /* now quickly go to silence */
    bEEt_to_silence(v);
    go(v, 10);
    setformants(v, 310, 2000, 3100, 3700);
    for (i = 0; i < 6; i++)
        go(v, 1);
}

VB_COLD_CODE void vb_voice_word(vb_voice *v, int key)
{
#ifndef VB_NO_EXTRAS
    unsigned word = v->pot[VB_POT_WORD] / VB_WORD_STEP;

    if (word) {
        go_word(v, word < VB_WORDS ? word : VB_WORDS - 1u, key);
        vb_voice_null(v);
        return;
    }
#endif
    go_blah(v, key);
    vb_voice_null(v);
}

VB_COLD_CODE void vb_voice_formants(vb_voice *v, int key)
{
    const uint8_t *pot = v->pot;
    int i;

    formant_shape(v, pot);
    set_gp_to_pitch(v, key + pot[VB_POT_FM_PITCH] / 21 - 6);
    ga_wrapper(v, pot[VB_POT_FM_GA] / 3);
    v->p.vp = pot[VB_POT_FM_VP] / 3;
    v->p.vr = pot[VB_POT_FM_VR] / 3;

    go(v, pot[VB_POT_FM_TIME] * 2u);
    for (i = 0; i < 7; i++)
        go(v, 1);
}

VB_COLD_CODE void vb_voice_null(vb_voice *v)
{
    /* fade while falling to key 1's pitch, which gives a word its tail */
    set_gp_to_pitch(v, 1);
    ga_wrapper(v, 0);
    v->p.aa = 0;
    v->p.fa = 0;
    v->p.na = 0;
    go(v, 30);
}

/* ---- capture: notes for the arranger ------------------------------------ */

typedef struct {
    vt_params      p;
    const uint8_t *pot;
    int8_t         bend;
    uint8_t        velocity, mod;
} voice_state;

VB_COLD_CODE static void capture_begin(vb_voice *v, voice_state *keep, vb_capture *c,
                                       const vt_params *p, const uint8_t *pot)
{
    keep->p = v->p;
    keep->pot = v->pot;
    keep->bend = v->bend;
    keep->velocity = v->velocity;
    keep->mod = v->mod;
    v->p = *p;
    v->pot = pot;
    v->bend = 0;
    v->velocity = 127;
    v->mod = 0;
    v->stretch = 0;
    c->count = 0;
    c->lost = 0;
    v->capture = c;
}

VB_COLD_CODE static void capture_end(vb_voice *v, const voice_state *keep, vt_params *p)
{
    *p = v->p;
    v->capture = 0;
    v->stretch = 0;
    v->p = keep->p;
    v->pot = keep->pot;
    v->bend = keep->bend;
    v->velocity = keep->velocity;
    v->mod = keep->mod;
}

VB_COLD_CODE void vb_voice_capture_word(vb_voice *v, vb_capture *c, vt_params *p, unsigned word, int key)
{
    uint8_t pot[VB_NUM_POTS];
    voice_state keep;

    vb_fill(pot, 0, sizeof pot);
    pot[VB_POT_WORD] = VB_WORD_POT(word < VB_WORDS ? word : VB_WORDS - 1u);
    pot[VB_POT_WORD_TIME] = 40;     /* the knob's usual place */
    capture_begin(v, &keep, c, p, pot);
#ifndef VB_NO_EXTRAS
    if (word) {
        go_word(v, word < VB_WORDS ? word : VB_WORDS - 1u, key);
        vb_voice_null(v);
        capture_end(v, &keep, p);
        return;
    }
#endif
    /* "blah": its long last frame is the vowel */
    go_blah(v, key);
    if (c->count)
        c->stretch[c->count - 1] = 1;
    vb_voice_null(v);
    capture_end(v, &keep, p);
}

VB_COLD_CODE void vb_voice_capture_tsr(vb_voice *v, vb_capture *c, vt_params *p, const uint8_t *pot, int key)
{
    voice_state keep;

    capture_begin(v, &keep, c, p, pot);
    vb_voice_trigger(v, key);
    vb_voice_sustain(v, key);
    /* held: the sustain stays where it is until the note's end */
    v->stretch = 1;
    go(v, 1);
    v->stretch = 0;
    vb_voice_release(v, key);
    capture_end(v, &keep, p);
}
