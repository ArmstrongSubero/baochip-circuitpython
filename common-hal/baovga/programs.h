// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdint.h>

// The four BIO programs of the Dabao SDK example bio_vga_ps2, as run on
// the board. Sync is core 0, pixel core 1, feeder core 2, keyboard core 3.

static const uint32_t vga_sync_code[] = {
    0x00300193,  /* 000: addi x3,x0,3 */
    0x00419193,  /* 004: slli x3,x3,0x4 */
    0x00100513,  /* 008: addi x10,x0,1 */
    0x00451513,  /* 00C: slli x10,x10,0x4 */
    0x00018D13,  /* 010: addi x26,x3,0 */
    0x00018A93,  /* 014: addi x21,x3,0 */
    0x00018C13,  /* 018: addi x24,x3,0 */
    0x1E000613,  /* 01C: addi x12,x0,480 */
    0x1EA00693,  /* 020: addi x13,x0,490 */
    0x1EC00713,  /* 024: addi x14,x0,492 */
    0x20D00793,  /* 028: addi x15,x0,525 */
    0x1E000313,  /* 02C: addi x6,x0,480 */
    0x00000493,  /* 030: addi x9,x0,0 */
    0x00000A13,  /* 034: addi x20,x0,0 */
    0x00048E13,  /* 038: addi x28,x9,0 */
    0x28D00293,  /* 03C: addi x5,x0,653 */
    0x00000A13,  /* 040: addi x20,x0,0 */
    0x40D30233,  /* 044: sub x4,x6,x13 */
    0x00123213,  /* 048: sltiu x4,x4,1 */
    0x00521213,  /* 04C: slli x4,x4,0x5 */
    0x00000A13,  /* 050: addi x20,x0,0 */
    0x0041CBB3,  /* 054: xor x23,x3,x4 */
    0x00000A13,  /* 058: addi x20,x0,0 */
    0x40E30233,  /* 05C: sub x4,x6,x14 */
    0x00123213,  /* 060: sltiu x4,x4,1 */
    0x00521B13,  /* 064: slli x22,x4,0x5 */
    0x00000A13,  /* 068: addi x20,x0,0 */
    0xFFF28293,  /* 06C: addi x5,x5,-1 */
    0xFE029CE3,  /* 070: bne x5,x0,68 <l1> */
    0x00000A13,  /* 074: addi x20,x0,0 */
    0x02000B93,  /* 078: addi x23,x0,32 */
    0x05F00293,  /* 07C: addi x5,x0,95 */
    0x00000A13,  /* 080: addi x20,x0,0 */
    0xFFF28293,  /* 084: addi x5,x5,-1 */
    0xFE029CE3,  /* 088: bne x5,x0,80 <l2> */
    0x00000A13,  /* 08C: addi x20,x0,0 */
    0x00050B13,  /* 090: addi x22,x10,0 */
    0x02B00293,  /* 094: addi x5,x0,43 */
    0x00000A13,  /* 098: addi x20,x0,0 */
    0xFFF28293,  /* 09C: addi x5,x5,-1 */
    0xFE029CE3,  /* 0A0: bne x5,x0,98 <l3> */
    0x00000A13,  /* 0A4: addi x20,x0,0 */
    0x00130313,  /* 0A8: addi x6,x6,1 */
    0x00000A13,  /* 0AC: addi x20,x0,0 */
    0x00F31463,  /* 0B0: bne x6,x15,b8 <keep> */
    0x00000313,  /* 0B4: addi x6,x0,0 */
    0x00000A13,  /* 0B8: addi x20,x0,0 */
    0x00C334B3,  /* 0BC: sltu x9,x6,x12 */
    0xF75FF06F,  /* 0C0: jal x0,34 <line> */
};

static const uint32_t vga_pixel_code[] = {
    0x1F800D37,  /* 000: lui x26,0x1f800 */
    0x000D0C13,  /* 004: addi x24,x26,0 # 1f800000 <word+0x1f7fffe0> */
    0x00000A93,  /* 008: addi x21,x0,0 */
    0x00100D93,  /* 00C: addi x27,x0,1 */
    0x0A000493,  /* 010: addi x9,x0,160 */
    0x00048393,  /* 014: addi x7,x9,0 */
    0x000F0293,  /* 018: addi x5,x30,0 */
    0x00100E93,  /* 01C: addi x29,x0,1 */
    0x00088513,  /* 020: addi x10,x17,0 */
    0x00000A13,  /* 024: addi x20,x0,0 */
    0x01751A93,  /* 028: slli x21,x10,0x17 */
    0x00000A13,  /* 02C: addi x20,x0,0 */
    0x00F51A93,  /* 030: slli x21,x10,0xf */
    0xFFF38393,  /* 034: addi x7,x7,-1 */
    0x00000A13,  /* 038: addi x20,x0,0 */
    0x00751A93,  /* 03C: slli x21,x10,0x7 */
    0x00000A13,  /* 040: addi x20,x0,0 */
    0x00155A93,  /* 044: srli x21,x10,0x1 */
    0xFC039CE3,  /* 048: bne x7,x0,20 <word> */
    0x00000A13,  /* 04C: addi x20,x0,0 */
    0x00000A93,  /* 050: addi x21,x0,0 */
    0x00048393,  /* 054: addi x7,x9,0 */
    0xFC1FF06F,  /* 058: jal x0,18 <line> */
};

