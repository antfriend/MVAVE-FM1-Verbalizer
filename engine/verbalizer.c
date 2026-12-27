/*
 * The Verbalizer instrument. A port of VerbalizeIt.spin and the main loop of
 * Verbalizer.spin by Dan Ray.
 *
 * Differences from the original, all on purpose:
 *
 *  - Key states change on key events instead of on a matrix scan. The states
 *    and what each mode does with them every 2 ms are the same, except that
 *    a key released before it was noticed still plays.
 *  - Formants mode feeds voice 0 when its queue has run out, taking held keys
 *    in turn. The original re-queued every held key on every pass and relied
 *    on go() blocking to pace itself.
 *  - Changing mode releases all keys and fades the voices, so a held note
 *    cannot be left droning.
 *  - Voices are placed in the stereo field with low keys to the left,
 *    centred on the FM-1's keyboard. The original's formula,
 *    (37 - key) * 1771, put low keys on the right (its comment says it meant
 *    the opposite) and wrapped round above key 37, which the FM-1 reaches.
 *  - Unless the crackle is on, the voices enter the spatializer at half level
 *    and leave it through the soft limit at double, so that loud chords clip
 *    smoothly, and its echoes fade to exactly zero.
 *  - vb_set_stereo(vb, false) gives a plain mono mix instead.
 *  - Overdriven voices clip instead of wrapping into noise, unless
 *    vb_set_crackle() asks for the original behaviour.
 *  - Silent voices are brought to rest so the output returns to exactly zero.
 *  - Velocity, pitch bend, the mod wheel, the sustain pedal and MIDI
 *    controllers are new.
 */
#include "verbalizer.h"

typedef char spatializer_takes_every_voice[SP_INPUTS == VB_VOICES ? 1 : -1];

/* The original's eight `knobs` settings for its echo pot, %NNN_XXX_PPP_DDD:
 * dither, cross echo, parallel echo, depth decay. */
static const uint16_t echo_knobs[VB_ECHO_PRESETS] VB_DATA = {
    0x000, /* %000_000_000_000 */
    0x2C9, /* %001_011_001_001 */
    0x2D2, /* %001_011_010_010 */
    0x2D3, /* %001_011_010_011 */
    0x2E4, /* %001_011_100_100 */
    0x2AD, /* %001_010_101_101 */
    0x2F6, /* %001_011_110_110 */
    0x33F  /* %001_100_111_111 */
};

/* Where each setting starts on the original's pot (0..4, 5..9, 10..29, ...). */
static const uint8_t echo_from[VB_ECHO_PRESETS] = { 0, 5, 10, 30, 60, 100, 161, 250 };

/* Key states. The first four are the original's. */
enum {
    SILENCE = 0,
    RELEASE = 1,
    SUSTAIN = 2,
    TRIGGER = 3,
    TAP = 4,       /* pressed and released before a scan saw it */
    TAP_PLAYED = 5 /* a tap that got its voice this scan; released next scan */
};

#define NO_KEY (-1000)

#define KEY_OF(index) ((int)(index) + VB_KEY_MIN)

typedef void (*play_fn)(vb_voice *v, int key);

VB_CODE static bool wants_voice(uint8_t state)
{
    return state == TRIGGER || state == TAP;
}

VB_COLD_CODE static void started(verbalizer *vb, int k)
{
    vb->key_state[k] = (uint8_t)(vb->key_state[k] == TAP ? TAP_PLAYED : SUSTAIN);
}

VB_COLD_CODE static uint16_t key_angle(int key)
{
    int32_t angle = SP_ANGLE_CENTRE + (int32_t)(key - VB_SPACE_CENTRE_KEY) * VB_SPACE_KEY_STEP;

    if (angle < SP_ANGLE_LEFT)
        angle = SP_ANGLE_LEFT;
    if (angle > SP_ANGLE_RIGHT)
        angle = SP_ANGLE_RIGHT;
    return (uint16_t)angle;
}

VB_COLD_CODE int vb_echo_preset(unsigned pot)
{
    int preset = 0;

    while (preset + 1 < VB_ECHO_PRESETS && pot >= echo_from[preset + 1])
        preset++;
    return preset;
}

VB_COLD_CODE uint16_t vb_echo_knobs(unsigned preset)
{
    return echo_knobs[preset < VB_ECHO_PRESETS ? preset : VB_ECHO_PRESETS - 1];
}

VB_COLD_CODE uint8_t vb_echo_pot(int preset)
{
    if (preset < 0)
        preset = 0;
    if (preset >= VB_ECHO_PRESETS - 1)
        return (uint8_t)((echo_from[VB_ECHO_PRESETS - 1] + 255) / 2);
    return (uint8_t)((echo_from[preset] + echo_from[preset + 1]) / 2);
}

VB_COLD_CODE static void play(verbalizer *vb, int voice, int k, play_fn fn)
{
    vb_voice *v = &vb->voice[voice];

    vb->space.angle[voice] = key_angle(KEY_OF(k));
    v->velocity = vb->key_velocity[k];
    v->pot = vb->pot;              /* a part's word or keystroke changes these */
    vt_set_attenuation(&v->vt, 0); /* and a part's hymn vowel this */
    if (fn)
        fn(v, KEY_OF(k));
}

/* While an arrangement plays (or fades) the keys may use only the voices it
 * has lent them. */
