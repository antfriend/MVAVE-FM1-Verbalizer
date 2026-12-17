/*
 * One Verbalizer voice: a vocal tract plus the phoneme and key-phase logic
 * that drives it. A port of Voice.spin by Dan Ray.
 *
 * A voice reads its settings from the instrument's knob array (`pot`, values
 * 0..255). The same sixteen knobs mean different things in each mode, exactly
 * as on the hardware; the VB_POT_* names below say which is which.
 */
#ifndef VOICE_H
#define VOICE_H

#include "vocal_tract.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VB_NUM_POTS 16

/* The mod wheel's vibrato rate, for frames whose own rate is 0: 72 steps of
 * 0.0763 Hz, about 5.5 Hz. */
#define VB_MOD_VIBRATO_RATE 72

/* Trigger / Sustain / Release mode. Each key phase has its own five knobs. */
enum {
    VB_POT_TRIG_PHONEME   = 0,  /* /7 selects a phoneme, see docs/phonemes.md */
    VB_POT_TRIG_TIME      = 1,  /* x2 glide steps of 700 us */
    VB_POT_TRIG_VOLUME    = 2,  /* /3 glottal amplitude */
    VB_POT_TRIG_VIB_DEPTH = 3,  /* /3 vibrato pitch */
    VB_POT_TRIG_VIB_RATE  = 4,  /* /3 vibrato rate */
    VB_POT_SUS_PHONEME    = 5,
    VB_POT_SUS_TIME       = 6,
    VB_POT_SUS_VOLUME     = 7,
    VB_POT_SUS_VIB_DEPTH  = 8,
    VB_POT_SUS_VIB_RATE   = 9,
    VB_POT_REL_PHONEME    = 10,
    VB_POT_REL_TIME       = 11,
    VB_POT_SPACE          = 12, /* echo/reverb amount; unused until the spatializer is ported */
    VB_POT_REL_VOLUME     = 13,
    VB_POT_REL_VIB_DEPTH  = 14,
    VB_POT_REL_VIB_RATE   = 15
};

/* Formants mode. The knobs set tract parameters directly. */
enum {
    VB_POT_FM_AA    = 0,
    VB_POT_FM_F4    = 1,
    VB_POT_FM_F3    = 2,
    VB_POT_FM_F1    = 3,
    VB_POT_FM_F2    = 4,
    VB_POT_FM_PITCH = 5,  /* /21 - 6: transpose by -6..+6 keys */
    VB_POT_FM_TIME  = 6,  /* x2 glide steps */
    VB_POT_FM_GA    = 7,  /* /3 */
    VB_POT_FM_VP    = 8,  /* /3 */
    VB_POT_FM_VR    = 9,  /* /3 */
    VB_POT_FM_FA    = 10,
    VB_POT_FM_FF    = 13,
    VB_POT_FM_NA    = 14,
    VB_POT_FM_NF    = 15
};

/* Words mode. The word is knob value / VB_WORD_STEP; word 0 is the original's
 * "blah", which is the only word when the extras are left out (VB_NO_EXTRAS).
 * Values past the last word say the last word. The step was 15 up to 1.4,
 * which had room for eighteen words (0..17) and no more. */
enum {
    VB_POT_WORD      = 0,
    VB_POT_WORD_TIME = 1
};
#ifndef VB_NO_EXTRAS
#define VB_WORDS 24
#else
#define VB_WORDS 1
#endif
#define VB_WORD_STEP 10
#define VB_WORD_SEVEN 17
/* The knob in the middle of a word's step. */
#define VB_WORD_POT(word) ((uint8_t)((word) * VB_WORD_STEP + VB_WORD_STEP / 2))

/* Phoneme numbers (knob value / 7). In the original 20..33 and 36 were all
 * the noise phoneme; 21..33 and 36 are now consonants unless the extras are
 * left out. */