// The pixel core for 8 bit colour. A word holds two pixels of 16 bits,
// the first in the top half and the second one bit above the bottom.
static const uint32_t vga_pixel8_code[] = {
    0x1F8C0D37,  /* 000: lui x26,0x1f8c0 */
    0x000D0C13,  /* 004: addi x24,x26,0 # 1f8c0000 <word+0x1f8bffe0> */
    0x00000A93,  /* 008: addi x21,x0,0 */
    0x00100D93,  /* 00C: addi x27,x0,1 */
    0x14000493,  /* 010: addi x9,x0,320 */
    0x00048393,  /* 014: addi x7,x9,0 */
    0x000F0293,  /* 018: addi x5,x30,0 */
    0x00100E93,  /* 01C: addi x29,x0,1 */
    0x00088513,  /* 020: addi x10,x17,0 */
    0x00000A13,  /* 024: addi x20,x0,0 */
    0x00050A93,  /* 028: addi x21,x10,0 */
    0xFFF38393,  /* 02C: addi x7,x7,-1 */
    0x00000A13,  /* 030: addi x20,x0,0 */
    0x00F51A93,  /* 034: slli x21,x10,0xf */
    0xFE0394E3,  /* 038: bne x7,x0,20 <word> */
    0x00000A13,  /* 03C: addi x20,x0,0 */
    0x00000A93,  /* 040: addi x21,x0,0 */
    0x00048393,  /* 044: addi x7,x9,0 */
    0xFC0008E3,  /* 048: beq x0,x0,18 <line> */
};

static const uint32_t vga_feed_code[] = {
    0x00090413,  /* 000: addi x8,x18,0 */
    0x00090493,  /* 004: addi x9,x18,0 */
    0x00040513,  /* 008: addi x10,x8,0 */
    0x00052583,  /* 00C: lw x11,0(x10) */
    0x00058893,  /* 010: addi x17,x11,0 */
    0x00450513,  /* 014: addi x10,x10,4 */
    0xFE951AE3,  /* 018: bne x10,x9,c <loop> */
    0xFEDFF06F,  /* 01C: jal x0,8 <frame> */
};

static const uint32_t vga_ps2_code[] = {
    0x00400393,  /* 000: addi x7,x0,4 */
    0x00800413,  /* 004: addi x8,x0,8 */
    0x00100493,  /* 008: addi x9,x0,1 */
    0x00A49493,  /* 00C: slli x9,x9,0xa */
    0x00000513,  /* 010: addi x10,x0,0 */
    0x00B00593,  /* 014: addi x11,x0,11 */
    0x00010637,  /* 018: lui x12,0x10 */
    0x007AF2B3,  /* 01C: and x5,x21,x7 */
    0x00029863,  /* 020: bne x5,x0,30 <low_arm> */
    0xFFF60613,  /* 024: addi x12,x12,-1 # ffff <zero+0xffa7> */
    0xFE061AE3,  /* 028: bne x12,x0,1c <high> */
    0xFE5FF06F,  /* 02C: jal x0,10 <frame> */
    0x00010637,  /* 030: lui x12,0x10 */
    0x007AF2B3,  /* 034: and x5,x21,x7 */
    0x00028863,  /* 038: beq x5,x0,48 <edge> */
    0xFFF60613,  /* 03C: addi x12,x12,-1 # ffff <zero+0xffa7> */
    0xFE061AE3,  /* 040: bne x12,x0,34 <low> */
    0xFCDFF06F,  /* 044: jal x0,10 <frame> */
    0x008AF333,  /* 048: and x6,x21,x8 */
    0x00155513,  /* 04C: srli x10,x10,0x1 */
    0x00030463,  /* 050: beq x6,x0,58 <zero> */
    0x00956533,  /* 054: or x10,x10,x9 */
    0xFFF58593,  /* 058: addi x11,x11,-1 */
    0xFA059EE3,  /* 05C: bne x11,x0,18 <bit> */
    0x00050993,  /* 060: addi x19,x10,0 */
    0xFADFF06F,  /* 064: jal x0,10 <frame> */
};

// Scan code set 2 to ASCII, plain and shifted.
static const char s_plain[128] = {
    [0x1C] = 'a', [0x32] = 'b', [0x21] = 'c', [0x23] = 'd',
    [0x24] = 'e', [0x2B] = 'f', [0x34] = 'g', [0x33] = 'h',
    [0x43] = 'i', [0x3B] = 'j', [0x42] = 'k', [0x4B] = 'l',
    [0x3A] = 'm', [0x31] = 'n', [0x44] = 'o', [0x4D] = 'p',
    [0x15] = 'q', [0x2D] = 'r', [0x1B] = 's', [0x2C] = 't',
    [0x3C] = 'u', [0x2A] = 'v', [0x1D] = 'w', [0x22] = 'x',
    [0x35] = 'y', [0x1A] = 'z',
    [0x45] = '0', [0x16] = '1', [0x1E] = '2', [0x26] = '3',
    [0x25] = '4', [0x2E] = '5', [0x36] = '6', [0x3D] = '7',
    [0x3E] = '8', [0x46] = '9',
    [0x0E] = '`', [0x4E] = '-', [0x55] = '=', [0x54] = '[',
    [0x5B] = ']', [0x5D] = '\\', [0x4C] = ';', [0x52] = '\'',
    [0x41] = ',', [0x49] = '.', [0x4A] = '/',
    [0x29] = ' ', [0x5A] = '\n', [0x66] = '\b', [0x0D] = '\t',
};

static const char s_shift[128] = {
    [0x45] = ')', [0x16] = '!', [0x1E] = '@', [0x26] = '#',
    [0x25] = '$', [0x2E] = '%', [0x36] = '^', [0x3D] = '&',
    [0x3E] = '*', [0x46] = '(',
    [0x0E] = '~', [0x4E] = '_', [0x55] = '+', [0x54] = '{',
    [0x5B] = '}', [0x5D] = '|', [0x4C] = ':', [0x52] = '"',
    [0x41] = '<', [0x49] = '>', [0x4A] = '?',
};