VB_COLD_CODE static bool sharing(const verbalizer *vb)
{
    return vb->show == VB_SHOW_ARRANGE && vb->demo_state != VB_DEMO_OFF;
}

VB_COLD_CODE static bool usable(const verbalizer *vb, int i)
{
    return !sharing(vb) || (vb->lent & (1u << i));
}

/* Borrow a part's voice from the arrangement for key `key`, or for the
 * given part if `part` >= 0. Returns the voice, or -1. */
VB_COLD_CODE static int borrow(verbalizer *vb, int key, int part)
{
    vocal_tract *tract[VB_VOICES];
    int i, gp = (key + 12) * 4;

    if (!vb_arrange_playing(vb))
        return -1;    /* fading: wait for the lent voices */
    for (i = 0; i < VB_VOICES; i++)
        tract[i] = &vb->voice[i].vt;
    i = part >= 0 ? arr_lend_part(&vb->arr, tract, part)
                  : arr_lend(&vb->arr, tract, (unsigned)(gp < 0 ? 0 : gp > 255 ? 255 : gp));
    if (i < 0)
        return -1;
    vb->lent |= (uint8_t)(1u << i);
    vt_set_attenuation(&vb->voice[i].vt, 0);
    vb->voice_quiet[i] = false;
    vb->voice_key[i] = NO_KEY;
    return i;
}

/* Give back each lent voice that has finished and whose key is silent. */
VB_COLD_CODE static void give_back(verbalizer *vb)
{
    int i, k;

    for (i = 0; i < VB_VOICES; i++) {
        bool busy = false;

        if (!(vb->lent & (1u << i)) || !vb_voice_done(&vb->voice[i]))
            continue;
        for (k = 0; k < VB_NUM_KEYS && !busy; k++) {
            if (vb->key_state[k] == SILENCE)
                continue;
            /* Formants mode plays every key on voice 0 */
            busy = vb->mode == VB_MODE_FORMANTS ? i == 0 : vb->voice_key[i] == KEY_OF(k);
        }
        if (busy || (i == 0 && vb->formants_fade_pending))
            continue;
        vb->lent &= (uint8_t)~(1u << i);
        vb->voice_key[i] = NO_KEY;
        if (vb_arrange_playing(vb))
            arr_return(&vb->arr, i);
    }
}

/* A key wants a voice: returns the one it gets, made ready by play() with
 * `fn` (none: the caller plays it), or -1 if all are busy (the key keeps
 * trying). */
VB_COLD_CODE static int key_voice(verbalizer *vb, int k, play_fn fn)
{
    int key = KEY_OF(k);
    int i;

    /* if a voice last played this key, only that voice may take it */
    for (i = 0; i < VB_VOICES; i++) {
        if (vb->voice_key[i] == key && usable(vb, i)) {
            if (!vb_voice_done(&vb->voice[i]))
                return -1; /* this key is in use */
            play(vb, i, k, fn);
            return i;
        }
    }
    for (i = 0; i < VB_VOICES; i++) {
        if (usable(vb, i) && vb_voice_done(&vb->voice[i])) {
            vb->voice_key[i] = key;
            play(vb, i, k, fn);
            return i;
        }
    }
    i = -1;
    if (sharing(vb) && vb->arr.pat.bars && vb_keys_part(vb) >= 0)
        i = borrow(vb, key, vb_keys_part(vb));   /* a track's keys take its own voice first */
    if (i < 0 && sharing(vb))
        i = borrow(vb, key, -1);
    if (i >= 0) {
        vb->voice_key[i] = key;
        play(vb, i, k, fn);
        return i;
    }
    return -1;
}

/* Keys singing a part on the hymn's vowel or Seven's "seven": the arranger
 * shapes the note; it holds while the key does. */
VB_COLD_CODE static void scan_sung(verbalizer *vb, int part)
{
    int k, i;

    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (vb->key_state[k] == SILENCE || vb->key_state[k] == TRIGGER || vb->key_state[k] == TAP)
            continue;
        for (i = 0; i < VB_VOICES; i++) {
            vb_voice *v = &vb->voice[i];

            if (vb->voice_key[i] != KEY_OF(k))
                continue;
            if (vb->key_state[k] == RELEASE)
                arr_key_release(&vb->arr, part, &v->p, &v->vt);
            else if (vb->key_state[k] == SUSTAIN && vt_queued(&v->vt) <= 1)
                arr_key_hold(&vb->arr, part, &v->p, &v->vt);
        }
    }
    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (wants_voice(vb->key_state[k]) && (i = key_voice(vb, k, NULL)) >= 0) {
            arr_key_attack(&vb->arr, part, KEY_OF(k), &vb->voice[i].p, &vb->voice[i].vt);
            started(vb, k);
        }
    }
}

VB_COLD_CODE static void scan_tsr(verbalizer *vb, const uint8_t *pot)
{
    int k, i;

    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (vb->key_state[k] != RELEASE)
            continue;
        for (i = 0; i < VB_VOICES; i++) {
            if (vb->voice_key[i] == KEY_OF(k))
                vb_voice_release(&vb->voice[i], KEY_OF(k));
        }
    }
    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (vb->key_state[k] != SUSTAIN)
            continue;
        for (i = 0; i < VB_VOICES; i++) {
            if (vb->voice_key[i] == KEY_OF(k) && vb_voice_done(&vb->voice[i]))
                vb_voice_sustain(&vb->voice[i], KEY_OF(k));
        }
    }
    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (wants_voice(vb->key_state[k]) && (i = key_voice(vb, k, NULL)) >= 0) {
            vb->voice[i].pot = pot;    /* its sustain and release read them too */
            vb_voice_trigger(&vb->voice[i], KEY_OF(k));
            started(vb, k);
        }
    }
}

