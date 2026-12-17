/* Song templates: see song_template.h. */
#include "song_template.h"
#include "verbalizer.h"

/* Never called from the audio interrupt, so on the FM-1 it can stay in
 * flash, compiled for size. */
#ifdef __GCC_PI32V2__
#define TPL_CODE __attribute__((minsize))
#else
#define TPL_CODE
#endif

/* The words, as voice.c numbers them (0 is BLAH). */
enum { YEAH = 1, WOW, WHY, YOU, OH, LA, AHOO, REALLY, MAMA, NO, NOW, ONE, AMEN, YES, HELLO, ROBOT,
       SEVEN, JAH, DOO, SOUND_SYSTEM, RASTA, CHANT, BABYLON };

/* A chord: its root in semitones above the tonic, and its kind: a triad,
 * major if it does not say, or with a seventh. */
#define MINOR 0x10
#define MAJ7  0x20
#define MIN7  0x30
#define DOM7  0x40
static const uint8_t thirds[5] = { 4, 3, 4, 3, 4 }, tops[5] = { 7, 7, 11, 10, 10 };

/*
 * A progression: a chord a bar, and the tune written over it, a character a
 * sixteenth: '.' a rest, '-' holds the note before, '0'..'9' and 'a'..'d'
 * semitones above the tonic, 'z' 'y' 'x' 'w' 'v' one to five below it.
 */
typedef struct {
    uint8_t chord[TPL_BARS];
    char    tune[TPL_BARS][ARR_BAR_STEPS + 1];
} progression;

static const progression reggae[TPL_CHORDS] = {
    /* ROOTS: Am Am G G, Am Am F G */
    {{0 | MINOR, 0 | MINOR, 10, 10, 0 | MINOR, 0 | MINOR, 8, 10},
     {"..0-3-0-5-3-0---", "..0-3-0-y-----..", "..2-5-2-y-2-y---", "................",
      "..7-5-3-5-3-0---", "..7-5-3-0-----..", "..8-7-5-3-5-3---", "2---y---........"}},
    /* DUB: Am for four bars, Dm, Am: room for the echo */
    {{0 | MINOR, 0 | MINOR, 0 | MINOR, 0 | MINOR, 5 | MINOR, 5 | MINOR, 0 | MINOR, 0 | MINOR},
     {"0---..3---0-....", "..7-----5-3-....", "0---..3---5-....", "................",
      "5---..8---5-....", "..c-----a-8-....", "7---..5---3-....", "0-----.........."}},
    /* LIONS: Am F C G */
    {{0 | MINOR, 8, 3, 10, 0 | MINOR, 8, 3, 10},
     {"0-0-3---5-3-....", "3-3-0---3-0-....", "7-7-a---7-5-3-..", "................",
      "0-3-5-7---5-3-..", "8---7-5-3-5-3-..", "7---5-3-7------.", "5-2---.........."}},
    /* SUNNY: A A D E */
    {{0, 0, 5, 7, 0, 0, 5, 7},
     {"..4-4-2-0---2---", "..4-4-7-4-2-0-..", "..5-5-4-5---9---", "................",
      "..7-7-4-7---9---", "..c---9-7-4-....", "..9-9-7-5---4---", "2---v---........"}},
    /* LOVERS: A F#m Bm E */
    {{0, 9 | MINOR, 2 | MINOR, 7, 0, 9 | MINOR, 2 | MINOR, 7},
     {"4---4-5-4---0---", "0---0-2-0---x---", "5---5-7-5---2---", "................",
      "7---7-9-7---4---", "4---4-5-4---0---", "9-7-5---2-5-2---", "z---2---........"}},
    /* COAST: A G D A */
    {{0, 10, 5, 0, 0, 10, 5, 0},
     {"0-4-7---4-7-....", "5-2-a---5-2-....", "9-7-5---9-7-5---", "................",
      "c---7-4-7---....", "a---5-2-5---....", "9---5-0-5-7-9---", "7---4---........"}}
};

