/*
 * verbalize: play a score through the whole instrument and write a WAV file.
 *
 *   verbalize score.txt out.wav [44100]
 *
 * With 44100 the audio goes through the FM-1 output stage (the resampler and
 * 24-bit conversion the firmware will use) and the file is written at
 * 44.1 kHz. Otherwise it is the engine's own 20 kHz.
 *
 * Score format, one command per line, '#' starts a comment:
 *
 *   mode words|tsr|formants   select the play mode
 *   crackle on|off            wrap on overflow like the original (default off)
 *   stereo on|off             through the spatializer (default on), or mono
 *   pot <index> <value>       set one knob (index 0..15, value 0..255)
 *   pots <v0> <v1> ...        set knobs 0, 1, ... in order
 *   on <note> [velocity]      MIDI note on  (20..83), velocity 1..127
 *   off <note>                MIDI note off
 *   pedal on|off              sustain pedal
 *   bend <value>              pitch bend, -8192..8191 for -2..+2 semitones
 *   wait <ms>                 let time pass
 *   say <note> <hex>          speech (vb_say): the steps' bytes in hexadecimal
 *   monks [seven|off]         start the singing monks (the hymn, or Seven), or stop them
 *
 * The arranger (engine/arrange.h). These edit the instrument's arrangement,
 * the hymn as written until changed, which plays from `arrange` or MIDI
 * start; edits reach it while it plays (piece and stagger at its next start):
 *
 *   piece hymn|seven          start again from that piece as written
 *   arrange [off]             play the arrangement from the start, or stop it
 *   tempo <bpm>               20..300
 *   sing <part> vowel|seven   what a part sings; parts are 1..4 or bass,
 *                             tenor, alto, soprano
 *   sing <part> word <n>      Words mode's word n (0 "blah", 1 "yeah" ...) on every note
 *   sing <part> tsr           a keystroke on the knobs as they are (set them
 *                             in Trigger / Sustain / Release mode)
 *   mute <part> on|off        silence a part (it keeps its place)
 *   solo <part> on|off        any solo silences the parts without one
 *   transpose <part> <n>      semitones, -24..24
 *   level <part> <n>          0..255 (255 as written)
 *   pan <part> <n>            0 left .. 65535 right
 *   chain <phrase> ...        the phrases (1..4) to play, in order, up to 16
 *   loop <from> <to>|off      repeat chain slots <from>..<to> (1-based) until stopped
 *   fermata <hold> <rest>     beats a held note sounds (1..8) and rests (0..4)
 *   stagger off|original|canon [beats]
 *   echo <knobs>              the spatializer's knobs word (0x1B0 the demos')
 *
 * Song templates (engine/song_template.h), played by `arrange` as well:
 *
 *   template shanty|lounge|chip|folk|weave  the template as written, in place of the piece
 *   template <setting> <n>    key 0..11 (C..B), chords 0..5, groove 0..4,
 *                             lead 0..4 (off, three lyrics, one word),
 *                             balance -10..10, echo 0..7,
 *                             backing or word: Words mode's word n for the
 *                             backing voices, or for the lead with lead 4
 *
 * MIDI clock and transport, as if from a DAW:
 *
 *   sync auto|int|ext         follow MIDI clock when it comes (default), never, or only
 *   midi start|stop|continue  FA, FC, FB
 *   position <sixteenths>     F2 song position
 *   clock <bpm> <ms> [jitter] let <ms> pass while sending F8 at <bpm>, each up to
 *                             [jitter] ms late (default 0)
 *
 * When the score ends, all keys are released and the tail is rendered,
 * including the echo if knob 12 has one, and the monks or the arrangement
 * sing to the end (an arrangement that loops: two minutes at most). Output is 16-bit stereo.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hostlib.h"
#include "resampler.h"
#include "song_template.h"
#include "verbalizer.h"

/* set when writing at the FM-1's rate */
static vb_output *fm1_output;


static int part_of(const char *s)
{
    static const char *const names[ARR_PARTS] = { "bass", "tenor", "alto", "soprano" };
    int i;

    for (i = 0; s && i < ARR_PARTS; i++) {
        if (strcmp(s, names[i]) == 0)
            return i;
    }
    i = s ? (int)strtol(s, NULL, 10) : 0;
    return i >= 1 && i <= ARR_PARTS ? i - 1 : -1;
}