/* `pot`: the knobs the word is read from (the mode's, or a part's word). */
VB_COLD_CODE static void scan_words(verbalizer *vb, const uint8_t *pot)
{
    int k, i;

    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (wants_voice(vb->key_state[k]) && (i = key_voice(vb, k, NULL)) >= 0) {
            vb->voice[i].pot = pot;
            vb_voice_word(&vb->voice[i], KEY_OF(k));
            started(vb, k);
        }
    }
}

/* Keys singing arrangement part `part`, as its SINGS says. */
VB_COLD_CODE static void scan_part(verbalizer *vb, int part)
{
    const arr_part *ap = &vb->arr.a.part[part];

    if (ap->sings == ARR_WORD) {
        /* as the arranger sings a word: the knob in its usual place */
        vb_fill(vb->word_pot, 0, sizeof vb->word_pot);
        vb->word_pot[VB_POT_WORD] = VB_WORD_POT(ap->word < VB_WORDS ? ap->word : VB_WORDS - 1u);
        vb->word_pot[VB_POT_WORD_TIME] = 40;
        scan_words(vb, vb->word_pot);
    } else if (ap->sings == ARR_TSR) {
        scan_tsr(vb, vb->arr.tsr_pot ? vb->arr.tsr_pot : vb->pot);
    } else {
        scan_sung(vb, part);
    }
}

VB_COLD_CODE int vb_keys_part(const verbalizer *vb)
{
    if (vb->arr.rec_state != ARR_REC_OFF)
        return vb->arr.rec_part;
    return vb->key_part;
}

VB_COLD_CODE void vb_set_key_part(verbalizer *vb, int part)
{
    vb->key_part = (int8_t)(part >= 0 && part < ARR_PARTS ? part : -1);
}

VB_COLD_CODE void vb_set_formant_pot(verbalizer *vb, const uint8_t *pot)
{
    int i;

    for (i = 0; i < VB_VOICES; i++)
        vb->voice[i].fm_pot = pot;
}

VB_COLD_CODE static void scan_formants(verbalizer *vb)
{
    vb_voice *v = &vb->voice[0];
    int k, n;

    /* Fade on each release. If frames are piling up (where the original
     * would have stalled waiting for a free buffer), hold the fade back
     * until there is room rather than lose it. */
    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (vb->key_state[k] == RELEASE)
            vb->formants_fade_pending++;
    }
    if (sharing(vb) && !(vb->lent & 1u)) {
        /* voice 0 is the arrangement's bass: it lends it while keys are held */
        vb->formants_fade_pending = 0;
        for (k = 0; k < VB_NUM_KEYS; k++) {
            if (wants_voice(vb->key_state[k]) || vb->key_state[k] == SUSTAIN)
                break;
        }
        if (k == VB_NUM_KEYS || borrow(vb, 0, 0) != 0)
            return;
    }
    while (vb->formants_fade_pending && vt_queued(&v->vt) <= VT_QUEUE_FRAMES / 2) {
        vb_voice_null(v);
        vb->formants_fade_pending--;
    }
    if (!vb_voice_done(v))
        return;
    for (n = 1; n <= VB_NUM_KEYS; n++) {
        k = (vb->formants_cursor + n) % VB_NUM_KEYS;
        if (wants_voice(vb->key_state[k]) || vb->key_state[k] == SUSTAIN) {
            play(vb, 0, k, vb_voice_formants);
            started(vb, k);
            vb->formants_cursor = k;
            break;
        }
    }
}

/* ---- the singing monks ---------------------------------------------- */

VB_COLD_CODE static void demo_tracts(verbalizer *vb, vocal_tract *tract[VB_VOICES])
{
    int i;

    for (i = 0; i < VB_VOICES; i++)
        tract[i] = &vb->voice[i].vt;
}

/* Forget the keys and let each voice glide from where it is into the
 * show's first frame, which starts silent: no click. */
VB_COLD_CODE static void show_start(verbalizer *vb, uint8_t show)
{
    int i;

    vb->formants_fade_pending = 0;
    vb->switch_to = 0;
    vb->say_left = 0;
    vb->say_voice = -1;
    vb_fill(vb->key_state, SILENCE, sizeof vb->key_state);
    vb_fill(vb->key_pedalled, 0, sizeof vb->key_pedalled);
    for (i = 0; i < VB_VOICES; i++) {
        vt_cut(&vb->voice[i].vt);
        vb->voice_key[i] = NO_KEY;
        vb->voice_quiet[i] = false;
        vb->space.depth[i] = 0;
    }
    vb->show = show;
    vb->demo_state = VB_DEMO_PLAYING;
    vb->lent = 0;
}

