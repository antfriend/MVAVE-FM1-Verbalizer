/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 *
 * The screen of the Verbalizer-only firmware. It takes the place of M-VAVE's
 * app/screen.c (fm1_open V14) and is cut down from it: the font, the band
 * painter, the text and knob drawing and the Bluetooth page are M-VAVE's.
 * Every other stock page is gone. What is left:
 *
 *   - the Verbalizer's page, which is where the device starts;
 *   - SEL (SCL in the code): a title page, the eye and THE VERBALIZER over
 *     a few paragraphs about it that KNOB 1 scrolls; SEL again goes back;
 *   - PLAY, which plays the song chosen with PRESETS (SONG): the singing
 *     monks or Seven as the Propeller sang them, shown in place of the page
 *     while they sing, or an arrangement; another SONG while one plays
 *     takes over on the next bar;
 *   - REC, which opens the Parts page and switches on writing notes: KNOB 4
 *     is POSITION, which scrolls the score along the top, and a key gives
 *     the part's note there its pitch; again, off. While an arrangement
 *     plays it records the part's next phrase from the keys instead. When
 *     SONG is a sequence (SEQ 1-4) it opens Sequence: every key writes a
 *     note and moves on, a tap on SEQ writes a rest, and REC goes to the
 *     next track, off after the fourth; while the loop plays the keys
 *     record in time. When SONG is a template (SHANTY, LOUNGE, CHIP, FOLK, WEAVE) it opens Voices and
 *     the keys write a lead of the player's own the same way; with SEQ held
 *     it brings the written lead back, and again the whole song;
 *   - PRESETS, the song, and ALGORITHM, the word (T/S/R first, which opens
 *     the Trigger page; on a song's pages it is SINGS or LEAD), on every page; SELECT turns
 *     through the banks of KNOB 1-4;
 *   - the knob popup, while any encoder turns;
 *   - the page buttons: HOME opens Words, ENV steps through Trigger, Sustain
 *     and Release, LFO opens Vibrato, EDIT steps through Formant 1-4, FX
 *     opens Space, GLO Clock, and a tap on SEQ steps through Parts, Mix and
 *     Song, or Sequence and Mix, or Template and Voices; on these but Mix
 *     and Song the keys sing the part shown, or the template's lead;
 *   - SEQ held: the keys launch the arrangement instead of playing, F3 to
 *     G#3 muting the four parts and A3 to C4 cueing phrases 1 to 4;
 *   - the Bluetooth page, on ARP (ARP again goes back);
 *   - the keys, which play the Verbalizer, and OCT - / OCT +;
 *   - MASTER, which is still the stock output level (its level shows on the
 *     bottom line, with no popup);
 *   - green CRT colours.
 */
#include "instrument.h"
#include "fm1_engine_control.h"
#include "audio_output.h"
#include "verbalizer/fm1_verbalizer.h"
#include "verbalizer/fm1_verbalizer_ui.h"
#include "verbalizer/fm1_verbalizer_ble.h"
#include <string.h>
#include "midi_system.h"
/* project.c: the Bluetooth settings take their sector too (see SAVE). */
void groove_settings_replace(void);
/* project.c: Bluetooth audio against the Verbalizer, -10..10, 0 the middle. */
int groove_settings_balance_value(void);
void groove_settings_balance(int balance);
/* The screen's colours, a green phosphor screen: black, three greens and a
 * near-white highlight. The first seven have the stock names; the other eight
 * are the knob colours. */
static const uint16_t scheme[15] = {0x0000, 0x0140, 0x37e6, 0xaff5, 0x0400, 0x07e0, 0xaff5,
                                    0x07e0, 0x37e6, 0x07e0, 0x37e6, 0x07e0, 0x37e6, 0x07e0, 0x37e6};
#define BACK   (scheme[0])
#define PANEL  (scheme[1])
#define TEXT   (scheme[2])
#define ACCENT (scheme[3])
#define DIM    (scheme[4])
#define GREEN  (scheme[5])
#define AMBER  (scheme[6])
#define colors (scheme + 7)
/* Five columns per glyph, bit 0 at the top. Digits followed by uppercase. */
static const uint8_t font[36][5] = {
    {0x3e, 0x51, 0x49, 0x45, 0x3e}, {0, 0x42, 0x7f, 0x40, 0},       {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4b, 0x31}, {0x18, 0x14, 0x12, 0x7f, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3c, 0x4a, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1e}, {0x7e, 0x11, 0x11, 0x11, 0x7e}, {0x7f, 0x49, 0x49, 0x49, 0x36},
    {0x3e, 0x41, 0x41, 0x41, 0x22}, {0x7f, 0x41, 0x41, 0x22, 0x1c}, {0x7f, 0x49, 0x49, 0x49, 0x41},
    {0x7f, 0x09, 0x09, 0x09, 0x01}, {0x3e, 0x41, 0x49, 0x49, 0x7a}, {0x7f, 0x08, 0x08, 0x08, 0x7f},
    {0, 0x41, 0x7f, 0x41, 0},       {0x20, 0x40, 0x41, 0x3f, 0x01}, {0x7f, 0x08, 0x14, 0x22, 0x41},
    {0x7f, 0x40, 0x40, 0x40, 0x40}, {0x7f, 0x02, 0x0c, 0x02, 0x7f}, {0x7f, 0x04, 0x08, 0x10, 0x7f},
    {0x3e, 0x41, 0x41, 0x41, 0x3e}, {0x7f, 0x09, 0x09, 0x09, 0x06}, {0x3e, 0x41, 0x51, 0x21, 0x5e},
    {0x7f, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7f, 0x01, 0x01},
    {0x3f, 0x40, 0x40, 0x40, 0x3f}, {0x1f, 0x20, 0x40, 0x20, 0x1f}, {0x3f, 0x40, 0x38, 0x40, 0x3f},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}};
/* Compose the final pixels before touching the LCD. Sixteen rows cost 7,680
 * bytes; unchanged bands and unchanged horizontal margins are not transferred.
 * A page change never exposes the temporary background clear on the panel. */
enum { PAINT_ROWS = 16, PAINT_BANDS = FM1_SCREEN_HEIGHT / PAINT_ROWS };
_Static_assert(FM1_SCREEN_WIDTH * PAINT_ROWS <= FM1_SCREEN_DMA_PIXELS, "LCD band capacity");
static uint16_t paint_pixels[FM1_SCREEN_WIDTH * PAINT_ROWS];
static uint8_t paint_left[PAINT_BANDS], paint_right[PAINT_BANDS];
static unsigned paint_rendering, paint_top, paint_next, paint_x, paint_end;
static uint32_t paint_priority;
static struct fm1_ble_status frame_ble;
static struct fm1_bluetooth_status frame_radio;
static unsigned frame_radio_flags, frame_radio_role;
static int frame_balance;
static void paint_mark(unsigned x, unsigned y, unsigned w, unsigned h)
{
    for (unsigned b = y / PAINT_ROWS; b <= (y + h - 1) / PAINT_ROWS; ++b) {
        paint_priority |= 1U << b;
        if (x < paint_left[b]) paint_left[b] = (uint8_t)x;
        if (x + w > paint_right[b]) paint_right[b] = (uint8_t)(x + w);
    }
}
/* Many LCD pages share this bounded fill; keep a single native copy. */
static __attribute__((noinline)) void paint_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color)
{
    if (!w || !h || x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT) return;
    if (w > FM1_SCREEN_WIDTH - x) w = FM1_SCREEN_WIDTH - x;
    if (h > FM1_SCREEN_HEIGHT - y) h = FM1_SCREEN_HEIGHT - y;
    if (!paint_rendering) { paint_mark(x, y, w, h); return; }
    if (x >= paint_end || x + w <= paint_x) return;
    unsigned right = x + w < paint_end ? x + w : paint_end;
    if (x < paint_x) x = paint_x;
    unsigned first = y < paint_top ? paint_top : y;
    unsigned end = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
    for (unsigned row = first; row < end; ++row)
        for (unsigned col = x; col < right; ++col)
            paint_pixels[(row - paint_top) * (paint_end - paint_x) + col - paint_x] = color;
}
static const uint8_t punctuation[][6] = {
    {45,8,8,8,8,8}, {47,0x60,0x18,6,1,0}, {43,8,8,0x3e,8,8},
    {35,0x14,0x7f,0x14,0x7f,0x14}, {37,0x63,0x13,8,0x64,0x63},
    {62,0x41,0x22,0x14,8,0}, {63,2,1,0x51,9,6},
    {33,0,0,0x5f,0,0}, {34,0,7,0,7,0}, {36,0x24,0x2a,0x7f,0x2a,0x12},
    {38,0x36,0x49,0x55,0x22,0x50}, {39,0,5,3,0,0}, {40,0,0x1c,0x22,0x41,0},
    {41,0,0x41,0x22,0x1c,0}, {42,0x14,8,0x3e,8,0x14}, {44,0,0x50,0x30,0,0},
    {46,0,0x60,0x60,0,0}, {58,0,0x36,0x36,0,0}, {59,0,0x56,0x36,0,0},
    {60,8,0x14,0x22,0x41,0}, {61,0x14,0x14,0x14,0x14,0x14},
    {64,0x32,0x49,0x79,0x41,0x3e}, {91,0,0x7f,0x41,0x41,0},
    {92,1,6,0x18,0x60,0}, {93,0,0x41,0x41,0x7f,0}, {94,4,2,1,2,4},
    {95,0x40,0x40,0x40,0x40,0x40}, {96,0,1,2,4,0}, {123,0,8,0x36,0x41,0},
    {124,0,0,0x7f,0,0}, {125,0,0x41,0x36,8,0}, {126,8,4,8,0x10,8}
};
/* Text rows outside clip_top..clip_bottom are left alone (the knob popup's
 * scrolling list), and a background of KEEP_BG leaves the pixels behind the
 * glyphs as they are. */
enum { KEEP_BG = 0x0821 };
static unsigned clip_top, clip_bottom = FM1_SCREEN_HEIGHT;
static void text(unsigned x, unsigned y, const char *s, unsigned scale, uint16_t color,
                 uint16_t background)
{
    if (!s || !scale || scale > 4 || x >= FM1_SCREEN_WIDTH ||
        y >= FM1_SCREEN_HEIGHT || 7U * scale > FM1_SCREEN_HEIGHT - y) return;
    unsigned w = 6U * scale, h = 7U * scale;
    if (paint_rendering && (y >= paint_top + PAINT_ROWS || y + h <= paint_top)) return;
    if (!paint_rendering) {
        unsigned n = (unsigned)strlen(s), available = (FM1_SCREEN_WIDTH - x) / w;
        if (n > available) n = available;
        if (n) paint_mark(x, y, n * w, h);
        return;
    }
    for (; *s && x + w <= FM1_SCREEN_WIDTH; ++s, x += w) {
        if (x >= paint_end) break;
        if (x + w <= paint_x) continue;
        char letter = *s >= 'a' && *s <= 'z' ? (char)(*s - 'a' + 'A') : *s;
        static const uint8_t blank[5] = {0};
        const uint8_t *shape = blank;
        if (*s >= '0' && *s <= '9')
            shape = font[*s - '0'];
        else if (letter >= 'A' && letter <= 'Z')
            shape = font[10 + letter - 'A'];
        else if (*s != ' ')
            for (unsigned i = 0; i < sizeof punctuation / sizeof punctuation[0]; ++i)
                if ((uint8_t)*s == punctuation[i][0]) {
                    shape = punctuation[i] + 1;
                    break;
                }
        unsigned first_row = y < paint_top ? paint_top : y;
        unsigned end_row = y + h < paint_top + PAINT_ROWS ? y + h : paint_top + PAINT_ROWS;
        if (first_row < clip_top) first_row = clip_top;
        if (end_row > clip_bottom) end_row = clip_bottom;
        unsigned first_col = x < paint_x ? paint_x : x;
        unsigned end_col = x + w < paint_end ? x + w : paint_end;
        unsigned stride = paint_end - paint_x;
        for (unsigned row = first_row; row < end_row; ++row) {
            unsigned mask = 1U << ((row - y) / scale);
            uint16_t *pixel = paint_pixels + (row - paint_top) * stride + first_col - paint_x;
            for (unsigned col = first_col; col < end_col; ++col) {
                unsigned column = (col - x) / scale;
                if (column < 5U && (shape[column] & mask)) *pixel = color;
                else if (background != KEEP_BG) *pixel = background;
                ++pixel;
            }
        }
    }
}
/* The page numbers are the stock ones, so the browser page reads the same. */
enum { BLE = 7, VERBALIZER = 19 };
enum { OCT_DOWN, OCT_UP, FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC };
/* The buttons that open the Verbalizer's pages, each with a run of pages:
 * HOME Words, ENV Trigger / Sustain / Release, LFO Vibrato, EDIT Formant
 * 1-4, FX Space, GLO Clock, SEQ Parts, Mix and Song (Sequence and Mix when SONG
 * is a sequence, Template and Voices when a template; a page that does not
 * show is passed over). From elsewhere a button
 * opens the page last used in its run; pressed again it steps to the next,
 * round to the first. SEQ does so when it is let go, unless the keys were
 * used as launch pads while it was held. SCL opens the title page. */
enum { PAGE_GROUPS = 7 };
static const struct { uint8_t button, first, last; } page_group[PAGE_GROUPS] = {
    {HOME, FM1_VB_WORDS, FM1_VB_WORDS}, {ENV, FM1_VB_TRIGGER, FM1_VB_RELEASE},
    {LFO, FM1_VB_VIBRATO, FM1_VB_VIBRATO}, {EDIT, FM1_VB_FORMANT1, FM1_VB_FORMANT4},
    {FX, FM1_VB_SPACE, FM1_VB_SPACE}, {GLO, FM1_VB_CLOCK, FM1_VB_CLOCK},
    {SEQ, FM1_VB_SEQUENCE, FM1_VB_VOICES}};
static uint8_t group_page[PAGE_GROUPS] = {FM1_VB_WORDS, FM1_VB_TRIGGER, FM1_VB_VIBRATO, FM1_VB_FORMANT1,
                                          FM1_VB_SPACE, FM1_VB_CLOCK, FM1_VB_PARTS};
