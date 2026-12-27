/*
 * The Verbalizer instrument: four voices, the three play modes and the key
 * handling. A port of VerbalizeIt.spin and the main loop of Verbalizer.spin
 * by Dan Ray.
 *
 * Feed it key or MIDI events and knob values, and pull stereo audio at
 * 20 kHz. Nothing here touches hardware.
 */
#ifndef VERBALIZER_H
#define VERBALIZER_H

#include "demo_monks.h"
#include "arrange.h"
#include "spatializer.h"
#include "voice.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VB_VOICES       4
#define VB_SAMPLE_RATE  VT_SAMPLE_RATE

/* Keys are the original's key numbers: key 1 = A1, key = MIDI note - 32. */
#define VB_KEY_MIN      (-12)   /* MIDI 20 */
#define VB_KEY_MAX      51      /* MIDI 83 */
#define VB_NUM_KEYS     (VB_KEY_MAX - VB_KEY_MIN + 1)
#define VB_MIDI_OFFSET  32

/* The original scanned its keyboard about every 2 ms; so does this. */
#define VB_SCAN_SAMPLES 40

/* A key released before it got a voice still plays if a voice comes free
 * within this many scans (100 ms); after that it is forgotten. */
#define VB_TAP_WAIT_SCANS 50

/* MIDI controllers understood by vb_midi(). See docs/midi.md. */
#define VB_CC_MOD           1    /* mod wheel: vibrato */
#define VB_CC_PEDAL         64
#define VB_CC_KNOB_FIRST    102  /* 102..117 set knobs 0..15 */
#define VB_CC_MODE          118  /* 0..42 words, 43..85 trigger/sustain/release, 86..127 formants */
#define VB_CC_CRACKLE       119  /* 64 and up turns the crackle on */
#define VB_CC_ALL_SOUND_OFF 120
#define VB_CC_ALL_NOTES_OFF 123

/*
 * Stereo. As on the original, the voices go through the stereo spatializer:
 * each voice is placed by the key it plays, low keys to the left, and knob
 * VB_POT_SPACE picks one of the original's eight echo settings.
 */
#define VB_SPACE_SIZE       4096  /* the original's buffer: 204 ms of echo */
#define VB_SPACE_KEY_STEP   1771  /* the original's angle per key */
#define VB_SPACE_CENTRE_KEY 34    /* F#4, the middle of the FM-1's keyboard */
#define VB_SPACE_DEPTH      1     /* the original's depth for every voice */
#define VB_ECHO_PRESETS     8

/* Pitch bend range, in semitones each way. */
#define VB_BEND_SEMITONES   2

/* The mod wheel's vibrato depth at full, in the tract's vp units (48 is
 * +-1/2 octave): 8 is +-1 semitone. */
#define VB_MOD_DEPTH        8

typedef enum {
    VB_MODE_WORDS,    /* each key says a word */
    VB_MODE_TSR,      /* trigger / sustain / release: the main mode */
    VB_MODE_FORMANTS  /* knobs drive the tract directly; one voice */
} vb_mode;

/* The voices point at `pot`, so do not copy or move an initialised verbalizer. */
typedef struct {
    uint8_t  pot[VB_NUM_POTS];   /* knobs, 0..255; write these directly */
    vb_mode  mode;

    vb_voice voice[VB_VOICES];
    int      voice_key[VB_VOICES];        /* last key each voice played */
    bool     voice_quiet[VB_VOICES];      /* settled at the last scan: not rendered */
    bool     stereo;                      /* through the spatializer (default) */
    bool     crackle;

    uint8_t  key_state[VB_NUM_KEYS];
    uint8_t  key_velocity[VB_NUM_KEYS];
    uint8_t  key_pedalled[VB_NUM_KEYS];   /* released while the pedal was down */
    uint8_t  key_tap_wait[VB_NUM_KEYS];   /* scans a tapped key will still wait */
    bool     pedal;
    int      formants_cursor;             /* round-robin over held keys */
    unsigned formants_fade_pending;       /* releases still owed a fade */
    unsigned scan_countdown;

    spatializer space;
    uint16_t space_buffer[2 * VB_SPACE_SIZE];

    uint8_t  demo_state;                  /* VB_DEMO_*: a demo or an arrangement */
    uint8_t  show;                        /* VB_SHOW_*: which of the two */
    monks    demo;
    arr_player arr;
    uint8_t  lent;                        /* voices an arrangement has lent to keys, a bit each */
    int8_t   key_part;                    /* vb_set_key_part: -1 the mode */
    int8_t   keys_sung;                   /* vb_keys_part() at the last scan */
    uint8_t  word_pot[VB_NUM_POTS];       /* the knobs a key singing a word part reads */
    uint32_t rendered;                    /* samples rendered: the MIDI clock's timer */
    const uint8_t *say;                   /* vb_say: the steps still to come */
    uint16_t say_left;                    /* how many */
    int8_t   say_key, say_voice;          /* -1: no voice, or not yet */
    uint8_t  switch_to;                   /* vb_switch: VB_PLAY_* waiting, or 0 */
    uint16_t switch_wait;                 /* scans left before it, over a demo */
    uint32_t switch_bar;                  /* the arranger tick it waits for */
} verbalizer;