VB_COLD_CODE void vb_demo_start(verbalizer *vb, monks_piece piece)
{
    vocal_tract *tract[VB_VOICES];
    int i;

    show_start(vb, VB_SHOW_DEMO);
    arr_end(&vb->arr);
    /* the demo's placement; the spatializer glides there */
    for (i = 0; i < VB_VOICES; i++)
        vb->space.angle[i] = monks_angle(piece, i);
    vb->space.knobs = MONKS_KNOBS;
    demo_tracts(vb, tract);
    monks_start(&vb->demo, tract, piece);
}

/* The arrangement's placement and echo, which may change as it plays. */
VB_COLD_CODE static void arrange_space(verbalizer *vb)
{
    int i;

    for (i = 0; i < VB_VOICES; i++) {
        if (!(vb->lent & (1u << i)))    /* a key's voice stays where its key put it */
            vb->space.angle[i] = vb->arr.a.part[i].angle;
    }
    vb->space.knobs = vb->arr.a.knobs;
}

VB_COLD_CODE void vb_arrange_start(verbalizer *vb, const arrangement *a)
{
    vocal_tract *tract[VB_VOICES];

    show_start(vb, VB_SHOW_ARRANGE);
    demo_tracts(vb, tract);
    arr_start(&vb->arr, a, tract);
    arrange_space(vb);
}

VB_COLD_CODE void vb_arrange_stop(verbalizer *vb)
{
    vb_demo_stop(vb);
}

VB_COLD_CODE void vb_set_sync(verbalizer *vb, arr_sync sync)
{
    vb->arr.clk.sync = (uint8_t)(sync <= ARR_SYNC_EXT ? sync : ARR_SYNC_AUTO);
    vb->arr.clk.live = 0;
}

/* System real-time and song position messages: the arranger's transport. */
VB_COLD_CODE static bool realtime(verbalizer *vb, uint8_t status, unsigned position)
{
    vocal_tract *tract[VB_VOICES];
    bool playing = vb_arrange_playing(vb);

    if (status == 0xF8) {
        arr_clock_in(&vb->arr, vb->rendered);
        return true;
    }
    if (vb->arr.clk.sync == ARR_SYNC_INT)
        return false;
    demo_tracts(vb, tract);
    switch (status) {
    case 0xFA:    /* start: from the top */
        vb_arrange_start(vb, &vb->arr.a);
        arr_continue(&vb->arr);
        return true;
    case 0xFB:    /* continue: from where it stopped, or the top */
        if (!playing)
            vb_arrange_start(vb, &vb->arr.a);
        arr_continue(&vb->arr);
        return true;
    case 0xFC:    /* stop: fade out, keep the place */
        if (playing)
            arr_pause(&vb->arr, tract);
        return true;
    case 0xF2:    /* song position, in sixteenths */
        if (!playing) {
            vb_arrange_start(vb, &vb->arr.a);
            arr_pause(&vb->arr, tract);
        }
        arr_locate(&vb->arr, position * ARR_SPP_TICKS);
        return true;
    default:
        return false;
    }
}

VB_COLD_CODE bool vb_arrange_playing(const verbalizer *vb)
{
    return vb->demo_state == VB_DEMO_PLAYING && vb->show == VB_SHOW_ARRANGE;
}

VB_COLD_CODE static void demo_resume(verbalizer *vb)
{
    vocal_tract *tract[VB_VOICES];

    demo_tracts(vb, tract);
    if (!monks_blocked(&vb->demo, tract))
        (void)monks_scan(&vb->demo, tract);
}

VB_COLD_CODE void vb_switch(verbalizer *vb, unsigned what)
{
    if (what < VB_PLAY_HYMN || what > VB_PLAY_ARRANGEMENT)
        return;
    if (vb->demo_state == VB_DEMO_FADING && vb->switch_to) {
        vb->switch_to = (uint8_t)what;    /* fading out for a switch: the newest song */
        return;
    }
    if (vb->demo_state != VB_DEMO_PLAYING)
        return;
    if (!vb->switch_to && vb->show == VB_SHOW_ARRANGE)
        vb->switch_bar = (arr_clock(&vb->arr) / ARR_BAR_TICKS + 1u) * ARR_BAR_TICKS;
    vb->switch_to = (uint8_t)what;
    vb->switch_wait = VB_SWITCH_SCANS;
}

/* The song vb_switch() waited for is due: fade what plays out, and start
 * it once the voices are silent (scan_demo). Starting it over four
 * sounding voices cost the FM-1 an audio block; from silence it does not. */
VB_COLD_CODE static void switch_fade(verbalizer *vb)
{
    unsigned what = vb->switch_to;

    vb_demo_stop(vb);         /* calls the switch off, */
    vb->switch_to = (uint8_t)what;   /* so keep it */
}

/* The song vb_switch() waited for starts now. */
VB_COLD_CODE static void switch_now(verbalizer *vb)
{
    unsigned what = vb->switch_to;

    vb->switch_to = 0;
    if (what == VB_PLAY_ARRANGEMENT)
        vb_arrange_start(vb, &vb->arr.a);
    else
        vb_demo_start(vb, what == VB_PLAY_SEVEN ? MONKS_SEVEN : MONKS_HYMN);
}

VB_COLD_CODE void vb_demo_stop(verbalizer *vb)
{
    int i;

    vb->switch_to = 0;
    if (vb->demo_state != VB_DEMO_PLAYING)
        return;
    arr_end(&vb->arr);
    for (i = 0; i < VB_VOICES; i++) {
        if (vb->lent & (1u << i))
            continue;             /* a key's: it plays on */
        vt_cut(&vb->voice[i].vt);
        vb_voice_null(&vb->voice[i]);     /* a 21 ms fade */
        vb->voice_quiet[i] = false;
        vb->space.angle[i] = SP_ANGLE_CENTRE;
        vb->space.depth[i] = VB_SPACE_DEPTH;
    }
    vb->demo_state = VB_DEMO_FADING;
}

