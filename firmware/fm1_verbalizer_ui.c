/* SPDX-License-Identifier: MIT */
/* The Verbalizer's pages and controls. See fm1_verbalizer_ui.h. */
#include "fm1_verbalizer_ui.h"

#include "fm1_verbalizer.h"
#include "verbalizer.h"

/* The firmware's program flash is nearly full and none of this runs in the
 * audio interrupt, so on the device it is compiled for size. */
#ifdef __GCC_PI32V2__
#define UI_CODE __attribute__((minsize))
#else
#define UI_CODE
#endif

/* How a knob's 0..255 is stepped and shown. Shown value = knob * mul / div
 * + offset. */
enum { RAW, THIRD, TIME, HZ, HZ2, PITCH, PHONEME, WORD_NAME, ECHO, SWITCH, TEMPO, SYNC, CLOCK_IN,
       ARRANGER, KINDS };

static const struct {
    uint8_t step;      /* knob units per detent */
    uint16_t mul, div;
    int8_t offset;
} kinds[KINDS] = {
    [RAW]     = {1, 1, 1, 0},
    [THIRD]   = {3, 1, 3, 0},        /* the engine divides these by 3 */
    [TIME]    = {1, 7, 5, 0},        /* x2 steps of 700 us, in ms */
    [HZ]      = {1, 1953, 100, 0},   /* 19.53 Hz units */
    [HZ2]     = {1, 3906, 100, 0},   /* 39.06 Hz units */
    [PITCH]   = {21, 1, 21, -6},     /* keys up or down */
    [PHONEME] = {7, 1, 7, 0},
    [WORD_NAME] = {VB_WORD_STEP, 1, VB_WORD_STEP, 0},    /* always the Words mode's knob */
    [ECHO]    = {1, 1, 1, 0},        /* shown and stepped as the original's 8 settings */
    [SWITCH]  = {1, 1, 1, 0},        /* a setting, not a knob: ON or OFF */
    [TEMPO]   = {1, 1, 1, 0},        /* settings: the arranger's BPM, */
    [SYNC]    = {1, 1, 1, 0},        /* AUTO / INT / EXT, */
    [CLOCK_IN] = {1, 1, 1, 0},       /* and the MIDI clock's tempo, shown only */
    [ARRANGER] = {1, 1, 1, 0}        /* the arrangement's: see arranger_scale() */
};

/* Settings that are not one of the sixteen knobs, in the slot's knob field. */
enum { SET_STEREO = 240, SET_CRACKLE = 241, SET_TEMPO = 242, SET_SYNC = 243, SET_CLOCK_IN = 244 };

/* The arrangement's controls, in the knob field of an ARRANGER slot. */
enum { A_PART, A_SINGS, A_TRANSPOSE, A_LEVEL, A_PAN, A_PLAYS,
       A_SONG, A_CHAIN, A_PHRASE, A_HOLD, A_REST, A_STAGGER, A_POSITION,
       A_BARS, A_NOTE, A_SEQ_POSITION,
       A_KEY, A_CHORDS, A_GROOVE, A_LEAD, A_BACKING, A_BALANCE, A_T_ECHO };

enum { L_PHONE, L_TIME, L_VOLUME, L_VIB, L_RATE, L_VOICE, L_F1, L_F2, L_F3, L_F4, L_GLIDE,
       L_BREATH, L_NASAL, L_NFREQ, L_FRIC, L_FFREQ, L_PITCH, L_LENGTH, L_WORD, L_ECHO,
       L_T_RATE, L_S_RATE, L_R_RATE, L_STEREO, L_CRACKLE,
       L_TEMPO, L_SYNC, L_CLOCK_IN, L_PART, L_SINGS, L_TRANSPOSE, L_LEVEL, L_PAN, L_PLAYS,
       L_SONG, L_CHAIN, L_PHRASE, L_HOLD, L_REST, L_STAGGER, L_POSITION,
       L_TRACK, L_BARS, L_NOTE, L_SEQ_POSITION,
       L_KEY, L_CHORDS, L_GROOVE, L_LEAD, L_BACKING, L_BALANCE, L_T_ECHO, LABELS };

static const char labels[LABELS][9] = {
    "PHONEME", "TIME", "VOLUME", "VIB", "RATE", "VOICE", "F1", "F2", "F3", "F4", "GLIDE",
    "BREATH", "NASAL", "N FREQ", "FRIC", "F FREQ", "PITCH", "LENGTH", "WORD", "ECHO",
    "T RATE", "S RATE", "R RATE", "STEREO", "CRACK",
    "TEMPO", "SYNC", "MIDI", "PART", "SINGS", "TRANSP", "LEVEL", "PAN", "PLAYS",
    "SONG", "SLOT", "PHRASE", "HOLD", "REST", "STAGGR", "POSITION",
    "TRACK", "BARS", "NOTE", "POSITION",
    "KEY", "CHORDS", "GROOVE", "LEAD", "BACKING", "BALANCE", "ECHO"
};

/* The popup's long names and descriptions, in the order of the labels. The
 * screen wraps them at 36 characters a line, seven lines at most. */