static const progression lounge[TPL_CHORDS] = {
    /* MOON, in F: FM7 Dm7 Gm7 C7, twice */
    {{0 | MAJ7, 9 | MIN7, 2 | MIN7, 7 | DOM7, 0 | MAJ7, 9 | MIN7, 2 | MIN7, 7 | DOM7},
     {"7-----4-7-------", "9-----7-4-------", "5---4-5-9-------", "7-----------....",
      "7-----b-c-------", "b---9-7-4-------", "5-4-2-4-5---9---", "b-----7---......"}},
    /* VELVET: Gm7 C7 FM7 FM7, Gm7 C7 FM7 C7 */
    {{2 | MIN7, 7 | DOM7, 0 | MAJ7, 0 | MAJ7, 2 | MIN7, 7 | DOM7, 0 | MAJ7, 7 | DOM7},
     {"..9-b-9-5-------", "..7-9-7-2-------", "..4-7-b-9---7---", "4-----------....",
      "..9-c-9-5-------", "..7-b-7-5---2---", "4---2-0---------", "....z---2---5---"}},
    /* SMOKE: Fm7 Bbm7 Eb7 AbM7, DbM7 Bbm7 C7 Fm7 */
    {{0 | MIN7, 5 | MIN7, 10 | DOM7, 3 | MAJ7, 8 | MAJ7, 5 | MIN7, 7 | DOM7, 0 | MIN7},
     {"..7-8-7-3-------", "..8-a-8-5-------", "..5-7-5-2-------", "7-----------....",
      "..c-a-8-7-------", "..8-7-5-3-------", "2---5-3-2---z---", "0-----------...."}},
    /* NEON: FM7 Eb7 FM7 D7, Gm7 C7 FM7 C7 */
    {{0 | MAJ7, 10 | DOM7, 0 | MAJ7, 9 | DOM7, 2 | MIN7, 7 | DOM7, 0 | MAJ7, 7 | DOM7},
     {"0-4-7-----4-7---", "8-----5-2-----..", "0-4-7-----9-b---", "7---4-1-----....",
      "2-5-9-----7-5---", "b-----9-7-------", "7---4-2-0-------", "z-------2---...."}},
    /* MARTINI: FM7 BbM7 FM7 BbM7, Am7 D7 Gm7 C7 */
    {{0 | MAJ7, 5 | MAJ7, 0 | MAJ7, 5 | MAJ7, 4 | MIN7, 9 | DOM7, 2 | MIN7, 7 | DOM7},
     {"..b---9-7-------", "..9---7-4-----..", "..b---9-7---c---", "9-----------....",
      "..b---7-4---2---", "1-----4-7-----..", "..9---7-5---4---", "2-----------...."}},
    /* RAIN: FM7 Am7 BbM7 Bbm7, FM7 Dm7 Gm7 C7 */
    {{0 | MAJ7, 4 | MIN7, 5 | MAJ7, 5 | MIN7, 0 | MAJ7, 9 | MIN7, 2 | MIN7, 7 | DOM7},
     {"7-------..4-5-7-", "b-------7-----..", "9-------..5-7-9-", "c-------8-----..",
      "b---c-b-7-------", "9---7-4-0-------", "2---4-5-9---7---", "5---2-------...."}}
};

/*
 * A groove, the same for every bar or two: the bass's line ('1' the chord's
 * root, '3' its third, '5' its fifth, '7' its seventh, '8' the root an octave
 * up, 'a' a semitone under the next bar's root), where the backing voices
 * sing, and the swing (arr_pattern.swing).
 */
typedef struct {
    char bass[2][ARR_BAR_STEPS + 1];
    char chop[ARR_BAR_STEPS + 1];
    uint8_t swing;
} groove;

static const groove reggae_groove[TPL_GROOVES] = {
    {{"....1---..5-1-..", "....1-----3-5-.."}, "......x.......x.", 0},    /* ONE DROP */
    {{"1---..1-3---5-..", "1---..1-5---3-.."}, "..x...x...x...x.", 0},    /* SKANK */
    {{"1-1-..3-5-..5-3-", "1-1-..5-8-..5-3-"}, "..x...x...x...xx", 0},    /* ROCKERS */
    {{"1---1---1-3-5-3-", "1---1---8-5-3-5-"}, "..x...xx..x...xx", 0},    /* STEPPERS */
    {{"1-1-3-5-8-5-3-5-", "1-1-5-3-1-3-5-8-"}, "..xx..xx..xx..xx", 0}     /* BUBBLE */
};