static int on_off(const char *s)
{
    if (s && strcmp(s, "on") == 0)
        return 1;
    if (s && strcmp(s, "off") == 0)
        return 0;
    return -1;
}

static bool render(verbalizer *vb, samples *out, size_t n);

/* Let `ms` pass while sending MIDI clock at `bpm`, each F8 up to `jitter`
 * ms late, never out of order. */
static bool clock_for(verbalizer *vb, samples *out, double bpm, long ms, double jitter)
{
    static double due = 0, ideal = 0;
    static uint32_t rng = 1;
    double now = 0, end = (double)ms * VB_SAMPLE_RATE / 1000, period;

    if (bpm < 1 || bpm > 1000 || ms < 0 || jitter < 0)
        return false;
    period = VB_SAMPLE_RATE * 60.0 / (bpm * 24);
    ideal = due = 0;
    while (now < end) {
        double until = due < end ? due : end;
        size_t n = (size_t)(until - now + 0.5);

        if (n && !render(vb, out, n))
            return false;
        now += (double)n;
        if (due <= now + 0.5 && due < end) {
            vb_midi(vb, 0xF8, 0, 0);
            ideal += period;
            rng = rng * 1664525u + 1013904223u;
            due = ideal + jitter * VB_SAMPLE_RATE / 1000 * (rng >> 8) / 16777216.0;
            if (due < now + 1)
                due = now + 1;
        } else if (!n) {
            break;
        }
    }
    return true;
}

/* `template shanty`, `lounge`, `chip`, `folk` or `weave`, or one of the template's settings. */
static bool template_line(verbalizer *vb, const char *name, long n, bool have_n)
{
    static song_template t;
    arrangement a = vb->arr.a;

    if (strcmp(name, "shanty") == 0) {
        tpl_default(&t, &a, TPL_SHANTY);
    } else if (strcmp(name, "lounge") == 0) {
        tpl_default(&t, &a, TPL_LOUNGE);
    } else if (strcmp(name, "chip") == 0) {
        tpl_default(&t, &a, TPL_CHIP);
    } else if (strcmp(name, "folk") == 0) {
        tpl_default(&t, &a, TPL_FOLK);
    } else if (strcmp(name, "weave") == 0) {
        tpl_default(&t, &a, TPL_WEAVE);
    } else if (!have_n || !vb->arr.pat.bars) {
        return false;
    } else if (strcmp(name, "key") == 0) {
        t.key = (uint8_t)n;
    } else if (strcmp(name, "chords") == 0) {
        t.chords = (uint8_t)n;
    } else if (strcmp(name, "groove") == 0) {
        t.groove = (uint8_t)n;
    } else if (strcmp(name, "lead") == 0) {
        t.lead = (uint8_t)n;
    } else if (strcmp(name, "balance") == 0) {
        t.balance = (int8_t)n;
    } else if (strcmp(name, "echo") == 0) {
        t.echo = (uint8_t)n;
    } else if (strcmp(name, "backing") == 0) {
        t.voice[0].sings = ARR_WORD;
        t.voice[0].word = (uint8_t)n;
    } else if (strcmp(name, "word") == 0) {
        t.voice[1].word = (uint8_t)n;
    } else {
        return false;
    }
    tpl_clamp(&t);
    tpl_expand(&t, &a, &vb->arr.pat);
    vb->arr.a = a;
    return true;
}