typedef char two_digits_of_pages[FM1_VB_PAGES >= 10 && FM1_VB_PAGES <= 99 ? 1 : -1]; /* "/12" */
typedef char every_page_has_a_button[FM1_VB_VOICES == FM1_VB_PAGES - 1 ? 1 : -1];
/* SEQ held: keys pressed meanwhile are launch pads until let go, and
 * whether any was, so that letting go of SEQ does not also turn the page. */
static uint32_t pad_keys;
static unsigned seq_used;
#define BUTTON(b) (1U << (b))
static unsigned page = VERBALIZER, vb_page = FM1_VB_TRIGGER, vb_loaded;
/* SEL's title page: shown, and the first line of its text in view */
static unsigned title_on, title_scroll;
static unsigned group_of(unsigned p)
{
    unsigned g = 0;
    while (g + 1 < PAGE_GROUPS && p > page_group[g].last) ++g;
    return g;
}
/* Every page change goes through here, so each button remembers its page. */
static void vb_page_go(unsigned p)
{
    /* writing notes (REC) belongs to the page it is on */
    if (p != vb_page) fm1_vb_set_editing(0);
    vb_page = p;
    group_page[group_of(p)] = (uint8_t)p;
    fm1_vb_page_open(p);
}
/* The next page that shows after `p` in group `g`, round to the first. */
static unsigned group_next(unsigned g, unsigned p)
{
    do p = p < page_group[g].last ? p + 1 : page_group[g].first;
    while (!fm1_vb_page_shown(p));
    return p;
}
/* On Sequence, or a template's Voices, with REC on. */
static int sequencing(void)
{
    return page == VERBALIZER && (vb_page == FM1_VB_SEQUENCE || vb_page == FM1_VB_VOICES) && !title_on && fm1_vb_editing();
}
static int octave;
static const char *notice;
static unsigned demo_shown;
static uint32_t notice_until;
/* SAVE found someone else's data in the knob sector; a second SAVE before
 * this time replaces it. */
static uint32_t replace_until;
static char master_notice[24];
static char clock_notice[36];
static uint32_t clock_shown[3][GROOVE_MIDI_SYSTEM_KINDS];
static uint8_t key_note[27];
static uint32_t previous_buttons, previous_keys, frame_ms;
static uint32_t encoder_time[7];
static int8_t encoder_direction[7];
static uint8_t encoder_speed[7];
static unsigned ble_device, ble_view, ble_action, ble_forget, ble_stage, ble_seconds;
static int ble_result;
static uint32_t ble_stage_since;
static uint32_t health_at, health_dropped, health_dma;
struct draw_cache {
    unsigned shown_page;
    uint32_t title_cache, hint_cache, eye_cache, battery_cache, tempo_cache, lane_cache;
    uint32_t pop_dial, pop_list, pop_text;
    uint32_t foot_cache[4], row_cache[8], tile_cache[8];
};
static struct draw_cache saved_cache, band_cache, *cache = &saved_cache;
static uint32_t led_cache;
static uint16_t button_led_cache;
static struct fm1_ble_device frame_devices[FM1_BLE_MAX_DEVICES];
static uint32_t frame_time;
static __attribute__((noinline)) int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}
static unsigned encoder_active(const int16_t values[7])
{
    for (unsigned i = 0; i < 7; ++i)
        if (values[i])
            return 1;
    return 0;
}
static void read_encoders(const struct fm1_controls *controls, uint32_t now, unsigned boundary)
{
    /* Apply the first detent immediately. A continuing fast turn accelerates
     * only continuous parameters; page/option selectors retain raw detents.
     * Reversal, a pause or a new control context returns to fine adjustment. */
    if (boundary) memset(encoder_direction, 0, sizeof encoder_direction);
    for (unsigned i = 0; i < 7; ++i) {
        int direction = (controls->encoders[i] > 0) - (controls->encoders[i] < 0);
        if (!direction) continue;
        encoder_speed[i] = direction == encoder_direction[i] && now - encoder_time[i] <= 40U
            ? (uint8_t)clamp(encoder_speed[i] + 1, 1, 4) : 1;
        encoder_direction[i] = (int8_t)direction;
        encoder_time[i] = now;
    }
}
#ifdef FM1_HOST_TEST
static unsigned web_fine;
void groove_screen_web_fine(unsigned fine) { web_fine = fine; }
#endif
static int fm_encoder_delta(unsigned encoder, int16_t value)
{
#ifdef FM1_HOST_TEST
    if (web_fine) return value;
#endif
    int amount = value < 0 ? -(int)value : value;
    int gain = amount < 2 ? 1 : amount < 4 ? 2 : amount == 4 ? 3 : 4;
    if (gain < encoder_speed[encoder]) gain = encoder_speed[encoder];
    return value * gain;
}
static __attribute__((noinline)) void decimal(char out[12], int value, unsigned digits)
{
    unsigned n = value < 0 ? (unsigned)-value : (unsigned)value, length;
    /* All displayed values are within -24..300; minimum width is optional. */
    length = 1;
    for (unsigned v = n; v >= 10; v /= 10)
        ++length;
    if (length < digits)
        length = digits;
    unsigned start = value < 0;
    if (start)
        out[0] = '-';
    out[start + length] = 0;
    while (length) {
        out[start + --length] = (char)('0' + n % 10);
        n /= 10;
    }
}
/* Share numeric painting across pages instead of expanding it at every call. */
static __attribute__((noinline)) void number(unsigned x, unsigned y, int value, unsigned digits, unsigned scale,
                   uint16_t foreground, uint16_t background)
{
    char out[12];
    decimal(out, value, digits);
    text(x, y, out, scale, foreground, background);
}
static uint32_t signature(uint32_t seed, const void *bytes, unsigned n)
{
    const uint8_t *p = bytes;
    for (unsigned i = 0; i < n; ++i)
        seed = seed * 33U + p[i];
    return seed;
}
#ifdef FM1_HOST_TEST
static char web_knobs[4][2][16];
#endif
/* What the browser page shows beside its four knobs. */
static void web_knob(unsigned col, const char *label, const char *value)
{
#ifdef FM1_HOST_TEST
    if (col < 4) {
        memset(web_knobs[col], 0, sizeof web_knobs[col]);
        unsigned n = (unsigned)strlen(label); if (n > 15) n = 15;
        memcpy(web_knobs[col][0], label, n);
        n = (unsigned)strlen(value); if (n > 15) n = 15;
        memcpy(web_knobs[col][1], value, n);
    }
#else
    (void)col; (void)label; (void)value;
#endif
}
/* A knob in the strip along the foot (the Words page). */
static void knob(unsigned col, const char *label, const char *value, uint16_t color)
{
    web_knob(col, label, value);
    if (paint_rendering && (paint_top >= 227 || paint_top + PAINT_ROWS <= 195)) return;
    uint32_t sig =
        signature(signature(color, label, (unsigned)strlen(label)), value, (unsigned)strlen(value));
    if (cache->foot_cache[col] == sig)
        return;
    cache->foot_cache[col] = sig;
    unsigned x = 6 + 59 * col;
    paint_fill(x, 195, 54, 32, BACK);
    paint_fill(x, 195, 54, 2, color);
    text(x, 200, label, 1, TEXT, BACK);
    text(x, 212, value, strlen(value) <= 4 ? 2 : 1, color, BACK);
}
/* The Toot Toot Engineering eye: a white eyeball with a red iris that glances
 * about, as in the animated symbol on antfriend.github.io (its 100-unit
 * drawing scaled to a 27-pixel ball). It sits in the header, right of the
 * title, on every page. The iris and pupil jump to a new spot every 1.5 to 3
 * seconds; only then is the eye marked for repainting. */
enum { EYE_X = 168, EYE_Y = 14, EYE_R = 13, EYE_RED = 0xf800, EYE_WHITE = 0xffff };
static int8_t eye_dx, eye_dy;
static uint32_t eye_next, eye_random = 0x2545f491U;
/* Look at (x, y), in pixels from the centre, until `until`. */
static void eye_look(int x, int y, uint32_t until)
{
    if (x * x + y * y > 20) { x = x * 3 / 4; y = y * 3 / 4; } /* the iris stays inside the ball */
    eye_dx = (int8_t)x;
    eye_dy = (int8_t)y;
    eye_next = until;
}
/* Glance toward the control that was just used: the encoders in the order of
 * the table are SELECT, ALGORITHM, KNOB 1-4 and PRESETS, each toward where its
 * value is drawn; a key looks along the keyboard, left to right. */
static void eye_glance_encoder(unsigned encoder, uint32_t now)
{
    static const int8_t toward[7][2] = {{-3, -3}, {-4, 1}, {-3, 3}, {-1, 3}, {1, 3}, {3, 3}, {-2, 3}};
    eye_look(toward[encoder][0], toward[encoder][1], now + 1500U);
}
static void eye_glance_key(unsigned key, uint32_t now) { eye_look((int)(key * 8U / 26U) - 4, 2, now + 1500U); }
static void eye_update(uint32_t now)
{
    if ((int32_t)(now - eye_next) < 0) return;
    eye_random ^= eye_random << 13; eye_random ^= eye_random >> 17; eye_random ^= eye_random << 5;
    int x = (int)(eye_random % 9U) - 4, y = (int)((eye_random >> 8) % 9U) - 4;
    eye_look(x, y, now + 1500U + (eye_random >> 16) % 1500U);
}
/* The eyeball's pixels in the band being rendered: centred on (cx, cy),
 * `s` times the header eye's size, the iris (ix, iy) pixels off centre. */
static __attribute__((noinline)) void eye_pixels(int cx, int cy, int s, int ix0, int iy0)
{
    int r = EYE_R * s, s2 = s * s;
    /* r squared plus r: a scaled-up circle without a lone pixel at each
     * compass point; the header eye keeps its own pixels */
    int iris = 49 * s2 + (s > 1 ? 7 * s : 0), pupil = 9 * s2 + (s > 1 ? 3 * s : 0);
    unsigned top = (unsigned)(cy - r), bottom = (unsigned)(cy + r + 1);
    unsigned left = (unsigned)(cx - r), right = (unsigned)(cx + r + 1);
    unsigned row = top < paint_top ? paint_top : top;
    unsigned row_end = bottom < paint_top + PAINT_ROWS ? bottom : paint_top + PAINT_ROWS;
    unsigned col_start = left < paint_x ? paint_x : left;
    unsigned col_end = right < paint_end ? right : paint_end;
    unsigned stride = paint_end - paint_x;
    for (; row < row_end; ++row)
        for (unsigned col = col_start; col < col_end; ++col) {
            int dx = (int)col - cx, dy = (int)row - cy, d2 = dx * dx + dy * dy;
            if (d2 > 160 * s2) continue; /* r 12.6: no spurs at the compass points */
            int ix = dx - ix0, iy = dy - iy0, i2 = ix * ix + iy * iy;
            int hx = dx + 3 * s, hy = dy + 3 * s;
            uint16_t color = d2 > 130 * s2 ? TEXT /* outline */
                : hx * hx + hy * hy <= 6 * s2 ? EYE_WHITE /* highlight */
                : i2 <= pupil ? BACK /* pupil */
                : i2 <= iris ? EYE_RED /* iris */
                : EYE_WHITE;
            paint_pixels[(row - paint_top) * stride + col - paint_x] = color;
        }
}
static __attribute__((noinline)) void eye_draw(void)
{
    if (!paint_rendering) {
        uint32_t sig = 0x10000U | (uint32_t)(eye_dx + 8) << 8 | (uint32_t)(eye_dy + 8);
        if (cache->eye_cache == sig) return;
        cache->eye_cache = sig;
        paint_mark(EYE_X - EYE_R, EYE_Y - EYE_R, 2 * EYE_R + 1, 2 * EYE_R + 1);
        return;
    }
    eye_pixels(EYE_X, EYE_Y, 1, eye_dx, eye_dy);
}
/* Battery: a small horizontal cell left of the eye, its right end tucked
 * behind the eyeball (drawn first, so the eye covers it). Four bars.
 * The panel gives the raw ADC reading of the battery divider (PB1), 0..1023;
 * nothing in the SDK says what voltage or charge that is.
 * Measured on one FM-1: fully charged, 632-633 on battery and 636-637 with
 * USB plugged in (2026-12-10); run down until it switched itself off, 516-520
 * for at least the last 12 minutes and no lower at the end (2026-12-17). So
 * the reading has a floor, probably because the ADC's reference sinks with
 * the cell, and it cannot say how close the end is once it is there: "empty"
 * has to come on above the floor.
 * The bars between are estimates: 633 = 4.2 V and proportional above the
 * floor, on a typical lithium cell drained over about 10 hours. Going down,
 * a bar goes out BATTERY_MARGIN below its threshold: at about 3.95 V (75%),
 * 3.8 V (50%), 3.7 V (25%) and 3.5 V (5%, the red outline). */