static const char *const help[LABELS][2] = {
    [L_PHONE]  = {"PHONEME", "THE SOUND THIS PHASE GLIDES TO: A VOWEL, A CONSONANT, A WORD, OFF, OR "
                  "FORMANT, THE TRACT AS THE FORMANT PAGES SET IT. TRIGGER AT KEY DOWN, SUSTAIN WHILE HELD, "
                  "RELEASE AT KEY UP."},
    [L_TIME]   = {"GLIDE TIME", "HOW LONG THIS PHASE TAKES TO GLIDE TO ITS PHONEME, 0 TO 357 MS. "
                  "SHORT GIVES A HARD EDGE, LONG A SLOW MORPH FROM ONE SOUND TO THE NEXT."},
    [L_VOLUME] = {"VOLUME", "HOW LOUD THE VOICE IS IN THIS PHASE: THE GLOTTAL AMPLITUDE. HIGH KEYS ARE "
                  "BACKED OFF A LITTLE, SO A LOW SETTING CAN BE SILENT AT THE TOP OF THE KEYBOARD."},
    [L_VIB]    = {"VIBRATO DEPTH", "HOW FAR THE PITCH WOBBLES. THE RATE IS ITS OWN KNOB. "
                  "THE MOD WHEEL ADDS VIBRATO WHERE THIS SETS LESS; IT NEVER TAKES ANY AWAY."},
    [L_RATE]   = {"VIBRATO RATE", "HOW FAST THE PITCH WOBBLES, FROM STILL TO ABOUT 6.5 HZ."},
    [L_VOICE]  = {"VOICING", "THE BUZZ OF THE VOCAL FOLDS THAT THE FORMANTS SHAPE: THE GLOTTAL "
                  "AMPLITUDE. TURN IT DOWN AND BREATH UP TO WHISPER. ONLY ONE VOICE PLAYS IN FORMANTS MODE."},
    [L_F1]     = {"FORMANT 1", "THE LOWEST RESONANCE OF THE TRACT, IN HZ. MOSTLY HOW OPEN THE MOUTH IS: "
                  "HIGH FOR AN OPEN AH, LOW FOR A CLOSED EE OR OO."},
    [L_F2]     = {"FORMANT 2", "THE SECOND RESONANCE, IN HZ. MOSTLY WHERE THE TONGUE IS: HIGH FOR A FRONT "
                  "VOWEL LIKE EE, LOW FOR A BACK VOWEL LIKE OO."},
    [L_F3]     = {"FORMANT 3", "THE THIRD RESONANCE, IN HZ. IT COLOURS THE VOWEL; PULLED DOWN CLOSE TO "
                  "FORMANT 2 IT GIVES AN R."},
    [L_F4]     = {"FORMANT 4", "THE FOURTH RESONANCE, IN HZ: MORE THE BRIGHTNESS AND SIZE OF THE VOICE "
                  "THAN THE VOWEL."},
    [L_GLIDE]  = {"GLIDE TIME", "HOW LONG THE TRACT TAKES TO MOVE TO NEW SETTINGS, 0 TO 357 MS. "
                  "WHILE A KEY IS HELD THE KNOBS ARE READ AGAIN EACH TIME A GLIDE ENDS."},
    [L_BREATH] = {"ASPIRATION", "BREATH NOISE THROUGH THE TRACT, AS IN H OR A WHISPER. "
                  "THE FORMANTS SHAPE IT LIKE THE VOICE."},
    [L_NASAL]  = {"NASAL AMOUNT", "HOW DEEPLY THE NOSE'S ANTI-RESONANCE CUTS INTO THE SOUND, "
                  "AS IN M, N AND NG."},
    [L_NFREQ]  = {"NASAL FREQUENCY", "WHERE THE NASAL NOTCH SITS, IN HZ."},
    [L_FRIC]   = {"FRICATION", "HISS FROM A NARROW GAP IN THE MOUTH, AS IN S, SH, F AND Z."},
    [L_FFREQ]  = {"FRICATION FREQ", "THE PITCH OF THE HISS, IN HZ: HIGH FOR S, LOWER FOR SH."},
    [L_PITCH]  = {"PITCH OFFSET", "MOVES EVERY KEY UP OR DOWN, -6 TO +6 SEMITONES."},
    [L_LENGTH] = {"WORD LENGTH", "HOW LONG EACH WORD TAKES. IT STRETCHES THE VOWELS AND GLIDES AND "
                  "LEAVES THE CONSONANTS AS THEY ARE."},
    [L_WORD]   = {"WORD", "WHAT THE KEYS SAY: T/S/R, FIRST, OPENS THE TRIGGER, SUSTAIN AND RELEASE "
                  "PAGES; THE TWENTY-FOUR WORDS OPEN WORDS (HOME), EACH SAID AT THE KEY'S PITCH. ON A "
                  "SONG'S PAGES THIS KNOB IS SINGS OR LEAD."},
    [L_ECHO]   = {"ECHO", "ONE OF THE ORIGINAL'S EIGHT ECHO SETTINGS. EACH REPEAT COMES 204 MS AFTER "
                  "THE LAST, LOUDER AS THE SETTING RISES, SOME OF IT CROSSING TO THE OTHER SIDE. "
                  "EACH MODE KEEPS ITS OWN."},
    [L_T_RATE] = {"TRIGGER VIB RATE", "HOW FAST THE PITCH WOBBLES IN THE TRIGGER PHASE, UP TO ABOUT "
                  "6.5 HZ. ITS DEPTH IS VIB ON THE TRIGGER PAGE."},
    [L_S_RATE] = {"SUSTAIN VIB RATE", "HOW FAST THE PITCH WOBBLES WHILE A KEY IS HELD, UP TO ABOUT "
                  "6.5 HZ. ITS DEPTH IS VIB ON THE SUSTAIN PAGE."},
    [L_R_RATE] = {"RELEASE VIB RATE", "HOW FAST THE PITCH WOBBLES AFTER KEY UP, UP TO ABOUT 6.5 HZ. "
                  "ITS DEPTH IS VIB ON THE RELEASE PAGE."},
    [L_STEREO] = {"STEREO", "ON SPREADS THE VOICES LEFT TO RIGHT BY KEY, AS THE ORIGINAL DID. "
                  "OFF SINGS THEM ALL IN THE MIDDLE. CLOCKWISE IS ON."},
    [L_CRACKLE] = {"CRACKLE", "ON LETS LOUD VOICES OVERFLOW AND CRACKLE AS ON THE PROPELLER. OFF, "
                  "THE DEFAULT, KEEPS THEM CLEAN. CLOCKWISE IS ON."},
    [L_TEMPO]  = {"TEMPO", "THE CHOSEN SONG'S OWN TEMPO, 20 TO 300 BPM. A FAST TURN MOVES "
                  "FIVE AT A TIME. MIDI CLOCK TAKES OVER WHEN SYNC LETS IT."},
    [L_SYNC]   = {"MIDI SYNC", "AUTO FOLLOWS MIDI CLOCK WHILE IT COMES AND ITS OWN TEMPO OTHERWISE. "
                  "INT IGNORES MIDI CLOCK AND TRANSPORT. EXT MOVES ONLY ON MIDI CLOCK."},
    [L_CLOCK_IN] = {"MIDI CLOCK IN", "THE TEMPO OF THE MIDI CLOCK COMING IN, OR NONE. "
                  "IT IS ONLY SHOWN: TURNING THIS KNOB DOES NOTHING."},
    [L_PART]   = {"PART", "WHICH OF THE FOUR VOICES THIS PAGE EDITS: BASS, TENOR, ALTO OR SOPRANO, OR A "
                  "SEQUENCE'S TRACK. A STAR AND A NUMBER MEAN IT HAS A TAKE RECORDED WITH REC FOR THAT PHRASE."},
    [L_SINGS]  = {"SINGS", "WHAT THE PART SINGS: THE HYMN'S VOWEL, SEVEN, ONE OF THE WORDS, OR T/S/R, "
                  "THE TRIGGER, SUSTAIN AND RELEASE KNOBS. ON THIS PAGE THE KEYS SING IT TOO. "
                  "ALGORITHM TURNS IT HERE AS WELL."},
    [L_TRANSPOSE] = {"TRANSPOSE", "MOVES THE PART UP OR DOWN, -24 TO +24 SEMITONES."},
    [L_LEVEL]  = {"LEVEL", "THE PART'S VOLUME, 0 TO 100."},
    [L_PAN]    = {"PAN", "WHERE THE PART SITS, FROM -50 AT THE LEFT TO +50 AT THE RIGHT."},
    [L_PLAYS]  = {"PLAYS", "ON, MUTE OR SOLO. ONCE ANY PART IS SOLOED ONLY THE SOLOED PARTS SING. "
                  "SEQ HELD WITH F3 TO G#3 MUTES PARTS AS IT PLAYS."},
    [L_SONG]   = {"SONG", "WHAT PLAY PLAYS: SEQ 1 TO 4, BACKINGS TO SING OVER AND RECORD (REC), OR LOOPS OF YOUR OWN; SHANTY, "
                  "LOUNGE, CHIP, FOLK AND WEAVE, SONGS TO BEND; ARR 1 TO 6, ARRANGEMENTS OF THE HYMN; SEVEN AND HYMN AS CHIP GRACEY'S PROPELLER SANG THEM. "
                  "SEQ (BUTTON) OPENS ITS PAGES."},
    [L_CHAIN]  = {"CHAIN SLOT", "WHICH STEP OF THE ARRANGEMENT'S CHAIN PHRASE EDITS, OF UP TO SIXTEEN. "
                  "ONE PAST THE END ADDS A STEP."},
    [L_PHRASE] = {"PHRASE", "WHICH OF THE HYMN'S FOUR EIGHT-BEAT PHRASES THIS SLOT PLAYS; OR END, "
                  "TO STOP THERE, OR LOOP, TO GO BACK TO THE START THERE."},
    [L_HOLD]   = {"FERMATA HOLD", "HOW MANY BEATS THE HELD NOTE AT THE END OF EACH PHRASE SOUNDS, "
                  "1 TO 8."},
    [L_REST]   = {"FERMATA REST", "HOW MANY BEATS OF SILENCE FOLLOW THE HELD NOTE AT THE END OF EACH "
                  "PHRASE, 0 TO 4."},
    [L_POSITION] = {"POSITION", "WITH REC ON: WHERE IN THE SCORE THE KEYS WRITE, PHRASE:BEAT.SIXTEENTH. "
                  "A KEY GIVES THE PART'S NOTE THERE ITS PITCH AND MOVES ON TO THE NEXT; ON A REST "
                  "IT STARTS A NOTE. THE PART'S TAKE MOVES TO THAT PHRASE."},
    [L_STAGGER] = {"STAGGER", "HOW THE PARTS ENTER: OFF ALL TOGETHER; ORIG EVERY NOTE WHERE THE "
                  "PROPELLER SANG IT (NO CHAIN, NO REC); CANON N EACH PART N BEATS AFTER THE ONE BELOW."},
    [L_TRACK]  = {"TRACK", "WHICH OF THE SEQUENCE'S FOUR TRACKS THE KEYS PLAY AND REC WRITES, AND WHAT IT "
                  "SINGS: ALGORITHM CHANGES THAT. WITH REC ON, REC AGAIN GOES TO THE NEXT TRACK."},
    [L_BARS]   = {"LOOP LENGTH", "HOW MANY BARS OF FOUR BEATS GO ROUND, 1 TO 4. NOTES PAST THE END ARE "
                  "KEPT FOR WHEN IT IS LONGER AGAIN."},
    [L_NOTE]   = {"NOTE LENGTH", "HOW LONG A NOTE A KEY WRITES, OR A REST A TAP ON SEQ, WITH REC ON AND "
                  "NOTHING PLAYING. WHILE THE LOOP PLAYS, A NOTE IS AS LONG AS THE KEY IS HELD."},
    [L_SEQ_POSITION] = {"POSITION", "WITH REC ON: WHERE IN THE LOOP THE NEXT KEY WRITES, "
                  "BAR:BEAT.SIXTEENTH."},
    [L_KEY]    = {"KEY", "THE KEY OF THE WHOLE SONG, YOUR OWN LEAD TOO."},
    [L_CHORDS] = {"CHORDS", "SIX CHORD PROGRESSIONS, EACH WITH ITS OWN TUNE."},
    [L_GROOVE] = {"GROOVE", "FROM SPARSE TO BUSY: THE BASS LINE, WHERE THE BACKING VOICES SING AND, IN "
                  "SOME, HOW HARD IT SWINGS."},
    [L_LEAD]   = {"LEAD VOICE", "WHAT THE LEAD SINGS: OFF, TO PLAY IT YOURSELF; LYRIC 1 TO 3, A WORD A "
                  "NOTE; OR ONE SOUND ON EVERY NOTE. ON THESE PAGES THE KEYS SING IT. REC WRITES A "
                  "LEAD OF YOUR OWN."},
    [L_BACKING] = {"BACKING VOICES", "WHAT THE TWO BACKING VOICES SING: THE CHORD, LEFT AND RIGHT."},
    [L_BALANCE] = {"BALANCE", "THE LEAD AGAINST THE BACKING VOICES: LEFT FOR MORE BACKING, RIGHT FOR "
                  "MORE LEAD. THE BASS STAYS."},
    [L_T_ECHO] = {"ECHO", "THE SONG'S ECHO, 0 TO 7. AT 73 BPM EACH REPEAT IS A SIXTEENTH NOTE."}
};