/* An edit to the arrangement, or the clock and transport. */
static bool arrange_line(verbalizer *vb, samples *out, const char *cmd, char *arg)
{
    arrangement arr = vb->arr.a;
    char *arg2 = strtok(NULL, " \t");
    int part = part_of(arg), v;
    long n = arg2 ? strtol(arg2, NULL, 0) : 0;

    if (strcmp(cmd, "sync") == 0) {
        if (strcmp(arg, "auto") == 0)
            vb_set_sync(vb, ARR_SYNC_AUTO);
        else if (strcmp(arg, "int") == 0)
            vb_set_sync(vb, ARR_SYNC_INT);
        else if (strcmp(arg, "ext") == 0)
            vb_set_sync(vb, ARR_SYNC_EXT);
        else
            return false;
        return true;
    }
    if (strcmp(cmd, "midi") == 0) {
        if (strcmp(arg, "start") == 0)
            vb_midi(vb, 0xFA, 0, 0);
        else if (strcmp(arg, "stop") == 0)
            vb_midi(vb, 0xFC, 0, 0);
        else if (strcmp(arg, "continue") == 0)
            vb_midi(vb, 0xFB, 0, 0);
        else
            return false;
        return true;
    }
    if (strcmp(cmd, "position") == 0) {
        long p = strtol(arg, NULL, 10);

        if (p < 0 || p > 16383)
            return false;
        vb_midi(vb, 0xF2, (uint8_t)(p & 127), (uint8_t)(p >> 7));
        return true;
    }
    if (strcmp(cmd, "clock") == 0) {
        char *jitter = strtok(NULL, " \t");

        if (!arg2)
            return false;
        return clock_for(vb, out, strtod(arg, NULL), n, jitter ? strtod(jitter, NULL) : 0);
    }
    if (strcmp(cmd, "template") == 0)
        return template_line(vb, arg, n, arg2 != NULL);
    if (strcmp(cmd, "arrange") == 0) {
        if (*arg == '\0')
            vb_arrange_start(vb, &vb->arr.a);
        else if (strcmp(arg, "off") == 0)
            vb_arrange_stop(vb);
        else
            return false;
        return true;
    }
    if (strcmp(cmd, "piece") == 0) {
        if (strcmp(arg, "hymn") == 0)
            arr_default(&arr, MONKS_HYMN);
        else if (strcmp(arg, "seven") == 0)
            arr_default(&arr, MONKS_SEVEN);
        else
            return false;
    } else if (strcmp(cmd, "tempo") == 0) {
        arr.tempo = (uint16_t)strtol(arg, NULL, 10);
    } else if (strcmp(cmd, "sing") == 0) {
        if (part < 0 || !arg2)
            return false;
        if (strcmp(arg2, "vowel") == 0)
            arr.part[part].sings = ARR_VOWEL;
        else if (strcmp(arg2, "seven") == 0)
            arr.part[part].sings = ARR_SEVEN;
        else if (strcmp(arg2, "tsr") == 0)
            arr.part[part].sings = ARR_TSR;
        else if (strcmp(arg2, "word") == 0) {
            char *w = strtok(NULL, " \t");
            long n = w ? strtol(w, NULL, 10) : -1;

            if (n < 0 || n >= VB_WORDS)
                return false;
            arr.part[part].sings = ARR_WORD;
            arr.part[part].word = (uint8_t)n;
        } else
            return false;
    } else if (strcmp(cmd, "mute") == 0 || strcmp(cmd, "solo") == 0) {
        v = on_off(arg2);
        if (part < 0 || v < 0)
            return false;
        if (cmd[0] == 'm')
            arr.part[part].mute = (uint8_t)v;
        else
            arr.part[part].solo = (uint8_t)v;
    } else if (strcmp(cmd, "transpose") == 0) {
        if (part < 0 || !arg2)
            return false;
        arr.part[part].transpose = (int8_t)(n < -24 ? -24 : n > 24 ? 24 : n);
    } else if (strcmp(cmd, "level") == 0) {
        if (part < 0 || !arg2 || n < 0 || n > 255)
            return false;
        arr.part[part].level = (uint8_t)n;
    } else if (strcmp(cmd, "pan") == 0) {
        if (part < 0 || !arg2 || n < 0 || n > 0xFFFF)
            return false;
        arr.part[part].angle = (uint16_t)n;
    } else if (strcmp(cmd, "chain") == 0) {
        int i = 0;

        for (; arg; arg = i == 1 ? arg2 : strtok(NULL, " \t")) {
            long ph = strtol(arg, NULL, 10);

            if (i >= ARR_CHAIN || ph < 1 || ph > ARR_PHRASES)
                return false;
            arr.chain[i++] = (uint8_t)(ph - 1);
        }
        arr.chain_length = (uint8_t)i;
        arr.loop_end = ARR_NO_LOOP;
    } else if (strcmp(cmd, "loop") == 0) {
        if (strcmp(arg, "off") == 0) {
            arr.loop_end = ARR_NO_LOOP;
        } else {
            long from = strtol(arg, NULL, 10);

            if (!arg2 || from < 1 || n < from || n > arr.chain_length)
                return false;
            arr.loop_start = (uint8_t)(from - 1);
            arr.loop_end = (uint8_t)(n - 1);
        }
    } else if (strcmp(cmd, "fermata") == 0) {
        if (!arg2)
            return false;
        arr.fermata_hold = (uint8_t)strtol(arg, NULL, 10);
        arr.fermata_rest = (uint8_t)n;
    } else if (strcmp(cmd, "stagger") == 0) {
        if (strcmp(arg, "off") == 0)
            arr.stagger = ARR_STAGGER_OFF;
        else if (strcmp(arg, "original") == 0)
            arr.stagger = ARR_STAGGER_ORIGINAL;
        else if (strcmp(arg, "canon") == 0) {
            arr.stagger = ARR_STAGGER_CANON;
            if (arg2)
                arr.canon_beats = (uint8_t)n;
        } else
            return false;
    } else if (strcmp(cmd, "echo") == 0) {
        arr.knobs = (uint16_t)strtol(arg, NULL, 0);
    } else {
        return false;
    }
    arr_clamp(&arr);
    vb->arr.a = arr;
    return true;
}

