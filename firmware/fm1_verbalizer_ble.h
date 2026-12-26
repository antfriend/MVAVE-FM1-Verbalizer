/* SPDX-License-Identifier: MIT */
/*
 * The FM-1 as Bluetooth MIDI host, coming back to the keyboard it last used.
 *
 * The SDK never connects by itself: it scans, and connects to an entry of the
 * scan's list. This remembers the device that last became ready, and looks for
 * it after power-on, when the host role or Bluetooth is turned on, and when
 * the link is lost: a few scans with growing gaps between them, then no more.
 *
 * Control task only, like the SDK calls it makes. project.c stores the device.
 */
#ifndef FM1_VERBALIZER_BLE_H
#define FM1_VERBALIZER_BLE_H

#include "fm1.h"

/* Stored in flash as it is: do not change its layout. */
typedef struct {
    uint8_t address[6], address_type;
    uint8_t known;              /* 1: a device is remembered */
    char name[24];              /* always terminated */
} fm1_vb_ble_peer;

enum { FM1_VB_BLE_TRIES = 6 };

/* Start again with this device, or with none (NULL). */
void fm1_vb_ble_init(const fm1_vb_ble_peer *peer);
const fm1_vb_ble_peer *fm1_vb_ble_saved(void);
/* True once after the remembered device changed: store it. */
int fm1_vb_ble_changed(void);

/* Every pass of the control task. `listing` while the player has the device
 * list open: it is left alone then, and the tries start afresh afterwards. */
void fm1_vb_ble_poll(const struct fm1_ble_status *ble, uint32_t now, int listing);

/* The player's own commands; they return what the SDK's do. After a
 * disconnect it stays disconnected until the player connects again, turns the
 * role or Bluetooth off and on, or restarts the FM-1. */
int fm1_vb_ble_connect(unsigned index);
int fm1_vb_ble_disconnect(void);
int fm1_vb_ble_forget(void);

/* The device being looked for or connected to by itself, or NULL. */
const char *fm1_vb_ble_looking(void);

#endif