enum {
    VB_PH_SILENCE    = 0,  /* 0 and 2; 1 was silence too in the original */
    VB_PH_FORMANT    = 1,  /* the Formants mode's knobs (vb_voice.fm_pot), not the original's */
    VB_PH_SOAP       = 3,
    VB_PH_BEET       = 4,
    VB_PH_HAT        = 5,
    VB_PH_HOT        = 6,
    VB_PH_BORROW     = 7,
    VB_PH_BALL       = 8,
    VB_PH_EE         = 9,
    VB_PH_I          = 10,
    VB_PH_E          = 11,
    VB_PH_A          = 12,
    VB_PH_O          = 13,
    VB_PH_OH         = 14,
    VB_PH_FOOT       = 15,
    VB_PH_BOOT       = 16,
    VB_PH_R          = 17,
    VB_PH_L          = 18,
    VB_PH_UH         = 19,
    VB_PH_NOISE      = 20,
    VB_PH_M          = 21,
    VB_PH_N          = 22,
    VB_PH_NG         = 23,
    VB_PH_W          = 24,
    VB_PH_Y          = 25,
    VB_PH_H          = 26,
    VB_PH_F          = 27,
    VB_PH_S          = 28,
    VB_PH_SH         = 29,
    VB_PH_V          = 30,
    VB_PH_Z          = 31,
    VB_PH_B          = 32,
    VB_PH_D          = 33,
    VB_PH_BLAH       = 34, /* the word "blah", queued as several frames */
    VB_PH_SUSTAIN_AH = 35,
    VB_PH_G          = 36
};

typedef struct {
    vocal_tract    vt;
    vt_params      p;        /* staged parameters; go() queues a copy */
    const uint8_t *pot;      /* the instrument's VB_NUM_POTS knobs */
    const uint8_t *fm_pot;   /* the Formants mode's knobs, for VB_PH_FORMANT; 0: none */
    uint8_t        velocity; /* 1..127 scales ga, aa and fa; 127 = as set */
    int8_t         bend;     /* pitch offset in gp units (1/48 octave) */
    uint8_t        mod;      /* mod wheel: least vibrato depth (vp units); 0 = off */
    uint32_t       dropped;  /* frames lost to a full queue (should stay 0) */
    struct vb_capture *capture; /* while set, frames go here, not to the tract */
    uint8_t        stretch;  /* the next frame's time may stretch (see vb_capture) */
} vb_voice;

/*
 * A note's frames as a key would play them, written down instead of queued:
 * how the arranger (arrange.c) has its parts sing words and the Trigger /
 * Sustain / Release phonemes. A frame that repeats the one before only adds
 * its time to it. A frame marked `stretch` is a drawn-out sound (a word's
 * vowel, a held sustain) that may take up whatever time the note has over;
 * the others are consonants and glides that keep their times.
 */
#define VB_CAPTURE_FRAMES 24

typedef struct vb_capture {
    vt_params p[VB_CAPTURE_FRAMES];
    uint16_t  time[VB_CAPTURE_FRAMES];   /* 700 us steps */
    uint8_t   stretch[VB_CAPTURE_FRAMES];
    uint8_t   count;
    uint8_t   lost;                      /* frames past VB_CAPTURE_FRAMES */
} vb_capture;

/*
 * Keys are numbered as on the original's 37-key keyboard: key 1 is A1 (55 Hz)
 * and each key is a semitone, so key = MIDI note - 32. Usable range -12..51.
 */

/* Start the voice: resets the tract and queues a short silent frame that
 * parks the formants on a neutral vowel. */
void vb_voice_start(vb_voice *v, const uint8_t *pot);

/* True when every queued frame has been played. */
bool vb_voice_done(const vb_voice *v);

/* Trigger / Sustain / Release mode: the three phases of a keystroke. */
void vb_voice_trigger(vb_voice *v, int key);
void vb_voice_sustain(vb_voice *v, int key);
void vb_voice_release(vb_voice *v, int key);

/* Words mode: say the word. */
void vb_voice_word(vb_voice *v, int key);

/* Formants mode: queue the knobs' current tract settings at this key's pitch. */
void vb_voice_formants(vb_voice *v, int key);

/* Fade to silence. */
void vb_voice_null(vb_voice *v);

/*
 * Write down the frames of one sung note at `key` into `c`, starting from
 * the parameters `p` and leaving them where the note ends. The voice lends
 * only its code: its tract, its staged parameters, knobs, bend, velocity and
 * mod wheel are as they were afterwards, and none of them colours the note.
 *
 *   vb_voice_capture_word: Words mode's `word` (0 "blah", 1..VB_WORDS-1),
 *     then the fade a word ends with. Its vowels stretch.
 *   vb_voice_capture_tsr: a whole keystroke on the Trigger / Sustain /
 *     Release knobs `pot`: trigger, sustain, a hold that stretches, release.
 */
void vb_voice_capture_word(vb_voice *v, vb_capture *c, vt_params *p, unsigned word, int key);
void vb_voice_capture_tsr(vb_voice *v, vb_capture *c, vt_params *p, const uint8_t *pot, int key);

#ifdef __cplusplus
}
#endif

#endif