/* Render `n` samples of engine time (20 kHz), as interleaved stereo. */
static bool render(verbalizer *vb, samples *out, size_t n)
{
    int32_t *dst;

    if (!fm1_output) {
        while (n) {
            int32_t left[256], right[256];
            size_t c = n < 256 ? n : 256, i;

            dst = samples_reserve(out, 2 * c);
            if (!dst)
                return false;
            vb_render_stereo(vb, left, right, c);
            for (i = 0; i < c; i++) {
                dst[2 * i] = left[i];
                dst[2 * i + 1] = right[i];
            }
            samples_commit(out, 2 * c);
            n -= c;
        }
        return true;
    }
    /* the same stretch of time in FM-1 blocks: 441 output frames per 200 */
    n = n * RS_UP / RS_DOWN;
    while (n) {
        int32_t pcm[2 * VB_OUTPUT_MAX_FRAMES];
        size_t frames = n < VB_OUTPUT_MAX_FRAMES ? n : VB_OUTPUT_MAX_FRAMES;
        size_t i;

        dst = samples_reserve(out, 2 * frames);
        if (!dst)
            return false;
        vb_output_render(fm1_output, pcm, frames);
        for (i = 0; i < 2 * frames; i++)
            dst[i] = (int32_t)((uint32_t)pcm[i] << 8); /* Q23 back to 32 bits */
        samples_commit(out, 2 * frames);
        n -= frames;
    }
    return true;
}

