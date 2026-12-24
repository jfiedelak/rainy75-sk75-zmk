/*
 * Copyright (c) 2026 scholzri
 * SPDX-License-Identifier: Apache-2.0
 *
 * OS key decisions, see os_key.h. Pure: no Zephyr, no ZMK.
 */

#include "os_key.h"

#include <string.h>

#define MODE_MAC 0x01u
#define MODE_GUI_LOCK 0x02u

/* The mode the presses use, one byte: the OS of the output in use and
 * kb.gui_lock. Recomputed by apply() from the inputs below whenever one of
 * them changes (settings threads, the output listener on the system work
 * queue); each input is one byte, stored and loaded atomically. */
static uint8_t mode;
static uint8_t gui_lock;             /* kb.gui_lock */
static uint8_t os_of[OS_KEY_OUT_COUNT]; /* kb.os_usb .. kb.os_24g */
static uint8_t output = OS_KEY_OUT_NONE;

static uint8_t ld(const uint8_t *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
static void st(uint8_t *p, uint8_t v) { __atomic_store_n(p, v, __ATOMIC_RELAXED); }

uint8_t os_key_output_or_usb(void) {
    uint8_t out = ld(&output);

    return out < OS_KEY_OUT_COUNT ? out : OS_KEY_OUT_USB;
}

uint8_t os_key_os_now(void) { return ld(&os_of[os_key_output_or_usb()]); }

static void apply(void) {
    uint8_t m = (os_key_os_now() == OS_KEY_OS_MAC ? MODE_MAC : 0) |
                (ld(&gui_lock) ? MODE_GUI_LOCK : 0);

    st(&mode, m);
}

/* The keys held now: position and the keycode its press sent (0 = free). */
static struct {
    uint32_t position;
    uint32_t code;
} held[OS_KEY_HELD_MAX];

void os_key_reset(void) {
    st(&gui_lock, 0);
    for (int i = 0; i < OS_KEY_OUT_COUNT; i++) {
        st(&os_of[i], OS_KEY_OS_WIN);
    }
    st(&output, OS_KEY_OUT_NONE);
    apply();
    memset(held, 0, sizeof(held));
}

void os_key_set_gui_lock(bool lock) {
    st(&gui_lock, lock ? 1 : 0);
    apply();
}

void os_key_set_os(uint8_t out, uint8_t os) {
    if (out >= OS_KEY_OUT_COUNT) {
        return;
    }
    st(&os_of[out], os == OS_KEY_OS_MAC ? OS_KEY_OS_MAC : OS_KEY_OS_WIN);
    apply();
}

uint8_t os_key_os(uint8_t out) { return out < OS_KEY_OUT_COUNT ? ld(&os_of[out]) : OS_KEY_OS_WIN; }

void os_key_set_output(uint8_t out) {
    st(&output, out < OS_KEY_OUT_COUNT ? out : OS_KEY_OUT_NONE);
    apply();
}

uint8_t os_key_output(void) { return ld(&output); }

uint8_t os_key_out_of(bool rf24g, uint8_t transport, int ble_profile) {
    if (rf24g) {
        return OS_KEY_OUT_24G;
    }
    if (transport == OS_KEY_TRANSPORT_USB) {
        return OS_KEY_OUT_USB;
    }
    if (transport == OS_KEY_TRANSPORT_BLE && ble_profile >= 0 && ble_profile <= 2) {
        return (uint8_t)(OS_KEY_OUT_BLE1 + ble_profile);
    }
    return OS_KEY_OUT_NONE;
}

bool os_key_switch_shows(uint8_t prev, uint8_t out, int64_t uptime_ms) {
    return out != prev && out < OS_KEY_OUT_COUNT && uptime_ms >= OS_KEY_SWITCH_QUIET_MS;
}

uint8_t os_key_toggled_os(void) {
    return os_key_os_now() == OS_KEY_OS_MAC ? OS_KEY_OS_WIN : OS_KEY_OS_MAC;
}

bool os_key_param_valid(uint32_t param) { return param == OS_KEY_LGUI || param == OS_KEY_LALT; }

uint32_t os_key_map(uint32_t param, uint8_t os, bool gui_lock) {
    uint32_t code;

    if (!os_key_param_valid(param)) {
        return 0;
    }
    code = param;
    if (os == OS_KEY_OS_MAC) {
        code = (param == OS_KEY_LGUI) ? OS_KEY_LALT : OS_KEY_LGUI;
    }
    return (gui_lock && code == OS_KEY_LGUI) ? 0 : code;
}

/* The slot holding position, or -1. */
static int find(uint32_t position) {
    for (int i = 0; i < OS_KEY_HELD_MAX; i++) {
        if (held[i].code != 0 && held[i].position == position) {
            return i;
        }
    }
    return -1;
}

/* A free slot, or -1. */
static int find_free(void) {
    for (int i = 0; i < OS_KEY_HELD_MAX; i++) {
        if (held[i].code == 0) {
            return i;
        }
    }
    return -1;
}

uint32_t os_key_press(uint32_t position, uint32_t param) {
    uint8_t m = __atomic_load_n(&mode, __ATOMIC_RELAXED);
    uint32_t code;
    int slot;

    if (find(position) >= 0) {
        return 0; /* still held: its release releases the first press */
    }
    code = os_key_map(param, (m & MODE_MAC) ? OS_KEY_OS_MAC : OS_KEY_OS_WIN,
                      (m & MODE_GUI_LOCK) != 0);
    if (code == 0) {
        return 0;
    }
    slot = find_free();
    if (slot < 0) {
        return 0; /* OS_KEY_HELD_MAX keys held already */
    }
    held[slot].position = position;
    held[slot].code = code;
    return code;
}

uint32_t os_key_release(uint32_t position) {
    int i = find(position);
    uint32_t code;

    if (i < 0) {
        return 0;
    }
    code = held[i].code;
    held[i].code = 0;
    return code;
}

uint16_t os_key_count_bound(os_key_dev_at_fn dev_at, void *ctx, uint8_t n_layers, uint16_t n_pos,
                            const char *name) {
    uint16_t n = 0;

    for (uint16_t p = 0; p < n_pos; p++) {
        for (uint8_t l = 0; l < n_layers; l++) {
            const char *dev = dev_at(l, p, ctx);

            if (dev != NULL && strcmp(dev, name) == 0) {
                n++;
                break; /* a position counts once, however many layers bind it */
            }
        }
    }
    return n;
}
