/* SPDX-License-Identifier: MIT */
/*
 * What the Verbalizer's screen shows and what its encoders do, without any
 * drawing: the firmware's screen code asks this for names and values and
 * tells it which encoder turned.
 *
 * There are twelve pages, turned with the SELECT encoder: Words, Trigger,
 * Sustain, Release, Vibrato, Formant 1-3, Space, Clock, Parts and Song. The
 * page decides the engine's mode: Words on the first, Trigger / Sustain /
 * Release on the next four, Formants on the three after. Space (the echo,
 * stereo and crackle), Clock (the arranger's tempo and MIDI sync), Parts
 * and Song (the arrangement) leave the mode as it was; Space's echo is the
 * current mode's. Each page
 * has up to six controls, on the other six encoders:
 *
 *   slot 0      ALGORITHM
 *   slot 1..4   KNOB 1..4
 *   slot 5      PRESETS
 *
 * Everything here runs in the firmware's panel task.
 */
#ifndef FM1_VERBALIZER_UI_H
#define FM1_VERBALIZER_UI_H

enum { FM1_VB_PAGES = 12, FM1_VB_SLOTS = 6, FM1_VB_TEXT = 8 };

/* The pages, in SELECT's order. */
enum { FM1_VB_WORDS, FM1_VB_TRIGGER, FM1_VB_SUSTAIN, FM1_VB_RELEASE, FM1_VB_VIBRATO,
       FM1_VB_FORMANT1, FM1_VB_FORMANT2, FM1_VB_FORMANT3, FM1_VB_SPACE, FM1_VB_CLOCK,
       FM1_VB_PARTS, FM1_VB_SONG };

/* The first page of an engine mode (VB_MODE_*), for start-up. */
unsigned fm1_vb_mode_page(unsigned mode);

/* Page title, at most 9 characters. */
const char *fm1_vb_page_name(unsigned page);

/* Make `page` the current one: puts the engine in that page's mode, if it
 * has one. */
void fm1_vb_page_open(unsigned page);

/* The control's name, at most 6 characters, or 0 if the slot is unused. */
const char *fm1_vb_label(unsigned page, unsigned slot);

/* The control's value as text: a phoneme's name, milliseconds, hertz, or the
 * number the engine uses. */
void fm1_vb_value(unsigned page, unsigned slot, char out[FM1_VB_TEXT]);

/* The control was turned by `detents` (negative is anticlockwise). */
void fm1_vb_turn(unsigned page, unsigned slot, int detents);

/* The arranger pages' cursor: the part edited on Parts (0 the bass), the
 * chain slot on Song. */
unsigned fm1_vb_cursor(unsigned page);

/* What a part of the arrangement edited sings, as SINGS shows it ("YEAH"). */
void fm1_vb_part_sings(unsigned part, char out[FM1_VB_TEXT]);

#endif
