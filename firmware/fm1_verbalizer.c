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
 * arrangement's tempo (high and low byte) or the clock's sync, change
 * the song playing (SWITCH, as DEMO counts them), or say what is in
 * say_steps (which of the two, and the note). */
enum { SET_KNOB = 1, SET_MODE = 2, DEMO = 3, SET_SYNC = 5, CUE = 6, REC = 7, KEYS = 8, SWITCH = 9,
       SAY = 10 };
enum { DEMO_ARRANGEMENT = 3 };   /* DEMO's argument: play the engine's arrangement */

/* The demo as last rendered, for the screen: 0 silent, 1 the hymn, 2 Seven,
 * 3 an arrangement (demo_playing, below). Written by the audio interrupt. */
static volatile uint8_t demo_pitch[4], demo_level[4];

/* The knobs of each mode, as the tasks see them. Start-up values, until the
 * firmware can store patches: Words at a medium length; trigger "boot",
 * sustain "a" with a little vibrato, release "oh"; and for Formants the
 * vowel "a". The audio interrupt reads this once, when it starts, and
 * arrangement parts that sing keystrokes read the Trigger / Sustain / Release
 * set as they go. */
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

/* The sync setting, as the tasks see them; and the tempo the audio
 * interrupt last played at under MIDI clock, 0 when it did not. */
static uint8_t sync_mode = ARR_SYNC_AUTO;
static volatile uint16_t clock_bpm;

/* The arrangements, as the control task keeps them, and which is chosen.
 * The engine gets a copy through a one-place mailbox: the task fills it
 * when it is empty, the audio interrupt empties it. */
enum { SLOT_SEQUENCE = FM1_VERBALIZER_SONGS, SLOT_TEMPLATE = SLOT_SEQUENCE + FM1_VERBALIZER_SEQUENCES,
       SLOTS = SLOT_TEMPLATE + FM1_VERBALIZER_TEMPLATES };
/* the arrangements, then each sequence's and template's parts, tempo and
 * echo; a template's, and its pattern, are worked out from its settings */
static arrangement songs[SLOTS];
static arr_pattern patterns[FM1_VERBALIZER_SEQUENCES + FM1_VERBALIZER_TEMPLATES];
static song_template templates[FM1_VERBALIZER_TEMPLATES];
static uint8_t songs_ready, song = FM1_SONG_TEMPLATE, slot = SLOT_TEMPLATE, mailed_slot;
static arrangement mail;
static arr_pattern mail_pattern;   /* no bars: an arrangement */
static volatile uint8_t mail_full;
static uint8_t mail_wanted;

/* REC's finished takes, the other way: the audio interrupt copies each
 * into this box as the engine finishes it, and the control task puts it
 * into the arrangement it mailed (and mails that back, so that an edit sent
 * meanwhile cannot have wiped it from the engine's copy). */
static arr_take take_box;
static volatile uint8_t take_part, take_count;
static uint8_t take_seen, engine_takes;