enum { BATTERY_X = 137, BATTERY_Y = 9, BATTERY_W = 22, BATTERY_H = 11, BATTERY_MARGIN = 6 };
static const uint16_t battery_threshold[4] = {533, 564, 579, 601};
static uint32_t battery_avg, battery_at;  /* 16 x the mean ADC reading */
static unsigned battery_level = 4;
static void battery_read(unsigned adc, uint32_t now)
{
    unsigned first = !battery_avg;
    if (first) battery_avg = adc * 16U + 1U;
    else if (now - battery_at >= 100U) battery_avg = battery_avg - battery_avg / 16U + adc;
    else return;
    battery_at = now;
    unsigned mean = battery_avg / 16U, level = 0;
    while (level < 4 && mean >= battery_threshold[level]) ++level;
    /* Hysteresis: move only when the reading is clearly past the boundary. */
    if (first) { battery_level = level; return; }
    if (level > battery_level && mean < battery_threshold[level - 1] + BATTERY_MARGIN) return;
    if (level < battery_level && mean + BATTERY_MARGIN >= battery_threshold[battery_level - 1]) return;
    battery_level = level;
}
unsigned groove_screen_battery(void) { return battery_avg / 16U; }
static __attribute__((noinline)) void battery_draw(void)
{
    uint32_t sig = 0xba770000U | battery_level;
    if (cache->battery_cache == sig) return;
    cache->battery_cache = sig;
    uint16_t edge = battery_level ? TEXT : EYE_RED;
    uint16_t fill = battery_level > 1 ? GREEN : battery_level ? AMBER : EYE_RED;
    paint_fill(BATTERY_X, BATTERY_Y, BATTERY_W, BATTERY_H, edge);
    paint_fill(BATTERY_X + 1, BATTERY_Y + 1, BATTERY_W - 2, BATTERY_H - 2, BACK);
    for (unsigned i = 0; i < battery_level; ++i)
        paint_fill(BATTERY_X + 2 + i * 5, BATTERY_Y + 2, 4, BATTERY_H - 4, fill);
}
static void radio_line(unsigned slot, unsigned y, const char *value, uint16_t color)
{
    uint32_t sig = signature(color, value, (unsigned)strlen(value));
    if (cache->tile_cache[slot] == sig) return;
    cache->tile_cache[slot] = sig;
    paint_fill(8, y, 224, 7, BACK);
    text(8, y, value, 1, color, BACK);
}
static __attribute__((noinline)) void draw_ble(const struct fm1_ble_status *status)
{
    static const char *const states[] = {"OFF", "IDLE", "WAITING FOR DEVICE",
        "SCANNING", "CONNECTING", "FINDING MIDI", "CONNECTED", "MIDI READY", "DISCONNECTING"};
    static const char *const errors[] = {
        "", "STACK BUSY", "TIMED OUT", "NOT BLE MIDI", "GATT FAILED", "LINK LOST"};
    unsigned on = (frame_radio_flags & GROOVE_RADIO_ON) != 0;
    unsigned midi = frame_radio_flags & GROOVE_RADIO_MIDI ? 1U + frame_radio_role : 0;
    if (cache->title_cache != ble_view) {
        cache->title_cache = ble_view;
        memset(cache->row_cache, 0xff, sizeof cache->row_cache);
        memset(cache->tile_cache, 0xff, sizeof cache->tile_cache);
        paint_fill(0, 0, 240, 240, BACK);
        paint_fill(0, 29, 240, 1, PANEL);
        text(8, 8, ble_view ? "MIDI HOST" : "BLUETOOTH", 2, ACCENT, BACK);
    }
    const char *state = !on ? "BLUETOOTH OFF" : !frame_radio.ready ? "RADIO AVAILABLE ON DEVICE"
        : status->pending ? "APPLYING SETTINGS"
        : !midi ? "MIDI OFF" : status->state == FM1_BLE_OFF ? "STARTING MIDI"
        : status->state <= FM1_BLE_DISCONNECTING ? states[status->state] : "UNKNOWN";
    char progress[48];
    const char *looking = fm1_vb_ble_looking();
    if (on && frame_radio.ready && (status->pending || status->state == FM1_BLE_SCANNING ||
        status->state == FM1_BLE_CONNECTING || status->state == FM1_BLE_DISCOVERING)) {
        unsigned n = (unsigned)strlen(state);
        memcpy(progress, state, n);
        if (looking && !status->pending && status->state == FM1_BLE_SCANNING) {
            /* the keyboard last used, as much of its name as fits the line */
            memcpy(progress, "LOOKING FOR ", 12);
            n = (unsigned)strlen(looking);
            if (n > 18) n = 18;
            memcpy(progress + 12, looking, n);
            n += 12;
        }
        progress[n++] = ' ';
        decimal(progress + n, (int)ble_seconds, 1);
        n = (unsigned)strlen(progress);
        progress[n++] = 'S'; progress[n] = 0;
        state = progress;
    }
    radio_line(0, 39, state, on ? GREEN : DIM);
    if (!ble_view) {
        static const char *const labels[] = {"K1 BLUETOOTH", "K2 BT AUDIO", "K3 BLE ROLE", "K4 BALANCE"};
        /* the louder of the two and by how many steps: Bluetooth or the
         * Verbalizer */
        char balance[8] = "EVEN";
        int lean = frame_balance < 0 ? -frame_balance : frame_balance;
        if (lean) memcpy(balance, frame_balance < 0 ? "VB +" : "BT +", 5);
        if (lean == FM1_BALANCE_MAX) memcpy(balance + 3, "ONLY", 5);
        else if (lean) decimal(balance + 4, lean, 1);
        unsigned values[] = {on, (frame_radio_flags & GROOVE_RADIO_AUDIO) != 0, midi,
                             (unsigned)(frame_balance + FM1_BALANCE_MAX)};
        const char *const names[] = {on ? "ON" : "OFF", values[1] ? "ON" : "OFF",
            midi == 2 ? "HOST" : midi == 1 ? "DEVICE" : "OFF", balance};
        for (unsigned i = 0; i < 4; ++i) {
            uint32_t sig = values[i] | (on << 8);
            if (cache->row_cache[i] == sig) continue;
            cache->row_cache[i] = sig;
            unsigned y = 61 + i * 30;
            paint_fill(8, y, 224, 20, BACK);
            text(8, y + 4, labels[i], 1, TEXT, BACK);
            text(146, y, names[i], 2, i && !on ? DIM : ACCENT, BACK);
        }
        const char *audio = !on || !values[1] ? "AUDIO OFF" : frame_radio.audio_playing ? "AUDIO PLAYING"
            : frame_radio.audio_connected ? "AUDIO CONNECTED" : "AUDIO WAITING FOR CONNECTION";
        radio_line(1, 184, audio, frame_radio.audio_playing ? GREEN : DIM);
        radio_line(2, 196, ble_action ? "> FORGET MIDI PAIRS" : "> MIDI DEVICE LIST (HOST)", ACCENT);
    } else {
        for (unsigned i = 0; i < FM1_BLE_MAX_DEVICES; ++i) {
            const struct fm1_ble_device *device = &frame_devices[i];
            uint32_t sig = signature(i == ble_device, device, sizeof *device);
            sig = sig * 33U + (i < status->count);
            if (!status->count) sig = sig * 33U + status->state;
            if (cache->row_cache[i] == sig) continue;
            cache->row_cache[i] = sig;
            unsigned y = 60 + i * 17;
            uint16_t bg = i < status->count && i == ble_device ? PANEL : BACK;
            paint_fill(8, y, 224, 15, bg);
            if (i < status->count) {
                number(12, y + 4, i + 1, 1, 1, ACCENT, bg);
                text(27, y + 4, device->name[0] ? device->name : "UNNAMED MIDI DEVICE", 1, TEXT, bg);
                char signal[12];
                decimal(signal, device->rssi, 1);
                text(204, y + 4, signal, 1, DIM, bg);
            } else if (!i)
                text(12, y + 4, status->state == FM1_BLE_SCANNING ? "LOOKING FOR MIDI DEVICES..."
                    : "NO DEVICES - SELECT SCAN BELOW", 1, DIM, bg);
        }
        static const char *const actions[] = {"> CONNECT SELECTED", "> SCAN", "> DISCONNECT", "> SETTINGS"};
        radio_line(1, 200, actions[ble_action], ACCENT);
    }
    const char *error = ble_forget == 1 ? "FORGET MIDI PAIRS? SAVE YES / HOME NO"
        : ble_forget == 2 && !status->pending && !status->error ? "PAIR AGAIN; FORGET FM1 ON PEER TOO"
        : groove_settings_status() ? "SETTINGS NOT SAVED - RETRY"
        : ble_result == -2 ? "BUSY - RETRY" : ble_result == -3 ? "RADIO AVAILABLE ON DEVICE"
        : ble_result ? "COMMAND UNAVAILABLE"
        : status->error <= FM1_BLE_LINK_LOST ? errors[status->error] : "";
    radio_line(3, 213, error, AMBER);
    radio_line(4, 229, "PRESETS ACTION  SAVE OK  ARP BACK", DIM);
}
/* The arranger (docs/arranger-plan.md, section 6), from one snapshot a frame. */
static fm1_arranger_view frame_view;
enum { LANE_X = 16, LANE_W = 216, LANE_Y = 33, LANE_PITCH = 10, PLAYHEAD = LANE_X + LANE_W / 2,
       STEP_PX = 6 };
/* Parts: a lane a part, soprano at the top, its last notes as blocks
 * scrolling left past the playhead, one pixel a tick (a beat is 24), each
 * set higher or lower in its lane by its pitch among the notes shown. A
 * muted or soloed-away lane is dim, the part edited has its letter lit, and
 * a part whose voice a key has taken has its letter boxed. A part singing
 * its take (REC) has a lit bar at the start of its lane; the part being
 * recorded has its lane framed in amber, and its notes red while the keys
 * write them. The playhead is the red line in the middle while REC is on.
 *
 * With REC on and nothing playing, the lanes are the score instead, a
 * sixteenth STEP_PX pixels, around POSITION at the playhead: each part's
 * line as it sings (arr_phrase_steps), the part edited in red. */
static uint8_t score_steps[ARR_PARTS][ARR_POSITIONS];
static void lane_letter(unsigned part, unsigned y, unsigned cursor, int audible, unsigned lent)
{
    char letter[2] = {(fm1_verbalizer_template() ? "B12L" : fm1_verbalizer_pattern() ? "1234" : "BTAS")[part], 0};
    if (lent) {
        paint_fill(6, y, 9, 9, TEXT);
        text(8, y + 1, letter, 1, BACK, TEXT);
    } else {
        text(8, y + 1, letter, 1, part == cursor ? ACCENT : audible ? TEXT : DIM, BACK);
    }
    paint_fill(LANE_X, y, LANE_W, 9, PANEL);
}
static int lane_audible(const arrangement *a, unsigned part)
{
    unsigned solo = 0;
    for (unsigned i = 0; i < ARR_PARTS; ++i) solo |= a->part[i].solo;
    return !a->part[part].mute && (!solo || a->part[part].solo);
}
/* Sequence, and Mix for one, and a template's pages, its lead at the top:
 * the whole loop, track 1 at the top, with a line at each bar. While it plays a line runs along it; with REC on and nothing
 * playing, a red box is the note the next key writes. */
static void sequence_draw(void)
{
    const arrangement *a = fm1_verbalizer_edit();
    const arr_pattern *pat = fm1_verbalizer_pattern();
    unsigned cursor = fm1_vb_cursor(FM1_VB_SEQUENCE), editing = fm1_vb_editing();
    unsigned steps = pat->bars * ARR_BAR_STEPS, pos = fm1_vb_seq_position(), length = fm1_vb_seq_length();
    int tick = frame_view.loop_tick;
    uint32_t sig = signature(signature(0x5e000000U | cursor | editing << 2 | (editing ? pos << 3 | length << 10 : 0),
                                       a->part, sizeof a->part), pat, sizeof *pat);
    sig = (sig * 33U + (unsigned)(tick + 1)) * 33U + frame_view.lent;
    if (cache->lane_cache == sig) return;
    cache->lane_cache = sig;
    paint_fill(0, 31, 240, 44, BACK);
    for (unsigned part = 0; part < ARR_PARTS; ++part) {
        unsigned y = LANE_Y + (fm1_verbalizer_template() ? ARR_PARTS - 1 - part : part) * LANE_PITCH;
        unsigned low = 255, high = 0;
        const uint8_t *st = pat->step[part];
        int audible = lane_audible(a, part);
        lane_letter(part, y, cursor, audible, frame_view.lent & (1U << part));
        if (editing && tick < 0 && part == cursor) {
            unsigned end = pos + length < steps ? pos + length : steps;
            paint_fill(LANE_X + pos * LANE_W / steps, y, (end - pos) * LANE_W / steps, 9, EYE_RED);
            paint_fill(LANE_X + pos * LANE_W / steps + 1, y + 1, (end - pos) * LANE_W / steps - 2, 7, BACK);
        }
        for (unsigned k = 0; k < steps; ++k) {
            if (st[k] == ARR_TAKE_REST || st[k] == ARR_TAKE_TIE) continue;
            if (st[k] < low) low = st[k];
            if (st[k] > high) high = st[k];
        }
        for (unsigned k = 0; k < steps; ++k) {
            if (st[k] == ARR_TAKE_REST || st[k] == ARR_TAKE_TIE) continue;
            unsigned n = 1;
            while (k + n < steps && st[k + n] == ARR_TAKE_TIE) ++n;
            unsigned x0 = LANE_X + k * LANE_W / steps, x1 = LANE_X + (k + n) * LANE_W / steps;
            unsigned rise = high > low ? (st[k] - low) * 3U / (high - low) : 1U;
            paint_fill(x0, y + 4 - rise, x1 - x0 - 1, 4,
                       part == cursor && editing ? EYE_RED : audible ? colors[part] : DIM);
        }
    }
    for (unsigned bar = 1; bar < pat->bars; ++bar)
        paint_fill(LANE_X + bar * LANE_W / pat->bars, LANE_Y - 2, 1, ARR_PARTS * LANE_PITCH + 2, DIM);
    if (tick >= 0) {
        unsigned x = (unsigned)tick * LANE_W / (steps * ARR_STEP_TICKS);
        paint_fill(LANE_X + (x < LANE_W ? x : LANE_W - 1), LANE_Y - 1, 1, ARR_PARTS * LANE_PITCH, editing ? EYE_RED : TEXT);
    }
}
static void score_draw(void)
{
    const arrangement *a = fm1_verbalizer_edit();
    unsigned cursor = fm1_vb_cursor(FM1_VB_PARTS), pos = fm1_vb_position();
    uint32_t sig = signature(signature(0x5c000000U | cursor << 8 | pos, a->part, sizeof a->part),
                             a->take, sizeof a->take);
    if (cache->lane_cache == sig) return;
    cache->lane_cache = sig;
    paint_fill(0, 31, 240, 44, BACK);
    for (unsigned row = 0; row < ARR_PARTS; ++row) {
        unsigned part = ARR_PARTS - 1 - row, y = LANE_Y + row * LANE_PITCH, low = 255, high = 0;
        uint8_t *st = score_steps[part];
        int audible = lane_audible(a, part);
        for (unsigned ph = 0; ph < ARR_PHRASES; ++ph) arr_phrase_steps(a, (int)part, ph, st + ph * ARR_TAKE_STEPS);
        lane_letter(part, y, cursor, audible, 0);
        for (unsigned k = 0; k < ARR_POSITIONS; ++k) {
            if (st[k] == ARR_TAKE_REST || st[k] == ARR_TAKE_TIE) continue;
            if (st[k] < low) low = st[k];
            if (st[k] > high) high = st[k];
        }
        for (unsigned k = 0; k < ARR_POSITIONS; ++k) {
            if (st[k] == ARR_TAKE_REST || st[k] == ARR_TAKE_TIE) continue;
            unsigned n = 1;
            while ((k + n) % ARR_TAKE_STEPS && st[k + n] == ARR_TAKE_TIE) ++n;
            int x0 = PLAYHEAD + ((int)k - (int)pos) * STEP_PX, x1 = x0 + (int)n * STEP_PX;
            if (x0 < LANE_X) x0 = LANE_X;
            if (x1 > LANE_X + LANE_W) x1 = LANE_X + LANE_W;
            if (x1 - x0 < 3) continue;
            unsigned rise = high > low ? (st[k] - low) * 3U / (high - low) : 1U;
            paint_fill((unsigned)x0 + 1, y + 4 - rise, (unsigned)(x1 - x0 - 2), 4,
                       part == cursor ? EYE_RED : audible ? colors[part] : DIM);
        }
    }
    /* where each phrase starts, and the playhead */
    for (unsigned ph = 0; ph <= ARR_PHRASES; ++ph) {
        int x = PLAYHEAD + ((int)(ph * ARR_TAKE_STEPS) - (int)pos) * STEP_PX;
        if (x >= LANE_X && x < LANE_X + LANE_W) paint_fill((unsigned)x, LANE_Y - 2, 1, ARR_PARTS * LANE_PITCH + 2, DIM);
    }
    paint_fill(PLAYHEAD, LANE_Y - 1, 1, ARR_PARTS * LANE_PITCH, EYE_RED);
}
static void lanes_draw(void)
{
    const arrangement *a = fm1_verbalizer_edit();
    const fm1_arranger_view *w = &frame_view;
    unsigned cursor = fm1_vb_cursor(FM1_VB_PARTS), editing = fm1_vb_editing();
    if (editing && !w->running) { score_draw(); return; }
    /* the keys write the part's notes: REC armed or recording */
    unsigned writing = editing && w->rec_state != ARR_REC_OFF;
    uint32_t sig = signature(signature(cursor | editing << 8 | writing << 9, w, sizeof *w), a->part, sizeof a->part);
    if (cache->lane_cache == sig) return;
    cache->lane_cache = sig;
    paint_fill(0, 31, 240, 44, BACK);
    for (unsigned row = 0; row < ARR_PARTS; ++row) {
        unsigned part = ARR_PARTS - 1 - row, y = LANE_Y + row * LANE_PITCH;
        int audible = lane_audible(a, part);
        lane_letter(part, y, cursor, audible, w->lent & (1U << part));
        if (w->rec_state == ARR_REC_ON && w->rec_part == part) {
            paint_fill(LANE_X, y, LANE_W, 1, AMBER);
            paint_fill(LANE_X, y + 8, LANE_W, 1, AMBER);
        }
        if (w->takes_on & (1U << part)) paint_fill(LANE_X, y, 3, 9, ACCENT);
        unsigned low = 255, high = 0;
        for (unsigned k = 0; k < ARR_TRAIL; ++k) {
            unsigned gp = w->trail[part][k].gp;
            if (!gp) continue;
            if (gp < low) low = gp;
            if (gp > high) high = gp;
        }
        /* oldest first, so a newer block is drawn over an older one */
        for (unsigned k = 0; k < ARR_TRAIL; ++k) {
            const arr_mark *m = &w->trail[part][(w->trail_next[part] + k) % ARR_TRAIL];
            if (!m->gp || m->at > w->clock) continue;    /* empty, or not yet */
            int x0 = PLAYHEAD - (int)(w->clock - m->at);
            int x1 = m->ticks ? x0 + m->ticks : PLAYHEAD;
            if (x0 < LANE_X) x0 = LANE_X;
            if (x1 > LANE_X + LANE_W) x1 = LANE_X + LANE_W;
            if (x1 - x0 < 3) continue;
            unsigned rise = high > low ? (m->gp - low) * 3U / (high - low) : 1U;
            paint_fill((unsigned)x0 + 1, y + 4 - rise, (unsigned)(x1 - x0 - 2), 4,
                       writing && part == w->rec_part ? EYE_RED : m->sung && audible ? colors[part] : DIM);
        }
    }
    paint_fill(PLAYHEAD, LANE_Y - 1, 1, ARR_PARTS * LANE_PITCH, editing ? EYE_RED : TEXT);
}
/* Song: the chain as numbered slots, the ones playing lit, the slot edited
 * underlined, the loop between two marks. */