VB_COLD_CODE bool vb_demo_playing(const verbalizer *vb)
{
    return vb->demo_state == VB_DEMO_PLAYING && vb->show == VB_SHOW_DEMO;
}

/* While the demo plays it has the voices and the spatializer to itself; keys
 * wait until its fade has finished and the voices are back to normal. */
VB_COLD_CODE static bool scan_demo(verbalizer *vb)
{
    vocal_tract *tract[VB_VOICES];
    int i;

    if (vb->demo_state == VB_DEMO_PLAYING && vb->switch_to) {
        /* a new song, on the arrangement's bar or after the demo's wait */
        if (vb->show == VB_SHOW_ARRANGE ? arr_clock(&vb->arr) >= vb->switch_bar
                                        : !vb->switch_wait || !--vb->switch_wait)
            switch_fade(vb);
    }
    if (vb->demo_state == VB_DEMO_PLAYING) {
        bool more;

        demo_tracts(vb, tract);
        if (vb->show == VB_SHOW_ARRANGE) {
            more = arr_scan(&vb->arr, tract, VB_SCAN_SAMPLES);
            arrange_space(vb);
        } else {
            more = monks_scan(&vb->demo, tract);
        }
        if (!more && vb->switch_to)
            switch_fade(vb);      /* it ended before the bar: the next starts now */
        else if (!more)
            vb_demo_stop(vb);
    }
    if (vb->demo_state == VB_DEMO_FADING) {
        for (i = 0; i < VB_VOICES; i++) {
            if (!(vb->lent & (1u << i)) && !vb_voice_done(&vb->voice[i]))
                break;
        }
        if (i == VB_VOICES) {
            for (i = 0; i < VB_VOICES; i++)
                vt_set_attenuation(&vb->voice[i].vt, 0);
            vb->demo_state = VB_DEMO_OFF;
            vb->lent = 0;     /* the keys have every voice again */
            if (vb->switch_to)
                switch_now(vb);   /* faded out for a switch: the new song */
        }
    }
    if (vb->demo_state == VB_DEMO_OFF)
        return false;
    for (i = 0; i < VB_VOICES; i++)
        vb->voice_quiet[i] = vt_settle(&vb->voice[i].vt);
    return true;
}

#ifndef VB_NO_EXTRAS
/* Speech goes to the tract a few steps ahead of what is heard, since a
 * sentence is longer than the tract's queue. The voice is never done while
 * steps are left, so no key takes it. */
#define SAY_AHEAD 8

VB_COLD_CODE static void scan_say(verbalizer *vb)
{
    vb_voice *v;
    int i;

    if (!vb->say_left)
        return;
    if (vb->say_voice < 0) {
        /* from the top: Formants mode plays its keys on voice 0 */
        for (i = VB_VOICES - 1; i >= 0; i--) {
            if (usable(vb, i) && vb_voice_done(&vb->voice[i]))
                break;
        }
        if (i < 0 && sharing(vb))
            i = borrow(vb, vb->say_key, -1);
        if (i < 0)
            return;
        vb->say_voice = (int8_t)i;
        vb->voice_key[i] = NO_KEY;
        vb->space.angle[i] = SP_ANGLE_CENTRE;
        vb->voice[i].velocity = 127;
        vb->voice[i].p.vp = 0;
        vt_set_attenuation(&vb->voice[i].vt, 0);
    }
    v = &vb->voice[vb->say_voice];
    while (vb->say_left && vt_queued(&v->vt) < SAY_AHEAD) {
        const uint8_t *s = vb->say;

        vb_voice_step(v, s[0] & (VB_SAY_SOFT - 1u), s[1] * (unsigned)VB_SAY_UNIT, vb->say_key,
                      s[2] - VB_SAY_LEVEL, (s[0] & VB_SAY_SOFT) != 0);
        vb->say += VB_SAY_STEP;
        if (!--vb->say_left)
            vb_voice_null(v);
    }
}

VB_COLD_CODE void vb_say(verbalizer *vb, const uint8_t *steps, unsigned count, int key)
{
    if (vb->say_voice >= 0) {
        /* what was being said fades from where it is */
        vt_cut(&vb->voice[vb->say_voice].vt);
        vb_voice_null(&vb->voice[vb->say_voice]);
    }
    vb->say_voice = -1;
    vb->say = steps;
    vb->say_left = (uint16_t)count;
    vb->say_key = (int8_t)(key < VB_KEY_MIN ? VB_KEY_MIN : key > VB_KEY_MAX ? VB_KEY_MAX : key);
    if (count && vb->show == VB_SHOW_DEMO)
        vb_demo_stop(vb);
}

VB_COLD_CODE bool vb_saying(const verbalizer *vb)
{
    return vb->say_left != 0;
}
#endif