/* Caller holds the lock. */
static int put(unsigned a, unsigned b, unsigned c)
{
    uint32_t at = queue_in & (QUEUE_SIZE - 1U);

    if (queue_in - queue_out >= QUEUE_SIZE) {
        dropped = dropped + 1U;
        return -1;
    }
    queue[at][0] = (uint8_t)a;
    queue[at][1] = (uint8_t)b;
    queue[at][2] = (uint8_t)c;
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

/* Notes played while a sequence is being written: filled with the queue's
 * lock held, emptied by the control task. */
#define EVENTS 16U /* power of two */
static fm1_note_event events[EVENTS];
static volatile uint32_t events_in, events_out;
static volatile uint8_t events_on;

void fm1_verbalizer_note_events(int on)
{
    uint32_t flags;

    if ((on != 0) == events_on)
        return;
    flags = queue_lock();
    events_on = on != 0;
    events_out = events_in;
    queue_unlock(flags);
}

int fm1_verbalizer_next_note(fm1_note_event *out)
{
    if (events_out == events_in)
        return 0;
    *out = events[events_out & (EVENTS - 1U)];
    events_out = events_out + 1U;
    return 1;
}

/* Caller holds the lock. */
static void note_event(unsigned status, unsigned note, unsigned velocity)
{
    fm1_note_event *e = &events[events_in & (EVENTS - 1U)];
    int gp = ((int)note - 20) * 4;      /* as voice.c pitches a key */

    if (events_in - events_out >= EVENTS)
        return;
    e->gp = (uint8_t)(gp < 4 ? 4 : gp > 228 ? 228 : gp);
    e->down = (status & 0xf0U) == 0x90U && velocity;
    e->tick = (int16_t)arr_pattern_tick(&instrument.arr);
    events_in = events_in + 1U;
}

static void template_default(unsigned i)
{
    tpl_default(&templates[i], &songs[SLOT_TEMPLATE + i], (tpl_kind)i);
    tpl_expand(&templates[i], &songs[SLOT_TEMPLATE + i], &patterns[FM1_VERBALIZER_SEQUENCES + i]);
}

/* Sequence i starts as a backing to sing over: template i's first bars. */
static void sequence_default(unsigned i)
{
    tpl_sequence(&songs[SLOT_SEQUENCE + i], &patterns[i], (tpl_kind)i);
}

static void songs_init(void)
{
    unsigned i;

    if (songs_ready)
        return;
    /* nothing saved: ARR 1 the hymn as written, ARR 2-6 examples */
    for (i = 0; i < FM1_VERBALIZER_SONGS; i++)
        arr_example(&songs[i], i);
    for (i = 0; i < FM1_VERBALIZER_SEQUENCES; i++)
        sequence_default(i);
    for (i = 0; i < FM1_VERBALIZER_TEMPLATES; i++)
        template_default(i);
    songs_ready = 1;
    mail_wanted = 1;     /* the engine starts with the hymn as written */
}

void fm1_verbalizer_poll(void)
{
    uint32_t flags;

    songs_init();
    if (take_count != take_seen) {
        flags = queue_lock();
        songs[mailed_slot].take[take_part & (ARR_PARTS - 1U)] = take_box;
        take_seen = take_count;
        queue_unlock(flags);
        mail_wanted = 1;
    }
    if (!mail_wanted || mail_full)
        return;
    flags = queue_lock();
    mail = songs[slot];
    if (slot >= SLOT_SEQUENCE)
        mail_pattern = patterns[slot - SLOT_SEQUENCE];
    else
        mail_pattern.bars = 0;
    mailed_slot = slot;
    mail_full = 1;
    mail_wanted = 0;
    queue_unlock(flags);
}

int fm1_verbalizer_record(int part)
{
    uint32_t flags = queue_lock();
    int result = put(REC, part < 0 || part >= ARR_PARTS ? 0U : (unsigned)part + 1U, 0);

    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_set_key_part(int part)
{
    uint32_t flags = queue_lock();
    int result = put(KEYS, part < 0 || part >= ARR_PARTS ? 0U : (unsigned)part + 1U, 0);

    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_keys_part(void)
{
    return vb_keys_part(&instrument);
}

unsigned fm1_verbalizer_recording(unsigned *part, unsigned *phrase)
{
    const arr_player *pl = &instrument.arr;

    *part = pl->rec_part;
    *phrase = pl->rec.phrase;
    return pl->rec_state;
}

unsigned fm1_verbalizer_takes(unsigned *part, unsigned *phrase)
{
    *part = take_part;
    *phrase = take_box.phrase;
    return take_count;
}

unsigned fm1_verbalizer_song(void)
{
    return song;
}

arr_pattern *fm1_verbalizer_pattern(void)
{
    songs_init();
    return slot >= SLOT_SEQUENCE ? &patterns[slot - SLOT_SEQUENCE] : 0;
}

song_template *fm1_verbalizer_template(void)
{
    songs_init();
    return slot >= SLOT_TEMPLATE ? &templates[slot - SLOT_TEMPLATE] : 0;
}

void fm1_verbalizer_template_reset(void)
{
    if (!fm1_verbalizer_template())
        return;
    template_default(slot - SLOT_TEMPLATE);
    mail_wanted = 1;
    fm1_verbalizer_poll();
}

void fm1_verbalizer_sequence_reset(void)
{
    if (slot < SLOT_SEQUENCE || slot >= SLOT_TEMPLATE)
        return;
    sequence_default(slot - SLOT_SEQUENCE);
    mail_wanted = 1;
    fm1_verbalizer_poll();
}

arrangement *fm1_verbalizer_edit(void)
{
    songs_init();
    return &songs[slot];
}

int fm1_verbalizer_commit(void)
{
    arrangement *a = fm1_verbalizer_edit();
    unsigned i, sevens = 0;

    if (slot >= SLOT_TEMPLATE) {
        tpl_clamp(&templates[slot - SLOT_TEMPLATE]);
        tpl_expand(&templates[slot - SLOT_TEMPLATE], a, &patterns[slot - SLOT_SEQUENCE]);
    }
    arr_clamp(a);
    if (slot >= SLOT_SEQUENCE)
        arr_pattern_clamp(&patterns[slot - SLOT_SEQUENCE]);
    /* the piece, for the ORIGINAL stagger's timing: Seven if all sing it */
    for (i = 0; i < ARR_PARTS; i++)
        sevens += a->part[i].sings == ARR_SEVEN;
    a->piece = sevens == ARR_PARTS ? MONKS_SEVEN : MONKS_HYMN;
    mail_wanted = 1;
    fm1_verbalizer_poll();
    return 0;
}

static volatile uint8_t demo_playing;

/* Where a song is kept: a sequence's, a template's or an arrangement's slot. A demo has
 * none: the last arrangement stays the one edited, or the first if it was
 * another kind of song. */
static unsigned slot_of(unsigned choice)
{
    if (choice < FM1_SONG_TEMPLATE)
        return SLOT_SEQUENCE + choice - FM1_SONG_SEQUENCE;
    if (choice < FM1_SONG_ARRANGEMENT)
        return SLOT_TEMPLATE + choice - FM1_SONG_TEMPLATE;
    if (choice < FM1_SONG_SEVEN)
        return choice - FM1_SONG_ARRANGEMENT;
    return slot < SLOT_SEQUENCE ? slot : 0U;
}

/* What vb_switch and DEMO call a song. */
static unsigned play_of(unsigned choice)
{
    return choice == FM1_SONG_HYMN ? VB_PLAY_HYMN : choice == FM1_SONG_SEVEN ? VB_PLAY_SEVEN
                                                                            : VB_PLAY_ARRANGEMENT;
}

int fm1_verbalizer_set_song(unsigned choice)
{
    if (choice >= FM1_SONG_COUNT)
        return -1;
    if (choice == song)
        return 0;
    song = (uint8_t)choice;
    if (slot != slot_of(choice)) {
        slot = (uint8_t)slot_of(choice);
        (void)fm1_verbalizer_commit();
    }
    if (demo_playing) {
        /* something plays: the new song takes over, on the arrangement's
         * next bar (vb_switch) */
        uint32_t flags = queue_lock();
        int result = put(SWITCH, play_of(choice), 0);

        queue_unlock(flags);
        return result;
    }
    return 0;
}

unsigned fm1_verbalizer_playing(void)
{
    return demo_playing;
}

void fm1_verbalizer_view(fm1_arranger_view *out)
{
    const arr_player *pl = &instrument.arr;
    uint32_t flags = queue_lock();
    unsigned i;

    out->clock = pl->clock;
    out->bpm = (uint16_t)arr_bpm(pl);
    out->running = (uint8_t)(vb_arrange_playing(&instrument) ? 1 : 0);
    out->paused = (uint8_t)(pl->paused || pl->wait);
    out->external = (uint8_t)(arr_external(pl) ? 1 : 0);
    out->rec_state = pl->rec_state;   /* REC */
    out->rec_part = pl->rec_part;
    out->rec_phrase = pl->rec.phrase;
    out->lent = out->takes_on = 0;
    out->loop_tick = (int16_t)(out->running ? arr_pattern_tick(pl) : -1);
    for (i = 0; i < ARR_PARTS; i++) {
        if (pl->v[i].lent)
            out->lent |= (uint8_t)(1U << i);
        if (pl->v[i].take && !pl->pat.bars)
            out->takes_on |= (uint8_t)(1U << i);
        out->slot[i] = pl->v[i].slot;
        out->trail_next[i] = pl->v[i].trail_next;
        vb_copy(out->trail[i], pl->v[i].trail, sizeof out->trail[i]);
    }
    queue_unlock(flags);
}

int fm1_verbalizer_play(void)
{
    uint32_t flags;
    unsigned what;
    int result;

    if (demo_playing)
        what = 0;
    else {
        what = play_of(song);
        fm1_verbalizer_poll();   /* the latest edits first, if there is room */
    }
    flags = queue_lock();
    result = put(DEMO, what, 0);
    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_cue(unsigned phrase)
{
    uint32_t flags = queue_lock();
    int result = put(CUE, phrase, 0);

    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_tempo(void)
{
    return fm1_verbalizer_edit()->tempo;
}

int fm1_verbalizer_set_tempo(unsigned bpm)
{
    if (bpm < ARR_TEMPO_MIN || bpm > ARR_TEMPO_MAX)
        return -1;
    fm1_verbalizer_edit()->tempo = (uint16_t)bpm;
    return fm1_verbalizer_commit();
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

unsigned fm1_verbalizer_mode_knob(unsigned in_mode, unsigned knob)
{
    return in_mode > VB_MODE_FORMANTS ? 0U : patch[in_mode][knob & (VB_NUM_POTS - 1U)];
}

int fm1_verbalizer_set_mode_knob(unsigned in_mode, unsigned knob, unsigned value)
{
    if (in_mode > VB_MODE_FORMANTS || knob >= VB_NUM_POTS || value > 255)
        return -1;
    if (in_mode == mode)
        return fm1_verbalizer_set_knob(knob, value);
    patch[in_mode][knob] = (uint8_t)value;  /* sent when the mode is entered */
    return 0;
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

#define STORE_MAGIC_1 0x31424256U /* "VBB1": 1.0.x, the knobs */
#define STORE_MAGIC_2 0x32424256U /* "VBB2": 1.1.x, and the arranger */
#define STORE_MAGIC_3 0x33424256U /* "VBB3": 1.2 to 1.4, and REC's takes */
#define STORE_MAGIC_4 0x34424256U /* "VBB4": and the sequences; words a knob step of 10 apart
                                     (never released) */
#define STORE_MAGIC_5 0x35424256U /* "VBB5": and two song templates (never released) */
#define STORE_MAGIC_6 0x36424256U /* "VBB6": and four (never released) */
#define STORE_MAGIC   0x37424256U /* "VBB7": and room for eight */

/* Version 1 is the first three fields and its check. Version 2 adds the
 * rest; the arrangements are stored as the engine's struct, so a change to
 * it needs a new version. Version 3's arrangements add the takes at their
 * end, so version 2's are each a 62-byte start of one (offsetof take).
 * Version 4 adds the sequences after them, version 5 two templates,
 * version 6 four, and version 7 room for eight, each with its check after
 * its templates. */
#define V2_SONG_BYTES 62U
/* With a sequence's bars: it has its song's feel (tpl_feel); and it was
 * saved by a build whose sequences start as backings. Without the second an
 * empty one was never written, and becomes its backing. */
#define SEQ_FEEL 0x80U
#define SEQ_KEPT 0x40U
#define STORED_TEMPLATES 8U
#define V5_TEMPLATES 2U
#define V6_TEMPLATES 4U
typedef char templates_fit_the_record[FM1_VERBALIZER_TEMPLATES <= STORED_TEMPLATES ? 1 : -1];
struct stored {
    uint32_t magic;
    uint32_t mode;
    uint8_t patch[3][VB_NUM_POTS];
    uint32_t check_1;
    uint8_t stereo, crackle, sync, song, slot, spare[3];
    arrangement songs[FM1_VERBALIZER_SONGS];
    /* version 3's check is here */
    struct {
        arr_part part[ARR_PARTS];
        uint16_t tempo, knobs;
        uint8_t bars, step[ARR_PARTS][ARR_SEQ_STEPS];
    } sequence[FM1_VERBALIZER_SEQUENCES];
    /* version 4's check is here */
    struct {
        uint16_t tempo;
        uint8_t used;     /* 0: nothing stored for this one */
        uint8_t spare;
        song_template settings;
    } template[STORED_TEMPLATES];
    uint32_t check;
};
typedef char record_fits_its_sector[sizeof(struct stored) <= 4096 ? 1 : -1];

/* `song` in a record: its numbers from before the sequences, which keep. */
enum { STORED_HYMN, STORED_SEVEN, STORED_ARRANGEMENT,
       STORED_SEQUENCE = STORED_ARRANGEMENT + FM1_VERBALIZER_SONGS,
       STORED_TEMPLATE = STORED_SEQUENCE + FM1_VERBALIZER_SEQUENCES };

/* About 3,600 bytes: kept off the control task's stack. */
static struct stored record;

STORE_CODE static uint32_t check_of(const struct stored *r, size_t bytes)
{
    const uint8_t *p = (const uint8_t *)r;
    uint32_t check = STORE_MAGIC_1;
    size_t i;

    for (i = 0; i < bytes; i++)
        check = check * 31U + p[i];
    return check;
}

STORE_CODE static unsigned song_to_store(unsigned s)
{
    return s == FM1_SONG_HYMN ? STORED_HYMN : s == FM1_SONG_SEVEN ? STORED_SEVEN
         : s >= FM1_SONG_ARRANGEMENT ? s - FM1_SONG_ARRANGEMENT + STORED_ARRANGEMENT
         : s >= FM1_SONG_TEMPLATE ? s - FM1_SONG_TEMPLATE + STORED_TEMPLATE
                                     : s - FM1_SONG_SEQUENCE + STORED_SEQUENCE;
}

STORE_CODE static unsigned song_from_store(unsigned s)
{
    return s == STORED_SEVEN ? FM1_SONG_SEVEN
         : s >= STORED_TEMPLATE + FM1_VERBALIZER_TEMPLATES || s < STORED_ARRANGEMENT ? FM1_SONG_HYMN
         : s >= STORED_TEMPLATE ? s - STORED_TEMPLATE + FM1_SONG_TEMPLATE
         : s >= STORED_SEQUENCE ? s - STORED_SEQUENCE + FM1_SONG_SEQUENCE
                                : s - STORED_ARRANGEMENT + FM1_SONG_ARRANGEMENT;
}

STORE_CODE int fm1_verbalizer_load(uint32_t offset)
{
    unsigned i, part;

    if (fm1_flash_read(offset, &record, sizeof record) || record.mode > VB_MODE_FORMANTS)
        return -1;
    if (record.magic == STORE_MAGIC_1) {
        if (record.check_1 != check_of(&record, offsetof(struct stored, check_1)))
            return -1;
    } else if (record.magic == STORE_MAGIC_2 || record.magic == STORE_MAGIC_3 || record.magic == STORE_MAGIC_4 ||
               record.magic == STORE_MAGIC_5 || record.magic == STORE_MAGIC_6) {
        size_t end = record.magic >= STORE_MAGIC_5 ? offsetof(struct stored, template) + sizeof record.template[0] *
                     (record.magic == STORE_MAGIC_5 ? V5_TEMPLATES : V6_TEMPLATES)
                   : record.magic == STORE_MAGIC_4 ? offsetof(struct stored, template)
                   : offsetof(struct stored, songs) + FM1_VERBALIZER_SONGS *
                     (record.magic == STORE_MAGIC_2 ? V2_SONG_BYTES : sizeof(arrangement));
        uint32_t check;

        vb_copy(&check, (const uint8_t *)&record + end, sizeof check);
        if (check != check_of(&record, end))
            return -1;
    } else if (record.magic != STORE_MAGIC ||
               record.check != check_of(&record, offsetof(struct stored, check))) {
        return -1;
    }
    for (i = 0; i < sizeof patch; i++)
        patch[0][i] = record.patch[0][i];
    if (record.magic < STORE_MAGIC_4) {
        /* up to 1.4 a word was 15 of the knob wide */
        uint8_t *word = &patch[VB_MODE_WORDS][VB_POT_WORD];

        *word = VB_WORD_POT(*word / 15U);
    }
    if (record.magic != STORE_MAGIC_1) {
        songs_init();    /* the sequences, where the record has none */
        for (i = 0; i < FM1_VERBALIZER_SONGS; i++) {
            if (record.magic == STORE_MAGIC_2) {
                /* version 2: the arrangements without takes, packed */
                vb_fill(&songs[i], 0, sizeof songs[i]);
                vb_copy(&songs[i], (const uint8_t *)&record + offsetof(struct stored, songs) +
                        i * V2_SONG_BYTES, V2_SONG_BYTES);
            } else {
                songs[i] = record.songs[i];
            }
            arr_clamp(&songs[i]);
        }
        if (record.magic >= STORE_MAGIC_4)
            for (i = 0; i < FM1_VERBALIZER_SEQUENCES; i++) {
                arrangement *a = &songs[SLOT_SEQUENCE + i];
                unsigned bars = record.sequence[i].bars, steps = 0;

                for (part = 0; part < ARR_PARTS * ARR_SEQ_STEPS; part++)
                    steps |= record.sequence[i].step[part / ARR_SEQ_STEPS][part % ARR_SEQ_STEPS];
                if (!steps && !(bars & SEQ_KEPT))
                    continue;
                vb_copy(a->part, record.sequence[i].part, sizeof a->part);
                a->tempo = record.sequence[i].tempo;
                a->knobs = record.sequence[i].knobs;
                vb_fill(&patterns[i], 0, sizeof patterns[i]);
                if (bars & SEQ_FEEL)
                    tpl_feel(&patterns[i], (tpl_kind)i);
                bars &= SEQ_KEPT - 1U;
                patterns[i].bars = (uint8_t)(bars > ARR_SEQ_BARS ? ARR_SEQ_BARS : bars);
                for (part = 0; part < ARR_PARTS; part++)
                    vb_copy(patterns[i].step[part], record.sequence[i].step[part], ARR_SEQ_STEPS);
                arr_clamp(a);
                arr_pattern_clamp(&patterns[i]);
            }
        if (record.magic >= STORE_MAGIC_5)
            for (i = 0; i < (record.magic == STORE_MAGIC_5 ? V5_TEMPLATES : record.magic == STORE_MAGIC_6 ? V6_TEMPLATES
                             : FM1_VERBALIZER_TEMPLATES); i++) {
                arrangement *a = &songs[SLOT_TEMPLATE + i];

                if (!record.template[i].used)
                    continue;
                templates[i] = record.template[i].settings;
                templates[i].kind = (uint8_t)i;
                a->tempo = record.template[i].tempo;
                tpl_clamp(&templates[i]);
                tpl_expand(&templates[i], a, &patterns[FM1_VERBALIZER_SEQUENCES + i]);
                arr_clamp(a);
            }
        song = (uint8_t)song_from_store(record.song);
        slot = record.slot < FM1_VERBALIZER_SONGS ? record.slot : 0;
        slot = (uint8_t)slot_of(song);
        (void)fm1_verbalizer_commit();
        (void)fm1_verbalizer_set_stereo(record.stereo);
        (void)fm1_verbalizer_set_crackle(record.crackle);
        (void)fm1_verbalizer_set_sync(record.sync <= ARR_SYNC_EXT ? record.sync : ARR_SYNC_AUTO);
    }
    return enter(record.mode);
}

STORE_CODE int fm1_verbalizer_save(uint32_t offset, int replace)
{
    const uint8_t *sector = fm1_flash_map(offset, FM1_FLASH_SECTOR_BYTES);
    unsigned i, part;

    if (!sector || fm1_flash_read(offset, &record, sizeof record))
        return -1;
    /* Only ever erase a blank sector or an earlier record, unless the
     * player has chosen to replace what is there. */
    if (record.magic != STORE_MAGIC && record.magic != STORE_MAGIC_6 && record.magic != STORE_MAGIC_5 &&
        record.magic != STORE_MAGIC_4 && record.magic != STORE_MAGIC_3 &&
        record.magic != STORE_MAGIC_2 && record.magic != STORE_MAGIC_1 && !replace)
        for (i = 0; i < FM1_FLASH_SECTOR_BYTES; i++)
            if (sector[i] != 0xff)
                return FM1_VERBALIZER_SECTOR_IN_USE;
    vb_fill(&record, 0, sizeof record);
    record.magic = STORE_MAGIC;
    record.mode = mode;
    for (i = 0; i < sizeof patch; i++)
        record.patch[0][i] = patch[0][i];
    record.check_1 = check_of(&record, offsetof(struct stored, check_1));
    record.stereo = stereo_wanted;
    record.crackle = crackle_on;
    record.sync = sync_mode;
    record.song = (uint8_t)song_to_store(song);
    record.slot = slot < FM1_VERBALIZER_SONGS ? slot : 0;
    songs_init();
    for (i = 0; i < FM1_VERBALIZER_SONGS; i++)
        record.songs[i] = songs[i];
    for (i = 0; i < FM1_VERBALIZER_SEQUENCES; i++) {
        const arrangement *a = &songs[SLOT_SEQUENCE + i];

        vb_copy(record.sequence[i].part, a->part, sizeof a->part);
        record.sequence[i].tempo = a->tempo;
        record.sequence[i].knobs = a->knobs;
        record.sequence[i].bars = (uint8_t)(patterns[i].bars | SEQ_KEPT | (patterns[i].lift[0] ? SEQ_FEEL : 0U));
        for (part = 0; part < ARR_PARTS; part++)
            vb_copy(record.sequence[i].step[part], patterns[i].step[part], ARR_SEQ_STEPS);
    }
    for (i = 0; i < FM1_VERBALIZER_TEMPLATES; i++) {
        record.template[i].used = 1;
        record.template[i].tempo = songs[SLOT_TEMPLATE + i].tempo;
        record.template[i].settings = templates[i];
    }
    record.check = check_of(&record, offsetof(struct stored, check));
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
    if (!result && events_on && message[0] < 0xa0 && bytes == 3)
        note_event(message[0], message[1] & 127U, message[2]);
    queue_unlock(flags);
    return result;
}

/* Two sets of steps, so that new speech never writes over what is being said.
 * One is written only while no request waits: the interrupt is then done with
 * it, since the last request it took moved it to the other. */
static uint8_t say_steps[2][FM1_VERBALIZER_SAY_STEPS * VB_SAY_STEP];
static volatile uint16_t say_count;
static volatile uint8_t say_waiting;
static uint8_t say_next;

int fm1_verbalizer_say(const uint8_t *steps, size_t count, unsigned note)
{
    uint32_t flags;
    int result;

    if (count > FM1_VERBALIZER_SAY_STEPS || say_waiting)
        return -1;
    vb_copy(say_steps[say_next], steps, count * VB_SAY_STEP);
    say_count = (uint16_t)count;
    flags = queue_lock();
    result = put(SAY, say_next, (uint8_t)note);
    if (!result) {
        say_waiting = 1;
        say_next ^= 1U;
    }
    queue_unlock(flags);
    return result;
}

int fm1_verbalizer_demo(unsigned on)
{
    uint32_t flags = queue_lock();
    int result = put(DEMO, on > DEMO_ARRANGEMENT ? 1U : on, 0);

    queue_unlock(flags);
    return result;
}

unsigned fm1_verbalizer_demo_playing(void)
{
    return demo_playing < DEMO_ARRANGEMENT ? demo_playing : 0U;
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
        /* arrangement parts that sing keystrokes sing the Trigger / Sustain /
         * Release knobs, whatever page is showing; each is a byte the
         * control task writes whole */
        instrument.arr.tsr_pot = patch[VB_MODE_TSR];
        /* the FORMANT phoneme sings the Formants pages' knobs, likewise */
        vb_set_formant_pot(&instrument, patch[VB_MODE_FORMANTS]);
        vb_output_init(&output_stage, &instrument);
        started = 1;
    }
    if (mail_full) {
        /* the arrangement the control task chose or edited */
        instrument.arr.a = mail;
        instrument.arr.pat = mail_pattern;
        mail_full = 0;
    }
    while (queue_out != queue_in) {
        uint32_t at = queue_out & (QUEUE_SIZE - 1U);
        unsigned a = queue[at][0], b = queue[at][1], c = queue[at][2];

        if (a == SET_KNOB)
            instrument.pot[b & (VB_NUM_POTS - 1U)] = (uint8_t)c;
        else if (a == SET_MODE)
            vb_set_mode(&instrument, (vb_mode)b);
        else if (a == DEMO) {
            if (b == DEMO_ARRANGEMENT)
                vb_arrange_start(&instrument, &instrument.arr.a);
            else if (b)
                vb_demo_start(&instrument, b == 2 ? MONKS_SEVEN : MONKS_HYMN);
            else
                vb_demo_stop(&instrument);
        }
        else if (a == CUE)
            arr_cue(&instrument.arr, b);
        else if (a == REC)
            arr_record(&instrument.arr, (int)b - 1);
        else if (a == KEYS)
            vb_set_key_part(&instrument, (int)b - 1);
        else if (a == SWITCH)
            vb_switch(&instrument, b);
        else if (a == SAY) {
            vb_say(&instrument, say_steps[b], say_count, (int)c - VB_MIDI_OFFSET);
            say_waiting = 0;
        }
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
    if (instrument.arr.takes != engine_takes) {
        /* REC finished a take in this block */
        engine_takes = instrument.arr.takes;
        take_box = instrument.arr.a.take[instrument.arr.rec_part];
        take_part = instrument.arr.rec_part;
        take_count = (uint8_t)(take_count + 1U);
    }
    clock_bpm = arr_external(&instrument.arr) && instrument.arr.clk.tick_q8
                ? (uint16_t)arr_bpm(&instrument.arr) : 0;
    demo_playing = vb_demo_playing(&instrument) ? (uint8_t)(instrument.demo.piece + 1)
                 : vb_arrange_playing(&instrument) && !instrument.arr.paused ? DEMO_ARRANGEMENT : 0;
    if (demo_playing) {
        /* where each tract is now: the parameter's top byte */
        for (i = 0; i < 4; i++) {
            demo_pitch[i] = (uint8_t)(instrument.voice[i].vt.cur[2] >> 24);
            demo_level[i] = (uint8_t)(instrument.voice[i].vt.cur[1] >> 24);
        }
    }
}
