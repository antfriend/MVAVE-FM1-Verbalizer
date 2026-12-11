/* SPDX-License-Identifier: MIT */
/*
 * Verbalizer-only firmware: the system messages midi_router.c counts, for
 * transfer.c (command 20) and screen.c. Step 0 of docs/arranger-plan.md.
 */
#ifndef MIDI_SYSTEM_H
#define MIDI_SYSTEM_H

#include <stdint.h>

/* Clock F8, start FA, continue FB, stop FC, song position F2 and active
 * sensing FE, counted in that order. Inputs are FM1_MIDI_DIN, _USB, _BLE. */
enum { GROOVE_MIDI_SYSTEM_KINDS = 6 };

/* Every count since start-up, and the shortest and longest gap between two
 * clocks on each input (ms; 0xffff and 0 when there were none) since the
 * previous call, which starts them again. Control task. */
void groove_midi_system_counts(uint32_t counts[3][GROOVE_MIDI_SYSTEM_KINDS], uint16_t shortest[3],
                               uint16_t longest[3]);

/* One count, without starting anything again. */
uint32_t groove_midi_system_count(unsigned source, unsigned kind);

/* The tempo of the clock on one input since the previous call, from the
 * mean gap between clocks, in BPM; 0 if no clocks came. Screen only. */
unsigned groove_midi_clock_tempo(unsigned source);

#endif