enum { VB_DEMO_OFF, VB_DEMO_PLAYING, VB_DEMO_FADING };
enum { VB_SHOW_DEMO, VB_SHOW_ARRANGE };

/* Reset everything: knobs at 0, Trigger/Sustain/Release mode, all silent,
 * crackle off, stereo on. */
void vb_init(verbalizer *vb);

/*
 * What the keys sing. By default the mode's sound; vb_set_key_part(vb, n)
 * makes them sing arrangement part n's voice instead (its SINGS: the hymn's
 * vowel, Seven's "seven", its word or the Trigger / Sustain / Release
 * knobs), at the key's pitch and the part's level; -1 goes back to the
 * mode. While REC is armed or recording, the keys sing the part recorded,
 * whatever this says. vb_keys_part() is the part the keys sing, or -1.
 * A change silences the keys held, as a mode change does.
 */
void vb_set_key_part(verbalizer *vb, int part);
int vb_keys_part(const verbalizer *vb);

#ifndef VB_NO_EXTRAS
/*
 * Speech: say `count` steps at `key`'s pitch on one voice, in any mode, while
 * the keys play the others. A step is three bytes: a sound's number (its slot
 * in engine/phonemes.ttdb.md) plus VB_SAY_SOFT for an unstressed one, the
 * time to glide there in VB_SAY_UNIT tract steps (1.4 ms), and the pitch in
 * quarter-semitones from the key, plus VB_SAY_LEVEL. The caller keeps the
 * steps until they are said (vb_saying). New speech takes the place of old,
 * and no steps just stop it, as a mode change, all sound off and a song
 * starting do. If every voice is busy it waits for one; a demo stops for it,
 * and an arrangement lends it a part's voice.
 */
#define VB_SAY_STEP  3
#define VB_SAY_SOFT  0x40
#define VB_SAY_UNIT  2
#define VB_SAY_LEVEL 64
void vb_say(verbalizer *vb, const uint8_t *steps, unsigned count, int key);
bool vb_saying(const verbalizer *vb);
#endif

/*
 * The FORMANT phoneme (VB_PH_FORMANT) shapes the tract as these knobs do in
 * Formants mode: a set of VB_NUM_POTS laid out as VB_POT_FM_*, kept by the
 * caller. Until one is given (or with 0) it is a neutral vowel.
 */
void vb_set_formant_pot(verbalizer *vb, const uint8_t *pot);

/*
 * Change what plays without stopping: VB_PLAY_HYMN or _SEVEN (the demos) or
 * _ARRANGEMENT (vb->arr.a). Over an arrangement the new song starts on its
 * next bar (ARR_BAR_TICKS); over a demo, VB_SWITCH_SCANS scans later, so
 * that a knob turned through several songs lands on the last. Then what
 * plays fades out (about 21 ms) and the new song starts from silence. A later switch before then changes the
 * song waited for; stopping calls it off. Does nothing if nothing plays.
 */
enum { VB_PLAY_HYMN = 1, VB_PLAY_SEVEN = 2, VB_PLAY_ARRANGEMENT = 3 };
#define VB_SWITCH_SCANS 200   /* 0.4 s */
void vb_switch(verbalizer *vb, unsigned what);

/*
 * The original's arithmetic wraps when a voice is driven too hard, which is
 * heard as bursts of loud noise. By default the voices clip instead. Pass
 * true to get the original's crackle back. That also gives the original's
 * spatializer, whose sums wrap as well.
 */
void vb_set_crackle(verbalizer *vb, bool on);

/*
 * true (the default) sends the voices through the stereo spatializer, as the
 * original did. false mixes them to mono with a soft limit, as this port did
 * before the spatializer, and costs less processor time. Switching clears the
 * echo.
 */
void vb_set_stereo(verbalizer *vb, bool on);

/* Which of the original's eight echo settings (0..7) a VB_POT_SPACE value
 * picks, and a knob value in the middle of a setting's range. */
int vb_echo_preset(unsigned pot);
uint8_t vb_echo_pot(int preset);

/* The spatializer's knobs word for an echo setting, for an arrangement's. */
uint16_t vb_echo_knobs(unsigned preset);

void vb_set_mode(verbalizer *vb, vb_mode mode);