static const groove lounge_groove[TPL_GROOVES] = {
    {{"1-----5-5-----1-", "1-----5-5-----a-"}, "x---..x-----x---", 0},   /* STRAIGHT */
    {{"1-------5-------", "1-------5---a---"}, "x-------------..", 2},   /* EASY */
    {{"1---3---5---a---", "1---5---3---a---"}, "x-------..x-----", 4},   /* SWING */
    {{"1---1-3-5---7-a-", "1---5-7-8---5-a-"}, "..x---x-..x---x-", 4},   /* SHUFFLE */
    {{"1-1-3---5-5-a-a-", "1-1-5---3-3-a-a-"}, "x-..x-..x-x-....", 6}    /* HARD */
};

/* What makes a kind of song, beside the settings a player turns. */
static const struct {
    const progression *chords;
    const groove *grooves;
    uint8_t lyric[TPL_LYRICS];      /* in lyrics[] */
    /* In bars four and eight the backing voices hold a chord from a step,
     * for so many, in place of what they would sing there. */
    uint8_t hold_at, hold_steps;
    /* the mix as written: each part's level and lift, and its croon */
    uint8_t level[ARR_PARTS], lift[ARR_PARTS], croon[ARR_PARTS];
    uint8_t tempo, key, groove, echo;       /* as the settings start */
    uint8_t backing_sings, backing, lead;
} kinds[TPL_KINDS] = {
    /* the bass heavy, the lead next, the backing voices' chops about as loud
     * but short. At 73 BPM the original's 204 ms echo is a sixteenth. */
    {reggae, reggae_groove, {0, 1, 2}, 8, 6,
     {255, 200, 255, 255}, {34, 22, 22, 22}, {0, 0, 0, 0}, 73, 9, 1, 6, ARR_WORD, JAH, YEAH},
    /* the lead in front, the choir soft */
    {lounge, lounge_groove, {3, 4, 2}, 0, 14,
     {255, 110, 130, 255}, {28, 36, 36, 30}, {0, 3, 3, ARR_SLIDE | 8}, 88, 5, 2, 3, ARR_VOWEL, DOO, YOU}
};

/* What the lead sings: a line a bar, a word a note, starting the line again
 * if the bar has more notes. Every bar has one, for a lead of one's own. */
#define LINE 6
#define SHEETS 5
static const uint8_t lyrics[SHEETS][TPL_BARS][LINE] = {
    {{YES, RASTA, CHANT, NOW, YEAH, OH}, {CHANT, BABYLON, NO, NO, OH, OH},
     {ONE, SOUND_SYSTEM, CHANT, NOW, YEAH, OH}, {JAH, YEAH, OH, OH, OH, OH},
     {YOU, RASTA, CHANT, NOW, YEAH, OH}, {WHY, BABYLON, WHY, NO, NO, OH},
     {ONE, MAMA, ONE, JAH, YEAH, OH}, {YES, JAH, OH, OH, OH, OH}},
    {{HELLO, YOU, OH, YOU, YEAH, OH}, {WHY, WHY, NO, NOW, OH, OH},
     {REALLY, YOU, REALLY, YOU, OH, OH}, {OH, YEAH, OH, OH, OH, OH},
     {MAMA, YES, MAMA, NOW, YEAH, OH}, {WOW, YOU, WOW, YOU, OH, OH},
     {YES, ONE, YES, YOU, YEAH, OH}, {YOU, NOW, OH, OH, OH, OH}},
    {{LA, LA, DOO, LA, LA, OH}, {DOO, DOO, LA, DOO, OH, OH},
     {LA, LA, YEAH, LA, LA, OH}, {AHOO, OH, OH, OH, OH, OH},
     {DOO, LA, DOO, LA, LA, OH}, {LA, DOO, LA, DOO, OH, OH},
     {LA, LA, LA, DOO, LA, OH}, {OH, YEAH, OH, OH, OH, OH}},
    {{HELLO, YOU, HELLO, YOU, OH, OH}, {WHY, YOU, WHY, YOU, OH, OH},
     {ONE, YOU, REALLY, YOU, OH, OH}, {YOU, OH, OH, OH, OH, OH},
     {YES, YOU, ONE, YOU, OH, OH}, {NO, NO, WHY, YOU, OH, OH},
     {REALLY, YOU, ONE, NOW, YOU, OH}, {YOU, YOU, OH, OH, OH, OH}},
    {{MAMA, OH, MAMA, WHY, OH, OH}, {NO, NO, REALLY, NOW, OH, OH},
     {MAMA, OH, MAMA, WHY, OH, OH}, {WHY, OH, OH, OH, OH, OH},
     {HELLO, MAMA, YES, NOW, OH, OH}, {LA, LA, LA, OH, OH, OH},
     {ONE, YOU, NOW, REALLY, OH, OH}, {YES, AMEN, OH, OH, OH, OH}}
};