static bool play_line(verbalizer *vb, samples *out, char *line)
{
    char *cmd, *arg;

    line[strcspn(line, "#\r\n")] = '\0';
    cmd = strtok(line, " \t");
    if (!cmd)
        return true;
    arg = strtok(NULL, " \t");
    if (!arg && (strcmp(cmd, "monks") == 0 || strcmp(cmd, "arrange") == 0))
        arg = "";
    if (!arg)
        return false;

    if (strcmp(cmd, "mode") == 0) {
        if (strcmp(arg, "words") == 0)
            vb_set_mode(vb, VB_MODE_WORDS);
        else if (strcmp(arg, "tsr") == 0)
            vb_set_mode(vb, VB_MODE_TSR);
        else if (strcmp(arg, "formants") == 0)
            vb_set_mode(vb, VB_MODE_FORMANTS);
        else
            return false;
        return true;
    }
    if (strcmp(cmd, "say") == 0) {
        static uint8_t steps[1200];
        char *hex = strtok(NULL, " \t\r\n"), two[3] = "", *end;
        unsigned n = 0;

        for (; hex && hex[0] && hex[1] && n < sizeof steps; hex += 2) {
            two[0] = hex[0];
            two[1] = hex[1];
            steps[n++] = (uint8_t)strtol(two, &end, 16);
            if (*end)
                return false;
        }
        if (!hex || *hex || !n || n % VB_SAY_STEP)
            return false;
        vb_say(vb, steps, n / VB_SAY_STEP, (int)strtol(arg, NULL, 10) - VB_MIDI_OFFSET);
        return true;
    }
    if (strcmp(cmd, "crackle") == 0) {
        if (strcmp(arg, "on") != 0 && strcmp(arg, "off") != 0)
            return false;
        vb_set_crackle(vb, strcmp(arg, "on") == 0);
        return true;
    }
    if (strcmp(cmd, "stereo") == 0) {
        if (strcmp(arg, "on") != 0 && strcmp(arg, "off") != 0)
            return false;
        vb_set_stereo(vb, strcmp(arg, "on") == 0);
        return true;
    }
    if (strcmp(cmd, "pot") == 0) {
        long index = strtol(arg, NULL, 10);
        char *value = strtok(NULL, " \t");

        if (!value || index < 0 || index >= VB_NUM_POTS)
            return false;
        vb->pot[index] = (uint8_t)strtol(value, NULL, 10);
        return true;
    }
    if (strcmp(cmd, "pots") == 0) {
        int i;

        for (i = 0; arg; i++, arg = strtok(NULL, " \t")) {
            if (i >= VB_NUM_POTS)
                return false;
            vb->pot[i] = (uint8_t)strtol(arg, NULL, 10);
        }
        return true;
    }
    if (strcmp(cmd, "on") == 0) {
        char *velocity = strtok(NULL, " \t");

        return vb_note_on_velocity(vb, (int)strtol(arg, NULL, 10),
                                   velocity ? (int)strtol(velocity, NULL, 10) : 127);
    }
    if (strcmp(cmd, "pedal") == 0) {
        if (strcmp(arg, "on") != 0 && strcmp(arg, "off") != 0)
            return false;
        vb_set_pedal(vb, strcmp(arg, "on") == 0);
        return true;
    }
    if (strcmp(cmd, "bend") == 0) {
        vb_set_pitch_bend(vb, (int)strtol(arg, NULL, 10));
        return true;
    }
    if (strcmp(cmd, "off") == 0)
        return vb_note_off(vb, (int)strtol(arg, NULL, 10));
    if (strcmp(cmd, "monks") == 0) {
        if (*arg == '\0')
            vb_demo_start(vb, MONKS_HYMN);
        else if (strcmp(arg, "seven") == 0)
            vb_demo_start(vb, MONKS_SEVEN);
        else if (strcmp(arg, "off") == 0)
            vb_demo_stop(vb);
        else
            return false;
        return true;
    }
    if (strcmp(cmd, "wait") == 0) {
        long ms = strtol(arg, NULL, 10);

        if (ms < 0 || ms > 600000)
            return false;
        return render(vb, out, (size_t)ms * VB_SAMPLE_RATE / 1000);
    }
    return arrange_line(vb, out, cmd, arg);
}

int main(int argc, char **argv)
{
    static verbalizer vb;
    static vb_output output;
    unsigned rate = VB_SAMPLE_RATE;
    samples out = { 0 };
    char line[512];
    FILE *f;
    int lineno = 0;
    int guard;

    if (argc != 3 && !(argc == 4 && strcmp(argv[3], "44100") == 0)) {
        fprintf(stderr, "usage: verbalize score.txt out.wav [44100]\n");
        return 2;
    }
    f = fopen(argv[1], "r");
    if (!f) {
        fprintf(stderr, "%s: cannot open\n", argv[1]);
        return 1;
    }
    vb_init(&vb);
    if (argc == 4) {
        vb_output_init(&output, &vb);
        fm1_output = &output;
        rate = RS_OUT_RATE;
    }
    while (fgets(line, sizeof line, f)) {
        lineno++;
        if (!play_line(&vb, &out, line)) {
            fprintf(stderr, "%s:%d: bad command\n", argv[1], lineno);
            fclose(f);
            return 1;
        }
    }
    fclose(f);

    /* release everything, let the voices (or the monks) finish, 2 minutes at
     * most, then ring out */
    vb_all_keys_up(&vb);
    for (guard = 0; guard < 12000; guard++) {
        if (!render(&vb, &out, VB_SAMPLE_RATE / 100))
            return 1;
        if (vb_idle(&vb))
            break;
    }
    /* a quarter of a second, or four seconds for an echo to die away */
    if (!render(&vb, &out, vb.stereo && (vb_echo_preset(vb.pot[VB_POT_SPACE]) > 0 ||
                                         vb.space.knobs)
                               ? 4 * VB_SAMPLE_RATE : VB_SAMPLE_RATE / 4))
        return 1;

    if (!wav_write_channels(argv[2], &out, rate, 2)) {
        fprintf(stderr, "%s: cannot write\n", argv[2]);
        return 1;
    }
    printf("%s: %.2f s at %u Hz, stereo\n", argv[2], (double)out.count / 2 / rate, rate);
    samples_free(&out);
    return 0;
}
