#include "hostlib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "spatializer.h"
#include "vocal_tract.h"

int32_t *samples_reserve(samples *s, size_t extra)
{
    if (s->count + extra > s->capacity) {
        size_t cap = s->capacity ? s->capacity * 2 : 4096;
        int32_t *data;

        while (cap < s->count + extra)
            cap *= 2;
        data = (int32_t *)realloc(s->data, cap * sizeof *data);
        if (!data)
            return NULL;
        s->data = data;
        s->capacity = cap;
    }
    return s->data + s->count;
}

void samples_commit(samples *s, size_t written)
{
    s->count += written;
}

void samples_free(samples *s)
{
    free(s->data);
    memset(s, 0, sizeof *s);
}

uint64_t samples_hash(const samples *s)
{
    uint64_t h = 0xCBF29CE484222325ull;
    size_t i;
    int b;

    for (i = 0; i < s->count; i++) {
        uint32_t v = (uint32_t)s->data[i];

        for (b = 0; b < 4; b++) {
            h = (h ^ (v & 0xFF)) * 0x100000001B3ull;
            v >>= 8;
        }
    }
    return h;
}

static void put_le(FILE *f, uint32_t v, int bytes)
{
    while (bytes--) {
        fputc((int)(v & 0xFF), f);
        v >>= 8;
    }
}

bool wav_write(const char *path, const samples *s, unsigned sample_rate)
{
    return wav_write_channels(path, s, sample_rate, 1);
}

bool wav_write_channels(const char *path, const samples *s, unsigned sample_rate,
                        unsigned channels)
{
    FILE *f = fopen(path, "wb");
    uint32_t data_bytes = (uint32_t)(s->count * 2);
    size_t i;
    bool ok;

    if (!f)
        return false;
    fputs("RIFF", f);
    put_le(f, 36 + data_bytes, 4);
    fputs("WAVEfmt ", f);
    put_le(f, 16, 4);              /* fmt chunk size */
    put_le(f, 1, 2);               /* PCM */
    put_le(f, channels, 2);
    put_le(f, sample_rate, 4);
    put_le(f, sample_rate * 2 * channels, 4); /* bytes per second */
    put_le(f, 2 * channels, 2);               /* block align */
    put_le(f, 16, 2);              /* bits per sample */
    fputs("data", f);
    put_le(f, data_bytes, 4);
    for (i = 0; i < s->count; i++)
        put_le(f, (uint32_t)s->data[i] >> 16, 2);
    ok = !ferror(f);
    return fclose(f) == 0 && ok;
}

/* ---- .vts scripts ------------------------------------------------------- */

static bool render(vocal_tract *vt, samples *out, size_t n)
{
    int32_t *dst = samples_reserve(out, n);

    if (!dst)
        return false;
    vt_render(vt, dst, n);
    samples_commit(out, n);
    return true;
}

static bool set_param(vt_params *p, const char *name, long value)
{
    static const char *const names[VT_NUM_PARAMS] = {
        "aa", "ga", "gp", "vp", "vr", "f1", "f2", "f3", "f4", "na", "nf", "fa", "ff"
    };
    int i;

    for (i = 0; i < VT_NUM_PARAMS; i++) {
        if (strcmp(name, names[i]) == 0) {
            ((uint8_t *)p)[i] = (uint8_t)value;
            return true;
        }
    }
    return false;
}

bool vts_play(const char *path, samples *out, char *err, size_t err_size)
{
    FILE *f = fopen(path, "r");
    vocal_tract vt;
    vt_params p;
    char line[512];
    int lineno = 0;
    bool ok = true;

    if (!f) {
        snprintf(err, err_size, "%s: cannot open", path);
        return false;
    }
    vt_init(&vt);
    memset(&p, 0, sizeof p);

    while (ok && fgets(line, sizeof line, f)) {
        char *cmd, *arg;

        lineno++;
        line[strcspn(line, "#\r\n")] = '\0';
        cmd = strtok(line, " \t");
        if (!cmd)
            continue;
        arg = strtok(NULL, " \t");

        if (strcmp(cmd, "set") == 0) {
            for (; ok && arg; arg = strtok(NULL, " \t")) {
                char *eq = strchr(arg, '=');

                if (!eq) {
                    ok = false;
                    break;
                }
                *eq = '\0';
                ok = set_param(&p, arg, strtol(eq + 1, NULL, 10));
            }
        } else if (!arg) {
            ok = false;
        } else if (strcmp(cmd, "go") == 0) {
            /* the original's go() blocked while all eight buffers were in use */
            while (ok && vt_full(&vt))
                ok = render(&vt, out, 1);
            if (ok)
                vt_go(&vt, &p, (uint32_t)strtoul(arg, NULL, 10));
        } else if (strcmp(cmd, "run") == 0) {
            ok = render(&vt, out, (size_t)strtoul(arg, NULL, 10));
        } else if (strcmp(cmd, "pace") == 0) {
            vt_set_pace(&vt, (unsigned)strtoul(arg, NULL, 10));
        } else if (strcmp(cmd, "atten") == 0) {
            vt_set_attenuation(&vt, (unsigned)strtoul(arg, NULL, 10));
        } else {
            ok = false;
        }
    }
    fclose(f);
    if (!ok)
        snprintf(err, err_size, "%s:%d: bad command", path, lineno);
    return ok;
}