struct ctl { uint8_t knob, kind, label; };

#define NONE {255, 0, 0}
/* The page leaves the engine's mode as it is. */
#define KEEP_MODE 255

/* ALGORITHM and PRESETS, the same on every page. */
#ifndef VB_NO_EXTRAS
static const struct ctl word_ctl = {VB_POT_WORD, WORD_NAME, L_WORD};
#else
static const struct ctl word_ctl = NONE; /* the one word needs no choosing */
#endif
static const struct ctl song_ctl = {A_SONG, ARRANGER, L_SONG};
static const struct ctl sings_ctl = {A_SINGS, ARRANGER, L_SINGS};
static const struct ctl lead_ctl = {A_LEAD, ARRANGER, L_LEAD};
static const struct ctl note_ctl = {A_NOTE, ARRANGER, L_NOTE};
static const struct ctl seq_position_ctl = {A_SEQ_POSITION, ARRANGER, L_SEQ_POSITION};
static const struct ctl no_ctl = NONE;

static const struct {
    char name[10];
    uint8_t mode;
    struct ctl knob[4];   /* KNOB 1..4 */
    const char *help;
} pages[FM1_VB_PAGES] = {
    {"WORDS", VB_MODE_WORDS,
        {{VB_POT_WORD_TIME, TIME, L_LENGTH}, NONE, NONE, NONE},
        "WORDS MODE: EACH KEY SAYS THE WORD CHOSEN WITH ALGORITHM, ONCE, AT ITS PITCH."},
    {"TRIGGER", VB_MODE_TSR,
        {{VB_POT_TRIG_PHONEME, PHONEME, L_PHONE}, {VB_POT_TRIG_TIME, TIME, L_TIME},
         {VB_POT_TRIG_VOLUME, THIRD, L_VOLUME}, {VB_POT_TRIG_VIB_DEPTH, THIRD, L_VIB}},
        "TRIGGER / SUSTAIN / RELEASE MODE. THE SOUND A KEY GLIDES TO WHEN IT GOES DOWN."},
    {"SUSTAIN", VB_MODE_TSR,
        {{VB_POT_SUS_PHONEME, PHONEME, L_PHONE}, {VB_POT_SUS_TIME, TIME, L_TIME},
         {VB_POT_SUS_VOLUME, THIRD, L_VOLUME}, {VB_POT_SUS_VIB_DEPTH, THIRD, L_VIB}},
        "THE SOUND A HELD KEY GLIDES TO, AGAIN AND AGAIN WHILE IT IS DOWN."},
    {"RELEASE", VB_MODE_TSR,
        {{VB_POT_REL_PHONEME, PHONEME, L_PHONE}, {VB_POT_REL_TIME, TIME, L_TIME},
         {VB_POT_REL_VOLUME, THIRD, L_VOLUME}, {VB_POT_REL_VIB_DEPTH, THIRD, L_VIB}},
        "THE SOUND A KEY GLIDES TO WHEN IT IS LET GO, BEFORE A 7 MS FADE."},
    /* The vibrato rates of the three phases side by side; the depths are on
     * the three pages before. */
    {"VIBRATO", VB_MODE_TSR,
        {{VB_POT_TRIG_VIB_RATE, THIRD, L_T_RATE}, {VB_POT_SUS_VIB_RATE, THIRD, L_S_RATE},
         {VB_POT_REL_VIB_RATE, THIRD, L_R_RATE}, NONE},
        "THE VIBRATO RATE OF EACH PHASE. THE DEPTHS ARE VIB ON THE TRIGGER, SUSTAIN AND RELEASE PAGES."},
    {"FORMANT 1", VB_MODE_FORMANTS,
        {{VB_POT_FM_F1, HZ, L_F1}, {VB_POT_FM_F2, HZ, L_F2},
         {VB_POT_FM_F3, HZ, L_F3}, {VB_POT_FM_F4, HZ, L_F4}},
        "FORMANTS MODE: THE TRACT BY HAND. THE FOUR RESONANCES THAT MAKE THE VOWEL."},
    {"FORMANT 2", VB_MODE_FORMANTS,
        {{VB_POT_FM_GA, THIRD, L_VOICE}, {VB_POT_FM_AA, RAW, L_BREATH},
         {VB_POT_FM_PITCH, PITCH, L_PITCH}, {VB_POT_FM_TIME, TIME, L_GLIDE}},
        "FORMANTS MODE: THE SOURCE. VOICE AND BREATH, PITCH AND GLIDE."},
    {"FORMANT 3", VB_MODE_FORMANTS,
        {{VB_POT_FM_NA, RAW, L_NASAL}, {VB_POT_FM_NF, HZ, L_NFREQ},
         {VB_POT_FM_FA, RAW, L_FRIC}, {VB_POT_FM_FF, HZ2, L_FFREQ}},
        "FORMANTS MODE: THE NOSE AND THE HISS, FOR M, N, S AND SH."},
    {"FORMANT 4", VB_MODE_FORMANTS,
        {{VB_POT_FM_VP, THIRD, L_VIB}, {VB_POT_FM_VR, THIRD, L_RATE}, NONE, NONE},
        "FORMANTS MODE: VIBRATO."},
    /* The echo is the current mode's: each mode keeps its own. Stereo and
     * crackle are the instrument's, and are not saved. */
    {"SPACE", KEEP_MODE,
        {{VB_POT_SPACE, ECHO, L_ECHO}, {SET_STEREO, SWITCH, L_STEREO}, {SET_CRACKLE, SWITCH, L_CRACKLE},
         NONE},
        "THE ROOM: ECHO, STEREO SPREAD AND CRACKLE. THE MODE STAYS AS IT WAS."},
    /* The arranger's clock (docs/arranger-plan.md): its own tempo, whether
     * it follows MIDI clock, the tempo of the MIDI clock coming in, and how
     * the parts enter. */
    {"CLOCK", KEEP_MODE,
        {{SET_TEMPO, TEMPO, L_TEMPO}, {SET_SYNC, SYNC, L_SYNC}, {SET_CLOCK_IN, CLOCK_IN, L_CLOCK_IN},
         {A_STAGGER, ARRANGER, L_STAGGER}},
        "THE ARRANGEMENT'S TIME: ITS TEMPO, MIDI SYNC, THE MIDI CLOCK COMING IN, AND THE STAGGER."},
    /* A sequence (arr_pattern), for SEQ 1-4 only: one track at a time. */
    {"SEQUENCE", KEEP_MODE,
        {{A_PART, ARRANGER, L_TRACK}, {A_BARS, ARRANGER, L_BARS},
         {A_NOTE, ARRANGER, L_NOTE}, {SET_TEMPO, TEMPO, L_TEMPO}},
        "A LOOP OF FOUR TRACKS. REC, THEN PRESS KEYS: EACH WRITES A NOTE. REC AGAIN: THE NEXT TRACK. "
        "PLAY LOOPS IT. SEQ TAPPED IS A REST; SEQ HELD + REC CLEARS THE TRACK."},
    /* The arranger (docs/arranger-plan.md): one part of the arrangement at a
     * time, then the song: its chain of phrases and the fermata. All edit
     * the arrangement chosen with SONG. */
    {"PARTS", KEEP_MODE,
        {{A_PART, ARRANGER, L_PART}, {A_SINGS, ARRANGER, L_SINGS},
         {A_TRANSPOSE, ARRANGER, L_TRANSPOSE}, {A_POSITION, ARRANGER, L_POSITION}},
        "ONE PART OF THE ARRANGEMENT: WHAT IT SINGS AND IN WHAT KEY; THE KEYS SING IT. REC "
        "WRITES ITS NOTES FROM THE KEYS AT POSITION (KNOB 4)."},
    {"MIX", KEEP_MODE,
        {{A_PART, ARRANGER, L_PART}, {A_LEVEL, ARRANGER, L_LEVEL},
         {A_PAN, ARRANGER, L_PAN}, {A_PLAYS, ARRANGER, L_PLAYS}},
        "EACH PART'S LEVEL, PLACE, MUTE AND SOLO."},
    {"SONG", KEEP_MODE,
        {{A_CHAIN, ARRANGER, L_CHAIN}, {A_PHRASE, ARRANGER, L_PHRASE},
         {A_HOLD, ARRANGER, L_HOLD}, {A_REST, ARRANGER, L_REST}},
        "THE ARRANGEMENT'S CHAIN OF PHRASES, AND THE FERMATA AT THE END OF EACH."},
    /* A song template (engine/song_template.h): eight settings. */
    {"TEMPLATE", KEEP_MODE,
        {{A_KEY, ARRANGER, L_KEY}, {A_CHORDS, ARRANGER, L_CHORDS},
         {A_GROOVE, ARRANGER, L_GROOVE}, {SET_TEMPO, TEMPO, L_TEMPO}},
        "A WRITTEN SONG TO BEND. PLAY STARTS IT; THE KEYS SING THE LEAD OVER IT. SEQ HELD + REC BRINGS "
        "THE WRITTEN LEAD BACK, AND AGAIN THE WHOLE SONG AS WRITTEN."},
    {"VOICES", KEEP_MODE,
        {{A_LEAD, ARRANGER, L_LEAD}, {A_BACKING, ARRANGER, L_BACKING},
         {A_BALANCE, ARRANGER, L_BALANCE}, {A_T_ECHO, ARRANGER, L_T_ECHO}},
        "THE SONG'S VOICES. REC WRITES A LEAD OF YOUR OWN FROM THE KEYS, IN TIME WHILE IT PLAYS; "
        "THEN KNOB 3 IS NOTE AND KNOB 4 POSITION."}
};

