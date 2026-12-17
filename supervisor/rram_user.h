// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "supervisor/internal_flash.h"

// Runtime storage above the saved copy of CIRCUITPY.
#define BAOCHIP_NVM_BASE        0x601E1000u
#define BAOCHIP_NVM_SIZE        0x0002E000u
#define BAOCHIP_SAVES_BASE      (BAOCHIP_NVM_BASE + BAOCHIP_NVM_SIZE)
#define BAOCHIP_SAVES_SIZE      0x001CB000u
#define BAOCHIP_SAVES_END       (BAOCHIP_SAVES_BASE + BAOCHIP_SAVES_SIZE)

// Writes len bytes at addr, which must lie inside the nvm or /saves
// range. Only the 32 byte pages that change are written.
bool baochip_rram_user_write(uint32_t addr, const uint8_t *data, uint32_t len);

// Mounts /saves when the range holds a file system. Safe to call again.
bool baochip_saves_mount(void);

// Makes a fresh file system on the /saves range and mounts it.
bool baochip_saves_format(void);

bool baochip_saves_mounted(void);
