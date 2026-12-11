/* SPDX-License-Identifier: MIT */
/* The Verbalizer inside M-VAVE's open FM-1 firmware. See fm1_verbalizer.h. */
#include "fm1_verbalizer.h"

#include "fm1_device.h"
#include "resampler.h"

/* What keeps the audio interrupt out while a task writes the queue. The
 * browser preview and host tests run everything on one thread, and have no
 * board header. */
#ifdef FM1_HOST_TEST
#define queue_lock() 0U
#define queue_unlock(flags) ((void)(flags))
#else
#include "fm1_audio.h"
#define queue_lock() fm1_audio_irq_save()
#define queue_unlock(flags) fm1_audio_irq_restore(flags)
#endif

/* MIDI queue: written by tasks with interrupts masked, read by the audio
 * interrupt. Indexes only ever grow; the slot is index modulo the size. */
#define QUEUE_SIZE 64U /* power of two */

static volatile uint8_t queue[QUEUE_SIZE][3];
static volatile uint32_t queue_in;  /* next slot to write: tasks */
static volatile uint32_t queue_out; /* next slot to read: audio interrupt */
static volatile uint32_t dropped;

static verbalizer instrument;
static vb_output output_stage;
static uint8_t started;

/* Queue entries whose first byte is below 0x80 are not MIDI but the
 * firmware's own: set a knob to a full 0..255 value, set the mode, start
 * the singing monks (1 the hymn, 2 Seven) or stop them (0), set the
 * arrangement's tempo (high and low byte) or the clock's sync. */
enum { SET_KNOB = 1, SET_MODE = 2, DEMO = 3, SET_TEMPO = 4, SET_SYNC = 5 };

/* The demo as last rendered, for the screen: 0 silent, 1 the hymn, 2 Seven.
 * Written by the audio interrupt. */
static volatile uint8_t demo_playing;
static volatile uint8_t demo_pitch[4], demo_level[4];

/* The knobs of each mode, as the tasks see them. Start-up values, until the
 * firmware can store patches: Words at a medium length; trigger "boot",
 * sustain "a" with a little vibrato, release "oh"; and for Formants the
 * vowel "a". The audio interrupt reads this once, when it starts. */
static uint8_t patch[3][VB_NUM_POTS] = {
    {0, 40},
    {115, 20, 90, 0, 0, 87, 60, 90, 12, 150, 101, 40, 0, 60, 0, 0},
    {0, 174, 130, 35, 92, 128, 20, 90, 12, 150}
};
static uint8_t mode = VB_MODE_TSR;

/* The Space page's settings, as the tasks see them; not saved. Stereo is
 * read by the audio interrupt, which may still play mono for a while after
 * an overload. The crackle reaches the engine as its MIDI controller, so it
 * follows controller 119 arriving over MIDI too. */
static volatile uint8_t stereo_wanted = 1;
static uint8_t crackle_on;

/* The Clock page's settings, as the tasks see them; and the tempo the audio
 * interrupt last played at under MIDI clock, 0 when it did not. */
static uint16_t tempo = 86;
static uint8_t sync_mode = ARR_SYNC_AUTO;
static volatile uint16_t clock_bpm;

/* Caller holds the lock. */
static int put(unsigned a, unsigned b, unsigned c)
{
    uint32_t slot = queue_in & (QUEUE_SIZE - 1U);

    if (queue_in - queue_out >= QUEUE_SIZE) {
        dropped = dropped + 1U;
        return -1;
    }
    queue[slot][0] = (uint8_t)a;
    queue[slot][1] = (uint8_t)b;
    queue[slot][2] = (uint8_t)c;
    queue_in = queue_in + 1U;
    return 0;
}

unsigned fm1_verbalizer_stereo(void)
{
    return stereo_wanted;
}

int fm1_verbalizer_set_stereo(unsigned on)
{
    stereo_wanted = on ? 1U : 0U;
    return 0;
}

unsigned fm1_verbalizer_crackle(void)
{
    return crackle_on;
}

