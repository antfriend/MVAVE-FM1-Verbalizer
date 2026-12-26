/* SPDX-License-Identifier: MIT */
/*
 * Verbalizer-only firmware: what is left of the stock storage.
 *
 * M-VAVE's library still calls the application's project, sample-bank and
 * DX7-library entry points, so they exist here and do nothing. The one thing
 * kept is the Bluetooth settings (on/off, audio, MIDI role, balance, and the
 * keyboard last used as MIDI host), in a sector of their own; the Verbalizer's knobs are stored by fm1_verbalizer.c.
 *
 * No stock data is touched: projects, the sample bank and the DX7 banks stay
 * in flash as they were, unread. The one exception is the player's choice:
 * a stock sample bank can reach the two sectors kept here, and a second SAVE
 * on the Verbalizer page replaces it (groove_settings_replace).
 */
#include "instrument.h"
#include "fm_patch.h"
#include "fm1_device.h"
#include "audio_output.h"
#include "verbalizer/fm1_verbalizer_ble.h"
#include <string.h>

#define SETTINGS_MAGIC 0x31534256U /* "VBS1" */
#define HOST_MAGIC 0x31484256U /* "VBH1" */
enum { SETTINGS_IN_USE = -2 };

struct stored {
    uint32_t magic;
    /* `scheme` held the screen's colour scheme, which FX used to swap. It
     * stays in the record so that records written then still check. */
    uint8_t radio_off, role, scheme;
    int8_t balance; /* was spare, always 0, up to 1.4: 0 is the middle */
    uint32_t check;
};
/* The keyboard last used as MIDI host, after the settings: they are as 1.5
 * and before wrote them, so either firmware reads the other's. */
struct stored_host {
    uint32_t magic;
    fm1_vb_ble_peer peer;
    uint32_t check;
};
struct stored_sector { struct stored settings; struct stored_host host; };
static struct { uint8_t radio_off, role; int8_t balance; } settings;
static uint8_t load_pending, role_pending, settings_dirty, settings_replace;
static uint32_t settings_changed;
static int settings_result;
static struct groove_project scratch;

static uint32_t check_of(const struct stored *record)
{
    return ~(record->magic ^ ((uint32_t)record->radio_off | (uint32_t)record->role << 8 |
                              (uint32_t)record->scheme << 16 |
                              (uint32_t)(uint8_t)record->balance << 24));
}
static uint32_t host_check(const struct stored_host *host)
{
    const uint8_t *bytes = (const uint8_t *)&host->peer;
    uint32_t sum = host->magic;
    for (unsigned i = 0; i < sizeof host->peer; ++i) sum = (sum << 5 | sum >> 27) ^ bytes[i];
    return ~sum;
}
static int settings_load(void)
{
    struct stored_sector sector;
    int result = fm1_flash_read(GROOVE_SETTINGS_OFFSET, &sector, sizeof sector);
    if (result) return result;
    struct stored record = sector.settings;
    if (record.magic == SETTINGS_MAGIC && sector.host.magic == HOST_MAGIC &&
        sector.host.check == host_check(&sector.host))
        fm1_vb_ble_init(&sector.host.peer);
    if (record.magic == SETTINGS_MAGIC && record.check == check_of(&record) &&
        record.radio_off <= GROOVE_RADIO_ALL && record.role <= FM1_BLE_CENTRAL &&
        record.balance >= -FM1_BALANCE_MAX && record.balance <= FM1_BALANCE_MAX) {
        settings.radio_off = record.radio_off;
        settings.role = record.role;
        settings.balance = record.balance;
    }
    return 0;
}
static int settings_save(void)
{
    const uint8_t *sector = fm1_flash_map(GROOVE_SETTINGS_OFFSET, FM1_FLASH_SECTOR_BYTES);
    struct stored record;
    int result = sector ? fm1_flash_read(GROOVE_SETTINGS_OFFSET, &record, sizeof record) : -1;
    if (result) return result;
    /* Only ever erase a blank sector or an earlier record, unless the
     * player has given up the stock data there. */
    if (record.magic != SETTINGS_MAGIC && !settings_replace)
        for (unsigned i = 0; i < FM1_FLASH_SECTOR_BYTES; ++i)
            if (sector[i] != 0xff) return SETTINGS_IN_USE;
    struct stored_sector out;
    memset(&out, 0, sizeof out);
    memset(&record, 0, sizeof record);
    record.magic = SETTINGS_MAGIC;
    record.radio_off = settings.radio_off;
    record.role = settings.role;
    record.balance = settings.balance;
    record.check = check_of(&record);
    out.settings = record;
    out.host.magic = HOST_MAGIC;
    out.host.peer = *fm1_vb_ble_saved();
    out.host.check = host_check(&out.host);
    result = fm1_flash_erase(GROOVE_SETTINGS_OFFSET);
    return result ? result : fm1_flash_write(GROOVE_SETTINGS_OFFSET, &out, sizeof out);
}

