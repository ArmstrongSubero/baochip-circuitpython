// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#include <string.h>

#include "py/runtime.h"
#include "supervisor/port_heap.h"

#include "common-hal/baobio/Core.h"
#include "common-hal/baobio/Memory.h"
#include "common-hal/baovga/Framebuffer.h"
#include "common-hal/baousb/Keyboard.h"
#include "common-hal/baovga/programs.h"
#include "common-hal/microcontroller/Pin.h"
#include "peripherals/pins.h"
#include "shared-bindings/framebufferio/FramebufferDisplay.h"
#include "shared-bindings/microcontroller/Pin.h"
#include "shared-module/displayio/__init__.h"

#include "bao.h"
#include "hardware/bio.h"
#include "hardware/gpio.h"

// 640x480 at 60 Hz from three BIO cores. displayio draws RGB332 into one
// buffer and a refresh converts the changed rows into the scanout buffer.

#define VGA_W           640
#define VGA_H           480
#define VGA_BYTES       (VGA_W * VGA_H)
#define VGA_DIV         28u
#define VGA_WINDOW      0u
#define PAGE            4096u

#define SYNC_CORE       0u
#define PIXEL_CORE      1u
#define FEED_CORE       2u
#define PS2_CORE        3u

#define PIN_HSYNC       4u
#define PIN_VSYNC       5u
#define DEPTH_6         6u
#define DEPTH_8         8u
#define PIN_PS2_CLK     2u
#define PIN_PS2_DAT     3u

#define IOX_DRVSELC     (*(volatile uint32_t *)(IOX_BASE + 0x268u))
#define DRV_12MA        3u

baovga_framebuffer_obj_t *baovga_active;

static const mcu_pin_obj_t *const vga_pins[] = {
    &pin_PB4, &pin_PB5,
    &pin_PC7, &pin_PC8, &pin_PC9, &pin_PC10, &pin_PC11, &pin_PC12,
};

static const mcu_pin_obj_t *const deep_pins[] = {
    &pin_PC2, &pin_PC3,
};

// Port C pin numbers of the colour pins.
static const uint8_t colour_pc[] = { 7, 8, 9, 10, 11, 12 };
static const uint8_t deep_pc[] = { 2, 3 };

static const mcu_pin_obj_t *const ps2_pins[] = {
    &pin_PB2, &pin_PB3,
};

// At 6 bit the entry is RRGGBB, at 8 bit the pixel as port C pin bits.
static uint16_t rgb332_to_pins[256];

static void build_colour_table(uint32_t depth) {
    for (uint32_t c = 0; c < 256; c++) {
        uint32_t r = c >> 5;
        uint32_t g = (c >> 2) & 7u;
        uint32_t b = c & 3u;
        if (depth == DEPTH_8) {
            rgb332_to_pins[c] = (uint16_t)(((r >> 1) << 11) | ((g >> 1) << 9) |
                (b << 7) | ((r & 1u) << 3) | ((g & 1u) << 2));
        } else {
            rgb332_to_pins[c] = (uint16_t)(((r >> 1) << 4) | ((g >> 1) << 2) | b);
        }
    }
}

// The 8 bit pixel core shows the top half of a word first, then the word
// shifted up by 15.
static inline uint32_t pixel_pair(uint32_t first, uint32_t second) {
    return (first << 16) | (second << 1);
}

static uint32_t scan_bytes(uint32_t depth) {
    return depth == DEPTH_8 ? VGA_BYTES * 2u : VGA_BYTES;
}

// The BIO reads SRAM directly, so what the CPU drew has to leave its
// data cache. Same sequence as the SDK example.
static void dcache_flush(void) {
    __asm__ volatile (
        "fence\n"
        ".word 0x500F\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        ::: "memory"
        );
}

static uint32_t bio_pin(const mcu_pin_obj_t *pin) {
    return (pin->port - GPIO_PORT_B) * 16u + pin->number;
}

static bool pins_free(const mcu_pin_obj_t *const *pins, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (!common_hal_mcu_pin_is_free(pins[i])) {
            return false;
        }
    }
    return true;
}

static void take_pins(const mcu_pin_obj_t *const *pins, size_t count) {
    for (size_t i = 0; i < count; i++) {
        claim_pin(pins[i]);
        common_hal_never_reset_pin(pins[i]);
        bio_map_pin(bio_pin(pins[i]));
    }
}