TPL_CODE void tpl_default(song_template *t, arrangement *a, tpl_kind kind)
{
    vb_fill(t, 0, sizeof *t);
    t->kind = (uint8_t)kind;
    t->key = kinds[kind].key;
    t->groove = kinds[kind].groove;
    t->lead = TPL_LEAD_LYRIC;
    t->echo = kinds[kind].echo;
    t->voice[0].sings = kinds[kind].backing_sings;
    t->voice[0].word = kinds[kind].backing;
    t->voice[1].sings = ARR_WORD;
    t->voice[1].word = kinds[kind].lead;
    arr_default(a, MONKS_HYMN);
    a->tempo = kinds[kind].tempo;
}

TPL_CODE void tpl_clamp(song_template *t)
{
    unsigned i;

    if (t->kind >= TPL_KINDS)
        t->kind = 0;
    if (t->key > 11)
        t->key = 9;
    if (t->chords >= TPL_CHORDS)
        t->chords = 0;
    if (t->groove >= TPL_GROOVES)
        t->groove = 1;
    if (t->lead > TPL_LEAD_SUNG)
        t->lead = TPL_LEAD_LYRIC;
    if (t->echo >= VB_ECHO_PRESETS)
        t->echo = VB_ECHO_PRESETS - 1;
    if (t->balance < -TPL_BALANCE)
        t->balance = -TPL_BALANCE;
    if (t->balance > TPL_BALANCE)
        t->balance = TPL_BALANCE;
    t->own = t->own ? 1 : 0;
    for (i = 0; i < 2; i++) {
        if (t->voice[i].sings >= ARR_SINGERS)
            t->voice[i].sings = ARR_VOWEL;
        if (t->voice[i].word >= VB_WORDS)
            t->voice[i].word = 0;
    }
}

/* MIDI note `note` moved by octaves into low..low + 11. */
TPL_CODE static int fold(int note, int low)
{
    while (note < low)
        note += 12;
    while (note > low + 11)
        note -= 12;
    return note;
}

/* A MIDI note as the pattern has it. */
TPL_CODE static uint8_t step_of(int note)
{
    int gp = (note - 20) * 4;

    return (uint8_t)(gp < 4 ? 4 : gp > 228 ? 228 : gp);
}

/* The lead's tonic: A3 in A, E3 to D#4 in the other keys. */
TPL_CODE static int tonic(const song_template *t)
{
    return fold(48 + t->key, 52);
}

/* A step of a lead moved by `semitones`. */
TPL_CODE static uint8_t moved(uint8_t step, int semitones)
{
    return step == ARR_TAKE_REST || step == ARR_TAKE_TIE ? step : step_of(step / 4 + 20 + semitones);
}

TPL_CODE static void line(uint8_t *to, char c, int note)
{
    *to = c == '.' ? ARR_TAKE_REST : c == '-' ? ARR_TAKE_TIE : step_of(note);
}