int fm1_verbalizer_set_crackle(unsigned on)
{
    uint32_t flags = queue_lock();
    int result = put(0xb0, VB_CC_CRACKLE, on ? 127U : 0U);

    if (!result)
        crackle_on = on ? 1U : 0U;
    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_tempo(void)
{
    return tempo;
}

int fm1_verbalizer_set_tempo(unsigned bpm)
{
    uint32_t flags;
    int result;

    if (bpm < ARR_TEMPO_MIN || bpm > ARR_TEMPO_MAX)
        return -1;
    flags = queue_lock();
    result = put(SET_TEMPO, bpm >> 7, bpm & 127U);
    if (!result)
        tempo = (uint16_t)bpm;
    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_sync(void)
{
    return sync_mode;
}

int fm1_verbalizer_set_sync(unsigned sync)
{
    uint32_t flags;
    int result;

    if (sync > ARR_SYNC_EXT)
        return -1;
    flags = queue_lock();
    result = put(SET_SYNC, sync, 0);
    if (!result)
        sync_mode = (uint8_t)sync;
    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_clock_bpm(void)
{
    return clock_bpm;
}

unsigned fm1_verbalizer_mode(void)
{
    return mode;
}

unsigned fm1_verbalizer_knob(unsigned knob)
{
    return patch[mode][knob & (VB_NUM_POTS - 1U)];
}

int fm1_verbalizer_set_knob(unsigned knob, unsigned value)
{
    uint32_t flags;
    int result;

    if (knob >= VB_NUM_POTS || value > 255)
        return -1;
    flags = queue_lock();
    result = put(SET_KNOB, knob, value);
    if (!result)
        patch[mode][knob] = (uint8_t)value;
    queue_unlock(flags);
    return result;
}

/* Give the engine a mode and that mode's sixteen knobs: all or nothing. */
static int enter(unsigned next)
{
    uint32_t flags = queue_lock();
    unsigned i;
    int result = -1;

    if (QUEUE_SIZE - (queue_in - queue_out) > VB_NUM_POTS) {
        (void)put(SET_MODE, next, 0);
        for (i = 0; i < VB_NUM_POTS; i++)
            (void)put(SET_KNOB, i, patch[next][i]);
        mode = (uint8_t)next;
        result = 0;
    } else {
        dropped = dropped + 1U;
    }
    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_set_mode(unsigned next)
{
    if (next > VB_MODE_FORMANTS)
        return -1;
    return next == mode ? 0 : enter(next);
}

/* The stored record. Storage runs rarely and the program flash is nearly
 * full, so on the device it is compiled for size. */
#ifdef __GCC_PI32V2__
#define STORE_CODE __attribute__((minsize))
#else
#define STORE_CODE
#endif

#define STORE_MAGIC 0x31424256U /* "VBB1" */

struct stored {
    uint32_t magic;
    uint32_t mode;
    uint8_t patch[3][VB_NUM_POTS];
    uint32_t check;
};

STORE_CODE static uint32_t check_of(const struct stored *record)
{
    const uint8_t *bytes = (const uint8_t *)record;
    uint32_t check = STORE_MAGIC;
    unsigned i;

    for (i = 0; i < offsetof(struct stored, check); i++)
        check = check * 31U + bytes[i];
    return check;
}

STORE_CODE int fm1_verbalizer_load(uint32_t offset)
{
    struct stored record;
    unsigned i;

    if (fm1_flash_read(offset, &record, sizeof record) || record.magic != STORE_MAGIC ||
        record.mode > VB_MODE_FORMANTS || record.check != check_of(&record))
        return -1;
    for (i = 0; i < sizeof patch; i++)
        patch[0][i] = record.patch[0][i];
    return enter(record.mode);
}

STORE_CODE int fm1_verbalizer_save(uint32_t offset, int replace)
{
    const uint8_t *sector = fm1_flash_map(offset, FM1_FLASH_SECTOR_BYTES);
    struct stored record;
    unsigned i;

    if (!sector || fm1_flash_read(offset, &record, sizeof record))
        return -1;
    /* Only ever erase a blank sector or an earlier record, unless the
     * player has chosen to replace what is there. */
    if (record.magic != STORE_MAGIC && !replace)
        for (i = 0; i < FM1_FLASH_SECTOR_BYTES; i++)
            if (sector[i] != 0xff)
                return FM1_VERBALIZER_SECTOR_IN_USE;
    record.magic = STORE_MAGIC;
    record.mode = mode;
    for (i = 0; i < sizeof patch; i++)
        record.patch[0][i] = patch[0][i];
    record.check = check_of(&record);
    if (fm1_flash_erase(offset) || fm1_flash_write(offset, &record, sizeof record))
        return -1;
    return 0;
}

int fm1_verbalizer_midi(const uint8_t *message, size_t bytes)
{
    uint32_t flags;
    int result;

    if (!message || !bytes || bytes > 3 || message[0] < 0x80)
        return -1;
    /* of the system messages, only clock and transport, for the arranger */
    if (message[0] >= 0xf0) {
        if (message[0] == 0xf2 ? bytes != 3 :
            message[0] != 0xf8 && message[0] != 0xfa && message[0] != 0xfb && message[0] != 0xfc)
            return -1;
    } else if (bytes < 2) {
        return -1;
    }
    /* The knob and mode controllers go the same way as the screen's edits,
     * so that the per-mode knob sets stay true. */
    if ((message[0] & 0xf0) == 0xb0 && bytes == 3) {
        unsigned controller = message[1], value = message[2] & 127U;

        if (controller >= VB_CC_KNOB_FIRST && controller < VB_CC_KNOB_FIRST + VB_NUM_POTS)
            return fm1_verbalizer_set_knob(controller - VB_CC_KNOB_FIRST, (value << 1) | (value >> 6));
        if (controller == VB_CC_MODE)
            return fm1_verbalizer_set_mode(value / 43U);
        if (controller == VB_CC_CRACKLE)
            return fm1_verbalizer_set_crackle(value >= 64U);
    }
    flags = queue_lock();
    result = put(message[0], bytes > 1 ? message[1] : 0, bytes > 2 ? message[2] : 0);
    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_demo(unsigned on)
{
    uint32_t flags = queue_lock();
    int result = put(DEMO, on > 2 ? 1U : on, 0);

    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_demo_playing(void)
{
    return demo_playing;
}

void fm1_verbalizer_demo_parts(uint8_t pitch[4], uint8_t level[4])
{
    unsigned i;

    for (i = 0; i < 4; i++) {
        pitch[i] = demo_pitch[i];
        level[i] = demo_level[i];
    }
}

uint32_t fm1_verbalizer_dropped(void)
{
    return dropped;
}

/* Set by the audio interrupt when a block is late; the render then plays
 * mono until the instrument is idle. Both only touched from that interrupt. */
static uint8_t overload, mono, stereo_applied = 1;

FM1_AUDIO_CODE void fm1_verbalizer_overloaded(void)
{
    overload = 1;
}

FM1_AUDIO_CODE void fm1_verbalizer_render(int32_t *output, unsigned frames)
{
    unsigned i;

    if (!started) {
        vb_init(&instrument);
        for (i = 0; i < VB_NUM_POTS; i++)
            instrument.pot[i] = patch[VB_MODE_TSR][i];
        vb_output_init(&output_stage, &instrument);
        started = 1;
    }
    while (queue_out != queue_in) {
        uint32_t slot = queue_out & (QUEUE_SIZE - 1U);
        unsigned a = queue[slot][0], b = queue[slot][1], c = queue[slot][2];

        if (a == SET_KNOB)
            instrument.pot[b & (VB_NUM_POTS - 1U)] = (uint8_t)c;
        else if (a == SET_MODE)
            vb_set_mode(&instrument, (vb_mode)b);
        else if (a == DEMO) {
            if (b)
                vb_demo_start(&instrument, b == 2 ? MONKS_SEVEN : MONKS_HYMN);
            else
                vb_demo_stop(&instrument);
        }
        else if (a == SET_TEMPO)
            instrument.arr.a.tempo = (uint16_t)((b << 7) | c);
        else if (a == SET_SYNC)
            vb_set_sync(&instrument, (arr_sync)b);
        else
            vb_midi(&instrument, (uint8_t)a, (uint8_t)b, (uint8_t)c);
        queue_out = queue_out + 1U;
    }
    if (overload) {
        overload = 0;
        mono = 1;
    } else if (mono && vb_idle(&instrument)) {
        mono = 0;
    }
    /* stereo as the Space page asks, unless an overload has forced mono */
    if (stereo_applied != (mono ? 0U : stereo_wanted)) {
        stereo_applied = mono ? 0U : stereo_wanted;
        vb_set_stereo(&instrument, stereo_applied != 0);
    }
    vb_output_render(&output_stage, output, frames);
    clock_bpm = arr_external(&instrument.arr) && instrument.arr.clk.tick_q8
                ? (uint16_t)arr_bpm(&instrument.arr) : 0;
    demo_playing = vb_demo_playing(&instrument) ? (uint8_t)(instrument.demo.piece + 1) : 0;
    if (demo_playing) {
        /* where each tract is now: the parameter's top byte */
        for (i = 0; i < 4; i++) {
            demo_pitch[i] = (uint8_t)(instrument.voice[i].vt.cur[2] >> 24);
            demo_level[i] = (uint8_t)(instrument.voice[i].vt.cur[1] >> 24);
        }
    }
}
