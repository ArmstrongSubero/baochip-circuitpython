// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "py/obj.h"
#include "common-hal/microcontroller/Pin.h"

typedef struct {
    mp_obj_base_t base;
    bool open;
} baousb_keyboard_obj_t;

extern const mp_obj_type_t baousb_keyboard_type;

void common_hal_baousb_keyboard_construct(baousb_keyboard_obj_t *self,
    const mcu_pin_obj_t *dp, const mcu_pin_obj_t *dm);
void common_hal_baousb_keyboard_deinit(baousb_keyboard_obj_t *self);
bool common_hal_baousb_keyboard_deinited(baousb_keyboard_obj_t *self);

bool common_hal_baousb_connected(void);
void common_hal_baousb_report(uint8_t report[8]);
void common_hal_baousb_stats(uint32_t out[10]);

// For baovga, which starts every core at once. prepare loads core 3 while
// it is stopped, started is called once the cores run.
bool baochip_usbkbd_prepare(const mcu_pin_obj_t *dp, const mcu_pin_obj_t *dm);
void baochip_usbkbd_started(void);
void baochip_usbkbd_release(void);

bool baochip_usbkbd_active(void);
void baochip_usbkbd_poll(void);
void baochip_usbkbd_reset(void);
