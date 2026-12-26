/* The Bluetooth MIDI part of fm1_open's sdk/include/fm1.h (V14), for
 * test_ble.c, which plays the radio. Only the declarations. */
#ifndef FM1_H
#define FM1_H
#include <stddef.h>
#include <stdint.h>
enum fm1_ble_role { FM1_BLE_PERIPHERAL, FM1_BLE_CENTRAL };
enum fm1_ble_state {
    FM1_BLE_OFF, FM1_BLE_IDLE, FM1_BLE_ADVERTISING, FM1_BLE_SCANNING,
    FM1_BLE_CONNECTING, FM1_BLE_DISCOVERING, FM1_BLE_CONNECTED,
    FM1_BLE_READY, FM1_BLE_DISCONNECTING
};
#define FM1_BLE_MAX_DEVICES 8U
struct fm1_ble_device {
    char name[25];
    uint8_t address[6], address_type;
    int8_t rssi;
    uint8_t midi;
};
struct fm1_ble_status {
    uint8_t role, state, count, error, pending;
};
int fm1_ble_scan(void);
int fm1_ble_connect(unsigned index);
int fm1_ble_disconnect(void);
int fm1_ble_forget_bonds(void);
int fm1_ble_get_device(unsigned index, struct fm1_ble_device *device);
#endif