VB_COLD_CODE static void scan(verbalizer *vb)
{
    int k, i;

    bool showing;

    /* speech lets go of its voice before anything else can have it */
    if (!vb->say_left && vb->say_voice >= 0 && vb_voice_done(&vb->voice[vb->say_voice]))
        vb->say_voice = -1;
    arr_clock_time(&vb->arr, vb->rendered);
    showing = scan_demo(vb);
    if (showing && !sharing(vb))
        return;           /* a demo has the voices; keys wait */
    if (showing)
        give_back(vb);
    i = vb_keys_part(vb);
    if (i != vb->keys_sung) {
        /* the keys change voice: those sounding stop, as on a mode change
         * (a key pressed since the last scan plays in the new voice) */
        vb->keys_sung = (int8_t)i;
        for (k = 0; k < VB_NUM_KEYS; k++) {
            if (!wants_voice(vb->key_state[k]))
                vb->key_state[k] = SILENCE;
            vb->key_pedalled[k] = 0;
        }
        for (k = 0; k < VB_VOICES; k++) {
            if (usable(vb, k) && !vb_voice_done(&vb->voice[k])) {
                vt_cut(&vb->voice[k].vt);
                vb_voice_null(&vb->voice[k]);
            }
        }
        vb->formants_fade_pending = 0;
    }
#ifndef VB_NO_EXTRAS
    scan_say(vb);
#endif
    if (i >= 0) {
        scan_part(vb, i);
    } else {
        switch (vb->mode) {
        case VB_MODE_WORDS:    scan_words(vb, vb->pot); break;
        case VB_MODE_TSR:      scan_tsr(vb, vb->pot); break;
        case VB_MODE_FORMANTS: scan_formants(vb); break;
        }
    }
    for (k = 0; k < VB_NUM_KEYS; k++) {
        switch (vb->key_state[k]) {
        case RELEASE:    /* a release is seen for one scan only */
            vb->key_state[k] = SILENCE;
            break;
        case TAP:        /* no voice free yet: wait a little, then give up */
            if (vb->key_tap_wait[k] == 0 || --vb->key_tap_wait[k] == 0)
                vb->key_state[k] = SILENCE;
            break;
        case TAP_PLAYED: /* now let the next scan release it */
            vb->key_state[k] = RELEASE;
            break;
        default:
            break;
        }
    }
    if (showing)
        return;           /* the arrangement's echo; scan_demo settled the voices */
    for (i = 0; i < VB_VOICES; i++)
        vb->voice_quiet[i] = vt_settle(&vb->voice[i].vt);
    vb->space.knobs = echo_knobs[vb_echo_preset(vb->pot[VB_POT_SPACE])];
}

/* Start the spatializer afresh, with every voice already in its place. */
VB_COLD_CODE static void space_reset(verbalizer *vb)
{
    int i;

    sp_init(&vb->space, vb->space_buffer, VB_SPACE_SIZE);
    sp_set_clean(&vb->space, !vb->crackle);
    for (i = 0; i < VB_VOICES; i++) {
        vb->space.angle[i] = vb->voice_key[i] == NO_KEY ? (uint16_t)SP_ANGLE_CENTRE
                                                        : key_angle(vb->voice_key[i]);
        vb->space.depth[i] = VB_SPACE_DEPTH;
    }
    vb->space.knobs = echo_knobs[vb_echo_preset(vb->pot[VB_POT_SPACE])];
    sp_jump(&vb->space);
}

VB_COLD_CODE void vb_init(verbalizer *vb)
{
    int i;

    vb_fill(vb, 0, sizeof *vb);
    vb->mode = VB_MODE_TSR;
    vb_fill(vb->key_velocity, 127, sizeof vb->key_velocity);
    for (i = 0; i < VB_VOICES; i++) {
        vb_voice_start(&vb->voice[i], vb->pot);
        vt_advance_noise(&vb->voice[i].vt, (unsigned)i * 1000u);
        vt_set_saturate(&vb->voice[i].vt, true);
        vb->voice_key[i] = NO_KEY;
    }
    for (i = 0; i < VB_VOICES; i++)
        vb_voice_null(&vb->voice[i]);
    vb->stereo = true;
    space_reset(vb);
    /* parts that sing words or keystrokes borrow voice 0's code (never its
     * tract) and, unless the caller points them elsewhere, the knobs */
    vb->arr.singer = &vb->voice[0];
    vb->arr.tsr_pot = vb->pot;
    arr_init(&vb->arr);
    vb->key_part = vb->keys_sung = -1;
    vb->say_voice = -1;
}

VB_COLD_CODE void vb_set_crackle(verbalizer *vb, bool on)
{
    int i;

    vb->crackle = on;
    for (i = 0; i < VB_VOICES; i++)
        vt_set_saturate(&vb->voice[i].vt, !on);
    sp_set_clean(&vb->space, !on);
}

VB_COLD_CODE void vb_set_stereo(verbalizer *vb, bool on)
{
    if (on == vb->stereo)
        return;
    vb->stereo = on;
    if (on)
        space_reset(vb);
}

VB_COLD_CODE static void silence_all(verbalizer *vb)
{
    int i;

    vb->say_left = 0;
    vb->formants_fade_pending = 0;
    vb_fill(vb->key_state, SILENCE, sizeof vb->key_state);
    vb_fill(vb->key_pedalled, 0, sizeof vb->key_pedalled);
    for (i = 0; i < VB_VOICES; i++) {
        if (usable(vb, i))    /* not an arrangement's part */
            vb_voice_null(&vb->voice[i]);
    }
}