static const char sync_names[3][5] = {"AUTO", "INT", "EXT"};
static const char plays_names[3][5] = {"ON", "MUTE", "SOLO"};
static const char key_names[12][3] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char template_names[TPL_KINDS][7] = {"SHANTY", "LOUNGE", "CHIP", "FOLK", "WEAVE"};
static const char chords_names[TPL_KINDS][TPL_CHORDS][8] = {
    {"BOSUN", "TIDE", "ANCHOR", "HARBOR", "GALE", "LANTERN"},
    {"MOON", "VELVET", "SMOKE", "NEON", "MARTINI", "RAIN"},
    {"LEVEL 1", "CASTLE", "SPACE", "BOSS", "VICTORY", "PIXEL"},
    {"CABIN", "RAILWAY", "RAGTIME", "HOLLOW", "GOSPEL", "SWEETIE"},
    {"WARP", "WEFT", "SHUTTLE", "LOOM", "SKEIN", "QUILT"}};
static const char groove_names[TPL_KINDS][TPL_GROOVES][9] = {
    {"DRIFT", "CAPSTAN", "JIG", "HAUL", "STORM"},
    {"STRAIGHT", "EASY", "SWING", "SHUFFLE", "HARD"},
    {"BLIP", "ARP", "BOUNCE", "SHUFFLE", "TURBO"},
    {"PORCH", "RADIO", "HOEDOWN", "TRAIN", "REEL"},
    {"THREAD", "BRAID", "SWAY", "KNOT", "LACE"}};

/* Phonemes by name (docs/phonemes.md), five characters each. Below 3 is
 * silence. Without the extras 20..33 and 36 are all the same noise, so only
 * 3..20, the word (34) and the nasal "ah" (35) are named and offered. */
#ifndef VB_NO_EXTRAS
enum { FIRST_NAMED = 3, LAST_PHONEME = 36, OFF = 2 };
#else
enum { FIRST_NAMED = 3, NOISE = 20, WORD = 34, LAST_PHONEME = 35, OFF = 2 };
#endif
/* FORMANT is phoneme 1 (a spare silence in the original), offered at the
 * end of the list: this position. */
enum { FORMANT_AT = LAST_PHONEME + 1 };
static const char phonemes[] =
    "SOAP\0BEET\0HAT\0\0HOT\0\0RR\0\0\0BALL\0EE\0\0\0I\0\0\0\0E\0\0\0\0A\0\0\0\0"
    "O\0\0\0\0OH\0\0\0FOOT\0BOOT\0R\0\0\0\0L\0\0\0\0UH\0\0\0"
    "NOISE"
#ifndef VB_NO_EXTRAS
    "M\0\0\0\0N\0\0\0\0NG\0\0\0W\0\0\0\0Y\0\0\0\0H\0\0\0\0F\0\0\0\0"
    "S\0\0\0\0SH\0\0\0V\0\0\0\0Z\0\0\0\0B\0\0\0\0D\0\0\0\0"
    "BLAH\0AH\0\0\0G\0\0\0";

/* The words of Words mode, seven characters each. */
static const char words[VB_WORDS][7] = {
    "BLAH", "YEAH", "WOW", "WHY", "YOU", "OH", "LA", "AH-OO", "REALLY",
    "MAMA", "NO", "NOW", "ONE", "AMEN", "YES", "HELLO", "ROBOT", "SEVEN",
    "DOO", "SND-SYS", "CHANT", "HEAVE", "HO", "AWAY"
};
#else
    "BLAH\0AH\0\0\0";
#endif

UI_CODE static void copy(char *out, const char *from, unsigned most)
{
    while (most-- && *from)
        *out++ = *from++;
    *out = 0;
}

static uint8_t editing;   /* REC on Parts or Sequence: KNOB 4 is POSITION */

UI_CODE void fm1_vb_set_editing(int on)
{
    editing = on != 0;
}

UI_CODE int fm1_vb_editing(void)
{
    return editing;
}

UI_CODE static const struct ctl *ctl_of(unsigned page, unsigned slot)
{
    if (page >= FM1_VB_PAGES || slot >= FM1_VB_SLOTS)
        return &no_ctl;
    if (page == FM1_VB_PARTS) {
        if (slot == FM1_VB_SLOT_WORD)
            slot = 2;           /* ALGORITHM is SINGS here, as KNOB 2 */
        else if (slot == 4 && !editing)
            return &no_ctl;
    }
    if (page == FM1_VB_SEQUENCE) {
        if (slot == FM1_VB_SLOT_WORD)
            return &sings_ctl;
        if (slot == 4 && editing)
            return &seq_position_ctl;
    }
    if (page == FM1_VB_TEMPLATE || page == FM1_VB_VOICES) {
        if (slot == FM1_VB_SLOT_WORD)
            return &lead_ctl;
        if (page == FM1_VB_VOICES && editing && slot == 3)
            return &note_ctl;
        if (page == FM1_VB_VOICES && editing && slot == 4)
            return &seq_position_ctl;
    }
    if (page == FM1_VB_CLOCK && slot == 4 && fm1_verbalizer_pattern())
        return &no_ctl;         /* a loop has no stagger */
    if (slot == FM1_VB_SLOT_WORD)
        return &word_ctl;
    if (slot == FM1_VB_SLOT_SONG)
        return &song_ctl;
    return &pages[page].knob[slot - 1];
}

/* The knob a control turns: the Words mode's for WORD, wherever the
 * instrument is; the current mode's for the rest. */
UI_CODE static unsigned knob_get(const struct ctl *c)
{
    return c->kind == WORD_NAME ? fm1_verbalizer_mode_knob(VB_MODE_WORDS, c->knob)
                                : fm1_verbalizer_knob(c->knob);
}

UI_CODE static void knob_set(const struct ctl *c, unsigned value)
{
    if (c->kind == WORD_NAME)
        (void)fm1_verbalizer_set_mode_knob(VB_MODE_WORDS, c->knob, value);
    else
        (void)fm1_verbalizer_set_knob(c->knob, value);
}

UI_CODE const char *fm1_vb_page_name(unsigned page)
{
    return page < FM1_VB_PAGES ? pages[page].name : "";
}