TPL_CODE void tpl_expand(const song_template *t, arrangement *a, arr_pattern *pat)
{
    static const uint16_t angle[ARR_PARTS] = { 0x8000, 0x2000, 0xE000, 0x9000 };
    const progression *pr = &kinds[t->kind].chords[t->chords];
    const groove *gr = &kinds[t->kind].grooves[t->groove];
    unsigned hold = kinds[t->kind].hold_at, hold_end = hold + kinds[t->kind].hold_steps;
    int key = tonic(t);
    unsigned i, bar, k;

    for (i = 0; i < ARR_PARTS; i++) {
        arr_part *p = &a->part[i];
        const int lead = i == TPL_LEAD;
        int cut = lead ? -t->balance : t->balance;   /* taken off this voice */

        if (!i) {
            p->sings = ARR_WORD;
            p->word = DOO;
        } else {
            p->sings = t->voice[lead].sings;
            p->word = t->voice[lead].word;
        }
        if (!i || cut < 0)
            cut = 0;
        p->level = (uint8_t)(kinds[t->kind].level[i] * (TPL_BALANCE - cut) / TPL_BALANCE);
        p->angle = angle[i];
        p->transpose = 0;
    }
    a->knobs = vb_echo_knobs(t->echo);

    vb_fill(pat, 0, sizeof *pat);
    pat->bars = TPL_BARS;
    pat->swing = gr->swing;
    vb_copy(pat->lift, kinds[t->kind].lift, ARR_PARTS);
    vb_copy(pat->croon, kinds[t->kind].croon, ARR_PARTS);
    for (bar = 0; bar < TPL_BARS; bar++) {
        unsigned at = bar * ARR_BAR_STEPS;
        int root = fold(key + (pr->chord[bar] & 15), 31);       /* G1 to F#2 */
        int next = fold(key + (pr->chord[(bar + 1u) % TPL_BARS] & 15), 31);
        int third = thirds[pr->chord[bar] >> 4], top = tops[pr->chord[bar] >> 4];
        int low = fold(root + third, 55), high = fold(root + top, 60);

        for (k = 0; k < ARR_BAR_STEPS; k++) {
            char c = gr->bass[bar & 1][k];
            int held = (bar & 3) == 3 && k >= hold && k < hold_end;

            line(&pat->step[0][at + k], c, c == 'a' ? next - 1 : root + (c == '3' ? third : c == '5' ? 7 :
                                                                     c == '7' ? top : c == '8' ? 12 : 0));
            c = held ? (k == hold ? 'x' : '-') : gr->chop[k];
            line(&pat->step[1][at + k], c, low);
            line(&pat->step[2][at + k], c, high);
            c = pr->tune[bar][k];
            if (t->own)
                pat->step[TPL_LEAD][at + k] = moved(t->own_lead[at + k], key - 57);
            else
                line(&pat->step[TPL_LEAD][at + k], c,
                     key + (c >= 'v' ? c - 'z' - 1 : c >= 'a' ? c - 'a' + 10 : c - '0'));
        }
    }
    if (t->lead == TPL_LEAD_OFF) {
        vb_fill(pat->step[TPL_LEAD], ARR_TAKE_REST, TPL_STEPS);
    } else if (t->lead < TPL_LEAD_SUNG) {
        /* a word for each note; a key on its own sings the first */
        const uint8_t (*sheet)[LINE] = lyrics[kinds[t->kind].lyric[t->lead - TPL_LEAD_LYRIC]];

        a->part[TPL_LEAD].sings = ARR_WORD;
        a->part[TPL_LEAD].word = sheet[0][0];
        for (i = k = 0; i < TPL_STEPS; i++) {
            uint8_t s = pat->step[TPL_LEAD][i];

            if (!(i % ARR_BAR_STEPS))
                k = 0;
            if (s != ARR_TAKE_REST && s != ARR_TAKE_TIE)
                pat->say[i] = (uint8_t)(sheet[i / ARR_BAR_STEPS][k++ % LINE] + 1);
        }
    }
}

TPL_CODE void tpl_own_begin(song_template *t, arr_pattern *pat)
{
    if (t->lead == TPL_LEAD_OFF)
        t->lead = TPL_LEAD_LYRIC;
    if (t->own)
        return;
    t->own = 1;
    vb_fill(pat->step[TPL_LEAD], ARR_TAKE_REST, TPL_STEPS);
}

TPL_CODE void tpl_own_keep(song_template *t, const arr_pattern *pat)
{
    int up = 57 - tonic(t);
    unsigned i;

    for (i = 0; i < TPL_STEPS; i++)
        t->own_lead[i] = moved(pat->step[TPL_LEAD][i], up);
}

TPL_CODE void tpl_own_drop(song_template *t)
{
    t->own = 0;
    vb_fill(t->own_lead, ARR_TAKE_REST, TPL_STEPS);
}