/* A key or a mode change stops a demo; an arrangement plays on under it. */
VB_COLD_CODE static void stop_demo(verbalizer *vb)
{
    if (vb->show == VB_SHOW_DEMO)
        vb_demo_stop(vb);
}

VB_COLD_CODE void vb_set_mode(verbalizer *vb, vb_mode mode)
{
    stop_demo(vb);
    if (mode == vb->mode)
        return;
    vb->mode = mode;
    silence_all(vb);
}

VB_COLD_CODE bool vb_key_down_velocity(verbalizer *vb, int key, int velocity)
{
    int k = key - VB_KEY_MIN;

    if (key < VB_KEY_MIN || key > VB_KEY_MAX)
        return false;
    if (velocity < 1)
        velocity = 1;
    if (velocity > 127)
        velocity = 127;
    stop_demo(vb);
    /* REC: the key's pitch, unbent, as voice.c gives it */
    arr_record_key(&vb->arr, (unsigned)(key + 12) * 4u, true);
    vb->key_pedalled[k] = 0;
    if (vb->key_state[k] != SUSTAIN) {
        vb->key_state[k] = TRIGGER;
        vb->key_velocity[k] = (uint8_t)velocity;
    }
    return true;
}

VB_COLD_CODE bool vb_key_down(verbalizer *vb, int key)
{
    return vb_key_down_velocity(vb, key, 127);
}

VB_COLD_CODE static void release_key(verbalizer *vb, int k)
{
    uint8_t *state = &vb->key_state[k];

    vb->key_pedalled[k] = 0;
    switch (*state) {
    case SUSTAIN: *state = RELEASE; break;
    case TRIGGER:
        *state = TAP;
        vb->key_tap_wait[k] = VB_TAP_WAIT_SCANS;
        break;
    default:      break; /* already on its way out */
    }
}

VB_COLD_CODE bool vb_key_up(verbalizer *vb, int key)
{
    int k = key - VB_KEY_MIN;

    if (key < VB_KEY_MIN || key > VB_KEY_MAX)
        return false;
    arr_record_key(&vb->arr, (unsigned)(key + 12) * 4u, false);
    if (vb->pedal) {
        if (vb->key_state[k] == SUSTAIN || vb->key_state[k] == TRIGGER)
            vb->key_pedalled[k] = 1;
    } else {
        release_key(vb, k);
    }
    return true;
}

VB_COLD_CODE bool vb_note_on(verbalizer *vb, int note)
{
    return vb_key_down(vb, note - VB_MIDI_OFFSET);
}

VB_COLD_CODE bool vb_note_on_velocity(verbalizer *vb, int note, int velocity)
{
    return vb_key_down_velocity(vb, note - VB_MIDI_OFFSET, velocity);
}

VB_COLD_CODE bool vb_note_off(verbalizer *vb, int note)
{
    return vb_key_up(vb, note - VB_MIDI_OFFSET);
}

VB_COLD_CODE void vb_set_pedal(verbalizer *vb, bool down)
{
    int k;

    vb->pedal = down;
    if (down)
        return;
    for (k = 0; k < VB_NUM_KEYS; k++) {
        if (vb->key_pedalled[k])
            release_key(vb, k);
    }
}

VB_COLD_CODE void vb_set_pitch_bend(verbalizer *vb, int bend)
{
    int i;

    if (bend < -8192)
        bend = -8192;
    if (bend > 8191)
        bend = 8191;
    /* 4 gp units to the semitone */
    bend = bend * (VB_BEND_SEMITONES * 4) / 8192;
    for (i = 0; i < VB_VOICES; i++)
        vb->voice[i].bend = (int8_t)bend;
}

VB_COLD_CODE void vb_set_mod_wheel(verbalizer *vb, int value)
{
    int i;

    if (value < 0)
        value = 0;
    if (value > 127)
        value = 127;
    value = (value * VB_MOD_DEPTH + 63) / 127;
    for (i = 0; i < VB_VOICES; i++)
        vb->voice[i].mod = (uint8_t)value;
}

VB_COLD_CODE bool vb_midi(verbalizer *vb, uint8_t status, uint8_t data1, uint8_t data2)
{
    data1 &= 0x7F;
    data2 &= 0x7F;
    if (status >= 0xF0)
        return realtime(vb, status, ((unsigned)data2 << 7) | data1);

    switch (status & 0xF0) {
    case 0x80:
        return vb_note_off(vb, data1);
    case 0x90:
        if (data2 == 0)
            return vb_note_off(vb, data1);
        return vb_note_on_velocity(vb, data1, data2);
    case 0xE0:
        vb_set_pitch_bend(vb, ((data2 << 7) | data1) - 8192);
        return true;
    case 0xB0:
        if (data1 >= VB_CC_KNOB_FIRST && data1 < VB_CC_KNOB_FIRST + VB_NUM_POTS) {
            /* spread 0..127 over 0..255 */
            vb->pot[data1 - VB_CC_KNOB_FIRST] = (uint8_t)((data2 << 1) | (data2 >> 6));
            return true;
        }
        switch (data1) {
        case VB_CC_MOD:
            vb_set_mod_wheel(vb, data2);
            return true;
        case VB_CC_PEDAL:
            vb_set_pedal(vb, data2 >= 64);
            return true;
        case VB_CC_MODE:
            vb_set_mode(vb, data2 < 43 ? VB_MODE_WORDS : data2 < 86 ? VB_MODE_TSR : VB_MODE_FORMANTS);
            return true;
        case VB_CC_CRACKLE:
            vb_set_crackle(vb, data2 >= 64);
            return true;
        case VB_CC_ALL_SOUND_OFF:
            vb_demo_stop(vb);
            silence_all(vb);
            return true;
        case VB_CC_ALL_NOTES_OFF:
            vb_all_keys_up(vb);
            return true;
        default:
            return false;
        }
    default:
        return false;
    }
}

