/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * &os_tog (Fn+Left Win): flip between Windows and Mac keys for the output in
 * use now (USB, BLE profile 1..3, 2.4 GHz), stored as that output's own OS
 * (kb.os_usb, kb.os_ble1..3, kb.os_24g; USB's when the output is not
 * known), what kb.os reads.
 * The W key (Windows) or the M key (Mac) blinks three times to show the
 * result. Decisions in os_key/os_key.c (host tested).
 */
#define DT_DRV_COMPAT rainy_behavior_os_tog

#include <zephyr/device.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include "os_key/os_key.h"
#if IS_ENABLED(CONFIG_RAINY75_CONFIG)
#include "config/cfg_store.h"
#include "config/cfg_table.h"
#endif
#if IS_ENABLED(CONFIG_RAINY_RGB)
#include "rainy_rgb/engine.h"
#endif

LOG_MODULE_REGISTER(behavior_os_tog, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_os_tog_pressed(struct zmk_behavior_binding *binding,
                             struct zmk_behavior_binding_event event) {
    uint8_t os = os_key_toggled_os();

    ARG_UNUSED(binding);
    ARG_UNUSED(event);
#if IS_ENABLED(CONFIG_RAINY75_CONFIG)
    /* Through the settings: stored, and hosts see the change. */
    if (cfg_table_set_os(os) == 0) {
        cfg_store_request_save();
    }
#else
    /* No settings: until the next restart. */
    os_key_set_os(os_key_output_or_usb(), os);
#endif
    LOG_INF("output %u: %s keys", os_key_output(),
            os_key_os_now() == OS_KEY_OS_MAC ? "mac" : "win");
#if IS_ENABLED(CONFIG_RAINY_RGB)
    rrgb_os_blink(os_key_os_now());
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_os_tog_released(struct zmk_behavior_binding *binding,
                              struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_os_tog_api = {
    .binding_pressed = on_os_tog_pressed,
    .binding_released = on_os_tog_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_os_tog_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