/*
 * Key events. Out-of-range keys are ignored and return false. `velocity` is
 * 1..127 and scales the loudness of the note; 127 plays the knobs' volumes
 * as they are, which is what vb_key_down() does.
 *
 * A key released before the instrument has started it still plays, as a note
 * of the shortest possible length, provided a voice comes free within 100 ms.
 */
bool vb_key_down(verbalizer *vb, int key);
bool vb_key_down_velocity(verbalizer *vb, int key, int velocity);
bool vb_key_up(verbalizer *vb, int key);

/* The same, by MIDI note number (20..83). */
bool vb_note_on(verbalizer *vb, int note);
bool vb_note_on_velocity(verbalizer *vb, int note, int velocity);
bool vb_note_off(verbalizer *vb, int note);

/* Sustain pedal: while it is down, released keys keep sounding. */
void vb_set_pedal(verbalizer *vb, bool down);

/*
 * Pitch bend, -8192..8191 for -2..+2 semitones, in steps of a quarter
 * semitone. It applies to frames queued from now on, so a held note follows
 * it each time its sustain phase repeats.
 */
void vb_set_pitch_bend(verbalizer *vb, int bend);

/*
 * Mod wheel, 0..127: vibrato of at least 0..VB_MOD_DEPTH, at
 * VB_MOD_VIBRATO_RATE where the patch sets no rate. Like bend, it applies to
 * frames queued from now on. The demos do not follow it.
 */
void vb_set_mod_wheel(verbalizer *vb, int value);

/*
 * Feed one MIDI channel message (any channel). Handles note on/off with
 * velocity, pitch bend, the mod wheel, the sustain pedal, all-notes-off, and the VB_CC_*
 * controllers. Returns false for messages it does not use.
 */
bool vb_midi(verbalizer *vb, uint8_t status, uint8_t data1, uint8_t data2);

/* Release every key, pedal or not. */
void vb_all_keys_up(verbalizer *vb);

/*
 * The singing monks (demo_monks.h): Chip Gracey's 2006 demos, a 16th-century
 * hymn in four parts on the four voices, on vowels (MONKS_HYMN) or on the
 * word "seven" (MONKS_SEVEN), placed left to right from bass to soprano with
 * the demo's own echo. Starting one fades out whatever is playing. A key, a
 * mode change or vb_demo_stop() ends it with a short fade, and it ends by
 * itself at the end of the piece. It never changes the knobs.
 */
void vb_demo_start(verbalizer *vb, monks_piece piece);
void vb_demo_stop(verbalizer *vb);   /* stops an arrangement too */
bool vb_demo_playing(const verbalizer *vb);

/*
 * Play an arrangement of the demos' score (arrange.h) on the four voices, on
 * the arranger's own clock, the parts placed and echoed as `a` says.
 * Starting one stops a demo, and the other way round. Edits to vb->arr.a
 * take effect as arr_scan() describes.
 *
 * Keys play over it: each key borrows a part's voice (arr_lend: a muted
 * part's first, else the part singing nearest its pitch), plays as usual in
 * the current mode, and gives it back once released and silent; the part
 * comes back in with its next note. Formants mode borrows the bass. A mode
 * change keeps the arrangement playing. vb_arrange_stop() fades the parts
 * and leaves the keys sounding.
 */
void vb_arrange_start(verbalizer *vb, const arrangement *a);
void vb_arrange_stop(verbalizer *vb);
bool vb_arrange_playing(const verbalizer *vb);

/*
 * MIDI clock and transport, through vb_midi(): F8 clock, FA start, FB
 * continue, FC stop and F2 song position play the arrangement in vb->arr.a
 * (the hymn as written until changed), as arrange.h describes. Start plays
 * it from the top; stop fades it out and keeps its place for continue; song
 * position moves it, starting it stopped if nothing is playing. With sync
 * ARR_SYNC_INT all five are ignored. The default is ARR_SYNC_AUTO.
 */
void vb_set_sync(verbalizer *vb, arr_sync sync);

/* True when no key is held, every voice has finished speaking and no demo
 * or arrangement is playing. */
bool vb_idle(const verbalizer *vb);

/*
 * Render `count` stereo samples at 20 kHz, full-scale signed 32-bit, into
 * `left` and `right`. Up to half of full scale the voices pass through
 * unchanged; above that they are squeezed smoothly so that they never clip
 * hard (unless the crackle is on). The result does not depend on how the
 * calls are split up.
 */
void vb_render_stereo(verbalizer *vb, int32_t *left, int32_t *right, size_t count);

/* The same mixed to mono: the average of left and right. */
void vb_render(verbalizer *vb, int32_t *out, size_t count);

#ifdef __cplusplus
}
#endif

#endif
