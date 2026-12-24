/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Which output the keys go to, for the per-output OS (os_key.h:
 * os_key_set_output). Recomputed on ZMK's zmk_endpoint_changed and
 * zmk_ble_active_profile_changed, when the 2.4 GHz mode starts or stops
 * (rf_24g/zmk_24g.c calls os_output_refresh(), it raises no ZMK event), and
 * once at boot.
 *
 * The output is ZMK's selected endpoint (where the reports go now: USB, or
 * the BLE profile), or the preferred one while nothing is selected (a BLE
 * profile chosen with Fn+F1..F3 that is not connected yet), so the OS
 * switches with the same key press; 2.4 GHz wins while it is on, since it
 * owns the reports then.
 *
 * A change to another output blinks W (Windows) or M (Mac), as Fn+Left Win
 * does, except in the boot quiet time (os_key_switch_shows()).
 *
 * Threads: the listener and the 2.4 GHz switch run on the system work
 * queue, the boot call in the init thread; os_key_set_output() stores one
 * byte.
 */
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include "os_key/os_key.h"
#include "os_key/os_output.h"
#if IS_ENABLED(CONFIG_RAINY75_RF_24G)
#include "rf_24g/zmk_24g.h"
#endif
#if IS_ENABLED(CONFIG_RAINY75_CONFIG)
#include "config/cfg_registry.h"
#endif
#if IS_ENABLED(CONFIG_RAINY_RGB)
#include "rainy_rgb/engine.h"
#endif

LOG_MODULE_REGISTER(os_output, CONFIG_ZMK_LOG_LEVEL);

BUILD_ASSERT(OS_KEY_TRANSPORT_NONE == ZMK_TRANSPORT_NONE &&
                 OS_KEY_TRANSPORT_USB == ZMK_TRANSPORT_USB &&
                 OS_KEY_TRANSPORT_BLE == ZMK_TRANSPORT_BLE,
             "os_key.h transports differ from ZMK's");

void os_output_refresh(void) {
    struct zmk_endpoint_instance ep = zmk_endpoint_get_selected();
    bool rf = false;
    uint8_t out, prev = os_key_output();

#if IS_ENABLED(CONFIG_RAINY75_RF_24G)
    rf = rf24g_is_enabled();
#endif
    if (ep.transport == ZMK_TRANSPORT_NONE) {
        ep = zmk_endpoint_get_preferred();
    }
    out = os_key_out_of(rf, (uint8_t)ep.transport,
                        ep.transport == ZMK_TRANSPORT_BLE ? ep.ble.profile_index : -1);
    os_key_set_output(out);
    if (out != prev) {
        LOG_INF("output %u: keys follow %s", out, os_key_os_now() == OS_KEY_OS_MAC ? "mac" : "win");
#if IS_ENABLED(CONFIG_RAINY75_CONFIG)
        cfg_note_change(); /* kb.os may read differently: hosts poll rev */
#endif
#if IS_ENABLED(CONFIG_RAINY_RGB)
        if (os_key_switch_shows(prev, out, k_uptime_get())) {
            rrgb_os_blink(os_key_os_now());
        }
#endif
    }
}

static int os_output_listener(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    os_output_refresh();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(os_output, os_output_listener);
ZMK_SUBSCRIPTION(os_output, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(os_output, zmk_ble_active_profile_changed);
#endif

static int os_output_init(void) {
    os_output_refresh();
    return 0;
}

/* After ZMK's endpoints and BLE profiles are set up (APPLICATION, default
 * priority); the settings load later raises the events again. */
SYS_INIT(os_output_init, APPLICATION, 99);
