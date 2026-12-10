/* SPDX-License-Identifier: MIT */
/*
 * Verbalizer-only firmware: no file transfers.
 *
 * The stock firmware answered the web tool's requests for projects, samples
 * and DX7 banks here. Those are gone, so application SysEx is ignored, with
 * one exception: the audio statistics request (command 19), so that a
 * computer can see whether the audio interrupt keeps up. Its frame is the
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
 * Firmware update messages never come this way: M-VAVE's library handles
 * them itself.
 */
#include "instrument.h"

void fm1_audio_peak_reset(void); /* board/audio.c */
unsigned groove_screen_battery(void); /* screen.c */

/* 21 data bytes pack into 24 seven-bit bytes, plus 8 of header, sum and F7. */
enum { STATS_COMMAND = 19, REQUEST_BYTES = 10, REPLY_BYTES = 34 };

/* Written by fm1_app_sysex, read by groove_transfer_poll on the control task. */
static volatile uint8_t request_pending;
static uint8_t request_source, request_token[2];
static uint8_t reply[REPLY_BYTES];
static uint8_t reply_pending, reply_tries;

void fm1_app_sysex(const uint8_t *m, size_t n)
{
    unsigned sum = 0, i;

    if (!m || n != REQUEST_BYTES || request_pending || m[0] != 0xf0 || m[1] != 0x7d ||
        m[2] != 'F' || m[3] != 'M' || m[4] != 2 || m[5] != STATS_COMMAND || m[9] != 0xf7)
        return;
    for (i = 1; i < 9; ++i) {
        if (m[i] >= 128)
            return;
        sum += m[i];
    }
    if (sum & 127U)
        return;
    request_source = (uint8_t)fm1_midi_input_source();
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

static void build_reply(void)
{
    struct fm1_audio_stats stats;
    uint8_t data[21];
    unsigned at = 8, i, bits = 0, sum = 0;
    uint32_t value = 0;

    fm1_audio_stats_read(&stats);
    fm1_audio_peak_reset();
    data[0] = 0; /* success */
    put32(data + 1, stats.blocks);
    put32(data + 5, stats.short_intervals);
    put32(data + 9, stats.overruns);
    put32(data + 13, stats.peak_ticks);
    put32(data + 17, groove_screen_battery());

    reply[0] = 0xf0; reply[1] = 0x7d; reply[2] = 'F'; reply[3] = 'M'; reply[4] = 2;
    reply[5] = STATS_COMMAND | 64;
    reply[6] = request_token[0];
    reply[7] = request_token[1];
    for (i = 0; i < sizeof data; ++i) {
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
        (fm1_midi_send_port(request_source, reply, REPLY_BYTES) != -2 || ++reply_tries >= 50))
        reply_pending = 0;
}