static void chain_draw(void)
{
    const arrangement *a = fm1_verbalizer_edit();
    const fm1_arranger_view *w = &frame_view;
    unsigned cursor = fm1_vb_cursor(FM1_VB_SONG), live = w->running || w->paused;
    char line[24];
    uint32_t sig = signature(cursor + (live << 8), a->chain, sizeof a->chain);
    sig = signature(sig, &a->chain_length, 3);  /* chain_length, loop_start, loop_end */
    if (live) sig = signature(sig, w->slot, sizeof w->slot);
    if (cache->lane_cache == sig) return;
    cache->lane_cache = sig;
    paint_fill(0, 31, 240, 44, BACK);
    for (unsigned i = 0; i <= a->chain_length && i < ARR_CHAIN; ++i) {
        unsigned x = 8 + i * 14, lit = 0;
        if (i == cursor) paint_fill(x, 53, 13, 2, i < a->chain_length ? TEXT : DIM);
        if (i == a->chain_length) break;
        for (unsigned p = 0; live && p < ARR_PARTS; ++p) lit |= w->slot[p] == i;
        char digit[2] = {(char)('1' + a->chain[i]), 0};
        paint_fill(x, 34, 13, 17, lit ? ACCENT : PANEL);
        text(x + 4, 39, digit, 1, lit ? BACK : TEXT, lit ? ACCENT : PANEL);
    }
    if (a->loop_end != ARR_NO_LOOP) {
        paint_fill(7 + a->loop_start * 14, 32, 1, 25, AMBER);
        paint_fill(21 + a->loop_end * 14, 32, 1, 25, AMBER);
    }
    decimal(line, a->chain_length, 1);
    strcat(line, a->chain_length == 1 ? " SLOT" : " SLOTS");
    if (a->loop_end != ARR_NO_LOOP) {
        char n[12];
        strcat(line, "  LOOP ");
        decimal(n, a->loop_start + 1, 1); strcat(line, n); strcat(line, "-");
        decimal(n, a->loop_end + 1, 1); strcat(line, n);
    }
    text(8, 63, line, 1, DIM, BACK);
}
/* A KNOB 1-4 control as a panel of its own, one of four rows down the page
 * (every page but Words): its colour at the left edge, the encoder's name,
 * the control's name, and its value large at the right. An unused knob
 * leaves its row empty. */
static void knob_row(unsigned col, const char *label, const char *value, uint16_t color)
{
    static const char names[4][7] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
    unsigned y = 76 + col * 38, n = (unsigned)strlen(value);
    web_knob(col, label ? label : "", value);
    uint32_t sig = label ? signature(signature(col + 1, label, (unsigned)strlen(label)), value, n) : col;
    if (cache->row_cache[col] == sig) return;
    cache->row_cache[col] = sig;
    if (!label) { paint_fill(8, y, 224, 34, BACK); return; }
    paint_fill(8, y, 224, 34, PANEL);
    paint_fill(8, y, 3, 34, color);
    text(16, y + 4, names[col], 1, DIM, PANEL);
    text(16, y + 15, label, 2, TEXT, PANEL);
    text(n > 6 ? 118 : 226 - 18 * n, y + 7, value, n > 6 ? 2 : 3, color, PANEL);
}
/* The header's title: the tempo on the arranger's pages and while an
 * arrangement plays, with INT or EXT for whose clock moves it. On Clock,
 * Parts, Mix and Song the song they edit comes first ("ARR 2"), the tempo
 * small beside it. */
static void title_draw(void)
{
    int tempo = vb_page >= FM1_VB_CLOCK || frame_view.running, seq = vb_page >= FM1_VB_CLOCK;
    char line[12], song[FM1_VB_TEXT];
    song[0] = 0;
    if (seq) fm1_vb_value(vb_page, FM1_VB_SLOT_SONG, song);
    uint32_t sig = tempo ? 0x54000000U + frame_view.bpm + (frame_view.external << 16) : 0;
    sig = signature(sig, song, (unsigned)strlen(song));
    if (cache->tempo_cache == sig) return;
    cache->tempo_cache = sig;
    paint_fill(0, 0, 135, 29, BACK);
    if (!tempo) { text(8, 8, "VERBALIZER", 2, ACCENT, BACK); return; }
    decimal(line, frame_view.bpm, 1);
    strcat(line, " BPM");
    if (seq) {
        unsigned x = 8 + 12 * (unsigned)strlen(song) + 8;
        text(8, 8, song, 2, ACCENT, BACK);
        text(x, 8, line, 1, TEXT, BACK);
        text(x, 17, frame_view.external ? "EXT" : "INT", 1, DIM, BACK);
        return;
    }
    text(8, 8, line, 2, ACCENT, BACK);
    text(8 + 12 * (unsigned)strlen(line) + 6, 15, frame_view.external ? "EXT" : "INT", 1, DIM, BACK);
}
static __attribute__((noinline, cold, minsize)) void verbalizer_draw(void)
{
    static const char *const encoder[2] = {"PRESETS", "ALGORITHM"};
    char value[12];
    unsigned pages = fm1_vb_page_count(), place = fm1_vb_page_order(vb_page) + 1;
    if (cache->title_cache != (vb_page | pages << 8)) {
        cache->title_cache = vb_page | pages << 8;
        paint_fill(0, 0, 240, 29, BACK);
        paint_fill(0, 30, 240, 200, BACK);
        cache->tempo_cache = cache->lane_cache = ~0U;
        memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
        number(place >= 10 ? 186 : 198, 8, (int)place, 1, 2, TEXT, BACK);
        const char of_pages[] = {'/', (char)('0' + pages / 10), (char)('0' + pages % 10), 0};
        text(210, 15, of_pages, 1, DIM, BACK);
        if (vb_page < FM1_VB_SEQUENCE)
            text(8, 40, fm1_vb_page_name(vb_page), 3, TEXT, BACK);
        memset(cache->row_cache, 0xff, sizeof cache->row_cache);
    }
    title_draw();
    if (vb_page >= FM1_VB_SEQUENCE && fm1_verbalizer_pattern()) sequence_draw();
    else if (vb_page == FM1_VB_PARTS || vb_page == FM1_VB_MIX) lanes_draw();
    else if (vb_page == FM1_VB_SONG) chain_draw();
    /* Words shows SONG and WORD as panels, SONG first, its knob in the
     * strip at the foot; every other page its four knobs as panels (SONG and
     * WORD still turn there, and show in the knob popup). */
    for (unsigned i = 0; i < FM1_VB_SLOTS; ++i) {
        const char *label = fm1_vb_label(vb_page, i);
        fm1_vb_value(vb_page, i, value);
        if (vb_page != FM1_VB_WORDS) {
            if (i >= 1 && i <= 4) knob_row(i - 1, label, value, colors[i]);
            continue;
        }
        if (i >= 1 && i <= 4) { knob(i - 1, label ? label : "", value, colors[i]); continue; }
        if (!label) continue;
        unsigned row = i ? 0 : 1, y = 76 + row * 58;
        uint32_t sig = signature(i, value, (unsigned)strlen(value));
        if (cache->row_cache[row] == sig) continue;
        cache->row_cache[row] = sig;
        paint_fill(8, y, 224, 50, PANEL);
        text(14, y + 6, encoder[row], 1, DIM, PANEL);
        text(14, y + 22, label, 2, TEXT, PANEL);
        text(110, y + 16, value, 3, colors[i], PANEL);
    }
    const char *hint = notice ? notice : "SAVE KEEP  ARP RADIO  SEL ABOUT";
    uint32_t sig = signature(0, hint, (unsigned)strlen(hint));
    if (cache->hint_cache == sig) return;
    cache->hint_cache = sig;
    paint_fill(6, 231, 228, 7, BACK);
    text(6, 231, hint, 1, DIM, BACK);
}
/* The singing monks: each part's sounding note and how loud it is. */
static void part_note_name(char out[4], unsigned pitch)
{
    static const char names[12][3] = {"A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#"};
    int semis = ((int)pitch + 2 - 100) >> 2; /* 4 units a semitone, 100 = A2 */
    int name = semis % 12, octave = 2 + (semis + 9 + 120) / 12 - 10;
    if (name < 0) name += 12;
    unsigned n = names[name][1] ? 2U : 1U;
    memcpy(out, names[name], n);
    out[n] = octave >= 0 && octave <= 9 ? (char)('0' + octave) : '?';
    out[n + 1] = '\0';
}
static __attribute__((noinline, cold, minsize)) void monks_draw(void)
{
    static const char *const part[4] = {"BASS", "TENOR", "ALTO", "SOPRANO"};
    uint8_t pitch[4], level[4];
    if (cache->title_cache != 0x4D4F4E00U + demo_shown) {
        cache->title_cache = 0x4D4F4E00U + demo_shown;
        paint_fill(0, 0, 240, 29, BACK);
        paint_fill(0, 30, 240, 200, BACK);
        text(8, 8, demo_shown == 2 ? "SEVEN" : "MONKS", 2, ACCENT, BACK);
        for (unsigned i = 0; i < 4; ++i) {
            paint_fill(8, 36 + i * 47, 224, 42, PANEL);
            text(14, 42 + i * 47, part[i], 2, TEXT, PANEL);
        }
        memset(cache->row_cache, 0xff, sizeof cache->row_cache);
    }
    fm1_verbalizer_demo_parts(pitch, level);
    for (unsigned i = 0; i < 4; ++i) {
        unsigned y = 36 + i * 47, width = level[i] >= 160 ? 212U : level[i] * 212U / 160U;
        char note[4] = "-";
        if (level[i]) part_note_name(note, pitch[i]);
        uint32_t sig = signature(i, note, (unsigned)strlen(note));
        if (cache->row_cache[i] != sig) {
            cache->row_cache[i] = sig;
            paint_fill(150, y + 4, 76, 21, PANEL);
            text(150, y + 4, note, 3, colors[i], PANEL);
        }
        width &= ~3U;
        if (cache->row_cache[4 + i] != width) {
            cache->row_cache[4 + i] = width;
            if (width) paint_fill(14, y + 31, width, 6, colors[i]);
            if (width < 212) paint_fill(14 + width, y + 31, 212 - width, 6, BACK);
        }
    }
    const char *hint = notice ? notice
                     : "CHIP GRACEY 2006  PLAY STOPS";
    uint32_t sig = signature(1, hint, (unsigned)strlen(hint));
    if (cache->hint_cache == sig) return;
    cache->hint_cache = sig;
    paint_fill(6, 231, 228, 7, BACK);
    text(6, 231, hint, 1, DIM, BACK);
}
/*
 * The knob popup. While an encoder turns, a window covers the
 * page: the eye, three times the header's, looks where the knob would point
 * on a dial drawn around it (lower left is the bottom of the scale, lower
 * right the top); right of it a rounded, inset window lists the value
 * before, the value and the value after, rolling up or down as the knob
 * turns; below, the knob's name and what it does. It goes 2 s after the
 * last turn, or at once when a button is pressed or the page changes.
 *
 * The popup's state is gathered in popup_update(), once a frame, so that
 * every band of a frame draws the same thing.
 */
