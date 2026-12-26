/* The Bluetooth MIDI host's memory (firmware/fm1_verbalizer_ble.h), against a
 * radio played here from what fm1.h says of the real one. */
#include <stdio.h>
#include <string.h>
#include "fm1_verbalizer_ble.h"

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("line %d: %s\n", __LINE__, #x); } } while (0)

static struct fm1_ble_status ble;
static struct fm1_ble_device air[2], list[2];   /* in the room; in the scan's list */
static int here[2], works, busy, listing;
static unsigned scans, connects, target;
static uint32_t now, due;
static enum { NOTHING, TO_SCAN, TO_CONNECT, TO_IDLE } command;

int fm1_ble_scan(void)
{
    if (busy || command) return -2;
    command = TO_SCAN; ble.pending = 1; scans++;
    return 0;
}
int fm1_ble_connect(unsigned index)
{
    if (busy || command) return -2;
    if (index >= ble.count) return -1;
    command = TO_CONNECT; ble.pending = 1; target = index; connects++;
    return 0;
}
int fm1_ble_disconnect(void) { command = TO_IDLE; ble.pending = 1; return 0; }
int fm1_ble_forget_bonds(void) { return fm1_ble_disconnect(); }
int fm1_ble_get_device(unsigned index, struct fm1_ble_device *device)
{
    if (index >= ble.count) return -1;
    *device = list[index];
    return 0;
}

static int in_room(const struct fm1_ble_device *d)
{
    int i;
    for (i = 0; i < 2; i++)
        if (here[i] && !memcmp(air[i].address, d->address, 6)) return 1;
    return 0;
}
/* 10 ms at a time: the firmware polls, then the radio moves on. */
static void run(unsigned ms)
{
    unsigned k, i, j;

    for (k = 0; k < ms; k += 10, now += 10) {
        fm1_vb_ble_poll(&ble, now, listing);
        if (command) {
            ble.pending = 0;
            if (command == TO_SCAN) { ble.state = FM1_BLE_SCANNING; ble.count = 0; due = now + 15000; }
            else if (command == TO_CONNECT) { ble.state = FM1_BLE_CONNECTING; due = now + 800; }
            else ble.state = FM1_BLE_IDLE;
            command = NOTHING;
        } else if (ble.state == FM1_BLE_SCANNING) {
            if (now + 14000 > due)              /* they answer after a second */
                for (i = 0; i < 2; i++) {
                    for (j = 0; j < ble.count && memcmp(list[j].address, air[i].address, 6); j++) {}
                    if (here[i] && j == ble.count) list[ble.count++] = air[i];
                }
            if ((int32_t)(now - due) >= 0) ble.state = FM1_BLE_IDLE;
        } else if (ble.state == FM1_BLE_CONNECTING && (int32_t)(now - due) >= 0) {
            ble.state = works && in_room(&list[target]) ? FM1_BLE_READY : FM1_BLE_IDLE;
        }
    }
}
static void power_on(const fm1_vb_ble_peer *peer)
{
    fm1_vb_ble_peer copy;

    if (peer) copy = *peer;
    memset(&ble, 0, sizeof ble);
    command = NOTHING;
    scans = connects = 0;
    listing = busy = 0;
    works = 1;
    fm1_vb_ble_init(peer ? &copy : NULL);
    run(500);
    ble.role = FM1_BLE_CENTRAL;
    ble.state = FM1_BLE_IDLE;
}

int main(void)
{
    fm1_vb_ble_peer keys;
    unsigned start;

    now = 0xFFFFFFFFu - 60000u;                 /* the clock wraps on the way */
    strcpy(air[0].name, "OTHER KEYS");  memcpy(air[0].address, "\1\2\3\4\5\6", 6);
    strcpy(air[1].name, "A KEYBOARD WITH A LONG NA"); memcpy(air[1].address, "\1\2\3\4\5\7", 6);
    air[1].name[24] = 0;
    here[0] = here[1] = 1;

    /* nothing remembered: it never scans by itself */
    power_on(NULL);
    run(120000);
    CHECK(scans == 0 && !fm1_vb_ble_looking() && !fm1_vb_ble_changed());

    /* the player picks one: remembered once it is ready, and only then */
    listing = 1;
    CHECK(fm1_ble_scan() == 0);
    run(3000);
    CHECK(ble.count == 2);
    works = 0;
    CHECK(fm1_vb_ble_connect(1) == 0);
    run(5000);
    CHECK(!fm1_vb_ble_changed() && !fm1_vb_ble_saved()->known);
    works = 1;
    CHECK(fm1_vb_ble_connect(1) == 0);
    run(2000);
    CHECK(ble.state == FM1_BLE_READY && fm1_vb_ble_changed() && !fm1_vb_ble_changed());
    keys = *fm1_vb_ble_saved();
    CHECK(keys.known == 1 && !memcmp(keys.address, air[1].address, 6));
    CHECK(!strcmp(keys.name, "A KEYBOARD WITH A LONG "));

    /* after a power cycle it finds that one, not the other */
    power_on(&keys);
    run(1500);
    CHECK(fm1_vb_ble_looking() && !strcmp(fm1_vb_ble_looking(), keys.name));
    run(3000);
    CHECK(ble.state == FM1_BLE_READY && scans == 1 && connects == 1);
    CHECK(!memcmp(list[target].address, keys.address, 6));
    CHECK(!fm1_vb_ble_changed() && !fm1_vb_ble_looking());    /* no needless write */

    /* the link is lost, and the keyboard comes back later */
    here[1] = 0;
    ble.state = FM1_BLE_IDLE;
    run(40000);
    CHECK(ble.state != FM1_BLE_READY && scans > 1 && connects == 1);
    here[1] = 1;
    run(40000);
    CHECK(ble.state == FM1_BLE_READY);

    /* never there: so many tries, and then quiet */
    here[1] = 0;
    power_on(&keys);
    run(400000);
    CHECK(scans == FM1_VB_BLE_TRIES && connects == 0 && ble.state == FM1_BLE_IDLE);
    /* the list open: not a scan of ours; closed: it tries afresh */
    listing = 1;
    run(60000);
    CHECK(scans == FM1_VB_BLE_TRIES);
    listing = 0;
    here[1] = 1;
    run(5000);
    CHECK(ble.state == FM1_BLE_READY);

    /* disconnected by the player: it stays so, until the role is turned */
    CHECK(fm1_vb_ble_disconnect() == 0);
    start = scans;
    run(120000);
    CHECK(ble.state == FM1_BLE_IDLE && scans == start);
    ble.role = FM1_BLE_PERIPHERAL; ble.state = FM1_BLE_ADVERTISING;
    run(5000);
    CHECK(scans == start);
    ble.role = FM1_BLE_CENTRAL; ble.state = FM1_BLE_IDLE;
    run(6000);
    CHECK(ble.state == FM1_BLE_READY);

    /* it answers but will not connect: still only so many tries */
    power_on(&keys);
    works = 0;
    run(400000);
    CHECK(scans == FM1_VB_BLE_TRIES && connects == FM1_VB_BLE_TRIES);

    /* a busy stack uses up no tries */
    power_on(&keys);
    busy = 1;
    run(30000);
    CHECK(scans == 0);
    busy = 0;
    run(5000);
    CHECK(ble.state == FM1_BLE_READY);

    /* choosing the other one replaces it */
    CHECK(fm1_vb_ble_disconnect() == 0);
    run(100);
    listing = 1;
    CHECK(fm1_ble_scan() == 0);
    run(3000);
    CHECK(fm1_vb_ble_connect(0) == 0);
    run(2000);
    CHECK(fm1_vb_ble_changed() && !strcmp(fm1_vb_ble_saved()->name, "OTHER KEYS"));

    /* and forgetting forgets */
    listing = 0;
    CHECK(fm1_vb_ble_forget() == 0);
    CHECK(fm1_vb_ble_changed() && !fm1_vb_ble_saved()->known);
    start = scans;
    run(60000);
    CHECK(scans == start);

    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