/* ---- .vss spatializer scripts ------------------------------------------- */

/* The integer test signals of tools/pasm_ref.py's Generator. */
typedef struct {
    int      kind;  /* 0 off, 1 saw, 2 noise */
    uint32_t state;
    uint32_t inc;
    unsigned shift;
} vss_input;

static int32_t vss_next(vss_input *g)
{
    uint32_t v;

    if (g->kind == 1) {
        v = g->state;
        g->state += g->inc;
    } else if (g->kind == 2) {
        v = g->state;
        v ^= v << 13;
        v ^= v >> 17;
        v ^= v << 5;
        g->state = v;
    } else {
        return 0;
    }
    return (int32_t)v >> g->shift;
}

/* A number as Python's int(text, 0) reads it: decimal, 0x... or 0b... */
static bool vss_number(const char *text, unsigned long *value)
{
    char *end;

    if (!text)
        return false;
    if (text[0] == '0' && (text[1] == 'b' || text[1] == 'B'))
        *value = strtoul(text + 2, &end, 2);
    else
        *value = strtoul(text, &end, 0);
    return *end == '\0' && end != text;
}

bool vss_play(const char *path, samples *out, char *err, size_t err_size)
{
    static uint16_t buffer[2 * SP_SIZE_MAX];
    FILE *f = fopen(path, "r");
    spatializer sp;
    vss_input inputs[SP_INPUTS];
    unsigned long size = SP_SIZE_MAX, a, b, c;
    bool started = false, ok = true;
    char line[512];
    int lineno = 0;

    if (!f) {
        snprintf(err, err_size, "%s: cannot open", path);
        return false;
    }
    memset(inputs, 0, sizeof inputs);

    while (ok && fgets(line, sizeof line, f)) {
        char *cmd, *arg1, *arg2, *arg3, *arg4;

        lineno++;
        line[strcspn(line, "#\r\n")] = '\0';
        cmd = strtok(line, " \t");
        if (!cmd)
            continue;
        arg1 = strtok(NULL, " \t");
        arg2 = strtok(NULL, " \t");
        arg3 = strtok(NULL, " \t");
        arg4 = strtok(NULL, " \t");

        if (strcmp(cmd, "size") == 0) {
            ok = !started && vss_number(arg1, &size) &&
                 size >= SP_SIZE_MIN && size <= SP_SIZE_MAX;
            continue;
        }
        if (!started) {
            sp_init(&sp, buffer, (unsigned)size);
            started = true;
        }
        if (strcmp(cmd, "in") == 0) {
            ok = vss_number(arg1, &a) && a < SP_INPUTS && arg2;
            if (ok && strcmp(arg2, "off") == 0) {
                inputs[a].kind = 0;
            } else if (ok) {
                ok = vss_number(arg3, &b) && vss_number(arg4, &c) && c < 32;
                inputs[a].kind = strcmp(arg2, "saw") == 0 ? 1 :
                                 strcmp(arg2, "noise") == 0 ? 2 : -1;
                ok = ok && inputs[a].kind > 0 && (inputs[a].kind == 1 || b != 0);
                inputs[a].state = inputs[a].kind == 1 ? 0u : (uint32_t)b;
                inputs[a].inc = (uint32_t)b;
                inputs[a].shift = (unsigned)c;
            }
        } else if (strcmp(cmd, "angle") == 0 || strcmp(cmd, "depth") == 0) {
            ok = vss_number(arg1, &a) && a < SP_INPUTS && vss_number(arg2, &b) && b <= 0xFFFF;
            if (ok && cmd[0] == 'a')
                sp.angle[a] = (uint16_t)b;
            else if (ok)
                sp.depth[a] = (uint16_t)b;
        } else if (strcmp(cmd, "knobs") == 0) {
            ok = vss_number(arg1, &a) && a <= 0xFFFF;
            if (ok)
                sp.knobs = (uint16_t)a;
        } else if (strcmp(cmd, "run") == 0) {
            int32_t *dst = NULL;
            unsigned long i;
            int k;

            ok = vss_number(arg1, &a) && (dst = samples_reserve(out, a)) != NULL;
            for (i = 0; ok && i < a; i++) {
                int32_t in[SP_INPUTS];

                for (k = 0; k < SP_INPUTS; k++)
                    in[k] = vss_next(&inputs[k]);
                dst[i] = (int32_t)sp_tick(&sp, in);
            }
            if (ok)
                samples_commit(out, a);
        } else {
            ok = false;
        }
    }
    fclose(f);
    if (!ok)
        snprintf(err, err_size, "%s:%d: bad command", path, lineno);
    return ok;
}