enum { POP_SELECT = 0, POP_MS = 2000U, POP_STEP_MS = 33U };
enum { BIG_X = 58, BIG_Y = 66, BIG_S = 3, IRIS_REACH = 12, DIAL_R = 46, DIAL_BOX = 50,
       WIN_X = 116, WIN_Y = 8, WIN_S = 116, WIN_R = 10, ROW_PITCH = 30,
       WIN_FILL = 0x0240, WIN_BAND = 0x0340, NO_ANGLE = 999 };
static unsigned pop_open, pop_encoder, pop_shown, pop_have_at;
static uint32_t pop_until, pop_tick;
/* the list's roll and the iris, in sixteenths of a pixel */
static int pop_at, pop_roll, pop_iris_x, pop_iris_y, pop_angle = NO_ANGLE;
static char pop_rows[5][12], pop_where[32], pop_knobs[40];
static const char *pop_name, *pop_help;
static const char *const pop_encoders[7] = {"SELECT", "ALGORITHM", "KNOB 1", "KNOB 2", "KNOB 3",
                                            "KNOB 4", "PRESETS"};
/* sin(5 k degrees) x 256 */
static const uint16_t sine_5[19] = {0, 22, 44, 66, 88, 108, 128, 147, 165, 181,
                                    196, 210, 222, 232, 241, 247, 252, 255, 256};
static int isin(int degrees)
{
    int sign = 1;
    degrees %= 360;
    if (degrees < 0) degrees += 360;
    if (degrees >= 180) { degrees -= 180; sign = -1; }
    if (degrees > 90) degrees = 180 - degrees;
    int i = degrees / 5, v = sine_5[i];
    if (i < 18) v += (sine_5[i + 1] - sine_5[i]) * (degrees % 5) / 5;
    return sign * v;
}
/* What SELECT or a slot shows at position `at`. */
static void pop_text_at(int at, char out[12])
{
    out[0] = 0;
    if (pop_encoder == POP_SELECT) {
        const char *name = fm1_vb_page_name(fm1_vb_page_at((unsigned)at));
        memcpy(out, name, strlen(name) + 1);
    } else {
        fm1_vb_scale_text(vb_page, pop_encoder - 1, at, out);
    }
}
/* The scale of the control the popup is for, and its words. */
static void pop_scale(fm1_vb_scale *scale)
{
    fm1_vb_scale sc = {0, 0, 0, 1};
    pop_knobs[0] = 0;
    if (pop_encoder == POP_SELECT) {
        sc.at = (int)fm1_vb_page_order(vb_page);
        sc.hi = (int)fm1_vb_page_count() - 1;
        pop_name = fm1_vb_page_name(vb_page);
        pop_help = fm1_vb_page_help(vb_page);
        strcpy(pop_where, "SELECT  BANK ");
        decimal(pop_where + strlen(pop_where), sc.at + 1, 1);
        strcat(pop_where, " OF ");
        decimal(pop_where + strlen(pop_where), sc.hi + 1, 1);
        /* the four knobs of the bank */
        for (unsigned i = 1; i <= 4; ++i) {
            const char *label = fm1_vb_label(vb_page, i);
            if (!label) continue;
            if (pop_knobs[0]) strcat(pop_knobs, "  ");
            strcat(pop_knobs, label);
        }
    } else {
        unsigned slot = pop_encoder - 1;
        (void)fm1_vb_scale_of(vb_page, slot, &sc);
        pop_name = fm1_vb_long_name(vb_page, slot);
        pop_help = fm1_vb_help(vb_page, slot);
        strcpy(pop_where, pop_encoders[pop_encoder]);
        if ((slot != FM1_VB_SLOT_WORD || fm1_vb_page_sings(vb_page)) && slot != FM1_VB_SLOT_SONG) {
            strcat(pop_where, "  ");
            strcat(pop_where, fm1_vb_page_name(vb_page));
        }
    }
    if (sc.step < 1) sc.step = 1;
    *scale = sc;
}
/* Called before the control changes, so that its first detent rolls too. */
static void popup_open(unsigned encoder, uint32_t now)
{
    if (!pop_open || pop_encoder != encoder) {
        fm1_vb_scale sc;
        pop_encoder = encoder;
        pop_scale(&sc);
        pop_at = sc.at;
        pop_have_at = 1;
        pop_roll = 0;
    }
    if (!pop_open) pop_iris_x = pop_iris_y = 0, pop_tick = now;
    pop_open = 1;
    pop_until = now + POP_MS;
}
static void popup_update(uint32_t now)
{
    if (pop_open && ((int32_t)(now - pop_until) >= 0 || page != VERBALIZER)) pop_open = 0;
    if (pop_open != pop_shown) {
        pop_shown = pop_open;
        saved_cache.shown_page = ~0U; /* the popup, or the page again, whole */
    }
    if (!pop_shown) return;
    fm1_vb_scale sc;
    pop_scale(&sc);
    /* the value and two each side, blank past the ends of the scale */
    pop_text_at(sc.at, pop_rows[2]);
    for (int side = -1; side <= 1; side += 2) {
        int at = sc.at;
        for (int k = 1; k <= 2; ++k) {
            int next = clamp(at + side * sc.step, sc.lo, sc.hi);
            if (next == at) { pop_rows[2 + side * k][0] = 0; at = next; continue; }
            at = next;
            pop_text_at(at, pop_rows[2 + side * k]);
        }
    }
    /* a new value rolls in from the side it lies on: up when it rose */
    if (pop_have_at && sc.at != pop_at)
        pop_roll = clamp(pop_roll + (sc.at > pop_at ? 1 : -1) * ROW_PITCH * 16,
                         -2 * ROW_PITCH * 16, 2 * ROW_PITCH * 16);
    pop_at = sc.at;
    pop_have_at = 1;
    pop_angle = sc.hi > sc.lo ? -135 + (sc.at - sc.lo) * 270 / (sc.hi - sc.lo) : NO_ANGLE;
    int tx = 0, ty = 0;
    if (pop_angle != NO_ANGLE) {
        tx = IRIS_REACH * 16 * isin(pop_angle) / 256;
        ty = -IRIS_REACH * 16 * isin(pop_angle + 90) / 256;
    }
    /* ease the roll and the iris, a step every 33 ms */
    for (unsigned n = 0; now - pop_tick >= POP_STEP_MS && n < 4; ++n) {
        pop_tick += POP_STEP_MS;
        pop_roll = pop_roll * 5 / 8;
        if (pop_roll > -16 && pop_roll < 16) pop_roll = 0;
        pop_iris_x += (tx - pop_iris_x) / 2;
        pop_iris_y += (ty - pop_iris_y) / 2;
    }
    if (now - pop_tick >= POP_STEP_MS) pop_tick = now;
}
/* A rectangle's outline with its corners cut round, as on the popup. */
static void rounded_outline(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t color)
{
    paint_fill(x + 4, y, w - 8, 1, color);
    paint_fill(x + 4, y + h - 1, w - 8, 1, color);
    paint_fill(x, y + 4, 1, h - 8, color);
    paint_fill(x + w - 1, y + 4, 1, h - 8, color);
    paint_fill(x + 1, y + 2, 1, 2, color);         paint_fill(x + 2, y + 1, 2, 1, color);
    paint_fill(x + w - 2, y + 2, 1, 2, color);     paint_fill(x + w - 4, y + 1, 2, 1, color);
    paint_fill(x + 1, y + h - 4, 1, 2, color);     paint_fill(x + 2, y + h - 2, 2, 1, color);
    paint_fill(x + w - 2, y + h - 4, 1, 2, color); paint_fill(x + w - 4, y + h - 2, 2, 1, color);
}
/* The dial: 28 ticks every 10 degrees, lit up to the value, a red pointer
 * at it; and the big eye looking at the pointer. */
static void dial_draw(void)
{
    paint_fill(BIG_X - DIAL_BOX, BIG_Y - DIAL_BOX, 2 * DIAL_BOX + 1, 2 * DIAL_BOX + 1, BACK);
    for (int a = -135; a <= 135; a += 10) {
        int x = BIG_X + DIAL_R * isin(a) / 256, y = BIG_Y - DIAL_R * isin(a + 90) / 256;
        uint16_t color = pop_angle != NO_ANGLE && a <= pop_angle ? GREEN : DIM;
        paint_fill((unsigned)(x - 1), (unsigned)(y - 1), 3, 3, color);
    }
    if (pop_angle != NO_ANGLE) {
        int x = BIG_X + DIAL_R * isin(pop_angle) / 256, y = BIG_Y - DIAL_R * isin(pop_angle + 90) / 256;
        paint_fill((unsigned)(x - 2), (unsigned)(y - 2), 5, 5, EYE_RED);
    }
    if (paint_rendering) eye_pixels(BIG_X, BIG_Y, BIG_S, pop_iris_x / 16, pop_iris_y / 16);
}
/* RGB565 at three quarters, half and a quarter of its brightness. */
static uint16_t shade(uint16_t c, unsigned level)
{
    uint16_t quarter = (uint16_t)((c >> 2) & 0x39e7);
    return level == 1 ? (uint16_t)(c - quarter) : level == 2 ? (uint16_t)((c >> 1) & 0x7bef) : quarter;
}
/* The value window: a rounded square, lit band across the middle, the
 * three values rolling through it, and an inner shadow along the top and
 * left (and a fade at the foot) as if it were set into the panel. */
static void window_draw(void)
{
    unsigned middle = WIN_Y + WIN_S / 2;
    paint_fill(WIN_X, WIN_Y, WIN_S, WIN_S, WIN_FILL);
    paint_fill(WIN_X + 3, middle - 13, WIN_S - 6, 26, WIN_BAND);
    /* three rows show: values roll in and out at the slot's edges */
    clip_top = middle - 3 * ROW_PITCH / 2;
    clip_bottom = middle + 3 * ROW_PITCH / 2;
    for (int k = 0; k < 5; ++k) {
        int y = (int)middle + (k - 2) * ROW_PITCH + pop_roll / 16 - 7;
        unsigned n = (unsigned)strlen(pop_rows[k]);
        if (!n || y + 14 <= (int)clip_top || y >= (int)clip_bottom) continue;
        int off = y + 7 - (int)middle;
        uint16_t color = off > -ROW_PITCH / 2 && off < ROW_PITCH / 2 ? ACCENT : TEXT;
        text(WIN_X + (WIN_S - n * 12U) / 2U, (unsigned)y, pop_rows[k], 2, color, KEEP_BG);
    }
    clip_top = 0;
    clip_bottom = FM1_SCREEN_HEIGHT;
    if (!paint_rendering) return;
    unsigned row = WIN_Y < paint_top ? paint_top : WIN_Y;
    unsigned row_end = WIN_Y + WIN_S < paint_top + PAINT_ROWS ? WIN_Y + WIN_S : paint_top + PAINT_ROWS;
    unsigned col_start = WIN_X < paint_x ? paint_x : WIN_X;
    unsigned col_end = WIN_X + WIN_S < paint_end ? WIN_X + WIN_S : paint_end;
    unsigned stride = paint_end - paint_x;
    for (; row < row_end; ++row)
        for (unsigned col = col_start; col < col_end; ++col) {
            int lx = (int)(col - WIN_X), ly = (int)(row - WIN_Y), far = WIN_S - 1 - WIN_R;
            int cx = lx < WIN_R ? WIN_R : lx > far ? far : lx;
            int cy = ly < WIN_R ? WIN_R : ly > far ? far : ly;
            int d2 = (lx - cx) * (lx - cx) + (ly - cy) * (ly - cy);
            uint16_t *pixel = paint_pixels + (row - paint_top) * stride + col - paint_x;
            if (d2 > WIN_R * WIN_R + WIN_R) { *pixel = BACK; continue; }
            if (d2 > (WIN_R - 1) * (WIN_R - 1) + WIN_R - 1) { *pixel = TEXT; continue; }
            int edge = lx < ly ? lx : ly, foot = WIN_S - 1 - ly, right = WIN_S - 1 - lx;
            unsigned level = edge <= 2 ? 3 : edge <= 4 ? 2 : edge <= 7 ? 1 : 0;
            if (foot <= 3 && level < 2) level = 2;
            else if ((foot <= 6 || right <= 2) && level < 1) level = 1;
            if (level) *pixel = shade(*pixel, level);
        }
}
/* The next line of `*s` wrapped at `width` (under 40) characters, into
 * `line`: a newline ends a line, so two make a blank one. Returns 0 at the
 * end of the text. */
static int next_line(const char **sp, char line[40], unsigned width)
{
    const char *s = *sp;
    unsigned n = 0;
    if (!*s) return 0;
    while (s[n] && s[n] != '\n' && n < width) ++n;
    if (n == width && s[n] && s[n] != '\n') {
        unsigned m = n;
        while (m && s[m] != ' ') --m;
        if (m) n = m;
    }
    memcpy(line, s, n);
    line[n] = 0;
    s += n;
    if (*s == '\n') ++s;
    else while (*s == ' ') ++s;
    *sp = s;
    return 1;
}
/* Words wrapped at `width` characters, at most `lines` lines; returns the
 * row below the last. */
