/* SPDX-License-Identifier: MIT */
/*
 * What the Verbalizer's screen shows and what its encoders do, without any
 * drawing: the firmware's screen code asks this for names and values and
 * tells it which encoder turned.
 *
 * Two encoders do the same thing on every page:
 *
 *   slot 5      PRESETS     SONG: what PLAY plays
 *   slot 0      ALGORITHM   WORD: T/S/R (the Trigger / Sustain / Release
 *                           mode), then the words of Words mode; on the
 *                           Parts page it is SINGS, as KNOB 2
 *
 * and the four KNOB encoders (slots 1..4) are a bank that the SELECT
 * encoder turns through. There are fourteen banks ("pages" in the code):
 * Words, Trigger, Sustain, Release, Vibrato, Formant 1-4, Space, Clock,
 * Parts, Mix and Song. The page decides the engine's mode: Words on the
 * first, Trigger / Sustain / Release on the next four, Formants on the four
 * after. Space (the echo, stereo and crackle), Clock (the arranger's tempo,
 * MIDI sync and stagger), Parts, Mix and Song (the arrangement) leave the
 * mode as it was; Space's echo is the current mode's.
 *
 * Everything here runs in the firmware's panel task.
 */
#ifndef FM1_VERBALIZER_UI_H
#define FM1_VERBALIZER_UI_H

enum { FM1_VB_PAGES = 14, FM1_VB_SLOTS = 6, FM1_VB_TEXT = 8 };

/* The slots that are the same on every page. */
enum { FM1_VB_SLOT_WORD = 0, FM1_VB_SLOT_SONG = 5 };

/* The pages, in SELECT's order. */
enum { FM1_VB_WORDS, FM1_VB_TRIGGER, FM1_VB_SUSTAIN, FM1_VB_RELEASE, FM1_VB_VIBRATO,
       FM1_VB_FORMANT1, FM1_VB_FORMANT2, FM1_VB_FORMANT3, FM1_VB_FORMANT4, FM1_VB_SPACE,
       FM1_VB_CLOCK, FM1_VB_PARTS, FM1_VB_MIX, FM1_VB_SONG };

/* The first page of an engine mode (VB_MODE_*), for start-up. */
unsigned fm1_vb_mode_page(unsigned mode);

/* Page title, at most 9 characters. */
const char *fm1_vb_page_name(unsigned page);

/* What the page is for, a sentence or two, for the knob popup. */
const char *fm1_vb_page_help(unsigned page);

/* Make `page` the current one: puts the engine in that page's mode, if it
 * has one. */
void fm1_vb_page_open(unsigned page);

/* The control's name, at most 8 characters, or 0 if the slot is unused. */
const char *fm1_vb_label(unsigned page, unsigned slot);

/* The control's name in full (at most 18 characters) and what it does, a
 * few sentences (at most about 230 characters), for the knob popup. Empty
 * strings if the slot is unused. */
const char *fm1_vb_long_name(unsigned page, unsigned slot);
const char *fm1_vb_help(unsigned page, unsigned slot);

/* The control's value as text: a phoneme's name, milliseconds, hertz, or the
 * number the engine uses. */
void fm1_vb_value(unsigned page, unsigned slot, char out[FM1_VB_TEXT]);

/* Where the control stands on its scale: positions lo..hi, `step` apart,
 * one detent each (a fast turn may go further). Returns 0 if the slot is
 * unused. A control that only shows a value has lo == hi == at. */
typedef struct { int at, lo, hi, step; } fm1_vb_scale;
int fm1_vb_scale_of(unsigned page, unsigned slot, fm1_vb_scale *scale);

/* The text the control would show at position `at` of its scale. */
void fm1_vb_scale_text(unsigned page, unsigned slot, int at, char out[FM1_VB_TEXT]);

/* The control was turned by `detents` (negative is anticlockwise). */
void fm1_vb_turn(unsigned page, unsigned slot, int detents);

/* The arranger pages' cursor: the part edited on Parts and Mix (0 the
 * bass), the chain slot on Song. */
unsigned fm1_vb_cursor(unsigned page);

/* What a part of the arrangement edited sings, as SINGS shows it ("YEAH"). */
void fm1_vb_part_sings(unsigned part, char out[FM1_VB_TEXT]);

/* REC on the Parts page: KNOB 4 is POSITION, a sixteenth of the score
 * (0..ARR_POSITIONS-1), and fm1_vb_edit_key() writes a key's pitch (gp, as
 * the tract has it) into the part shown there and moves POSITION on to its
 * next note (arr_edit_note). */
void fm1_vb_set_editing(int on);
int fm1_vb_editing(void);
unsigned fm1_vb_position(void);
void fm1_vb_edit_key(unsigned gp);

#endif
