/*
 * Copyright (c) 2026 Womier SK75 / Rainy 75 ZMK contributors
 * SPDX-License-Identifier: Apache-2.0
 *
 * Zephyr glue of the per-output OS (os_output.c, built with
 * CONFIG_RAINY75_OS_KEY): tell os_key which output the keys go to now.
 */
#ifndef RAINY75_OS_OUTPUT_H
#define RAINY75_OS_OUTPUT_H

/* Recompute the output now; rf_24g/zmk_24g.c calls it when the 2.4 GHz mode
 * starts or stops. System work queue. */
void os_output_refresh(void);

#endif /* RAINY75_OS_OUTPUT_H */
