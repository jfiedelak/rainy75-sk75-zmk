/*
 * Copyright (c) 2026 scholzri
 * SPDX-License-Identifier: Apache-2.0
 *
 * &os_key: the left GUI and Alt keys as the operating system wants them.
 * The decisions, pure and ZMK-free (host tested in tests/);
 * behaviors/behavior_os_key.c hands ZMK's key events to them and raises the
 * keycode they return, config/cfg_table.c pushes the settings kb.os_usb ..
 * kb.os_24g (os_key_set_os()) and kb.gui_lock (os_key_set_gui_lock()).
 *
 *  - The binding's parameter is LGUI or LALT, nothing else.
 *  - Each output (USB, BLE profile 1..3, 2.4 GHz) has its own OS; kb.os is
 *    the one of the output in use. mac swaps them: the Win key position
 *    sends Option (LALT) and the Alt position Command (LGUI), the order of
 *    a Mac keyboard.
 *  - Then, with kb.gui_lock on, a key that would send GUI sends nothing.
 *  - The key sent on press is remembered per key position and released on
 *    release, whatever the settings say by then: changing them while a key
 *    is held cannot leave a modifier stuck. At most OS_KEY_HELD_MAX &os_key
 *    keys are held at once; a press beyond that, or a second press of a
 *    position that is still held, sends nothing (and so releases nothing).
 *
 * Threads: press and release run in ZMK's key event path (system work
 * queue), the setters in the settings threads (mcumgr work queue, ZMK
 * main thread at load) and the output listener. The mode is one byte,
 * stored and loaded atomically; the held keys belong to the key event path
 * alone.
 */

#ifndef RAINY75_OS_KEY_H
#define RAINY75_OS_KEY_H

#include <stdbool.h>
#include <stdint.h>

/* LGUI and LALT as dt-bindings/zmk/keys.h encodes them (usage page 7 in bits
 * 16..23, the usage id below); behavior_os_key.c checks they match. */
#define OS_KEY_LGUI 0x000700E3u
#define OS_KEY_LALT 0x000700E2u

#define OS_KEY_HELD_MAX 4    /* &os_key keys held at the same time */
#define OS_KEY_COUNT_MAX 83  /* key positions of the board: the range of kb.os_keys */

/* An OS, in the order of the names of kb.os and kb.os_usb .. kb.os_24g
 * ("win", "mac"). */
enum os_key_os {
    OS_KEY_OS_WIN = 0,
    OS_KEY_OS_MAC = 1,
};

/* The outputs that remember their own OS (kb.os_usb, kb.os_ble1..3,
 * kb.os_24g). OS_KEY_OUT_NONE: not known (no output selected yet), the USB
 * output's OS applies. */
enum os_key_out {
    OS_KEY_OUT_USB = 0,
    OS_KEY_OUT_BLE1 = 1,
    OS_KEY_OUT_BLE2 = 2,
    OS_KEY_OUT_BLE3 = 3,
    OS_KEY_OUT_24G = 4,
    OS_KEY_OUT_COUNT,
    OS_KEY_OUT_NONE = 0xFF,
};

/* ZMK's enum zmk_transport values (os_key/os_output.c checks they match). */
#define OS_KEY_TRANSPORT_NONE 0
#define OS_KEY_TRANSPORT_USB 1
#define OS_KEY_TRANSPORT_BLE 2

/* Back to the start: every output on win, no GUI lock, output not known,
 * nothing held. For tests only: never call it while an &os_key key is
 * held, its release would then send nothing and leave the modifier down. */
void os_key_reset(void);
/* kb.gui_lock, used from the next press on. */
void os_key_set_gui_lock(bool gui_lock);

/* An output's own OS (enum os_key_os; any value but OS_KEY_OS_MAC counts as
 * win), used from the next press on while that output is in use. Ignored
 * for an output past OS_KEY_OUT_COUNT. */
void os_key_set_os(uint8_t out, uint8_t os);
uint8_t os_key_os(uint8_t out); /* OS_KEY_OS_WIN past the end */

/* The output the keys go to now (enum os_key_out); anything past
 * OS_KEY_OUT_COUNT counts as OS_KEY_OUT_NONE. */
void os_key_set_output(uint8_t out);
uint8_t os_key_output(void);
/* The output whose OS the keys follow now: the output in use, or
 * OS_KEY_OUT_USB while it is not known. Never OS_KEY_OUT_NONE. */
uint8_t os_key_output_or_usb(void);

/* The OS the keys follow now (enum os_key_os, kb.os): the one of
 * os_key_output_or_usb(). */
uint8_t os_key_os_now(void);

/* The output for a ZMK endpoint: rf24g (2.4 GHz owns the reports) wins,
 * then the transport (OS_KEY_TRANSPORT_*) with the BLE profile index 0..2;
 * OS_KEY_OUT_NONE for no transport or a profile past 2. */
uint8_t os_key_out_of(bool rf24g, uint8_t transport, int ble_profile);

/* Fn+Left Win: the OS that flips what the keys follow now. */
uint8_t os_key_toggled_os(void);

/* No W/M blink for an output change in the first OS_KEY_SWITCH_QUIET_MS
 * after boot: the output is found and the stored BLE profile loaded then. */
#define OS_KEY_SWITCH_QUIET_MS 5000

/* Show the OS (W/M blink) for the output changing from prev to out at
 * uptime_ms: a real change to a known output, after the boot quiet time. */
bool os_key_switch_shows(uint8_t prev, uint8_t out, int64_t uptime_ms);

/* True for the parameters &os_key takes: OS_KEY_LGUI and OS_KEY_LALT. */
bool os_key_param_valid(uint32_t param);
/* The keycode to send for param under os (enum os_key_os; any value but
 * OS_KEY_OS_MAC counts as win) and gui_lock; 0 = nothing (GUI lock, or a
 * parameter that is not valid). */
uint32_t os_key_map(uint32_t param, uint8_t os, bool gui_lock);

/* Key position pressed with the binding's parameter: the keycode to press
 * now, 0 = nothing. */
uint32_t os_key_press(uint32_t position, uint32_t param);
/* Key position released: the keycode its press sent, to release now; 0 =
 * nothing (the press sent nothing). */
uint32_t os_key_release(uint32_t position);

/* The behavior bound at (layer index, key position), as its device name;
 * NULL for none (also for a layer index that is not in use). */
typedef const char *(*os_key_dev_at_fn)(uint8_t layer, uint16_t pos, void *ctx);
/* kb.os_keys: how many of the key positions 0..n_pos-1 are bound to the
 * behavior named name on at least one of the layers 0..n_layers-1. */
uint16_t os_key_count_bound(os_key_dev_at_fn dev_at, void *ctx, uint8_t n_layers, uint16_t n_pos,
                            const char *name);

/* Zephyr glue (behaviors/behavior_os_key.c, built with CONFIG_RAINY75_OS_KEY):
 * os_key_count_bound() over ZMK's live keymap. */
uint16_t os_key_bound_count(void);

#endif /* RAINY75_OS_KEY_H */
