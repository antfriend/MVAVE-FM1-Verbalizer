/*
 * Song templates: whole songs written beforehand, with a few settings that
 * bend them. A template is small (its settings, and the player's own lead if
 * one was recorded); tpl_expand() works it out into what the arranger plays,
 * an arrangement's parts and an eight-bar pattern (arrange.h):
 *
 *   part 0  the bass, a low voice
 *   part 1  a backing voice, left:  the chord's third
 *   part 2  a backing voice, right: its fifth, or seventh if it has one
 *   part 3  the lead
 *
 * SHANTY: a sea shanty, an old-timey march. The bass goes oom-pah, the
 * backing voices are the crew, chanting HO on the off-beats; the lead calls
 * for three bars, and in the fourth it sings one note and the crew answers
 * with a long chord.
 *
 * LOUNGE: swung, the bass walking through seventh chords, the backing voices
 * a soft choir on the third and the seventh, and a crooning lead that slides
 * into its notes. Its groove is first of all how hard it swings.
 *
 * CHIP: chiptune, as an old games console played it. A bouncing octave
 * bass, the backing voices running arpeggios up and down the chord, and a
 * busy lead held steady on its pitch.
 *
 * FOLK: American folk as early radio played it. A boom-chick bass walking
 * from root to fifth, the backing voices a close-harmony trio with the
 * lead, and in bars four and eight a held chord to end the line on.
 *
 * WEAVE: slow threads from all four. Chords from SHANTY's minor, LOUNGE's
 * sevenths and FOLK's major; the backing voices turning slow arpeggios as
 * CHIP's do quickly; the lead sliding as LOUNGE's, singing a line from each
 * song; FOLK's held chord at the end of each line, in the deepest echo.
 *
 * The tunes are this project's own.
 *
 * Nothing here runs in the audio interrupt. Integer arithmetic only.
 */
#ifndef SONG_TEMPLATE_H
#define SONG_TEMPLATE_H

#include "arrange.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { TPL_SHANTY, TPL_LOUNGE, TPL_CHIP, TPL_FOLK, TPL_WEAVE, TPL_KINDS } tpl_kind;

#define TPL_BARS     ARR_PATTERN_BARS
#define TPL_STEPS    ARR_PATTERN_STEPS
#define TPL_LEAD     ARR_SAY_PART   /* the lead's part */
#define TPL_CHORDS   6              /* chord progressions, each with its tune */
#define TPL_GROOVES  5              /* sparse to busy */
#define TPL_LYRICS   3              /* written words for the lead */
#define TPL_BALANCE  10             /* balance: -TPL_BALANCE..TPL_BALANCE */

/* `lead`: no lead, a lyric (1..TPL_LYRICS), or every note the same sound,
 * the one in voice[1]. */
enum { TPL_LEAD_OFF, TPL_LEAD_LYRIC, TPL_LEAD_SUNG = TPL_LEAD_LYRIC + TPL_LYRICS };

typedef struct {
    uint8_t kind;                /* tpl_kind */
    uint8_t key;                 /* the tonic: 0 C .. 11 B */
    uint8_t chords, groove;
    uint8_t lead;                /* TPL_LEAD_* */
    uint8_t echo;                /* the original's echo settings, 0..7 */
    int8_t  balance;             /* below 0 the lead is quieter, above the backing */
    uint8_t own;                 /* the lead is own_lead, not the written tune */
    struct { uint8_t sings, word; } voice[2];   /* as arr_part: the backing's, the lead's */
    uint8_t own_lead[TPL_STEPS]; /* as arr_pattern.step, pitched as in the key of A */
} song_template;

/* The template as written; `tempo` in BPM goes into the arrangement. */
void tpl_default(song_template *t, arrangement *a, tpl_kind kind);

/* Keep a template's settings in their ranges. */
void tpl_clamp(song_template *t);

/* Work the template out into `a` and `pat`. The arrangement's tempo, mutes
 * and solos are its own and stay. */
void tpl_expand(const song_template *t, arrangement *a, arr_pattern *pat);

/*
 * A sequence to sing over: the song's first four bars as written, the bass
 * and the backing voices on tracks 1 to 3, and track 4, the lead's, empty.
 * tpl_feel() gives a sequence only how the song is sung, its swing, lift and
 * croon, which are not notes.
 */
void tpl_sequence(arrangement *a, arr_pattern *pat, tpl_kind kind);
void tpl_feel(arr_pattern *pat, tpl_kind kind);

/*
 * The player's own lead. tpl_own_begin() makes the lead the player's, empty,
 * unless it is already (and turns a lead that is OFF on again); write into
 * pat->step[TPL_LEAD], then tpl_own_keep() stores it. It follows KEY from
 * then on. tpl_own_drop() brings the written tune back.
 */
void tpl_own_begin(song_template *t, arr_pattern *pat);
void tpl_own_keep(song_template *t, const arr_pattern *pat);
void tpl_own_drop(song_template *t);

#ifdef __cplusplus
}
#endif

#endif