static unsigned wrapped(unsigned x, unsigned y, const char *s, unsigned width, unsigned lines, uint16_t color)
{
    char line[40];
    while (lines-- && next_line(&s, line, width)) {
        text(x, y, line, 1, color, BACK);
        y += 10;
    }
    return y;
}
/* SEL's title page: the eye, three times the header's, glancing about as it
 * does there; THE VERBALIZER in green; and below, what the README begins
 * with, TITLE_ROWS lines at a time, KNOB 1 scrolling it. */
static const char title_text[] =
    "A VOCAL-TRACT SYNTHESIZER FOR THE M-VAVE FM-1: A PORT OF THE VERBALIZER, A ONE-OF-A-KIND "
    "FORMANT INSTRUMENT FIRST BUILT ON THE PARALLAX PROPELLER.\n\n"
    "PLAY PHONEMES, FORMANTS AND WORD FRAGMENTS FROM THE KEYS INSTEAD OF FM PATCHES.\n\n"
    "FOUR COPIES OF CHIP GRACEY'S VOCAL TRACT, A REAL-TIME MODEL OF A HUMAN THROAT AND MOUTH, "
    "SING THROUGH HIS STEREO SPATIALIZER, SAMPLE FOR SAMPLE AS ON THE PROPELLER.\n\n"
    "EACH KEYSTROKE MOVES THROUGH THREE PHASES, TRIGGER, SUSTAIN AND RELEASE, EACH WITH ITS OWN "
    "PHONEME AND TIME: THAT IS WHAT MAKES IT SPEAK RATHER THAN JUST SING A VOWEL.\n\n"
    "PLAY SINGS WHAT PRESETS CHOOSES: FOUR-TRACK LOOPS YOU WRITE FROM THE KEYS WITH REC, OR CHIP "
    "GRACEY'S 2006 HYMN FOR FOUR MONKS AND YOUR OWN ARRANGEMENTS OF IT. SEQ OPENS THEM.\n\n"
    "UNOFFICIAL: NOT AFFILIATED WITH M-VAVE. INSTALLED AT YOUR OWN RISK.\n\n"
    "A TOOT TOOT ENGINEERING PROJECT.\n"
    "GITHUB.COM/ANTFRIEND/FM1-VERBALIZER";
enum { TITLE_EYE_X = 120, TITLE_EYE_Y = 50, TITLE_TOP = 122, TITLE_ROWS = 10, TITLE_WIDTH = 36 };
static unsigned title_lines(void)
{
    const char *s = title_text;
    char line[40];
    unsigned n = 0;
    while (next_line(&s, line, TITLE_WIDTH)) ++n;
    return n;
}
static __attribute__((noinline, cold, minsize)) void title_draw_page(void)
{
    if (cache->title_cache != 0x7171E000U) {
        cache->title_cache = 0x7171E000U;
        cache->lane_cache = cache->hint_cache = ~0U;
        paint_fill(0, 0, 240, 240, BACK);
        text(36, 98, "THE VERBALIZER", 2, GREEN, BACK);
        paint_fill(12, 117, 216, 1, DIM);
    }
    if (!paint_rendering) {
        uint32_t sig = 0x30000U | (uint32_t)(eye_dx + 8) << 8 | (uint32_t)(eye_dy + 8);
        if (cache->eye_cache != sig) {
            cache->eye_cache = sig;
            paint_mark(TITLE_EYE_X - 3 * EYE_R, TITLE_EYE_Y - 3 * EYE_R, 6 * EYE_R + 1, 6 * EYE_R + 1);
        }
    } else {
        eye_pixels(TITLE_EYE_X, TITLE_EYE_Y, 3, eye_dx * 3, eye_dy * 3);
    }
    if (cache->lane_cache != title_scroll) {
        cache->lane_cache = title_scroll;
        const char *s = title_text;
        char line[40];
        unsigned n = 0, y = TITLE_TOP;
        paint_fill(6, TITLE_TOP - 2, 228, TITLE_ROWS * 10 + 1, BACK);
        while (y < TITLE_TOP + TITLE_ROWS * 10 && next_line(&s, line, TITLE_WIDTH))
            if (n++ >= title_scroll) { text(12, y, line, 1, TEXT, BACK); y += 10; }
    }
    const char *hint = notice ? notice : "KNOB 1 SCROLLS   SEL GOES BACK";
    uint32_t sig = signature(2, hint, (unsigned)strlen(hint));
    if (cache->hint_cache == sig) return;
    cache->hint_cache = sig;
    paint_fill(6, 231, 228, 7, BACK);
    text(6, 231, hint, 1, DIM, BACK);
}
static __attribute__((noinline, cold, minsize)) void popup_draw(void)
{
    uint32_t sig = (uint32_t)(pop_angle + 1000) << 16 ^ (uint32_t)(pop_iris_x / 16 + 64) << 8 ^
                   (uint32_t)(pop_iris_y / 16 + 64);
    if (cache->pop_dial != sig) {
        cache->pop_dial = sig;
        dial_draw();
    }
    sig = signature((uint32_t)(pop_roll / 16), pop_rows, sizeof pop_rows);
    if (cache->pop_list != sig) {
        cache->pop_list = sig;
        window_draw();
    }
    sig = signature(signature((uint32_t)(uintptr_t)pop_help, pop_where, (unsigned)strlen(pop_where)),
                    pop_knobs, (unsigned)strlen(pop_knobs));
    if (cache->pop_text != sig) {
        cache->pop_text = sig;
        rounded_outline(2, 2, 236, 236, TEXT);
        paint_fill(6, 127, 228, 108, BACK);
        paint_fill(12, 128, 216, 1, DIM);
        text(12, 133, pop_where, 1, DIM, BACK);
        text(12, 144, pop_name, 2, ACCENT, BACK);
        unsigned y = wrapped(12, 163, pop_help, 36, pop_knobs[0] ? 6 : 7, TEXT);
        if (pop_knobs[0]) text(12, y > 213 ? y : 213, pop_knobs, 1, GREEN, BACK);
    }
}
/* the REC light: on while a take records or the keys write notes,
 * blinking while a take is armed */
static unsigned rec_lit(void)
{
    unsigned part, phrase, state = fm1_verbalizer_recording(&part, &phrase);
    return state == ARR_REC_ON || (state == ARR_REC_ARMED ? (fm1_millis() & 256U) != 0 : fm1_vb_editing() != 0);
}
static void leds(void)
{
    uint32_t bits = 0;
    for (unsigned key = 0; key < 27; ++key)
        if (key_note[key] != 0xff) bits |= 1U << key;
    uint32_t changed = bits ^ led_cache;
    for (unsigned key = 0; key < 27; ++key)
        if (changed & (1U << key)) fm1_led_set(key + 14, (bits >> key) & 1U);
    led_cache = bits;
    bits = ((octave < 0) << OCT_DOWN) | ((octave > 0) << OCT_UP) |
           ((page == BLE) << ARP) | ((demo_shown || fm1_verbalizer_playing() == 3) << PLAY) |
           (rec_lit() << REC) | (title_on << SCL);
    if (page == VERBALIZER && !demo_shown && !title_on) bits |= 1U << page_group[group_of(vb_page)].button;
    changed = bits ^ button_led_cache;
    for (unsigned key = 0; key < 14; ++key)
        if (changed & (1U << key)) fm1_led_set(key, (bits >> key) & 1U);
    button_led_cache = (uint16_t)bits;
}
static void draw_page(void)
{
    if (page != cache->shown_page) {
        cache->shown_page = page;
        paint_fill(0, 0, 240, 240, BACK);
        if (!pop_shown) paint_fill(0, 29, 240, 1, PANEL);
        cache->title_cache = cache->hint_cache = cache->eye_cache = cache->battery_cache = ~0U;
        cache->pop_dial = cache->pop_list = cache->pop_text = ~0U;
        memset(cache->foot_cache, 0xff, sizeof cache->foot_cache);
        memset(cache->row_cache, 0xff, sizeof cache->row_cache);
        memset(cache->tile_cache, 0xff, sizeof cache->tile_cache);
    }
    if (!paint_rendering) leds();
    if (pop_shown) { popup_draw(); return; }
    if (title_on) { title_draw_page(); return; }
    if (page == BLE) draw_ble(&frame_ble);
    else if (demo_shown) monks_draw();
    else verbalizer_draw();
    battery_draw();
    eye_draw(); /* last, so it is on top of the page's header and the battery */
}
static void draw(const struct fm1_ble_status *ble)
{
    frame_time = fm1_millis();
    if (notice && (int32_t)(frame_time - notice_until) >= 0) notice = NULL;
    unsigned demo = fm1_verbalizer_demo_playing();
    if (demo != demo_shown) {
        demo_shown = demo;
        saved_cache.shown_page = ~0U; /* repaint the whole page */
    }
    eye_update(frame_time);
    popup_update(frame_time);
    frame_ble = *ble;
    if (page == VERBALIZER) fm1_verbalizer_view(&frame_view);
    if (page == BLE) {
        fm1_bluetooth_get_status(&frame_radio);
        frame_radio_flags = groove_settings_radio_flags();
        frame_radio_role = groove_settings_role_value();
        frame_balance = groove_settings_balance_value();
        memset(frame_devices, 0, sizeof frame_devices);
        for (unsigned i = 0; i < ble->count && i < FM1_BLE_MAX_DEVICES; ++i)
            fm1_ble_get_device(i, &frame_devices[i]);
    }
    /* Merge new damage with unfinished bands. Input can replace a pending
     * frame; no stale queue of old encoder positions needs to be displayed. */
    paint_priority = 0;
    cache = &saved_cache;
    draw_page();
}
static void paint_flush(void)
{
    uint32_t started = fm1_millis();
    paint_rendering = 1;
    cache = &band_cache;
    for (unsigned visited = 0; visited < PAINT_BANDS; ++visited) {
        int pending = fm1_screen_pending();
        if (pending) {
            if (pending < 0) saved_cache.shown_page = ~0U;
            break;
        }
        unsigned band = paint_next;
        /* Fresh knob/key feedback goes ahead of the rest of a page repaint.
         * Rotate within that set so continuous motion cannot starve its text. */
        if (paint_priority)
            for (unsigned i = 0; i < PAINT_BANDS; ++i) {
                unsigned candidate = (paint_next + i) % PAINT_BANDS;
                if (paint_priority & (1U << candidate)) { band = candidate; break; }
            }
        paint_next = (band + 1U) % PAINT_BANDS;
        unsigned left = paint_left[band], width = paint_right[band] - left;
        if (left >= paint_right[band]) continue;
        paint_top = band * PAINT_ROWS;
        paint_x = left;
        paint_end = left + width;
        memset(cache, 0xff, sizeof *cache);
        draw_page();
        /* Rasterize directly into the tightly packed DMA rectangle. */
        if (fm1_screen_submit(left, paint_top, width, PAINT_ROWS,
                            paint_pixels, width * PAINT_ROWS)) {
            saved_cache.shown_page = ~0U; /* Retry the whole page after a transport error. */
            break;
        }
        paint_left[band] = FM1_SCREEN_WIDTH;
        paint_right[band] = 0;
        paint_priority &= ~(1U << band);
        /* The DMA borrows paint_pixels. The next iteration/poll must observe
         * completion before composing another band into that same buffer. */
        if (fm1_millis() - started >= 4U) break;
    }
    paint_rendering = 0;
    cache = &saved_cache;
}
void groove_screen_init(void)
{
    page = VERBALIZER;
    octave = 0;
    notice = NULL;
    previous_buttons = previous_keys = 0;
    ble_device = ble_view = ble_action = ble_forget = ble_stage = ble_seconds = 0;
    ble_result = 0;
    ble_stage_since = health_at = fm1_millis();
    struct fm1_audio_stats dma;
    fm1_audio_stats_read(&dma);
    health_dma = dma.overruns;
    health_dropped = fm1_verbalizer_dropped();
    cache->shown_page = ~0U;
    led_cache = button_led_cache = 0;
    memset(key_note, 0xff, sizeof key_note);
    memset(paint_left, FM1_SCREEN_WIDTH, sizeof paint_left);
    memset(paint_right, 0, sizeof paint_right);
    paint_next = paint_rendering = paint_priority = 0;
    memset(encoder_direction, 0, sizeof encoder_direction);
    memset(encoder_speed, 0, sizeof encoder_speed);
    fm1_controls_init();
    for (unsigned key = 0; key < 41; ++key) fm1_led_set(key, 0);
    fm1_screen_init();
    struct fm1_ble_status ble = {0};
    fm1_ble_get_status(&ble);
    draw(&ble);
    paint_flush();
    frame_ms = fm1_millis();
}
/* The keys play the Verbalizer directly: F below middle C upwards, as on the
 * stock firmware. A message that does not fit the queue is tried again on
 * the next pass, so a key is never left sounding. */