static void give_pins(const mcu_pin_obj_t *const *pins, size_t count) {
    for (size_t i = 0; i < count; i++) {
        bio_unmap_pin(bio_pin(pins[i]));
        baochip_pin_allow_reset(pins[i]);
        common_hal_reset_pin(pins[i]);
    }
}

static void set_pin_drive(uint32_t pc, uint32_t strength) {
    IOX_DRVSELC = (IOX_DRVSELC & ~(3u << (2u * pc))) | (strength << (2u * pc));
}

static void set_colour_drive(uint32_t depth, uint32_t strength) {
    for (uint32_t i = 0; i < MP_ARRAY_SIZE(colour_pc); i++) {
        set_pin_drive(colour_pc[i], strength);
    }
    if (depth == DEPTH_8) {
        for (uint32_t i = 0; i < MP_ARRAY_SIZE(deep_pc); i++) {
            set_pin_drive(deep_pc[i], strength);
        }
    }
}

static void free_buffers(baovga_framebuffer_obj_t *self) {
    if (self->scanout_alloc != NULL) {
        port_free(self->scanout_alloc);
    }
    if (self->pixels != NULL) {
        port_free(self->pixels);
    }
    self->scanout_alloc = NULL;
    self->scanout = NULL;
    self->pixels = NULL;
}

// The level converter gives slow edges, so the keyboard pins get the
// Schmitt trigger.
static void set_keyboard_schmitt(bool on) {
    for (size_t i = 0; i < MP_ARRAY_SIZE(ps2_pins); i++) {
        gpio_set_schmitt(ps2_pins[i]->port, ps2_pins[i]->number, on);
    }
}

static bool load_programs(bool keyboard, uint32_t depth) {
    if (bio_load_code_words(SYNC_CORE, vga_sync_code, MP_ARRAY_SIZE(vga_sync_code)) != 0) {
        return false;
    }
    const uint32_t *pixel = depth == DEPTH_8 ? vga_pixel8_code : vga_pixel_code;
    uint32_t words = depth == DEPTH_8 ? MP_ARRAY_SIZE(vga_pixel8_code) : MP_ARRAY_SIZE(vga_pixel_code);
    if (bio_load_code_words(PIXEL_CORE, pixel, words) != 0) {
        return false;
    }
    if (bio_load_code_words(FEED_CORE, vga_feed_code, MP_ARRAY_SIZE(vga_feed_code)) != 0) {
        return false;
    }
    if (keyboard &&
        bio_load_code_words(PS2_CORE, vga_ps2_code, MP_ARRAY_SIZE(vga_ps2_code)) != 0) {
        return false;
    }
    return true;
}