UI_CODE const char *fm1_vb_page_help(unsigned page)
{
    return page < FM1_VB_PAGES ? pages[page].help : "";
}

UI_CODE int fm1_vb_page_shown(unsigned page)
{
    if (page == FM1_VB_TEMPLATE || page == FM1_VB_VOICES || page == FM1_VB_MIX)
        return (fm1_verbalizer_template() != 0) == (page != FM1_VB_MIX);
    if (page == FM1_VB_SEQUENCE)
        return fm1_vb_song_page() == FM1_VB_SEQUENCE;
    if (page == FM1_VB_PARTS || page == FM1_VB_SONG)
        return !fm1_verbalizer_pattern();
    return page < FM1_VB_PAGES;
}

UI_CODE unsigned fm1_vb_song_page(void)
{
    return fm1_verbalizer_template() ? FM1_VB_TEMPLATE : fm1_verbalizer_pattern() ? FM1_VB_SEQUENCE : FM1_VB_PARTS;
}

UI_CODE int fm1_vb_page_sings(unsigned page)
{
    return page == FM1_VB_TEMPLATE || fm1_vb_page_writes(page);
}

UI_CODE int fm1_vb_page_writes(unsigned page)
{
    return page == FM1_VB_PARTS || page == FM1_VB_SEQUENCE || page == FM1_VB_VOICES;
}

UI_CODE unsigned fm1_vb_page_order(unsigned page)
{
    unsigned p, n = 0;

    for (p = 0; p < page; p++)
        n += fm1_vb_page_shown(p) != 0;
    return n;
}

UI_CODE unsigned fm1_vb_page_count(void)
{
    return fm1_vb_page_order(FM1_VB_PAGES);
}

UI_CODE unsigned fm1_vb_page_at(unsigned place)
{
    unsigned p;

    for (p = 0; p < FM1_VB_PAGES; p++)
        if (fm1_vb_page_shown(p) && !place--)
            return p;
    return 0;
}

UI_CODE unsigned fm1_vb_mode_page(unsigned mode)
{
    return mode == VB_MODE_TSR ? FM1_VB_TRIGGER : mode == VB_MODE_FORMANTS ? FM1_VB_FORMANT1 : FM1_VB_WORDS;
}

UI_CODE void fm1_vb_page_open(unsigned page)
{
    if (page < FM1_VB_PAGES && pages[page].mode != KEEP_MODE)
        (void)fm1_verbalizer_set_mode(pages[page].mode);
}

/* A setting's state, 0 or 1. */
UI_CODE static unsigned setting(unsigned knob)
{
    return knob == SET_STEREO ? fm1_verbalizer_stereo() : fm1_verbalizer_crackle();
}

/* ---- the arranger's pages ------------------------------------------- */

static uint8_t part_shown, chain_shown;   /* PART and SLOT: which one is edited */
static uint8_t position;                   /* POSITION: where the keys write */

/* The part the keys sing and REC writes: PART's, or a template's lead. */
UI_CODE static unsigned track(void)
{
    return fm1_verbalizer_template() ? TPL_LEAD : part_shown;
}

UI_CODE unsigned fm1_vb_cursor(unsigned page)
{
    return page == FM1_VB_SONG ? chain_shown : track();
}

UI_CODE unsigned fm1_vb_position(void)
{
    return position;
}

UI_CODE void fm1_vb_edit_key(unsigned gp)
{
    position = (uint8_t)arr_edit_note(fm1_verbalizer_edit(), (int)part_shown, position, gp);
    (void)fm1_verbalizer_commit();
}

/* ---- writing a sequence ---------------------------------------------- */

static uint8_t seq_position, seq_note = 2;  /* POSITION, and NOTE: a quarter */
static const uint8_t note_steps[5] = {1, 2, 4, 8, 16};
static const char note_names[5][5] = {"1/16", "1/8", "1/4", "1/2", "BAR"};
/* the key held while the loop plays: its note is written as short as can
 * be at key down, and stretched when the key is let go */
static uint8_t held_gp, held_at;
static int16_t held_tick;

UI_CODE static unsigned seq_steps(void)
{
    const arr_pattern *pat = fm1_verbalizer_pattern();
    return pat ? (unsigned)pat->bars * ARR_BAR_STEPS : ARR_BAR_STEPS;
}

UI_CODE unsigned fm1_vb_seq_position(void)
{
    return seq_position < seq_steps() ? seq_position : seq_steps() - 1;
}

UI_CODE unsigned fm1_vb_seq_length(void)
{
    return note_steps[seq_note];
}

UI_CODE void fm1_vb_seq_track(unsigned to)
{
    if (!fm1_verbalizer_template())
        part_shown = (uint8_t)(to & (ARR_PARTS - 1));
    seq_position = 0;
    held_gp = 0;
}

/* A sequence's track to sing next: the first with no notes, or the last. */
UI_CODE void fm1_vb_seq_pick(void)
{
    const arr_pattern *pat = fm1_verbalizer_pattern();
    unsigned to, i, steps;

    if (!pat || fm1_verbalizer_template())
        return;
    for (to = 0; to < ARR_PARTS - 1; to++) {
        for (i = steps = 0; i < ARR_SEQ_STEPS; i++)
            steps |= pat->step[to][i];
        if (!steps)
            break;
    }
    fm1_vb_seq_track(to);
}

/* Write into the track. A template's is the player's own lead, which takes
 * the written one's place with the first note. */
UI_CODE static unsigned seq_put(arr_pattern *pat, unsigned at, unsigned gp, unsigned length)
{
    song_template *t = fm1_verbalizer_template();

    if (t)
        tpl_own_begin(t, pat);
    at = arr_pattern_write(pat, track(), at, gp, length);
    if (t)
        tpl_own_keep(t, pat);
    return at;
}

/* at POSITION, with nothing playing */
UI_CODE static int seq_write(arr_pattern *pat, unsigned gp)
{
    seq_position = (uint8_t)seq_put(pat, fm1_vb_seq_position(), gp, fm1_vb_seq_length());
    (void)fm1_verbalizer_commit();
    return !seq_position;
}

UI_CODE int fm1_vb_seq_rest(void)
{
    arr_pattern *pat = fm1_verbalizer_pattern();
    return pat ? seq_write(pat, ARR_TAKE_REST) : 0;
}

UI_CODE int fm1_vb_seq_clear(void)
{
    arr_pattern *pat = fm1_verbalizer_pattern();
    if (!pat)
        return 0;
    if (arr_pattern_empty(pat)) {
        fm1_verbalizer_sequence_reset();
        fm1_vb_seq_pick();
        return 1;
    }
    vb_fill(pat->step[part_shown], ARR_TAKE_REST, sizeof pat->step[part_shown]);
    if (pat->lift[0] && arr_pattern_empty(pat))
        arr_sequence_default(fm1_verbalizer_edit(), pat);   /* a backing's last notes: a plain one */
    fm1_vb_seq_track(part_shown);
    (void)fm1_verbalizer_commit();
    return 0;
}

UI_CODE static void seq_stretch(arr_pattern *pat, int tick)
{
    int loop = (int)seq_steps() * ARR_STEP_TICKS, held = tick - held_tick;

    while (held < 0)
        held += loop;
    (void)seq_put(pat, held_at, held_gp, (unsigned)(held + ARR_STEP_TICKS / 2) / ARR_STEP_TICKS);
    held_gp = 0;
}

UI_CODE int fm1_vb_seq_note(const fm1_note_event *e)
{
    arr_pattern *pat = fm1_verbalizer_pattern();

    if (!pat)
        return 0;
    if (e->tick < 0) {
        held_gp = 0;
        return e->down ? seq_write(pat, e->gp) : 0;
    }
    if (e->down) {
        if (held_gp)
            seq_stretch(pat, e->tick);      /* one note at a time */
        held_gp = e->gp;
        held_tick = e->tick;
        held_at = (uint8_t)((unsigned)(e->tick + ARR_STEP_TICKS / 2) / ARR_STEP_TICKS % seq_steps());
        (void)seq_put(pat, held_at, held_gp, 1);
    } else if (held_gp && held_gp == e->gp) {
        seq_stretch(pat, e->tick);
    } else {
        return 0;
    }
    (void)fm1_verbalizer_commit();
    return 0;
}

static const char part_names[ARR_PARTS][6] = {"BASS", "TENOR", "ALTO", "SOPR"};

