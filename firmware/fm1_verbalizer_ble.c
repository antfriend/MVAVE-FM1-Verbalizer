/* SPDX-License-Identifier: MIT */
/* See fm1_verbalizer_ble.h. */
#include "fm1_verbalizer_ble.h"
#include <string.h>

#if defined(__clang__)
#define SMALL __attribute__((minsize))
#else
#define SMALL
#endif

enum { WAIT, SCAN, CONNECT };
enum { START_MS = 1000, LOST_MS = 2000, BUSY_MS = 500,
       NOTICE_MS = 3000,        /* for a command to show in the state */
       SCAN_MS = 20000 };       /* the SDK's scan takes 15 s */
static const uint8_t gap_s[FM1_VB_BLE_TRIES] = {2, 5, 10, 20, 30, 0};

static fm1_vb_ble_peer saved, candidate;
static uint8_t phase, tries, seen, hold, ready, changed;
static uint32_t since, next;

SMALL static int same(const fm1_vb_ble_peer *a, const struct fm1_ble_device *b)
{
    return a->known && a->address_type == b->address_type &&
           !memcmp(a->address, b->address, sizeof a->address);
}

SMALL void fm1_vb_ble_init(const fm1_vb_ble_peer *peer)
{
    memset(&saved, 0, sizeof saved);
    memset(&candidate, 0, sizeof candidate);
    if (peer && peer->known == 1) {
        saved = *peer;
        saved.name[sizeof saved.name - 1] = 0;
    }
    phase = WAIT;
    tries = seen = hold = ready = changed = 0;
    since = next = 0;
}

const fm1_vb_ble_peer *fm1_vb_ble_saved(void) { return &saved; }

SMALL int fm1_vb_ble_changed(void)
{
    int was = changed;
    changed = 0;
    return was;
}

const char *fm1_vb_ble_looking(void) { return phase == WAIT ? 0 : saved.name; }

/* That try came to nothing. */
SMALL static void again(uint32_t now)
{
    phase = WAIT;
    next = now + 1000U * gap_s[tries ? tries - 1 : 0];
}

SMALL static void look(const struct fm1_ble_status *ble, uint32_t now)
{
    struct fm1_ble_device device;
    unsigned i;

    if (ble->state == FM1_BLE_SCANNING) seen = 1;
    /* until the scan has begun the list is the one before's */
    if (!seen && now - since < NOTICE_MS) return;
    for (i = 0; seen && i < ble->count && i < FM1_BLE_MAX_DEVICES; ++i) {
        int result;

        if (fm1_ble_get_device(i, &device) || !same(&saved, &device)) continue;
        result = fm1_ble_connect(i);
        if (!result) {
            candidate = saved;
            phase = CONNECT;
            seen = 0;
            since = now;
        } else if (result != -2 || now - since > SCAN_MS) {
            again(now);
        }
        return;                 /* busy: ask again on the next pass */
    }
    if (ble->state == FM1_BLE_IDLE || now - since > SCAN_MS) again(now);
}

SMALL void fm1_vb_ble_poll(const struct fm1_ble_status *ble, uint32_t now, int listing)
{
    if (ble->role != FM1_BLE_CENTRAL || ble->state == FM1_BLE_OFF) {
        phase = WAIT;
        tries = hold = ready = 0;
        next = now + START_MS;
        return;
    }
    if (ble->state == FM1_BLE_READY) {
        phase = WAIT;
        if (ready) return;
        ready = 1;
        hold = 0;
        if (candidate.known && (!saved.known || saved.address_type != candidate.address_type ||
                                memcmp(saved.address, candidate.address, sizeof saved.address))) {
            saved = candidate;
            changed = 1;
        }
        return;
    }
    if (ready) {
        ready = 0;
        tries = 0;
        next = now + LOST_MS;
    }
    if (ble->pending) return;
    if (listing && phase != CONNECT) {
        phase = WAIT;
        tries = 0;
        return;
    }
    if (phase == SCAN) {
        look(ble, now);
    } else if (phase == CONNECT) {
        if (ble->state >= FM1_BLE_CONNECTING) seen = 1;
        else if (ble->state == FM1_BLE_IDLE && (seen || now - since >= NOTICE_MS)) again(now);
    } else if (saved.known && !hold && ble->state == FM1_BLE_IDLE &&
               tries < FM1_VB_BLE_TRIES && (int32_t)(now - next) >= 0) {
        if (fm1_ble_scan()) {
            next = now + BUSY_MS;
            return;
        }
        ++tries;
        phase = SCAN;
        seen = 0;
        since = now;
    }
}

SMALL int fm1_vb_ble_connect(unsigned index)
{
    struct fm1_ble_device device;
    int result = fm1_ble_get_device(index, &device);

    if (result) return result;
    result = fm1_ble_connect(index);
    if (result) return result;
    memset(&candidate, 0, sizeof candidate);
    memcpy(candidate.address, device.address, sizeof candidate.address);
    candidate.address_type = device.address_type;
    candidate.known = 1;
    memcpy(candidate.name, device.name, sizeof candidate.name - 1);
    phase = WAIT;
    hold = 1;                   /* until it is ready: the player's choice, not ours */
    return 0;
}

SMALL int fm1_vb_ble_disconnect(void)
{
    int result = fm1_ble_disconnect();

    if (!result) {
        phase = WAIT;
        hold = 1;
    }
    return result;
}

SMALL int fm1_vb_ble_forget(void)
{
    int result = fm1_ble_forget_bonds();

    if (!result) {
        memset(&candidate, 0, sizeof candidate);
        changed = saved.known;
        memset(&saved, 0, sizeof saved);
        phase = WAIT;
        hold = 1;
    }
    return result;
}
