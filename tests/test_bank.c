/* The user bank (engine/voice.h, built with VB_USER_BANK). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "verbalizer.h"
#include "voice_tables.h"

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static uint8_t pack[VB_BANK_MAX_BYTES + 64];

static size_t finish(size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < n; i++)
        for (crc ^= pack[i], k = 0; k < 8; k++)
            crc = crc >> 1 ^ (crc & 1u ? 0xEDB88320u : 0u);
    crc = ~crc;
    for (k = 0; k < 4; k++)
        pack[n++] = (uint8_t)(crc >> (8 * k));
    return n;
}

static size_t make(unsigned n_sounds, const uint8_t *own, unsigned n_words, const uint8_t *steps, size_t n_steps)
{
    size_t n = 8;

    memcpy(pack, "VBP1", 4);
    pack[4] = (uint8_t)n_sounds; pack[5] = (uint8_t)n_words;
    pack[6] = (uint8_t)n_steps; pack[7] = (uint8_t)(n_steps >> 8);
    if (n_sounds) memcpy(pack + n, own, 10u * n_sounds);
    n += 10u * n_sounds;
    memset(pack + n, 0, 8u * n_words);
    if (n_words) memcpy(pack + n, "FIRST", 5);
    n += 8u * n_words;
    memcpy(pack + n, steps, n_steps);
    return finish(n + n_steps);
}

/* What a word sounds like, as a hash of half a second and more of it. */
static uint64_t say(unsigned bank, unsigned word, int32_t *loudest)
{
    static verbalizer vb;
    static int32_t out[40000];
    uint64_t h = 1469598103934665603u;
    size_t i;

    vb_init(&vb);
    vb_bank_select(bank);
    vb_set_mode(&vb, VB_MODE_WORDS);
    vb.pot[VB_POT_WORD] = VB_WORD_POT(word);
    vb.pot[VB_POT_WORD_TIME] = 40;
    vb_note_on(&vb, 45);
    vb_render(&vb, out, 40000);
    *loudest = 0;
    for (i = 0; i < 40000; i++) {
        h = (h ^ (uint32_t)out[i]) * 1099511628211u;
        if (abs(out[i]) > *loudest) *loudest = abs(out[i]);
    }
    CHECK(vb.voice[0].dropped == 0);
    return h;
}

int main(void)
{
    /* blah's place in this pack says a single AH */
    static uint8_t steps[2048];
    uint8_t own[20], one[3 * 40 + 1];
    uint64_t factory[VB_WORDS], ah;
    int32_t peak;
    size_t n, i, n_steps;
    unsigned w, k;

    /* nothing loaded: the user bank cannot be selected */
    vb_bank_select(VB_BANK_USER);
    CHECK(vb_bank_selected() == VB_BANK_FACTORY);
    for (w = 0; w < VB_WORDS; w++)
        factory[w] = say(VB_BANK_FACTORY, w, &peak);

    /* the built-in words, as a user bank: they sound exactly the same */
    steps[0] = S_AH; steps[1] = LEN | 60; steps[2] = 0; steps[3] = END;
    memcpy(steps + 4, words, sizeof words);
    n_steps = 4 + sizeof words;
    n = make(0, own, VB_WORDS, steps, n_steps);
    CHECK(vb_bank_load(pack, n) == VB_BANK_OK);
    for (w = 1; w < VB_WORDS; w++)
        CHECK(say(VB_BANK_USER, w, &peak) == factory[w]);
    ah = say(VB_BANK_USER, 0, &peak);
    CHECK(ah != factory[0] && peak > 1 << 23);
    CHECK(say(VB_BANK_FACTORY, 0, &peak) == factory[0]);
    CHECK(!memcmp(vb_bank_name(0), "FIRST\0\0\0", 8));

    /* every damaged byte is refused, and changes nothing */
    for (i = 0; i < n; i++) {
        pack[i] ^= 0x10;
        CHECK(vb_bank_load(pack, n) != VB_BANK_OK);
        pack[i] ^= 0x10;
        CHECK(vb_bank_load(pack, i) != VB_BANK_OK);
    }
    CHECK(say(VB_BANK_USER, 0, &peak) == ah);

    /* an own sound with AH's values is AH */
    own[0] = sounds[S_AH].f1; own[1] = sounds[S_AH].f2; own[2] = sounds[S_AH].f3; own[3] = sounds[S_AH].f4;
    own[4] = sounds[S_AH].voice; own[5] = own[6] = own[7] = own[8] = own[9] = 0;
    memcpy(own + 10, own, 10);
    own[11] += 20;
    one[0] = VB_BANK_SOUND; one[1] = LEN | 60; one[2] = 0; one[3] = END;
    CHECK(vb_bank_load(pack, make(2, own, 1, one, 4)) == VB_BANK_OK);
    CHECK(say(VB_BANK_USER, 0, &peak) == ah);
    CHECK(say(VB_BANK_USER, 5, &peak) != ah && peak < 1 << 20);   /* an empty place */
    one[0] = VB_BANK_SOUND + 1;
    CHECK(vb_bank_load(pack, make(2, own, 1, one, 4)) == VB_BANK_OK);
    CHECK(say(VB_BANK_USER, 0, &peak) != ah);

    /* sounds that do not exist, steps cut short, words too long */
    one[0] = VB_BANK_SOUND + 2;
    CHECK(vb_bank_load(pack, make(2, own, 1, one, 4)) == VB_BANK_BAD_STEP);
    one[0] = sizeof sounds / sizeof sounds[0];
    CHECK(vb_bank_load(pack, make(2, own, 1, one, 4)) == VB_BANK_BAD_STEP);
    one[0] = S_AH;
    CHECK(vb_bank_load(pack, make(0, own, 1, one, 3)) == VB_BANK_BAD_STEP);
    CHECK(vb_bank_load(pack, make(0, own, 2, one, 4)) == VB_BANK_BAD_STEP);
    CHECK(vb_bank_load(pack, make(0, own, 0, one, 0)) == VB_BANK_OK);
    for (k = 1; k < 30; k++) {
        for (i = 0; i < k; i++) {
            one[3 * i] = i & 1 ? S_AH : S_S;      /* each S is two frames */
            one[3 * i + 1] = 5; one[3 * i + 2] = 0;
        }
        one[3 * k] = END;
        w = (unsigned)vb_bank_load(pack, make(0, own, 1, one, 3 * k + 1));
        CHECK(w == (k + (k + 1) / 2 + 1 <= VB_CAPTURE_FRAMES ? VB_BANK_OK : VB_BANK_TOO_LONG));
        if (w == VB_BANK_OK) say(VB_BANK_USER, 0, &peak);
    }

    /* noise with a good checksum: refused or safe to play, never a crash */
    srand(1);
    for (k = 0; k < 20000; k++) {
        size_t bytes = 1 + (size_t)rand() % 60;

        for (i = 0; i < bytes; i++)
            steps[i] = (uint8_t)(rand() % 5 ? rand() % 27 : rand());
        steps[bytes - 1] = END;
        if (vb_bank_load(pack, make(2, own, 1 + (unsigned)rand() % 3, steps, bytes)) == VB_BANK_OK && !(k % 20))
            say(VB_BANK_USER, (unsigned)rand() % VB_WORDS, &peak);
    }
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
