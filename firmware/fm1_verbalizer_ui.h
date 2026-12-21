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
 *                           Parts and Sequence pages it is SINGS, on a
 *                           template's pages LEAD
 *
 * and the four KNOB encoders (slots 1..4) are a bank that the SELECT
 * encoder turns through. There are seventeen banks ("pages" in the code):
 * Words, Trigger, Sustain, Release, Vibrato, Formant 1-4, Space, Clock,
 * Sequence, Parts, Mix, Song, and a template's Template and Voices, thirteen
 * or fourteen of which show at a
 * time (fm1_vb_page_shown). The page decides the engine's mode: Words on the
 * first, Trigger / Sustain / Release on the next four, Formants on the four
 * after. Space (the echo, stereo and crackle), Clock (the arranger's tempo,
 * MIDI sync and stagger), Sequence, Parts, Mix and Song (the arrangement) leave the
 * mode as it was; Space's echo is the current mode's.
 *
 * Everything here runs in the firmware's panel task.
 */
#ifndef FM1_VERBALIZER_UI_H
#define FM1_VERBALIZER_UI_H

#include "fm1_verbalizer.h"

enum { FM1_VB_PAGES = 17, FM1_VB_SLOTS = 6, FM1_VB_TEXT = 12 };

/* The slots that are the same on every page. */
enum { FM1_VB_SLOT_WORD = 0, FM1_VB_SLOT_SONG = 5 };

/* The pages, in SELECT's order. */
enum { FM1_VB_WORDS, FM1_VB_TRIGGER, FM1_VB_SUSTAIN, FM1_VB_RELEASE, FM1_VB_VIBRATO,
       FM1_VB_FORMANT1, FM1_VB_FORMANT2, FM1_VB_FORMANT3, FM1_VB_FORMANT4, FM1_VB_SPACE,
       FM1_VB_CLOCK, FM1_VB_SEQUENCE, FM1_VB_PARTS, FM1_VB_MIX, FM1_VB_SONG,
       FM1_VB_TEMPLATE, FM1_VB_VOICES };

/* The pages that show depend on SONG: a sequence has Sequence and Mix, a
 * template Template and Voices, the other songs Parts, Mix and Song.
 * _song_page() is the first of the song chosen. _count() is how many show,
 * _order() a page's place among them, from 0, and _at() the page at a
 * place. */
int fm1_vb_page_shown(unsigned page);
unsigned fm1_vb_page_count(void);
unsigned fm1_vb_page_order(unsigned page);
unsigned fm1_vb_page_at(unsigned place);
unsigned fm1_vb_song_page(void);

/* True on the pages where the keys sing a part and ALGORITHM is its sound:
 * Parts, Sequence, Template and Voices. */
int fm1_vb_page_sings(unsigned page);

/* True on the pages REC writes on, with POSITION on KNOB 4 while it is on:
 * Parts, Sequence and Voices. */
int fm1_vb_page_writes(unsigned page);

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

/*
 * REC on the Sequence page, or on Voices, where it writes a template's lead
 * (the player's own, from the first note on in place of the written one):
 * KNOB 4 is POSITION, a sixteenth of the loop
 * (_seq_position()). _seq_note() takes what fm1_verbalizer_next_note() gave:
 * with nothing playing a key writes a note of NOTE's length at POSITION and
 * moves past it; with the loop playing a key writes where the loop was, for
 * as long as it was held. _seq_rest() writes a silence of NOTE's length.
 * Both return 1 when that filled the track to the loop's end.
 * _seq_track() goes to a track, at the loop's start; _seq_clear() empties
 * the one shown, or, if no track has a note, brings the sequence's backing
 * back and returns 1. _seq_pick() goes to the first track with no notes, or
 * the last: a backing's is the one left to sing.
 */
unsigned fm1_vb_seq_position(void);
unsigned fm1_vb_seq_length(void);
int fm1_vb_seq_note(const fm1_note_event *event);
int fm1_vb_seq_rest(void);
void fm1_vb_seq_track(unsigned track);
int fm1_vb_seq_clear(void);
void fm1_vb_seq_pick(void);

#endif
