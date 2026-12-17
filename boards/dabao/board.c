// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#include "supervisor/board.h"
#include "supervisor/rram_user.h"

// The file system is up by now, so /saves can join the mount table.
void board_init(void) {
    baochip_saves_mount();
}