VB_COLD_CODE void vb_all_keys_up(verbalizer *vb)
{
    int k;

    for (k = 0; k < VB_NUM_KEYS; k++)
        release_key(vb, k);
}

VB_COLD_CODE bool vb_idle(const verbalizer *vb)
{
    int i;

    if (vb->say_left)
        return false;
    /* an arrangement stopped by MIDI is idle once its voices are */
    if (vb->formants_fade_pending ||
        (vb->demo_state != VB_DEMO_OFF && !(vb_arrange_playing(vb) && vb->arr.paused)))
        return false;
    for (i = 0; i < VB_NUM_KEYS; i++) {
        if (vb->key_state[i] != SILENCE)
            return false;
    }
    for (i = 0; i < VB_VOICES; i++) {
        if (!vb_voice_done(&vb->voice[i]))
            return false;
    }
    return true;
}

/*
 * Mix limiter. Sums up to half of full scale pass through untouched. Beyond
 * that the excess e is replaced by h * e / (e + h), h being the headroom left
 * (also half of full scale), which meets the straight part with the same
 * slope and approaches full scale without reaching it. Four full-scale
 * voices come out at 94%.
 *
 * It is computed as h - h * (h / (e + h)) with the ratio in 16 fractional
 * bits, which needs only a 32-bit division.
 */
VB_INLINE int32_t soft_clip(int64_t sum)
{
    const int64_t knee = (int64_t)1 << 30;
    uint32_t ratio, mag;
    int64_t total;

    if (sum >= -knee && sum <= knee)
        return (int32_t)sum;
    total = sum < 0 ? -sum : sum;                        /* e + h, up to 2^33 */
    ratio = ((uint32_t)1 << 30) / (uint32_t)(total >> 16); /* h / (e + h), Q16 */
    mag = ((uint32_t)1 << 31) - ((uint32_t)1 << 14) * ratio;
    if (mag > (uint32_t)INT32_MAX)
        mag = (uint32_t)INT32_MAX;
    return sum < 0 ? -(int32_t)mag : (int32_t)mag;
}

/* Spatializer output (16 bits, at half level) back to full scale through
 * the soft limit. */
VB_INLINE int32_t from_space(uint32_t word)
{
    return soft_clip((int64_t)(int16_t)word * 131072);
}

VB_CODE void vb_render_stereo(verbalizer *vb, int32_t *left, int32_t *right, size_t count)
{
    while (count) {
        size_t n, i;

        if (vb->scan_countdown == 0) {
            scan(vb);
            vb->scan_countdown = VB_SCAN_SAMPLES;
        }
        n = count < vb->scan_countdown ? count : vb->scan_countdown;
        for (i = 0; i < n; i++) {
            int32_t in[VB_VOICES];
            int64_t sum = 0;
            uint32_t pair;
            int v;

            /* A settled tract would only output zeros until a frame is
             * queued, so it is not run. This is most of the time saved on
             * the FM-1, where the tracts are the bulk of the audio work. */
            for (v = 0; v < VB_VOICES; v++) {
                vocal_tract *vt = &vb->voice[v].vt;

                in[v] = 0;
                if (vb->voice_quiet[v]) {
                    if (!vt->count)
                        continue;
                    vb->voice_quiet[v] = false; /* woken until the next scan */
                }
                in[v] = vt_tick(vt);
                sum += in[v];
            }
            /* The demo's Spin loop went on the moment a blocked go() found
             * room; do the same, rather than wait for the next scan. */
            if (vb->demo_state == VB_DEMO_PLAYING && vb->show == VB_SHOW_DEMO &&
                vb->demo.pending.count)
                demo_resume(vb);
            if (!vb->stereo) {
                left[i] = right[i] = soft_clip(sum);
            } else if (vb->crackle) {
                /* the original: full-level voices, sums that wrap */
                pair = sp_tick(&vb->space, in);
                left[i] = (int32_t)(pair & 0xFFFF0000u);
                right[i] = (int32_t)(pair << 16);
            } else {
                for (v = 0; v < VB_VOICES; v++)
                    in[v] >>= 1;
                pair = sp_tick(&vb->space, in);
                left[i] = from_space(pair >> 16);
                right[i] = from_space(pair);
            }
        }
        left += n;
        right += n;
        count -= n;
        vb->scan_countdown -= (unsigned)n;
        vb->rendered += (uint32_t)n;
    }
}

VB_CODE void vb_render(verbalizer *vb, int32_t *out, size_t count)
{
    int32_t left[64], right[64];

    while (count) {
        size_t n = count < 64 ? count : 64, i;

        vb_render_stereo(vb, left, right, n);
        for (i = 0; i < n; i++)
            out[i] = (int32_t)(((int64_t)left[i] + right[i]) >> 1);
        out += n;
        count -= n;
    }
}