/* BLE MIDI follows the radio master switch, as on the stock firmware. */
unsigned groove_settings_radio_flags(void) { return (GROOVE_RADIO_ALL ^ settings.radio_off) | GROOVE_RADIO_MIDI; }
unsigned groove_settings_role_value(void) { return settings.role; }
int groove_settings_balance_value(void) { return settings.balance; }
/* Bluetooth audio against the Verbalizer (fm1_output_balance): heard at once,
 * stored like the rest, without touching the radio. */
void groove_settings_balance(int balance)
{
    if (balance < -FM1_BALANCE_MAX || balance > FM1_BALANCE_MAX || balance == settings.balance) return;
    settings.balance = (int8_t)balance;
    fm1_output_balance(balance);
    settings_dirty = 1;
    settings_changed = fm1_millis();
    settings_result = 0;
}
int groove_settings_status(void) { return settings_result; }
/* The player replaced stock data in the knob sector (SAVE twice); write the
 * settings over whatever is in theirs too, at once. */
void groove_settings_replace(void)
{
    settings_replace = 1;
    settings_dirty = 1;
    settings_changed = fm1_millis() - 1500U;
    settings_result = 0;
}
int groove_settings_radio(unsigned flags, unsigned role)
{
    if ((flags & ~GROOVE_RADIO_ALL) || role > FM1_BLE_CENTRAL) return -1;
    flags |= GROOVE_RADIO_MIDI;
    if (flags == groove_settings_radio_flags() && role == settings.role) return 0;
    settings.radio_off = (uint8_t)(GROOVE_RADIO_ALL ^ flags);
    settings.role = (uint8_t)role;
    role_pending = 2;
    settings_dirty = 1;
    settings_changed = fm1_millis();
    settings_result = 0;
    return 0;
}

/* The SDK's build refuses an image without these library calls, which the
 * stock project and screen code used. Taking their addresses keeps them
 * linked. */
static volatile uintptr_t linked;
void groove_project_init(void)
{
    linked = (uintptr_t)groove_tuning_capture;
    linked = (uintptr_t)groove_tuning_apply;
    linked = (uintptr_t)groove_project_apply_edit;
    linked = (uintptr_t)groove_audio_stats;
    memset(&settings, 0, sizeof settings);
    fm1_vb_ble_init(0);
    load_pending = 1;
    role_pending = 2;
    settings_dirty = 0;
    settings_replace = 0;
    settings_result = 0;
}
void groove_project_poll(void)
{
    if (load_pending) {
        if (settings_load() == FM1_FLASH_BUSY) return;
        load_pending = 0;
        fm1_output_balance(settings.balance);
    }
    if (role_pending == 2) {
        unsigned flags = groove_settings_radio_flags();
        unsigned features = flags & GROOVE_RADIO_ON ? flags >> 1 : 0;
        if (!fm1_bluetooth_configure(features)) role_pending = 1;
    }
    if (role_pending == 1) {
        int result = fm1_ble_set_role(settings.role);
        if (!result || (result != -2 && result != -3)) role_pending = 0;
    }
    if (fm1_vb_ble_changed()) {
        settings_dirty = 1;
        settings_changed = fm1_millis();
        settings_result = 0;
    }
    /* A changed setting is written once it has been left alone for a moment. */
    if (settings_dirty && fm1_millis() - settings_changed >= 1500U) {
        int result = settings_save();
        if (result == FM1_FLASH_BUSY) return;
        settings_result = result;
        settings_dirty = 0;
        if (!result) settings_replace = 0;
    }
}
void groove_project_name(char name[13]) { memcpy(name, "VERBALIZER  ", 13); }
void groove_project_metadata(const struct groove_project *p) { (void)p; }
struct groove_project *groove_project_scratch(void) { return &scratch; }

/* The sample bank and the DX7 banks are never read. */
void groove_samples_init(void) {}
void groove_samples_poll(void) {}
void groove_fm_library_init(void) {}
/* The library's DX7 asks for its voices here even though it is never
 * rendered: every program is the DX7's plain initial voice. */
FM1_DSP_CODE void groove_fm_program(uint8_t p[156], unsigned program)
{
    (void)program;
    memset(p, 0, 156);
    for (unsigned op = 0; op < 6; ++op) {
        uint8_t *q = p + op * 21;
        memset(q, 99, 7); /* rates 1-4, levels 1-3 */
        q[8] = 39;        /* break point */
        q[18] = 1;        /* coarse */
        q[20] = 7;        /* detune, centre */
    }
    p[105 + 16] = 99;         /* operator 1 output level */
    memset(p + 126, 99, 4);   /* pitch envelope rates */
    memset(p + 130, 50, 4);   /* and levels */
    p[136] = 1; p[137] = 35; p[141] = 1; p[143] = 3; p[144] = 24;
    memcpy(p + 145, "INIT VOICE", 10);
    p[155] = 63;
}