static void play_keys(uint32_t keys)
{
    for (unsigned key = 0; key < 27; ++key) {
        unsigned note = (unsigned)clamp(53 + (int)key + octave * 12, 0, 127);
        unsigned down = (keys >> key) & 1U;
        if (key_note[key] != 0xff && (!down || key_note[key] != note)) {
            const uint8_t off[3] = {0x80, key_note[key], 0};
            if (fm1_verbalizer_midi(off, 3)) return;
            key_note[key] = 0xff;
        }
        if (down && key_note[key] == 0xff) {
            const uint8_t on[3] = {0x90, (uint8_t)note, 100};
            if (fm1_verbalizer_midi(on, 3)) return;
            key_note[key] = (uint8_t)note;
        }
    }
}
static void ble_controls(const struct fm1_controls *controls, uint32_t pressed, const struct fm1_ble_status *ble)
{
    if (encoder_active(controls->encoders)) ble_forget = 0;
    ble_action = (unsigned)clamp((int)ble_action + controls->encoders[6], 0, ble_view ? 3 : 1);
    if (!ble_view) {
        unsigned flags = groove_settings_radio_flags(), role = groove_settings_role_value();
        for (unsigned i = 0; i < 2; ++i) {
            int delta = controls->encoders[2 + i];
            if (delta > 0) flags |= 1U << i;
            else if (delta < 0) flags &= ~(1U << i);
        }
        if (controls->encoders[4])
            role = (unsigned)clamp((int)role + controls->encoders[4], FM1_BLE_PERIPHERAL, FM1_BLE_CENTRAL);
        if (controls->encoders[5])
            groove_settings_balance(clamp(groove_settings_balance_value() + controls->encoders[5],
                                          -FM1_BALANCE_MAX, FM1_BALANCE_MAX));
        if (flags != groove_settings_radio_flags() || role != groove_settings_role_value())
            ble_result = groove_settings_radio(flags, role);
        if (pressed & BUTTON(SAVE)) {
            if (ble_action) {
                if (ble_forget != 1) ble_forget = 1;
                else { ble_result = fm1_vb_ble_forget(); ble_forget = ble_result ? 0 : 2; }
            } else if ((flags & (GROOVE_RADIO_ON | GROOVE_RADIO_MIDI)) ==
                (GROOVE_RADIO_ON | GROOVE_RADIO_MIDI) && role == FM1_BLE_CENTRAL) {
                ble_view = 1; ble_action = ble->count ? 0 : 1; ble_forget = 0;
                if (ble->state == FM1_BLE_IDLE) ble_result = fm1_ble_scan();
            } else ble_result = -1;
        }
    } else {
        unsigned count = ble->count > FM1_BLE_MAX_DEVICES ? FM1_BLE_MAX_DEVICES : ble->count;
        ble_device = (unsigned)clamp((int)ble_device + controls->encoders[0], 0, count ? (int)count - 1 : 0);
        if (pressed & BUTTON(SAVE)) {
            if (!ble_action) ble_result = fm1_vb_ble_connect(ble_device);
            else if (ble_action == 1) {
                ble_result = fm1_ble_scan();
                if (!ble_result) ble_device = 0;
            } else if (ble_action == 2) ble_result = fm1_vb_ble_disconnect();
            else { ble_view = ble_action = ble_forget = 0; ble_result = 0; }
        }
    }
}
/* Step 0 of docs/arranger-plan.md: say which MIDI clock and transport
 * messages arrive, and on which input. Nothing acts on them yet. Returns
 * how long to show the notice (ms), or 0 if there is nothing new. */
static unsigned clock_notice_update(void)
{
    static const char *const inputs[3] = {"DIN", "USB", "BLUETOOTH"};
    /* start, continue, stop, song position: the kinds after clock */
    static const char *const events[4] = {"MIDI START", "MIDI CONTINUE", "MIDI STOP", "SONG POSITION"};
    unsigned shown = 0;

    for (unsigned source = 0; source < 3; ++source) {
        uint32_t count[GROOVE_MIDI_SYSTEM_KINDS];
        unsigned event = 0;
        for (unsigned kind = 0; kind < GROOVE_MIDI_SYSTEM_KINDS; ++kind)
            count[kind] = groove_midi_system_count(source, kind);
        for (unsigned kind = 1; kind <= 4; ++kind)
            if (count[kind] != clock_shown[source][kind]) event = kind;
        unsigned clocks = count[0] != clock_shown[source][0];
        unsigned tempo = groove_midi_clock_tempo(source);
        for (unsigned kind = 0; kind < GROOVE_MIDI_SYSTEM_KINDS; ++kind)
            clock_shown[source][kind] = count[kind];
        if (shown == 2000U || (!event && !clocks)) continue;
        size_t at;
        if (event) {
            at = strlen(events[event - 1]);
            memcpy(clock_notice, events[event - 1], at);
        } else {
            memcpy(clock_notice, "CLOCK IN", 8);
            at = 8;
        }
        memcpy(clock_notice + at, " - ", 3);
        at += 3;
        memcpy(clock_notice + at, inputs[source], strlen(inputs[source]) + 1);
        at += strlen(inputs[source]);
        if (!event && tempo) {
            memcpy(clock_notice + at, " - ", 3);
            decimal(clock_notice + at + 3, (int)(tempo > 999U ? 999U : tempo), 1);
            at = strlen(clock_notice);
            memcpy(clock_notice + at, " BPM", sizeof " BPM");
        }
        shown = event ? 2000U : 1200U;
    }
    return shown;
}
/* REC while an arrangement plays records the part Parts shows: its next
 * phrase, from the keys, over any take the part had (rec_pressed); PLAY
 * with REC on records from the start. With SEQ held, REC clears the part's
 * take instead. */
static const char rec_names[ARR_PARTS][8] = {"BASS", "TENOR", "ALTO", "SOPRANO"};
static char rec_notice[32];
static unsigned rec_state_seen, takes_seen;
static void rec_say(const char *first, unsigned part, const char *second, unsigned phrase, uint32_t now)
{
    strcpy(rec_notice, first);
    strcat(rec_notice, rec_names[part & (ARR_PARTS - 1U)]);
    strcat(rec_notice, second);
    if (phrase) {
        size_t at = strlen(rec_notice);
        rec_notice[at] = (char)('0' + phrase);
        rec_notice[at + 1] = 0;
    }
    notice = rec_notice;
    notice_until = now + 2000U;
}
static int arrangement_chosen(void)
{
    return fm1_verbalizer_song() >= FM1_SONG_ARRANGEMENT && fm1_verbalizer_song() < FM1_SONG_SEVEN;
}
static void rec_pressed(uint32_t now, int seq_held)
{
    unsigned part = fm1_vb_cursor(FM1_VB_PARTS), rec_part, phrase;
    arrangement *a = fm1_verbalizer_edit();

    if (seq_held) {
        if (a->take[part].phrase) {
            a->take[part].phrase = 0;
            (void)fm1_verbalizer_commit();
            rec_say("", part, " TAKE CLEARED", 0, now);
        } else {
            rec_say("", part, " HAS NO TAKE", 0, now);
        }
        return;
    }
    if (fm1_verbalizer_recording(&rec_part, &phrase) != ARR_REC_OFF) {
        (void)fm1_verbalizer_record(-1);
        notice = "REC OFF";
        notice_until = now + 1500U;
        return;
    }
    if (!arrangement_chosen()) {
        notice = "CHOOSE ARR 1-6 TO RECORD";
        notice_until = now + 2000U;
        return;
    }
    if (a->stagger == ARR_STAGGER_ORIGINAL) {
        /* Seven's drift is a fixed score, with no phrases to record into */
        notice = "CLOCK: SET STAGGER OFF OR CANON";
        notice_until = now + 2500U;
        return;
    }
    /* the part's next phrase in the chain, as the arranger goes */
    fm1_verbalizer_view(&frame_view);
    unsigned slot = frame_view.slot[part], next = slot + 1U;
    if (a->loop_end != ARR_NO_LOOP && slot == a->loop_end) next = a->loop_start;
    if (next >= a->chain_length) {
        rec_say("", part, " HAS NO PHRASE LEFT", 0, now);
        return;
    }
    if (fm1_verbalizer_record((int)part)) return;
    rec_say("REC ", part, " AT PHRASE ", a->chain[next] + 1U, now);
    if (a->take[part].phrase) {
        static const char over[] = ", OVER TAKE 0";
        size_t at = strlen(rec_notice);
        memcpy(rec_notice + at, over, sizeof over);
        rec_notice[at + sizeof over - 2] = (char)('0' + a->take[part].phrase);
    }
    notice_until = now + 3000U;
}
/* A sequence's track in a notice: "REC: TRACK 1 - PRESS KEYS". */
static void track_say(const char *first, unsigned track, const char *second, uint32_t now)
{
    char digit[2] = {(char)('1' + track), 0};
    strcpy(rec_notice, first);
    strcat(rec_notice, "TRACK ");
    strcat(rec_notice, digit);
    strcat(rec_notice, second);
    notice = rec_notice;
    notice_until = now + 2500U;
}
static void track_full(uint32_t now)
{
    unsigned track = fm1_vb_cursor(FM1_VB_SEQUENCE);
    if (fm1_verbalizer_template()) {
        notice = "ALL 8 BARS WRITTEN - PLAY LOOPS IT";
        notice_until = now + 2500U;
        return;
    }
    track_say("", track, track < ARR_PARTS - 1 ? " FULL - REC: THE NEXT" : " FULL - PLAY LOOPS IT", now);
}
/* REC with a sequence chosen: on at the track shown, then on through the
 * tracks, then off. With SEQ held it clears the track, or, with nothing in
 * any, brings the backing back. */
static void sequence_rec(uint32_t now, int seq_held)
{
    unsigned on = sequencing(), track = fm1_vb_cursor(FM1_VB_SEQUENCE);
    page = VERBALIZER;
    if (vb_page != FM1_VB_SEQUENCE) vb_page_go(FM1_VB_SEQUENCE);
    pop_open = 0;
    if (seq_held) {
        if (fm1_vb_seq_clear()) track_say("BACKING BACK - ", fm1_vb_cursor(FM1_VB_SEQUENCE), " IS YOURS", now);
        else track_say("", track, " CLEARED", now);
        return;
    }
    if (on && track == ARR_PARTS - 1) {
        fm1_vb_set_editing(0);
        fm1_vb_seq_pick();
        notice = "REC OFF - PLAY LOOPS IT";
        notice_until = now + 2500U;
        return;
    }
    fm1_vb_seq_track(on ? track + 1 : track);
    fm1_vb_set_editing(1);
    track_say("REC: ", on ? track + 1 : track, fm1_verbalizer_playing() ? " - PLAY ALONG" : " - PRESS KEYS", now);
}
/* REC with a template chosen: writing a lead of one's own, on or off. With
 * SEQ held the written lead comes back, and once more the whole song as
 * written. */
static uint32_t template_until;
static void template_rec(uint32_t now, int seq_held)
{
    song_template *t = fm1_verbalizer_template();
    unsigned on = sequencing();
    pop_open = 0;
    notice_until = now + 3000U;
    if (seq_held) {
        fm1_vb_set_editing(0);
        if (template_until && (int32_t)(now - template_until) < 0) {
            template_until = 0;
            fm1_verbalizer_template_reset();
            notice = "THE WHOLE SONG AS WRITTEN";
            return;
        }
        notice = t->own ? "WRITTEN LEAD BACK - AGAIN: ALL OF IT" : "AGAIN: THE WHOLE SONG AS WRITTEN";
        if (t->own) {
            tpl_own_drop(t);
            (void)fm1_verbalizer_commit();
        }
        template_until = (now + 3000U) | 1U;
        return;
    }
    page = VERBALIZER;
    if (vb_page != FM1_VB_VOICES) vb_page_go(FM1_VB_VOICES);
    fm1_vb_seq_track(0);
    fm1_vb_set_editing(!on);
    notice = on ? "REC OFF" : fm1_verbalizer_playing() ? "REC YOUR LEAD - PLAY ALONG" : "REC YOUR LEAD - PRESS KEYS";
}
/* The notes played since the last pass, into the sequence. */
static void sequence_notes(uint32_t now)
{
    fm1_note_event event;
    unsigned full = 0;
    fm1_verbalizer_note_events(sequencing());
    while (fm1_verbalizer_next_note(&event)) full |= (unsigned)fm1_vb_seq_note(&event);
    if (full) track_full(now);
}
/* On the Parts page the keys sing the part shown, in its SINGS voice,
 * instead of the mode's sound; elsewhere the mode. REC switches the keys
 * to its part by itself. */
static int keys_part = -1;
static void keys_say(int part, uint32_t now)
{
    if (part < 0) {
        strcpy(rec_notice, "KEYS SING THE MODE");
    } else {
        char sings[FM1_VB_TEXT];
        fm1_vb_part_sings((unsigned)part, sings);
        strcpy(rec_notice, "KEYS SING ");
        if (fm1_verbalizer_template()) {
            strcat(rec_notice, "THE LEAD");
        } else if (fm1_verbalizer_pattern()) {
            char track[8] = {'T', 'R', 'A', 'C', 'K', ' ', (char)('1' + part), 0};
            strcat(rec_notice, track);
        } else strcat(rec_notice, rec_names[part & (ARR_PARTS - 1)]);
        strcat(rec_notice, ": ");
        strcat(rec_notice, sings);
    }
    notice = rec_notice;
    notice_until = now + 2000U;
}
static void keys_control(uint32_t now)
{
    int want = page == VERBALIZER && fm1_vb_page_sings(vb_page) && !title_on
             ? (int)fm1_vb_cursor(FM1_VB_PARTS) : -1;
    if (want == keys_part || fm1_verbalizer_set_key_part(want)) return; /* a full queue: next time */
    if (keys_part < 0 && !fm1_vb_editing()) keys_say(want, now);
    keys_part = want;
}
/* REC: writing notes on the Parts page (KNOB 4 POSITION), on or off. On
 * while an arrangement plays, it records the part's next phrase instead. */
static void edit_set(unsigned on, uint32_t now)
{
    unsigned part, phrase;
    fm1_vb_set_editing((int)on);
    pop_open = 0;
    notice_until = now + 2000U;
    if (!on) {
        if (fm1_verbalizer_recording(&part, &phrase) != ARR_REC_OFF) (void)fm1_verbalizer_record(-1);
        notice = "REC OFF";
    } else if (fm1_verbalizer_playing() == 3) {
        rec_pressed(now, 0);
    } else {
        notice = "REC: KEYS WRITE AT POSITION";
    }
}
/* WORD has turned: T/S/R opens the Trigger / Sustain / Release pages (where
 * the run was left), a word the Words page. */
