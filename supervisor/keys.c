// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

// The queue between the board's own keyboards and the REPL. The
// supervisor reads it through the board_serial hooks, next to USB serial.

#include "supervisor/keys.h"

#if BAOCHIP_VGA
#include "common-hal/baovga/Framebuffer.h"
#endif
#if BAOCHIP_BIO
#include "common-hal/baousb/Keyboard.h"
#endif

#define KEY_BUF_SIZE    64u

static uint8_t key_buf[KEY_BUF_SIZE];
static uint32_t key_head;
static uint32_t key_tail;

void baochip_key_push(uint8_t ch) {
    uint32_t next = (key_head + 1u) % KEY_BUF_SIZE;
    if (next == key_tail) {
        return;
    }
    key_buf[key_head] = ch;
    key_head = next;
}

void baochip_key_push_escape(char final) {
    baochip_key_push(0x1B);
    baochip_key_push('[');
    baochip_key_push((uint8_t)final);
}

void baochip_key_clear(void) {
    key_head = 0;
    key_tail = 0;
}

bool board_serial_connected(void) {
    #if BAOCHIP_VGA
    if (baochip_vga_keyboard_active()) {
        return true;
    }
    #endif
    #if BAOCHIP_BIO
    if (baochip_usbkbd_active()) {
        return true;
    }
    #endif
    return false;
}

uint32_t board_serial_bytes_available(void) {
    #if BAOCHIP_VGA
    baochip_ps2_poll();
    #endif
    #if BAOCHIP_BIO
    baochip_usbkbd_poll();
    #endif
    return (key_head + KEY_BUF_SIZE - key_tail) % KEY_BUF_SIZE;
}

char board_serial_read(void) {
    if (key_head == key_tail) {
        return -1;
    }
    char ch = (char)key_buf[key_tail];
    key_tail = (key_tail + 1u) % KEY_BUF_SIZE;
    return ch;
}