void common_hal_baovga_framebuffer_construct(baovga_framebuffer_obj_t *self,
    mp_uint_t width, mp_uint_t height, bool keyboard, mp_uint_t depth,
    const mcu_pin_obj_t *usb_dp, const mcu_pin_obj_t *usb_dm) {
    // Core 3 reads one keyboard, USB when its pins are given and PS/2 if not.
    bool usb = usb_dp != NULL && usb_dm != NULL;
    if (usb) {
        keyboard = false;
    }
    if (self->active) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("VGA is already running"));
    }
    if (!((width == 640 && height == 480) || (width == 320 && height == 240))) {
        mp_raise_ValueError(MP_ERROR_TEXT("Size must be 640x480 or 320x240"));
    }
    if (depth != DEPTH_6 && depth != DEPTH_8) {
        mp_raise_ValueError(MP_ERROR_TEXT("Colour depth must be 6 or 8"));
    }
    if (baochip_bio_cores_in_use() != 0 || baochip_bio_memory_in_use()) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("Free the BIO cores first"));
    }
    if (!pins_free(vga_pins, MP_ARRAY_SIZE(vga_pins)) ||
        (depth == DEPTH_8 && !pins_free(deep_pins, MP_ARRAY_SIZE(deep_pins))) ||
        (keyboard && !pins_free(ps2_pins, MP_ARRAY_SIZE(ps2_pins)))) {
        mp_raise_ValueError(MP_ERROR_TEXT("VGA pins in use"));
    }
    if (usb && (usb_dp == usb_dm ||
                (usb_dp->port != GPIO_PORT_B && usb_dp->port != GPIO_PORT_C) ||
                (usb_dm->port != GPIO_PORT_B && usb_dm->port != GPIO_PORT_C))) {
        raise_ValueError_invalid_pin();
    }

    uint32_t bytes = scan_bytes(depth);
    self->scanout_alloc = port_malloc(bytes + PAGE, false);
    self->pixels = port_malloc(width * height, false);
    if (self->scanout_alloc == NULL || self->pixels == NULL) {
        free_buffers(self);
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("No room for the frame"));
    }
    uintptr_t base = ((uintptr_t)self->scanout_alloc + PAGE - 1u) & ~(uintptr_t)(PAGE - 1u);
    self->scanout = (uint8_t *)base;
    memset(self->scanout, 0, bytes);
    memset(self->pixels, 0, width * height);
    dcache_flush();

    if (!baochip_bio_start() || !load_programs(keyboard, depth)) {
        free_buffers(self);
        mp_raise_RuntimeError(MP_ERROR_TEXT("BIO did not start"));
    }
    bio_set_divider(SYNC_CORE, VGA_DIV, 0);
    bio_set_divider(PIXEL_CORE, VGA_DIV, 0);
    if (usb && !baochip_usbkbd_prepare(usb_dp, usb_dm)) {
        free_buffers(self);
        mp_raise_RuntimeError(MP_ERROR_TEXT("BIO did not start"));
    }
    if (bio_allow_range(VGA_WINDOW, (uint32_t)base, bytes) != 0) {
        free_buffers(self);
        mp_raise_RuntimeError(MP_ERROR_TEXT("BIO did not start"));
    }

    build_colour_table(depth);
    set_colour_drive(depth, DRV_12MA);
    take_pins(vga_pins, MP_ARRAY_SIZE(vga_pins));
    if (depth == DEPTH_8) {
        take_pins(deep_pins, MP_ARRAY_SIZE(deep_pins));
    }
    if (keyboard) {
        take_pins(ps2_pins, MP_ARRAY_SIZE(ps2_pins));
        set_keyboard_schmitt(true);
    }
    if (usb) {
        const mcu_pin_obj_t *usb_pins[] = { usb_dp, usb_dm };
        take_pins(usb_pins, 2);
    }

    // Every pad change lands on a pixel core quantum.
    uint32_t cfg = BIO_SFR_CONFIG & ~0x7u;
    BIO_SFR_CONFIG = cfg | BIO_CONFIG_SNAP_OUT_EN | BIO_CONFIG_SNAP_OUT_WHICH(PIXEL_CORE);

    // Starting cores stops every other core, so all of them go at once.
    uint32_t cores = (1u << SYNC_CORE) | (1u << PIXEL_CORE) | (1u << FEED_CORE);
    if (keyboard || usb) {
        cores |= 1u << PS2_CORE;
    }
    bio_start_cores(cores);
    BIO_SFR_TXF2 = (uint32_t)base;
    BIO_SFR_TXF2 = (uint32_t)base + bytes;
    memory_fence();

    self->base.type = &baovga_framebuffer_type;
    self->width = width;
    self->height = height;
    self->keyboard = keyboard;
    self->depth = (uint8_t)depth;
    self->active = true;
    self->usb_dp = usb ? usb_dp : NULL;
    self->usb_dm = usb ? usb_dm : NULL;
    baovga_active = self;
    if (keyboard) {
        baochip_ps2_start();
    }
    if (usb) {
        baochip_usbkbd_started();
    }
}

bool common_hal_baovga_framebuffer_deinited(baovga_framebuffer_obj_t *self) {
    return !self->active;
}

void common_hal_baovga_framebuffer_deinit(baovga_framebuffer_obj_t *self) {
    if (!self->active) {
        return;
    }
    self->active = false;
    baovga_active = NULL;
    if (self->usb_dp != NULL) {
        baochip_usbkbd_release();
    }
    bio_stop_all();
    BIO_SFR_CONFIG = BIO_SFR_CONFIG & ~0x7u;
    BIO_SFR_FILTER_BOUNDS_0 = 0;
    BIO_SFR_FILTER_BASE_0 = 0;
    BIO_SFR_FIFO_CLR = 0xFu;
    memory_fence();

    give_pins(vga_pins, MP_ARRAY_SIZE(vga_pins));
    if (self->depth == DEPTH_8) {
        give_pins(deep_pins, MP_ARRAY_SIZE(deep_pins));
    }
    if (self->keyboard) {
        set_keyboard_schmitt(false);
        give_pins(ps2_pins, MP_ARRAY_SIZE(ps2_pins));
    }
    if (self->usb_dp != NULL) {
        const mcu_pin_obj_t *usb_pins[] = { self->usb_dp, self->usb_dm };
        give_pins(usb_pins, 2);
        self->usb_dp = NULL;
        self->usb_dm = NULL;
    }
    set_colour_drive(self->depth, 0);
    self->keyboard = false;
    free_buffers(self);
}

