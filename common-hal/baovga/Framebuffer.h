// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "py/obj.h"
#include "shared-module/displayio/lifetime.h"

#include "common-hal/microcontroller/Pin.h"

typedef struct {
    mp_obj_base_t base;
    displayio_bus_lifetime_t bus_lifetime;
    bool active;
    bool keyboard;
    uint8_t depth;
    const mcu_pin_obj_t *usb_dp;
    const mcu_pin_obj_t *usb_dm;
    uint16_t width;
    uint16_t height;
    void *scanout_alloc;
    uint8_t *scanout;
    uint8_t *pixels;
} baovga_framebuffer_obj_t;

extern const mp_obj_type_t baovga_framebuffer_type;
// The framebuffer that owns the cores and the pins, or NULL.
extern baovga_framebuffer_obj_t *baovga_active;

void common_hal_baovga_framebuffer_construct(baovga_framebuffer_obj_t *self,
    mp_uint_t width, mp_uint_t height, bool keyboard, mp_uint_t depth,
    const mcu_pin_obj_t *usb_dp, const mcu_pin_obj_t *usb_dm);
void common_hal_baovga_framebuffer_deinit(baovga_framebuffer_obj_t *self);
bool common_hal_baovga_framebuffer_deinited(baovga_framebuffer_obj_t *self);
void common_hal_baovga_framebuffer_refresh(baovga_framebuffer_obj_t *self,
    const uint8_t *dirty_rows);
uint32_t common_hal_baovga_framebuffer_get_bad_frames(baovga_framebuffer_obj_t *self);
uint32_t common_hal_baovga_framebuffer_get_traps(baovga_framebuffer_obj_t *self);

bool baochip_vga_active(void);
bool baochip_vga_keyboard_active(void);

void baochip_ps2_start(void);
void baochip_ps2_poll(void);
uint32_t baochip_ps2_bad_frames(void);
void baochip_ps2_debug(uint32_t *out);
