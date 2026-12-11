/* SPDX-License-Identifier: MIT */
/*
 * Verbalizer-only firmware: MIDI.
 *
 * Everything that arrives on DIN, USB or Bluetooth goes to the Verbalizer.
 * Nothing is sent: the stock firmware's MIDI out, thru and clock belonged to
 * its sequencer and tracks. M-VAVE's library still calls the stock router's
 * entry points, so they exist here and do nothing.
 *
 * System messages are counted, per input (step 0 of the arranger plan,
 * docs/arranger-plan.md): the counts go to a computer (command 20 in
 * transfer.c) and to the screen. Clock, start, continue, stop and song
 * position then go on to the Verbalizer, whose arranger follows them
 * (step 3). Active sensing is only counted.
 */
#include "instrument.h"
#include "verbalizer/fm1_verbalizer.h"
#include "midi_system.h"

/* The order of the counts in groove_midi_system_counts(). */
static const uint8_t system_status[GROOVE_MIDI_SYSTEM_KINDS] = {0xf8, 0xfa, 0xfb, 0xfc, 0xf2, 0xfe};
static volatile uint32_t system_count[3][GROOVE_MIDI_SYSTEM_KINDS];
/* Clock timing, in ms: the last clock, and the gaps between clocks since the
 * computer last read them (shortest, longest) and since the screen last read
 * them (sum and count, for the tempo it shows). */
static volatile uint32_t clock_at[3], gap_sum[3], gap_count[3];
static volatile uint16_t gap_min[3] = {0xffff, 0xffff, 0xffff}, gap_max[3];

void fm1_app_midi_received(unsigned source, const uint8_t *m, size_t n)
{
    unsigned kind;

    if (!m || !n || n > 3) return;
    if (m[0] < 0xf0) { (void)fm1_verbalizer_midi(m, n); return; }
    if (source >= 3) return;
    for (kind = 0; kind < GROOVE_MIDI_SYSTEM_KINDS; ++kind)
        if (m[0] == system_status[kind]) break;
    if (kind == GROOVE_MIDI_SYSTEM_KINDS) return;
    if (!kind) {
        uint32_t now = fm1_millis(), gap = now - clock_at[source];
        /* A gap of a second or more is a new start, not a tempo. */
        if (system_count[source][0] && gap < 1000U) {
            if (gap < gap_min[source]) gap_min[source] = (uint16_t)gap;
            if (gap > gap_max[source]) gap_max[source] = (uint16_t)gap;
            gap_sum[source] += gap;
            gap_count[source]++;
        }
        clock_at[source] = now;
    }
    system_count[source][kind]++;
    if (m[0] != 0xfe) (void)fm1_verbalizer_midi(m, n);
}

void groove_midi_system_counts(uint32_t counts[3][GROOVE_MIDI_SYSTEM_KINDS], uint16_t shortest[3],
                               uint16_t longest[3])
{
    unsigned source, kind;

    for (source = 0; source < 3; ++source) {
        for (kind = 0; kind < GROOVE_MIDI_SYSTEM_KINDS; ++kind)
            counts[source][kind] = system_count[source][kind];
        shortest[source] = gap_min[source];
        longest[source] = gap_max[source];
        gap_min[source] = 0xffff;
        gap_max[source] = 0;
    }
}

uint32_t groove_midi_system_count(unsigned source, unsigned kind)
{
    return source < 3 && kind < GROOVE_MIDI_SYSTEM_KINDS ? system_count[source][kind] : 0U;
}

unsigned groove_midi_clock_tempo(unsigned source)
{
    uint32_t sum, count;

    if (source >= 3) return 0;
    sum = gap_sum[source];
    count = gap_count[source];
    gap_sum[source] = gap_count[source] = 0;
    /* 24 clocks to the beat: BPM = 60000 / (24 * mean gap) */
    return sum ? (unsigned)((2500U * count + sum / 2U) / sum) : 0U;
}

void groove_midi_init(void) {}
void groove_midi_poll(void) {}
void groove_midi_panic(void) {}
void groove_midi_clock_reset(void) {}
FM1_DSP_CODE unsigned groove_midi_mode(unsigned track) { (void)track; return 0; }
FM1_DSP_CODE void groove_midi_note(unsigned track, unsigned note, unsigned velocity)
{ (void)track; (void)note; (void)velocity; }
FM1_DSP_CODE void groove_midi_track_reset(unsigned track) { (void)track; }
FM1_DSP_CODE void groove_midi_transport(unsigned owner, uint8_t status) { (void)owner; (void)status; }
FM1_DSP_CODE void groove_midi_clock(unsigned owner, unsigned tempo) { (void)owner; (void)tempo; }
