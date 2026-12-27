/* SPDX-License-Identifier: MIT */
/*
 * Verbalizer-only firmware: no file transfers.
 *
 * The stock firmware answered the web tool's requests for projects, samples
 * and DX7 banks here. Those are gone, so application SysEx is ignored, apart
 * from three commands. Command 19, the audio statistics request, lets a
 * computer see whether the audio interrupt keeps up. Its frame is the
 * stock one:
 *
 *   F0 7D 'F' 'M' 02 cmd token-lo token-hi packed checksum F7
 *
 * The reply sets bit 6 of cmd and packs a status byte and five 32-bit words
 * (blocks, short intervals, overruns, peak ticks, and the battery: the screen's
 * smoothed ADC reading, 0..1023) LSB first into 7-bit bytes.
 * The checksum makes the sum from 7D through it zero modulo 128. Each reply
 * resets the peak, so it is the worst block since the previous request.
 *
 * Command 20 answers the MIDI system messages that have arrived (step 0 of
 * docs/arranger-plan.md): a status byte, then for each input in turn (DIN,
 * USB, Bluetooth) seven 32-bit words: the counts of clock, start, continue,
 * stop, song position and active sensing since start-up, then the shortest
 * gap between two clocks since the previous request (ms, low 16 bits; 0xffff
 * if none) and the longest (high 16 bits).
 *
 * Command 21 is speech (vb_say in the engine; docs/midi.md). Between the
 * token and the checksum it carries a MIDI note and up to
 * FM1_VERBALIZER_SAY_STEPS steps of three bytes, or nothing, which stops what
 * is being said. The answer: a status byte (0 taken, 1 busy or too long: send
 * it again), then a 32-bit word, the sounds the firmware has (low byte) and
 * the most steps a message may carry (the next 16 bits). A firmware older
 * than 1.7 does not answer.
 *
 * Firmware update messages never come this way: M-VAVE's library handles
 * them itself.
 */
#include "instrument.h"

#include "midi_system.h"
#include "verbalizer/fm1_verbalizer.h"
#include "verbalizer/voice.h"

void fm1_audio_peak_reset(void); /* board/audio.c */
unsigned groove_screen_battery(void); /* screen.c */

/* Data bytes pack 8 to 7 bits; a reply adds 8 bytes of header, sum and F7.
 * Command 19 has 21 data bytes (34 in all), command 20 has 85 (108). */
enum { STATS_COMMAND = 19, SYSTEM_COMMAND = 20, SAY_COMMAND = 21, REQUEST_BYTES = 10,
       STATS_DATA = 21, SYSTEM_DATA = 1 + 3 * 7 * 4, REPLY_MAX = 10 + (SYSTEM_DATA * 8 + 6) / 7 };

/* Written by fm1_app_sysex, read by groove_transfer_poll on the control task. */
static volatile uint8_t request_pending;
static uint8_t request_source, request_command, request_token[2], say_status;
static uint8_t reply[REPLY_MAX];
static unsigned reply_bytes;
static uint8_t reply_pending, reply_tries;

void fm1_app_sysex(const uint8_t *m, size_t n)
{
    unsigned sum = 0, i;

    if (!m || n < REQUEST_BYTES || request_pending || m[0] != 0xf0 || m[1] != 0x7d ||
        m[2] != 'F' || m[3] != 'M' || m[4] != 2 || m[n - 1] != 0xf7)
        return;
    if (m[5] == SAY_COMMAND ? n > REQUEST_BYTES && (n - REQUEST_BYTES) % 3U != 1U
                            : (m[5] != STATS_COMMAND && m[5] != SYSTEM_COMMAND) || n != REQUEST_BYTES)
        return;
    for (i = 1; i < n - 1; ++i) {
        if (m[i] >= 128)
            return;
        sum += m[i];
    }
    if (sum & 127U)
        return;
    if (m[5] == SAY_COMMAND)
        say_status = (uint8_t)(fm1_verbalizer_say(m + 9, (n - REQUEST_BYTES) / 3U, m[8]) != 0);
    request_source = (uint8_t)fm1_midi_input_source();
    request_command = m[5];
    request_token[0] = m[6];
    request_token[1] = m[7];
    request_pending = 1;
    fm1_control_request();
}

void groove_transfer_init(void) {}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

typedef char data_fits[SYSTEM_DATA >= STATS_DATA ? 1 : -1];

static unsigned stats_data(uint8_t *data)
{
    struct fm1_audio_stats stats;

    fm1_audio_stats_read(&stats);
    fm1_audio_peak_reset();
    data[0] = 0; /* success */
    put32(data + 1, stats.blocks);
    put32(data + 5, stats.short_intervals);
    put32(data + 9, stats.overruns);
    put32(data + 13, stats.peak_ticks);
    put32(data + 17, groove_screen_battery());
    return STATS_DATA;
}

static unsigned system_data(uint8_t *data)
{
    uint32_t counts[3][GROOVE_MIDI_SYSTEM_KINDS];
    uint16_t shortest[3], longest[3];
    unsigned source, kind, at = 1;

    groove_midi_system_counts(counts, shortest, longest);
    data[0] = 0; /* success */
    for (source = 0; source < 3; ++source) {
        for (kind = 0; kind < GROOVE_MIDI_SYSTEM_KINDS; ++kind, at += 4)
            put32(data + at, counts[source][kind]);
        put32(data + at, shortest[source] | (uint32_t)longest[source] << 16);
        at += 4;
    }
    return SYSTEM_DATA;
}

static unsigned say_data(uint8_t *data)
{
    data[0] = say_status;
    put32(data + 1, vb_voice_sounds() | FM1_VERBALIZER_SAY_STEPS << 8);
    return 5;
}

static void build_reply(void)
{
    uint8_t data[SYSTEM_DATA];
    unsigned at = 8, i, bits = 0, sum = 0, length;
    uint32_t value = 0;

    length = request_command == SYSTEM_COMMAND ? system_data(data) :
             request_command == SAY_COMMAND ? say_data(data) : stats_data(data);
    reply[0] = 0xf0; reply[1] = 0x7d; reply[2] = 'F'; reply[3] = 'M'; reply[4] = 2;
    reply[5] = (uint8_t)(request_command | 64);
    reply[6] = request_token[0];
    reply[7] = request_token[1];
    for (i = 0; i < length; ++i) {
        value |= (uint32_t)data[i] << bits;
        bits += 8;
        while (bits >= 7) {
            reply[at++] = (uint8_t)(value & 127U);
            value >>= 7;
            bits -= 7;
        }
    }
    if (bits)
        reply[at++] = (uint8_t)(value & 127U);
    for (i = 1; i < at; ++i)
        sum += reply[i];
    reply[at++] = (uint8_t)((0U - sum) & 127U);
    reply[at++] = 0xf7;
    reply_bytes = at;
}

void groove_transfer_poll(void)
{
    if (request_pending && !reply_pending) {
        build_reply();
        reply_pending = 1;
        reply_tries = 0;
        request_pending = 0;
    }
    /* A full output queue (-2) is retried on later polls, a few times. */
    if (reply_pending &&
        (fm1_midi_send_port(request_source, reply, reply_bytes) != -2 || ++reply_tries >= 50))
        reply_pending = 0;
}
