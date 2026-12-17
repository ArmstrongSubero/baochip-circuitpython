// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stdint.h>

// Characters typed on a keyboard wired to the board (PS/2 or USB through
// the BIO) wait here until the REPL reads them.
void baochip_key_push(uint8_t ch);
void baochip_key_push_escape(char final);
void baochip_key_clear(void);