/* `value` as text, with a sign if asked */
UI_CODE static void decimal_text(char *out, int value, int sign)
{
    char digits[6];
    unsigned n = 0, magnitude;

    if (value < 0) {
        *out++ = '-';
        value = -value;
    } else if (sign && value) {
        *out++ = '+';
    }
    magnitude = (unsigned)value;
    do
        digits[n++] = (char)('0' + magnitude % 10U);
    while ((magnitude /= 10U) && n < sizeof digits);
    while (n)
        *out++ = digits[--n];
    *out = 0;
}

UI_CODE static int clampi(int x, int lo, int hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

/* What a chain slot holds: its phrase 0..3, or 4 the end there, or 5 a loop
 * back to the start there; 6 past the end. */
enum { CH_END = 4, CH_LOOP = 5, CH_PAST = 6 };

/*
 * What a part sings, as one list for the SINGS control: the hymn's vowel,
 * Seven's "seven", the words of Words mode (all but its own "seven", which
 * would read the same as the demo's), and a keystroke on the Trigger /
 * Sustain / Release knobs.
 */
#ifndef VB_NO_EXTRAS
#define SUNG_WORDS (VB_WORDS - 1)
#define SKIP_WORD  VB_WORD_SEVEN
#else
#define SUNG_WORDS VB_WORDS
#define SKIP_WORD  VB_WORDS
#endif
#define SINGS_COUNT (2 + SUNG_WORDS + 1)

UI_CODE static int sings_index(const arr_part *p)
{
    switch (p->sings) {
    case ARR_SEVEN: return 1;
    case ARR_WORD:  return p->word == SKIP_WORD ? 1 : 2 + p->word - (p->word > SKIP_WORD);
    case ARR_TSR:   return SINGS_COUNT - 1;
    default:        return 0;
    }
}

UI_CODE static void set_sings(arr_part *p, int i)
{
    if (i <= 0) {
        p->sings = ARR_VOWEL;
    } else if (i == 1) {
        p->sings = ARR_SEVEN;
    } else if (i >= SINGS_COUNT - 1) {
        p->sings = ARR_TSR;
    } else {
        p->sings = ARR_WORD;
        p->word = (uint8_t)(i - 2 + (i - 2 >= SKIP_WORD));
    }
}

/* A template's voice (0 the backing, 1 the lead) as a place in that list. */
UI_CODE static int voice_index(const song_template *t, unsigned i)
{
    arr_part p = {0};

    p.sings = t->voice[i].sings;
    p.word = t->voice[i].word;
    return sings_index(&p);
}

UI_CODE static void set_voice(song_template *t, unsigned i, int to)
{
    arr_part p = {0};

    set_sings(&p, to);
    t->voice[i].sings = p.sings;
    t->voice[i].word = p.word;
}

UI_CODE static void sings_text(int i, char *out)
{
    if (i == 0)
        copy(out, "VOWEL", 5);
    else if (i == 1)
        copy(out, "SEVEN", 5);
    else if (i == SINGS_COUNT - 1)
        copy(out, "T/S/R", 5);
    else
#ifndef VB_NO_EXTRAS
        copy(out, words[i - 2 + (i - 2 >= SKIP_WORD)], 7);
#else
        copy(out, "BLAH", 4);
#endif
}

UI_CODE void fm1_vb_part_sings(unsigned part, char out[FM1_VB_TEXT])
{
    sings_text(sings_index(&fm1_verbalizer_edit()->part[part & (ARR_PARTS - 1u)]), out);
}

UI_CODE static unsigned chain_value(const arrangement *a, unsigned at)
{
    if (at < a->chain_length)
        return a->chain[at];
    if (at > a->chain_length)
        return CH_PAST;
    return a->loop_end != ARR_NO_LOOP ? CH_LOOP : CH_END;
}

/* An arrangement control's scale. Its positions are what the control
 * shows: the part's number, the level in percent, the stagger as OFF,
 * ORIG, CANON 1..8. */
UI_CODE static void arranger_scale(unsigned control, fm1_vb_scale *s)
{
    const arrangement *a = fm1_verbalizer_edit();
    const arr_part *p = &a->part[part_shown];
    const song_template *t = fm1_verbalizer_template();

    s->lo = 0;
    s->step = 1;
    switch (control) {
    case A_PART:      s->at = part_shown; s->hi = ARR_PARTS - 1; return;
    case A_SINGS:     s->at = sings_index(p); s->hi = SINGS_COUNT - 1; return;
    case A_TRANSPOSE: s->at = p->transpose; s->lo = -24; s->hi = 24; return;
    case A_LEVEL:     s->at = (p->level * 100 + 127) / 255; s->hi = 100; s->step = 5; return;
    case A_PAN:
        s->at = ((int)p->angle * 100 + 32767) / 65535 - 50;
        s->lo = -50; s->hi = 50; s->step = 5;
        return;
    case A_PLAYS:     s->at = p->solo ? 2 : p->mute ? 1 : 0; s->hi = 2; return;
    case A_SONG:
        s->at = (int)fm1_verbalizer_song();
        s->hi = FM1_SONG_COUNT - 1;
        return;
    case A_CHAIN:
        s->at = chain_shown;
        s->hi = clampi(a->chain_length, 0, ARR_CHAIN - 1);
        return;
    case A_PHRASE:
        /* 1, 2, 3, 4, END, LOOP; the first slot cannot end or loop, and a
         * slot past the end has nothing to choose */
        s->at = (int)chain_value(a, chain_shown);
        s->hi = chain_shown ? CH_LOOP : CH_END - 1;
        if (s->at == CH_PAST)
            s->lo = s->hi = CH_PAST;
        return;
    case A_HOLD:      s->at = a->fermata_hold; s->lo = 1; s->hi = ARR_HOLD_MAX; return;
    case A_REST:      s->at = a->fermata_rest; s->hi = ARR_REST_MAX; return;
    case A_STAGGER:
        s->at = a->stagger == ARR_STAGGER_CANON ? 1 + a->canon_beats : a->stagger == ARR_STAGGER_ORIGINAL;
        s->hi = 9;
        return;
    case A_POSITION:  s->at = position; s->hi = ARR_POSITIONS - 1; return;
    case A_BARS:
        s->at = (int)seq_steps() / ARR_BAR_STEPS;
        s->lo = 1;
        s->hi = ARR_SEQ_BARS;
        return;
    case A_NOTE:      s->at = seq_note; s->hi = 4; return;
    case A_SEQ_POSITION:
        s->at = (int)fm1_vb_seq_position();
        s->hi = (int)seq_steps() - 1;
        return;
    default:
        s->at = s->hi = 0;
    }
    if (!t)
        return;
    switch (control) {
    case A_KEY:       s->at = t->key; s->hi = 11; return;
    case A_CHORDS:    s->at = t->chords; s->hi = TPL_CHORDS - 1; return;
    case A_GROOVE:    s->at = t->groove; s->hi = TPL_GROOVES - 1; return;
    case A_LEAD:
        s->at = t->lead < TPL_LEAD_SUNG ? t->lead : TPL_LEAD_SUNG + voice_index(t, 1);
        s->hi = TPL_LEAD_SUNG + SINGS_COUNT - 1;
        return;
    case A_BACKING:   s->at = voice_index(t, 0); s->hi = SINGS_COUNT - 1; return;
    case A_BALANCE:   s->at = t->balance; s->lo = -TPL_BALANCE; s->hi = TPL_BALANCE; return;
    case A_T_ECHO:    s->at = t->echo; s->hi = VB_ECHO_PRESETS - 1; return;
    default:          return;
    }
}

UI_CODE static void arranger_text(unsigned control, int v, char *out)
{
    const arrangement *a = fm1_verbalizer_edit();
    const song_template *t = fm1_verbalizer_template();
    unsigned kind = t ? t->kind : 0;

    switch (control) {
    case A_PART:
        /* "BASS*2": the bass has a take for phrase 2 (REC) */
        v &= ARR_PARTS - 1;
        if (fm1_verbalizer_pattern()) {
            /* a sequence's track, with what it sings: "2 VOWEL" */
            *out++ = (char)('1' + v);
            *out++ = ' ';
            sings_text(sings_index(&a->part[v]), out);
            return;
        }
        copy(out, part_names[v], 5);
        if (a->take[v].phrase) {
            while (*out)
                out++;
            *out++ = '*';
            *out++ = (char)('0' + a->take[v].phrase);
            *out = 0;
        }
        return;
    case A_SINGS:     sings_text(v, out); return;
    case A_TRANSPOSE:
    case A_PAN:       decimal_text(out, v, 1); return;
    case A_LEVEL:
    case A_HOLD:
    case A_BARS:
    case A_REST:      decimal_text(out, v, 0); return;
    case A_PLAYS:     copy(out, plays_names[clampi(v, 0, 2)], 4); return;
    case A_SONG:
        if (v >= FM1_SONG_SEVEN) {
            copy(out, v == FM1_SONG_SEVEN ? "SEVEN" : "HYMN", 5);
        } else if (v >= FM1_SONG_TEMPLATE && v < FM1_SONG_ARRANGEMENT) {
            copy(out, template_names[v - FM1_SONG_TEMPLATE], 6);
        } else {
            copy(out, v < FM1_SONG_ARRANGEMENT ? "SEQ " : "ARR ", 4);
            decimal_text(out + 4, v - (v < FM1_SONG_ARRANGEMENT ? FM1_SONG_SEQUENCE : FM1_SONG_ARRANGEMENT) + 1, 0);
        }
        return;
    case A_NOTE:      copy(out, note_names[clampi(v, 0, 4)], 4); return;
    case A_KEY:       copy(out, key_names[clampi(v, 0, 11)], 2); return;
    case A_CHORDS:    copy(out, chords_names[kind][clampi(v, 0, TPL_CHORDS - 1)], 7); return;
    case A_GROOVE:    copy(out, groove_names[kind][clampi(v, 0, TPL_GROOVES - 1)], 9); return;
    case A_LEAD:
        if (v >= TPL_LEAD_SUNG) {
            sings_text(v - TPL_LEAD_SUNG, out);
        } else if (v) {
            copy(out, "LYRIC ", 6);
            decimal_text(out + 6, v, 0);
        } else {
            copy(out, "OFF", 3);
        }
        return;
    case A_BACKING:   sings_text(v, out); return;
    case A_BALANCE:   decimal_text(out, v, 1); return;
    case A_T_ECHO:    decimal_text(out, v, 0); return;
    case A_CHAIN:
        decimal_text(out, v + 1, 0);
        while (*out)
            out++;
        *out++ = '/';
        decimal_text(out, a->chain_length, 0);
        return;
    case A_PHRASE:
        if (v < CH_END)
            decimal_text(out, v + 1, 0);
        else
            copy(out, v == CH_END ? "END" : v == CH_LOOP ? "LOOP" : "-", 4);
        return;
    case A_STAGGER:
        if (v >= 2) {
            copy(out, "CANON", 5);
            decimal_text(out + 5, v - 1, 0);
        } else {
            copy(out, v ? "ORIG" : "OFF", 4);
        }
        return;
    case A_POSITION:
    case A_SEQ_POSITION: {
        /* phrase:beat.sixteenth, "2:3.1", or a sequence's bar:beat.sixteenth */
        int run = control == A_POSITION ? ARR_TAKE_STEPS : ARR_BAR_STEPS;

        v = clampi(v, 0, ARR_POSITIONS - 1);
        out[0] = (char)('1' + v / run);
        out[1] = ':';
        out[2] = (char)('1' + v % run / 4);
        out[3] = '.';
        out[4] = (char)('1' + v % 4);
        out[5] = 0;
        return;
    }
    default:
        out[0] = 0;
    }
}

UI_CODE static void arranger_turn(unsigned control, int detents)
{
    arrangement *a = fm1_verbalizer_edit();
    arr_part *p = &a->part[part_shown];
    song_template *t = fm1_verbalizer_template();
    int step = detents > 0 ? 1 : -1, v;

    if (control >= A_KEY) {
        fm1_vb_scale s;

        if (!t)
            return;
        arranger_scale(control, &s);
        v = clampi(s.at + step, s.lo, s.hi);
        switch (control) {
        case A_KEY:     t->key = (uint8_t)v; break;
        case A_CHORDS:  t->chords = (uint8_t)v; break;
        case A_GROOVE:  t->groove = (uint8_t)v; break;
        case A_LEAD:
            t->lead = (uint8_t)clampi(v, 0, TPL_LEAD_SUNG);
            if (v >= TPL_LEAD_SUNG)
                set_voice(t, 1, v - TPL_LEAD_SUNG);
            break;
        case A_BACKING: set_voice(t, 0, v); break;
        case A_BALANCE: t->balance = (int8_t)v; break;
        default:        t->echo = (uint8_t)v; break;
        }
        (void)fm1_verbalizer_commit();
        return;
    }
    switch (control) {
    case A_POSITION:  /* a sixteenth a detent; a fast turn goes further */
        position = (uint8_t)clampi(position + detents, 0, ARR_POSITIONS - 1);
        return;
    case A_SEQ_POSITION:
        seq_position = (uint8_t)clampi((int)fm1_vb_seq_position() + detents, 0, (int)seq_steps() - 1);
        return;
    case A_NOTE:
        seq_note = (uint8_t)clampi(seq_note + step, 0, 4);
        return;
    case A_BARS: {
        arr_pattern *pat = fm1_verbalizer_pattern();
        if (!pat)
            return;
        pat->bars = (uint8_t)clampi(pat->bars + step, 1, ARR_SEQ_BARS);
        break;
    }
    case A_PART:
        v = clampi(part_shown + step, 0, ARR_PARTS - 1);
        if (v != part_shown)
            fm1_vb_seq_track((unsigned)v);
        return;   /* nothing to hand over */
    case A_SINGS:     set_sings(p, clampi(sings_index(p) + step, 0, SINGS_COUNT - 1)); break;
    case A_TRANSPOSE: p->transpose = (int8_t)clampi(p->transpose + step, -24, 24); break;
    case A_LEVEL:
        v = clampi((p->level * 100 + 127) / 255 + 5 * step, 0, 100);
        p->level = (uint8_t)((v * 255 + 50) / 100);
        break;
    case A_PAN:
        v = clampi(((int)p->angle * 100 + 32767) / 65535 - 50 + 5 * step, -50, 50);
        p->angle = (uint16_t)((v + 50) * 65535 / 100);
        break;
    case A_PLAYS:     /* ON, MUTE, SOLO */
        v = clampi((p->solo ? 2 : p->mute ? 1 : 0) + step, 0, 2);
        p->mute = v == 1;
        p->solo = v == 2;
        break;
    case A_SONG:
        v = clampi((int)fm1_verbalizer_song() + step, 0, FM1_SONG_COUNT - 1);
        if ((unsigned)v != fm1_verbalizer_song()) {
            (void)fm1_verbalizer_set_song((unsigned)v);
            fm1_vb_seq_pick();
        }
        return;
    case A_CHAIN:
        chain_shown = (uint8_t)clampi(chain_shown + step, 0, clampi(a->chain_length, 0, ARR_CHAIN - 1));
        return;
    case A_PHRASE:
        /* 1, 2, 3, 4, END, LOOP: END and LOOP make the chain stop or loop
         * here; a phrase past the end lengthens it by this one */
        v = (int)chain_value(a, chain_shown);
        if (v == CH_PAST || (chain_shown == 0 && v + step >= CH_END))
            return;
        v = clampi(v + step, 0, CH_LOOP);
        if (v < CH_END) {
            a->chain[chain_shown] = (uint8_t)v;
            if (chain_shown >= a->chain_length) {
                a->chain_length = (uint8_t)(chain_shown + 1);
                a->loop_end = ARR_NO_LOOP;
            }
        } else {
            a->chain_length = chain_shown;
            a->loop_start = 0;
            a->loop_end = v == CH_LOOP ? (uint8_t)(chain_shown - 1) : ARR_NO_LOOP;
        }
        break;
    case A_HOLD:      a->fermata_hold = (uint8_t)clampi(a->fermata_hold + step, 1, ARR_HOLD_MAX); break;
    case A_REST:      a->fermata_rest = (uint8_t)clampi(a->fermata_rest + step, 0, ARR_REST_MAX); break;
    case A_STAGGER:   /* OFF, ORIG, CANON 1..8 */
        v = a->stagger == ARR_STAGGER_CANON ? 1 + a->canon_beats : a->stagger == ARR_STAGGER_ORIGINAL;
        v = clampi(v + step, 0, 9);
        a->stagger = v == 0 ? ARR_STAGGER_OFF : v == 1 ? ARR_STAGGER_ORIGINAL : ARR_STAGGER_CANON;
        if (v >= 2)
            a->canon_beats = (uint8_t)(v - 1);
        break;
    default:
        return;
    }
    (void)fm1_verbalizer_commit();
}

UI_CODE const char *fm1_vb_label(unsigned page, unsigned slot)
{
    const struct ctl *c = ctl_of(page, slot);
    return c->knob == 255 ? 0 : labels[c->label];
}

UI_CODE const char *fm1_vb_long_name(unsigned page, unsigned slot)
{
    const struct ctl *c = ctl_of(page, slot);
    return c->knob == 255 ? "" : help[c->label][0];
}

UI_CODE const char *fm1_vb_help(unsigned page, unsigned slot)
{
    const struct ctl *c = ctl_of(page, slot);
    return c->knob == 255 ? "" : help[c->label][1];
}

/* ---- values, as positions on a scale -------------------------------- */

/* The knob value (0..255) a stepped control's position stands for: the
 * middle of its step, so that the engine's division lands on the step
 * meant. */
UI_CODE static unsigned knob_of(unsigned kind, int at)
{
    unsigned step = kinds[kind].step;
    int v;

    if (kind == ECHO)
        return vb_echo_pot(at);
    if (kind == PHONEME && at == FORMANT_AT)
        at = VB_PH_FORMANT;
    v = step == 1 ? at : at * (int)step + (int)step / 2;
    return (unsigned)clampi(v, 0, 255);
}

UI_CODE int fm1_vb_scale_of(unsigned page, unsigned slot, fm1_vb_scale *s)
{
    const struct ctl *c = ctl_of(page, slot);
    unsigned kind = c->kind, step;
    int v;

    s->at = s->lo = s->hi = 0;
    s->step = 1;
    if (c->knob == 255)
        return 0;
    switch (kind) {
    case SWITCH:   s->at = (int)setting(c->knob); s->hi = 1; return 1;
    case SYNC:     s->at = (int)(fm1_verbalizer_sync() % 3U); s->hi = 2; return 1;
    case ARRANGER: arranger_scale(c->knob, s); return 1;
    case TEMPO:
        s->at = (int)fm1_verbalizer_tempo();
        s->lo = ARR_TEMPO_MIN;
        s->hi = ARR_TEMPO_MAX;
        return 1;
    case CLOCK_IN: s->at = s->lo = s->hi = (int)fm1_verbalizer_clock_bpm(); return 1;
    default:
        break;
    }
    v = (int)knob_get(c);
    step = kinds[kind].step;
    if (kind == ECHO) {
        s->at = vb_echo_preset((unsigned)v);
        s->hi = VB_ECHO_PRESETS - 1;
        return 1;
    }
    s->hi = 255 / (int)step;
    if (kind == PHONEME) {
        s->lo = OFF;
        s->hi = FORMANT_AT;
        s->at = v / (int)step == VB_PH_FORMANT ? FORMANT_AT : clampi(v / (int)step, OFF, LAST_PHONEME);
        return 1;
    }
#ifndef VB_NO_EXTRAS
    if (kind == WORD_NAME) {
        /* T/S/R first, then the words: T/S/R while that mode plays */
        s->lo = -1;
        s->hi = VB_WORDS - 1;
        if (fm1_verbalizer_mode() == VB_MODE_TSR) {
            s->at = -1;
            return 1;
        }
    }
#endif
    s->at = clampi(v / (int)step, s->lo, s->hi);
    return 1;
}

UI_CODE void fm1_vb_scale_text(unsigned page, unsigned slot, int at, char out[FM1_VB_TEXT])
{
    const struct ctl *c = ctl_of(page, slot);
    char digits[FM1_VB_TEXT];
    unsigned kind = c->kind, n = 0, magnitude;
    int value = at;

    out[0] = 0;
    if (c->knob == 255)
        return;
    switch (kind) {
    case SWITCH:   copy(out, at ? "ON" : "OFF", 3); return;
    case SYNC:     copy(out, sync_names[clampi(at, 0, 2)], 4); return;
    case ARRANGER: arranger_text(c->knob, at, out); return;
    case CLOCK_IN:
        if (!at) {
            copy(out, "NONE", 4);
            return;
        }
        break;
    case TEMPO:
    case ECHO:
        break;
    default:
        value = (int)(knob_of(kind, at) * kinds[kind].mul / kinds[kind].div) + kinds[kind].offset;
    }
    if (kind == PHONEME) {
        if (value == VB_PH_FORMANT)
            copy(out, "FORMANT", 7);
        else if (value < FIRST_NAMED)
            copy(out, "OFF", 3);
        else {
#ifdef VB_NO_EXTRAS
            if (value > NOISE)
                value = value == WORD || value == LAST_PHONEME ? value - WORD + NOISE + 1 : NOISE;
#endif
            copy(out, phonemes + (value - FIRST_NAMED) * 5, 5);
        }
        return;
    }
#ifndef VB_NO_EXTRAS
    if (kind == WORD_NAME) {
        if (at < 0)
            copy(out, "T/S/R", 5);
        else
            copy(out, words[value < VB_WORDS ? value : VB_WORDS - 1], 7);
        return;
    }
#endif
    if (value < 0) {
        *out++ = '-';
        value = -value;
    } else if (kind == PITCH && value) {
        *out++ = '+';
    }
    magnitude = (unsigned)value;
    do
        digits[n++] = (char)('0' + magnitude % 10U);
    while (magnitude /= 10U);
    while (n)
        *out++ = digits[--n];
    *out = 0;
}

UI_CODE void fm1_vb_value(unsigned page, unsigned slot, char out[FM1_VB_TEXT])
{
    fm1_vb_scale s;

    out[0] = 0;
    if (fm1_vb_scale_of(page, slot, &s))
        fm1_vb_scale_text(page, slot, s.at, out);
}

UI_CODE void fm1_vb_turn(unsigned page, unsigned slot, int detents)
{
    const struct ctl *c = ctl_of(page, slot);
    unsigned kind, knob;
    int step, value, most;

    if (!detents || c->knob == 255)
        return;
    kind = c->kind;
    knob = c->knob;
    if (kind == CLOCK_IN)
        return;
    if (kind == ARRANGER) {
        arranger_turn(knob, detents);
        return;
    }
    if (kind == TEMPO) {
        /* a BPM a detent; a faster turn five */
        value = (int)fm1_verbalizer_tempo() + (detents == 1 || detents == -1 ? detents : detents * 5);
        if (value < ARR_TEMPO_MIN)
            value = ARR_TEMPO_MIN;
        if (value > ARR_TEMPO_MAX)
            value = ARR_TEMPO_MAX;
        (void)fm1_verbalizer_set_tempo((unsigned)value);
        return;
    }
    if (kind == SYNC) {
        value = (int)fm1_verbalizer_sync() + (detents > 0 ? 1 : -1);
        if (value >= 0 && value <= ARR_SYNC_EXT)
            (void)fm1_verbalizer_set_sync((unsigned)value);
        return;
    }
    if (kind == SWITCH) {
        /* clockwise is on, anticlockwise off */
        unsigned on = detents > 0;
        if (knob == SET_STEREO)
            (void)fm1_verbalizer_set_stereo(on);
        else
            (void)fm1_verbalizer_set_crackle(on);
        return;
    }
    if (kind == PHONEME || kind == WORD_NAME) {
        /* one position a detent, along the list as the popup shows it */
        fm1_vb_scale s;
        (void)fm1_vb_scale_of(page, slot, &s);
        value = clampi(s.at + (detents > 0 ? 1 : -1), s.lo, s.hi);
#ifdef VB_NO_EXTRAS
        /* skip the run of identical noise phonemes */
        if (value > NOISE && value < WORD)
            value = detents > 0 ? WORD : NOISE;
#endif
        if (kind == WORD_NAME) {
            /* T/S/R plays that mode; a word plays Words */
            if (value >= 0)
                knob_set(c, knob_of(kind, value));
            (void)fm1_verbalizer_set_mode(value < 0 ? VB_MODE_TSR : VB_MODE_WORDS);
            return;
        }
        knob_set(c, knob_of(kind, value));
        return;
    }
    step = kinds[kind].step;
    value = (int)knob_get(c);
    if (kind == ECHO) {
        /* one detent is one of the original's settings */
        value = vb_echo_preset((unsigned)value) + (detents > 0 ? 1 : -1);
        if (value < 0 || value >= VB_ECHO_PRESETS)
            return;
        value = vb_echo_pot(value);
        most = 255;
    } else if (step == 1) {
        /* one detent is one unit; a faster turn covers the range sooner */
        value += detents == 1 || detents == -1 ? detents : detents * 2;
        most = 255;
    } else {
        /* stepped controls move one step at a time, and sit mid-step so
         * that the engine's division lands on the step meant */
        value = value / step + (detents > 0 ? 1 : -1);
        most = 255 / step;
        if (value > most)
            value = most;
        value = value < 0 ? 0 : value * step + step / 2;
        most = 255;
    }
    if (value < 0)
        value = 0;
    if (value > most)
        value = most;
    knob_set(c, (unsigned)value);
}