static bool row_dirty(const uint8_t *dirty_rows, uint32_t y) {
    return dirty_rows == NULL || (dirty_rows[y / 8] & (1u << (y & 7))) != 0;
}

static bool refresh_deep(baovga_framebuffer_obj_t *self, const uint8_t *dirty_rows) {
    uint32_t *words = (uint32_t *)self->scanout;
    bool changed = false;
    if (self->width == VGA_W) {
        for (uint32_t y = 0; y < VGA_H; y++) {
            if (!row_dirty(dirty_rows, y)) {
                continue;
            }
            const uint8_t *in = self->pixels + y * VGA_W;
            uint32_t *out = words + y * (VGA_W / 2);
            for (uint32_t x = 0; x < VGA_W / 2; x++) {
                out[x] = pixel_pair(rgb332_to_pins[in[2 * x]], rgb332_to_pins[in[2 * x + 1]]);
            }
            changed = true;
        }
    } else {
        for (uint32_t y = 0; y < VGA_H / 2; y++) {
            if (!row_dirty(dirty_rows, y)) {
                continue;
            }
            const uint8_t *in = self->pixels + y * (VGA_W / 2);
            uint32_t *out = words + (2 * y) * (VGA_W / 2);
            for (uint32_t x = 0; x < VGA_W / 2; x++) {
                uint32_t c = rgb332_to_pins[in[x]];
                out[x] = pixel_pair(c, c);
            }
            memcpy(out + VGA_W / 2, out, VGA_W * 2);
            changed = true;
        }
    }
    return changed;
}

void common_hal_baovga_framebuffer_refresh(baovga_framebuffer_obj_t *self,
    const uint8_t *dirty_rows) {
    if (!self->active) {
        return;
    }
    bool changed = false;
    if (self->depth == DEPTH_8) {
        changed = refresh_deep(self, dirty_rows);
    } else if (self->width == VGA_W) {
        for (uint32_t y = 0; y < VGA_H; y++) {
            if (!row_dirty(dirty_rows, y)) {
                continue;
            }
            const uint8_t *in = self->pixels + y * VGA_W;
            uint8_t *out = self->scanout + y * VGA_W;
            for (uint32_t x = 0; x < VGA_W; x++) {
                out[x] = (uint8_t)rgb332_to_pins[in[x]];
            }
            changed = true;
        }
    } else {
        for (uint32_t y = 0; y < VGA_H / 2; y++) {
            if (!row_dirty(dirty_rows, y)) {
                continue;
            }
            const uint8_t *in = self->pixels + y * (VGA_W / 2);
            uint8_t *out = self->scanout + (2 * y) * VGA_W;
            for (uint32_t x = 0; x < VGA_W / 2; x++) {
                uint8_t c = (uint8_t)rgb332_to_pins[in[x]];
                out[2 * x] = c;
                out[2 * x + 1] = c;
            }
            memcpy(out + VGA_W, out, VGA_W);
            changed = true;
        }
    }
    if (changed) {
        dcache_flush();
    }
}

uint32_t common_hal_baovga_framebuffer_get_bad_frames(baovga_framebuffer_obj_t *self) {
    return baochip_ps2_bad_frames();
}

// One bit per core that has trapped, core 0 in bit 0.
uint32_t common_hal_baovga_framebuffer_get_traps(baovga_framebuffer_obj_t *self) {
    uint32_t traps = 0;
    uint32_t cores = self->keyboard ? 4u : 3u;
    for (uint32_t core = 0; core < cores; core++) {
        if (bio_core_trapped(core)) {
            traps |= 1u << core;
        }
    }
    return traps;
}

bool baochip_vga_active(void) {
    return baovga_active != NULL;
}

bool baochip_vga_keyboard_active(void) {
    return baovga_active != NULL && baovga_active->keyboard;
}
