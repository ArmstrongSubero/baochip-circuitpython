// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#include <stdbool.h>
#include <stdint.h>

#include "py/mphal.h"
#include "py/runtime.h"
#include "shared/runtime/interrupt_char.h"
#include "supervisor/shared/serial.h"

#include "common-hal/baovga/Framebuffer.h"
#include "supervisor/keys.h"
#include "common-hal/baovga/programs.h"

#include "bao.h"
#include "hardware/bio.h"

// PS/2 keyboard as console input. BIO core 3 pushes each 11 bit frame
// into FIFO 3 (start bit in bit 0). Frames are checked and decoded here,
// scan code set 2, and the characters join the console input.

#define PS2_FIFO        3u
static uint32_t bad_frames;

#define DBG_RAW 32u
static uint32_t dbg_frames;
static uint32_t dbg_max_level;
static uint32_t dbg_max_gap;
static uint64_t dbg_last_poll;
static uint32_t dbg_raw[DBG_RAW];

static bool release;
static bool extended;
static bool shift_l;
static bool shift_r;
static bool ctrl_l;
static bool ctrl_r;
static bool caps;

static void key_push(uint8_t ch) {
    baochip_key_push(ch);
}

static void key_push_escape(char final) {
    baochip_key_push_escape(final);
}

static bool odd_ones(uint32_t frame, uint32_t first, uint32_t last) {
    uint32_t ones = 0;
    for (uint32_t i = first; i <= last; i++) {
        ones += (frame >> i) & 1u;
    }
    return (ones & 1u) != 0;
}

// A frame is 11 bits with the start bit in bit 0. The core sometimes
// counts a clock edge twice, which leaves the frame one place late.
// A frame that reads both ways is dropped, except after 0xF0 or 0xE0.
static bool frame_byte(uint32_t frame, bool follows_prefix, uint8_t *out) {
    bool start = !(frame & 1u);
    bool stop = (frame & (1u << 10)) != 0;
    bool placed = start && odd_ones(frame, 1, 9);
    bool late = !(frame & 2u) && odd_ones(frame, 2, 10);

    if (placed && stop) {
        *out = (uint8_t)(frame >> 1);
        return true;
    }
    if (placed && late) {
        if (!follows_prefix) {
            return false;
        }
        *out = (uint8_t)(frame >> 2);
        return true;
    }
    if (placed) {
        *out = (uint8_t)(frame >> 1);
        return true;
    }
    if (late) {
        *out = (uint8_t)(frame >> 2);
        return true;
    }
    return false;
}

static void extended_key(uint8_t code) {
    switch (code) {
        case 0x75:
            key_push_escape('A');
            break;
        case 0x72:
            key_push_escape('B');
            break;
        case 0x74:
            key_push_escape('C');
            break;
        case 0x6B:
            key_push_escape('D');
            break;
        case 0x6C:
            key_push_escape('H');
            break;
        case 0x69:
            key_push_escape('F');
            break;
        case 0x71:
            key_push(0x1B);
            key_push('[');
            key_push('3');
            key_push('~');
            break;
        case 0x5A:
            key_push('\r');
            break;
        case 0x4A:
            key_push('/');
            break;
        default:
            break;
    }
}

static void plain_key(uint8_t code) {
    bool shifted = shift_l || shift_r;
    char ch = s_plain[code];
    if (code == 0x76) {
        ch = 0x1B;
    }
    if (ch == 0) {
        return;
    }
    if (shifted && s_shift[code]) {
        ch = s_shift[code];
    }
    bool letter = ch >= 'a' && ch <= 'z';
    if (ctrl_l || ctrl_r) {
        if (letter) {
            ch = (char)(ch - 'a' + 1);
        } else if (ch == '[') {
            ch = 0x1B;
        } else {
            return;
        }
    } else if (letter && (shifted != caps)) {
        ch = (char)(ch - 'a' + 'A');
    }
    if (ch == '\n') {
        ch = '\r';
    }
    if ((int)ch == mp_interrupt_char) {
        mp_sched_keyboard_interrupt();
        return;
    }
    key_push((uint8_t)ch);
}

static void scan_byte(uint8_t b) {
    if (b == 0xF0) {
        release = true;
        return;
    }
    if (b == 0xE0) {
        extended = true;
        return;
    }
    if (b == 0x12 && !extended) {
        shift_l = !release;
    } else if (b == 0x59 && !extended) {
        shift_r = !release;
    } else if (b == 0x14) {
        if (extended) {
            ctrl_r = !release;
        } else {
            ctrl_l = !release;
        }
    } else if (b == 0x58 && !release && !extended) {
        caps = !caps;
    } else if (!release && b < 128) {
        if (extended) {
            extended_key(b);
        } else {
            plain_key(b);
        }
    }
    release = false;
    extended = false;
}

void baochip_ps2_start(void) {
    baochip_key_clear();
    bad_frames = 0;
    release = false;
    extended = false;
    shift_l = false;
    shift_r = false;
    ctrl_l = false;
    ctrl_r = false;
    caps = false;
}

void baochip_ps2_poll(void) {
    if (!baochip_vga_keyboard_active()) {
        return;
    }
    uint64_t now = millis();
    if (dbg_last_poll != 0 && now - dbg_last_poll > dbg_max_gap) {
        dbg_max_gap = (uint32_t)(now - dbg_last_poll);
    }
    dbg_last_poll = now;
    uint32_t level = bio_fifo_level(PS2_FIFO);
    if (level > dbg_max_level) {
        dbg_max_level = level;
    }
    while (bio_fifo_level(PS2_FIFO) > 0) {
        uint8_t b;
        uint32_t frame = bio_fifo_pop(PS2_FIFO);
        dbg_raw[dbg_frames % DBG_RAW] = frame;
        dbg_frames++;
        if (frame_byte(frame, release || extended, &b)) {
            scan_byte(b);
        } else {
            bad_frames++;
            release = false;
            extended = false;
        }
    }
}

void baochip_ps2_debug(uint32_t *out) {
    out[0] = dbg_frames;
    out[1] = dbg_max_level;
    out[2] = dbg_max_gap;
    for (uint32_t i = 0; i < DBG_RAW; i++) {
        out[3 + i] = dbg_raw[(dbg_frames + i) % DBG_RAW];
    }
    dbg_max_level = 0;
    dbg_max_gap = 0;
}

uint32_t baochip_ps2_bad_frames(void) {
    return bad_frames;
}