static void word_page(void)
{
    unsigned first = fm1_vb_mode_page(fm1_verbalizer_mode());
    if (first == FM1_VB_WORDS && vb_page != FM1_VB_WORDS) vb_page_go(FM1_VB_WORDS);
    else if (first == FM1_VB_TRIGGER && (vb_page < FM1_VB_TRIGGER || vb_page > FM1_VB_RELEASE))
        vb_page_go(group_page[group_of(FM1_VB_TRIGGER)]);
}
static void rec_notices(uint32_t now)
{
    unsigned part, phrase, state = fm1_verbalizer_recording(&part, &phrase);
    unsigned takes = fm1_verbalizer_takes(&part, &phrase);

    if (takes != takes_seen) {
        takes_seen = takes;
        rec_say("", part, " PHRASE ", phrase, now);
        strcat(rec_notice, " RECORDED");
    } else if (state != rec_state_seen && state == ARR_REC_ON) {
        (void)fm1_verbalizer_recording(&part, &phrase);
        rec_say("RECORDING ", part, " PHRASE ", phrase, now);
    }
    rec_state_seen = state;
}
static void verbalizer_controls(const struct fm1_controls *controls, uint32_t pressed, uint32_t now)
{
    if (pressed & BUTTON(SAVE)) {
        /* The two sectors the Verbalizer keeps are the end of the stock
         * sample area, and a stock sample bank (restoring V15 writes one)
         * can reach them. That data is never read here, but it is only
         * erased when the player presses SAVE a second time; the Bluetooth
         * settings' sector, the other half of the same stretch, goes too. */
        int replace = replace_until && (int32_t)(now - replace_until) < 0;
        int result = fm1_verbalizer_save(GROOVE_VERBALIZER_OFFSET, replace);
        replace_until = 0;
        notice_until = now + 2000U;
        if (!result) {
            notice = "VERBALIZER SAVED";
            if (replace) groove_settings_replace();
        } else if (result == FM1_VERBALIZER_SECTOR_IN_USE) {
            notice = "STOCK DATA THERE - SAVE TO REPLACE";
            replace_until = notice_until = (now + 3000U) | 1U;
        } else notice = "SAVE FAILED";
    }
    if (title_on) {
        /* the title page: KNOB 1 scrolls its text, a line a detent */
        int lines = (int)title_lines() - TITLE_ROWS;
        if (controls->encoders[2])
            title_scroll = (unsigned)clamp((int)title_scroll + controls->encoders[2], 0, lines > 0 ? lines : 0);
        return;
    }
    if (controls->encoders[0]) {
        popup_open(POP_SELECT, now);
        vb_page_go(fm1_vb_page_at((unsigned)clamp((int)fm1_vb_page_order(vb_page) + (controls->encoders[0] > 0 ? 1 : -1),
                                                  0, (int)fm1_vb_page_count() - 1)));
    }
    for (unsigned i = 1; i < 7; ++i) {
        if (!controls->encoders[i]) continue;
        /* POSITION (KNOB 4 while writing notes) opens no popup: it
         * scrolls the lanes, which are its display, and closes a popup that
         * would hide them */
        if (fm1_vb_page_writes(vb_page) && i == 5 && fm1_vb_editing()) pop_open = 0;
        else if (fm1_vb_label(vb_page, i - 1)) popup_open(i, now);
        fm1_vb_turn(vb_page, i - 1, fm_encoder_delta(i, controls->encoders[i]));
        /* SONG: each kind of song has its own pages */
        if (!fm1_vb_page_shown(vb_page)) vb_page_go(fm1_vb_song_page());
        /* WORD plays T/S/R or a word: it opens that mode's pages (on a
         * song's pages it is SINGS or LEAD) */
        if (i - 1 == FM1_VB_SLOT_WORD && !fm1_vb_page_sings(vb_page) && fm1_vb_label(vb_page, i - 1)) word_page();
    }
}
void groove_screen_control(void)
{
    struct fm1_controls controls;
    fm1_controls_read(&controls);
    uint32_t now = fm1_millis(), pressed = controls.buttons & ~previous_buttons;
    battery_read(controls.battery, now);
    /* MASTER is still the stock output level, applied in fm1_output_mix. */
    unsigned master_changed = groove_master_update(controls.knob);
    if (master_changed && (!notice || notice == master_notice || (int32_t)(now - notice_until) >= 0)) {
        unsigned level = fm1_engine_output_level();
        if (level) {
            memcpy(master_notice, "MASTER ", 7);
            decimal(master_notice + 7, (int)((level * 100U + 63U) / 127U), 1);
            memcpy(master_notice + strlen(master_notice), " / 100", sizeof " / 100");
        }
        else memcpy(master_notice, "MASTER MUTED", sizeof "MASTER MUTED");
        notice = master_notice;
        notice_until = now + 1200U;
    }
    if (pressed) pop_open = 0; /* a button closes the knob popup */
    if (now - health_at >= 500U) {
        struct fm1_audio_stats dma;
        fm1_audio_stats_read(&dma);
        uint32_t dropped = fm1_verbalizer_dropped();
        if (dma.overruns != health_dma) {
            notice = "AUDIO OVERLOAD"; notice_until = now + 2500U;
        } else if (dropped != health_dropped) {
            notice = "MIDI FULL - MESSAGES LOST"; notice_until = now + 2500U;
        } else {
            unsigned shown = clock_notice_update();
            if (shown && (!notice || notice == clock_notice || (int32_t)(now - notice_until) >= 0)) {
                notice = clock_notice; notice_until = now + shown;
            }
        }
        health_dma = dma.overruns; health_dropped = dropped; health_at = now;
    }
    unsigned input_changed = master_changed || controls.buttons != previous_buttons ||
                             controls.keys != previous_keys || encoder_active(controls.encoders);
    struct fm1_ble_status ble = {0};
    fm1_ble_get_status(&ble);
    unsigned stage = ble.state | (ble.pending << 8);
    if (stage != ble_stage) { ble_stage = stage; ble_stage_since = now; }
    ble_seconds = (now - ble_stage_since) / 1000U;
    if (ble_seconds > 999) ble_seconds = 999;
    read_encoders(&controls, now, controls.buttons != previous_buttons || controls.encoders[0] || controls.encoders[6]);
    if (!vb_loaded) {
        /* Here, not at start-up, because flash belongs to this task. */
        vb_loaded = 1;
        if (!fm1_verbalizer_load(GROOVE_VERBALIZER_OFFSET)) {
            vb_page = fm1_vb_mode_page(fm1_verbalizer_mode());
            group_page[group_of(vb_page)] = (uint8_t)vb_page;
            fm1_vb_seq_pick();
        }
    }
    for (unsigned i = 0; i < 7; ++i)
        if (controls.encoders[i]) eye_glance_encoder(i, now);
    uint32_t keys_down = controls.keys & ~previous_keys;
    for (unsigned key = 0; key < 27; ++key)
        if (keys_down & (1U << key)) { eye_glance_key(key, now); break; }
    unsigned old_page = page;
    uint32_t released = previous_buttons & ~controls.buttons, turns = pressed & ~BUTTON(SEQ);
    if (pressed & BUTTON(SEQ)) seq_used = 0;
    sequence_notes(now);
    if ((released & BUTTON(SEQ)) && !seq_used) {
        /* while a sequence is written SEQ is a rest, not a page button */
        if (!sequencing()) turns |= BUTTON(SEQ);
        else if (fm1_verbalizer_playing() != 3 && fm1_vb_seq_rest()) track_full(now);
    }
    if (controls.buttons & BUTTON(SEQ)) {
        /* launch pads: F3 to G#3 mute and unmute the bass, tenor, alto and
         * soprano; A3 to C4 cue phrases 1 to 4 for the end of this one */
        for (unsigned key = 0; key < 8; ++key) {
            if (!(keys_down & (1U << key))) continue;
            seq_used = 1;
            if (key < ARR_PARTS) {
                static char pad_notice[16];
                arrangement *a = fm1_verbalizer_edit();
                a->part[key].mute ^= 1U;
                (void)fm1_verbalizer_commit();
                static const char names[ARR_PARTS][8] = {"BASS", "TENOR", "ALTO", "SOPRANO"};
                static const char voices[ARR_PARTS][7] = {"BASS", "BACK 1", "BACK 2", "LEAD"};
                if (fm1_verbalizer_template()) strcpy(pad_notice, voices[key]);
                else if (fm1_verbalizer_pattern()) {
                    strcpy(pad_notice, "TRACK 1");
                    pad_notice[6] = (char)('1' + key);
                } else strcpy(pad_notice, names[key]);
                strcat(pad_notice, a->part[key].mute ? " MUTED" : " ON");
                notice = pad_notice;
            } else if (fm1_verbalizer_pattern()) {
                notice = "NO CUES: IT IS ONE LOOP";
            } else if (fm1_verbalizer_edit()->stagger == ARR_STAGGER_ORIGINAL) {
                notice = "STAGGER ORIG: NO CUES";
            } else {
                (void)fm1_verbalizer_cue(key - ARR_PARTS);
                static char cue_notice[] = "PHRASE 0 NEXT";
                cue_notice[7] = (char)('1' + key - ARR_PARTS);
                notice = cue_notice;
            }
            notice_until = now + 1500U;
        }
        pad_keys |= keys_down;
    }
    pad_keys &= controls.keys;
    if (page == VERBALIZER && vb_page == FM1_VB_PARTS && fm1_vb_editing() && !title_on &&
        !(controls.buttons & BUTTON(SEQ)) && fm1_verbalizer_playing() != 3)
        /* REC on, nothing playing: a key writes the part's note at POSITION
         * (as the tract pitches it: gp = (MIDI note - 20) x 4) */
        for (unsigned key = 0; key < 27; ++key)
            if (keys_down & (1U << key)) {
                unsigned part = fm1_vb_cursor(FM1_VB_PARTS), had = fm1_verbalizer_edit()->take[part].phrase;
                fm1_vb_edit_key((unsigned)clamp(53 + (int)key + octave * 12 - 20, 1, 63) * 4U);
                /* a part keeps one take: say when it moves to another phrase */
                if (had && had != fm1_verbalizer_edit()->take[part].phrase)
                    rec_say("", part, " TAKE NOW PHRASE ", fm1_verbalizer_edit()->take[part].phrase, now);
            }
    fm1_verbalizer_poll();
    if (pressed & BUTTON(SCL)) {
        /* the title page, over whatever shows; SEL again goes back */
        title_on = !title_on;
        title_scroll = 0;
        pop_open = 0;
        saved_cache.shown_page = ~0U;
        if (title_on) page = VERBALIZER;
    } else if (pressed & ~(BUTTON(PLAY) | BUTTON(SAVE) | BUTTON(OCT_UP) | BUTTON(OCT_DOWN)) && title_on) {
        /* a page button, ARP or REC: the title page gives way */
        title_on = 0;
        saved_cache.shown_page = ~0U;
    }
    if (pressed & BUTTON(ARP)) page = page == BLE ? VERBALIZER : BLE;
    for (unsigned g = 0; g < PAGE_GROUPS; ++g)
        if (turns & BUTTON(page_group[g].button)) {
            /* from anywhere, the run's last page; on the run, the next one */
            unsigned next = group_page[g];
            if (old_page == VERBALIZER && group_of(vb_page) == g)
                next = group_next(g, vb_page);
            else if (!fm1_vb_page_shown(next))
                next = group_next(g, page_group[g].last);
            page = VERBALIZER;
            vb_page_go(next);
            break;
        }
    if (pressed & BUTTON(PLAY)) {
        /* the transport: stops whatever plays, or starts the Song page's
         * choice (the hymn as sung, at first). On the Verbalizer's page.
         * With REC on, an arrangement records the part's first phrase. */
        if (!fm1_verbalizer_playing() && fm1_vb_editing() && arrangement_chosen() &&
            fm1_verbalizer_edit()->stagger != ARR_STAGGER_ORIGINAL)
            (void)fm1_verbalizer_record((int)fm1_vb_cursor(FM1_VB_PARTS));
        if (!fm1_verbalizer_playing() && fm1_verbalizer_song() < FM1_SONG_ARRANGEMENT && !sequencing() &&
            arr_pattern_empty(fm1_verbalizer_pattern())) {
            notice = "EMPTY: PRESS REC, THEN KEYS";
            notice_until = now + 2500U;
        } else if (!fm1_verbalizer_play()) page = VERBALIZER;
    } else if ((pressed & BUTTON(REC)) && fm1_verbalizer_pattern()) {
        (fm1_verbalizer_template() ? template_rec : sequence_rec)(now, (controls.buttons & BUTTON(SEQ)) != 0);
        if (controls.buttons & BUTTON(SEQ)) seq_used = 1;
    } else if (pressed & BUTTON(REC)) {
        /* REC always opens Parts: there it switches writing notes on and
         * off; with SEQ held it clears the part's take */
        int on_parts = page == VERBALIZER && vb_page == FM1_VB_PARTS;
        page = VERBALIZER;
        if (!on_parts) vb_page_go(FM1_VB_PARTS);
        if (controls.buttons & BUTTON(SEQ)) {
            rec_pressed(now, 1);
            seq_used = 1;
        } else {
            edit_set(!(on_parts && fm1_vb_editing()), now);
        }
    }
    rec_notices(now);
    keys_control(now);
    if (page != old_page) { ble_view = ble_forget = ble_action = 0; ble_result = 0; }
    octave = clamp(octave + !!(pressed & BUTTON(OCT_UP)) - !!(pressed & BUTTON(OCT_DOWN)), -2, 2);
    if (page == BLE) ble_controls(&controls, pressed, &ble);
    else verbalizer_controls(&controls, pressed, now);
    fm1_vb_ble_poll(&ble, now, page == BLE && ble_view);
    play_keys(controls.keys & ~pad_keys);
    previous_buttons = controls.buttons;
    previous_keys = controls.keys;
    /* Input changes do not wait for the animation timer. LCD work is bounded
     * separately and continues on later polls, even between animation frames. */
    if (now - frame_ms >= 33U || page != old_page || input_changed || saved_cache.shown_page == ~0U) {
        frame_ms = now;
        draw(&ble);
    }
    paint_flush();
}
#ifdef FM1_HOST_TEST
/* What the browser page asks of the screen. Its shortcuts into the stock
 * editors have nothing to open here. */
void groove_screen_snapshot(uint8_t state[8])
{
    memset(state, 0, 8);
    state[1] = (uint8_t)page;
    state[7] = (uint8_t)(octave + 24);
}
int groove_screen_open(unsigned target)
{
    if (target) return -1;
    page = VERBALIZER;
    return 0;
}
void groove_screen_tap(uint32_t now) { (void)now; }
int groove_screen_preset(unsigned slot) { (void)slot; return -1; }
unsigned groove_screen_preset_position(void) { return 0; }
unsigned groove_screen_web_context(void) { return page | vb_page << 8 | ble_view << 16; }
unsigned groove_screen_web_mask(void) { return 0; }
const void *groove_screen_web_targets(void) { return web_knobs; }
unsigned groove_screen_web_target_count(void) { return 0; }
int groove_screen_web_adjust(unsigned context, unsigned action, unsigned index, unsigned owner, int delta)
{ (void)context; (void)action; (void)index; (void)owner; (void)delta; return -1; }
const char *groove_screen_web_knobs(void) { return &web_knobs[0][0][0]; }
unsigned groove_screen_web_first(void) { return 0; }
int groove_screen_web_step(unsigned step, unsigned toggle) { (void)step; (void)toggle; return -1; }
#endif
