// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

// A low speed USB keyboard on two pins, bit banged by BIO core 3 through
// the SDK's bio_usbh driver. The keyboard is found, enumerated and polled
// from the background task, and what is typed goes to the REPL.

#include <string.h>

#include "py/runtime.h"
#include "shared-bindings/microcontroller/__init__.h"
#include "shared-bindings/microcontroller/Pin.h"
#include "supervisor/shared/tick.h"

#include "common-hal/baobio/Core.h"
#include "common-hal/baousb/Keyboard.h"
#include "supervisor/keys.h"

#if BAOCHIP_VGA
#include "common-hal/baovga/Framebuffer.h"
#endif

#include "bao.h"
#include "hardware/gpio.h"
#include "hardware/bio.h"
#include "hardware/bio_usbh.h"

#define LOOK_MS         250u    // how often to look for a keyboard
#define QUIET_LIMIT     5u      // unanswered polls before it counts as gone
#define REPEAT_DELAY_MS 500u
#define REPEAT_RATE_MS  40u

#define KEY_CAPS        57u
#define MOD_CTRL        0x11u
#define MOD_SHIFT       0x22u

typedef enum {
    KBD_OFF,
    KBD_LOOKING,
    KBD_READY,
} kbd_state_t;

static kbd_state_t state;
static bool with_vga;
static bool busy;
static const mcu_pin_obj_t *pin_dp;
static const mcu_pin_obj_t *pin_dm;

static bio_usbh_kbd_t dev;
static bool pending;
static uint64_t pending_since;
static uint64_t next_ms;
static uint32_t quiet;

static uint8_t last[8];
static uint8_t repeat_key;
static uint8_t repeat_mods;
static uint64_t repeat_at;
static bool caps;
static bool leds_dirty;

static uint32_t attaches;
static uint32_t reports;
static uint32_t failures;
static int32_t last_error;

// Usage 4 to 56 of the keyboard page, plain and with shift.
static const char plain[] =
    "abcdefghijklmnopqrstuvwxyz1234567890\n\x1b\b\t -=[]\\#;'`,./";
static const char shifted[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\n\x1b\b\t _+{}|~:\"~<>?";

void bio_usbh_delay_us(uint32_t us) {
    common_hal_mcu_delay_us(us);
}

static uint32_t bio_pin(const mcu_pin_obj_t *pin) {
    return (pin->port - GPIO_PORT_B) * 16u + pin->number;
}

static void type_key(uint8_t usage, uint8_t mods) {
    switch (usage) {
        case 79:
            baochip_key_push_escape('C');
            return;
        case 80:
            baochip_key_push_escape('D');
            return;
        case 81:
            baochip_key_push_escape('B');
            return;
        case 82:
            baochip_key_push_escape('A');
            return;
        case 74:
            baochip_key_push_escape('H');
            return;
        case 77:
            baochip_key_push_escape('F');
            return;
        case 76:
            baochip_key_push(0x1B);
            baochip_key_push('[');
            baochip_key_push('3');
            baochip_key_push('~');
            return;
        case 88:
            baochip_key_push('\n');
            return;
        default:
            break;
    }
    if (usage < 4 || usage > 56) {
        return;
    }
    bool shift = (mods & MOD_SHIFT) != 0;
    bool letter = usage <= 29;
    if (letter && caps) {
        shift = !shift;
    }
    char ch = shift ? shifted[usage - 4] : plain[usage - 4];
    if ((mods & MOD_CTRL) && letter) {
        ch = (char)(usage - 3);
    }
    baochip_key_push((uint8_t)ch);
}

static bool held(const uint8_t *report, uint8_t usage) {
    for (int i = 2; i < 8; i++) {
        if (report[i] == usage) {
            return true;
        }
    }
    return false;
}

static void take_report(const uint8_t *report) {
    if (report[2] == 1) {
        return;     // too many keys down
    }
    for (int i = 2; i < 8; i++) {
        uint8_t usage = report[i];
        if (usage == 0 || held(last, usage)) {
            continue;
        }
        if (usage == KEY_CAPS) {
            caps = !caps;
            leds_dirty = true;
            continue;
        }
        type_key(usage, report[0]);
        repeat_key = usage;
        repeat_mods = report[0];
        repeat_at = supervisor_ticks_ms64() + REPEAT_DELAY_MS;
    }
    if (repeat_key != 0 && !held(report, repeat_key)) {
        repeat_key = 0;
    }
    memcpy(last, report, 8);
    reports++;
}

static void lost(int32_t why) {
    bio_usbh_keepalive(0);
    state = KBD_LOOKING;
    pending = false;
    repeat_key = 0;
    last_error = why;
    next_ms = supervisor_ticks_ms64() + LOOK_MS;
}

static void look(uint64_t now) {
    if (now < next_ms) {
        return;
    }
    next_ms = now + LOOK_MS;
    if (bio_usbh_line_state() != BIO_USBH_LINE_LOW) {
        return;
    }
    int r = bio_usbh_kbd_attach(&dev);
    if (r != 0) {
        bio_usbh_keepalive(0);
        failures++;
        last_error = r;
        return;
    }
    state = KBD_READY;
    pending = false;
    quiet = 0;
    repeat_key = 0;
    caps = false;
    leds_dirty = false;
    memset(last, 0, sizeof(last));
    attaches++;
    next_ms = supervisor_ticks_ms64() + dev.interval;
}

static void serve(uint64_t now) {
    if (pending) {
        if (!bio_usbh_in_ready()) {
            if (now - pending_since > 50u) {
                lost(BIO_USBH_E_CORE);
            }
            return;
        }
        uint8_t report[8] = {0};
        int nak = 0;
        int n = bio_usbh_in_finish(&dev.toggle, report, 8, &nak);
        pending = false;
        next_ms = now + (dev.interval < 4u ? 4u : dev.interval);
        if (n == BIO_USBH_E_TIMEOUT) {
            if (++quiet >= QUIET_LIMIT) {
                lost(n);
            }
            return;
        }
        quiet = 0;
        if (n < 0) {
            failures++;
            last_error = n;
            return;
        }
        if (!nak && n >= 3) {
            take_report(report);
        }
        return;
    }
    if (repeat_key != 0 && now >= repeat_at) {
        type_key(repeat_key, repeat_mods);
        repeat_at = now + REPEAT_RATE_MS;
    }
    if (leds_dirty) {
        leds_dirty = false;
        (void)bio_usbh_kbd_set_leds(&dev, caps ? 2u : 0u);
        return;
    }
    if (now >= next_ms) {
        if (bio_usbh_in_start(dev.addr, dev.ep) == 0) {
            pending = true;
            pending_since = now;
        }
    }
}

void baochip_usbkbd_poll(void) {
    if (state == KBD_OFF || busy) {
        return;
    }
    busy = true;
    uint64_t now = supervisor_ticks_ms64();
    if (state == KBD_LOOKING) {
        look(now);
    } else {
        serve(now);
    }
    busy = false;
}

bool baochip_usbkbd_active(void) {
    return state != KBD_OFF;
}

static void begin(void) {
    state = KBD_LOOKING;
    pending = false;
    busy = false;
    next_ms = 0;
    attaches = 0;
    reports = 0;
    failures = 0;
    last_error = 0;
    memset(last, 0, sizeof(last));
    memset(&dev, 0, sizeof(dev));
}

bool baochip_usbkbd_prepare(const mcu_pin_obj_t *dp, const mcu_pin_obj_t *dm) {
    if (bio_usbh_load(bio_pin(dp), bio_pin(dm)) != 0) {
        return false;
    }
    pin_dp = dp;
    pin_dm = dm;
    with_vga = true;
    return true;
}

void baochip_usbkbd_started(void) {
    bio_usbh_started();
    begin();
}

void baochip_usbkbd_release(void) {
    if (state == KBD_OFF) {
        return;
    }
    bio_usbh_keepalive(0);
    bio_usbh_stopped();
    state = KBD_OFF;
    with_vga = false;
}

// Called when the BIO block is reset under the keyboard.
void baochip_usbkbd_reset(void) {
    if (state == KBD_OFF || with_vga) {
        return;
    }
    bio_usbh_keepalive(0);
    bio_usbh_stopped();
    bio_unmap_pin(bio_pin(pin_dp));
    bio_unmap_pin(bio_pin(pin_dm));
    state = KBD_OFF;
}

void common_hal_baousb_keyboard_construct(baousb_keyboard_obj_t *self,
    const mcu_pin_obj_t *dp, const mcu_pin_obj_t *dm) {
    if (state != KBD_OFF) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("USB keyboard is already running"));
    }
    #if BAOCHIP_VGA
    if (baochip_vga_active()) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("VGA has the BIO cores"));
    }
    #endif
    if (dp == dm ||
        (dp->port != GPIO_PORT_B && dp->port != GPIO_PORT_C) ||
        (dm->port != GPIO_PORT_B && dm->port != GPIO_PORT_C)) {
        raise_ValueError_invalid_pin();
    }
    if (baochip_bio_cores_in_use() != 0) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("Free the BIO cores first"));
    }
    if (!baochip_bio_start()) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("BIO did not start"));
    }
    claim_pin(dp);
    claim_pin(dm);
    if (bio_usbh_init(bio_pin(dp), bio_pin(dm)) != 0) {
        reset_pin_number(dp->port * 16u + dp->number);
        reset_pin_number(dm->port * 16u + dm->number);
        mp_raise_RuntimeError(MP_ERROR_TEXT("BIO did not start"));
    }
    pin_dp = dp;
    pin_dm = dm;
    with_vga = false;
    begin();
    self->open = true;
}

bool common_hal_baousb_keyboard_deinited(baousb_keyboard_obj_t *self) {
    return !self->open;
}

void common_hal_baousb_keyboard_deinit(baousb_keyboard_obj_t *self) {
    if (!self->open) {
        return;
    }
    self->open = false;
    if (state == KBD_OFF || with_vga) {
        return;
    }
    bio_usbh_keepalive(0);
    bio_usbh_stop();
    reset_pin_number(pin_dp->port * 16u + pin_dp->number);
    reset_pin_number(pin_dm->port * 16u + pin_dm->number);
    state = KBD_OFF;
}

bool common_hal_baousb_connected(void) {
    return state == KBD_READY;
}

void common_hal_baousb_report(uint8_t report[8]) {
    memcpy(report, last, 8);
}

void common_hal_baousb_stats(uint32_t out[10]) {
    const bio_usbh_stats_t *s = bio_usbh_stats();
    out[0] = attaches;
    out[1] = reports;
    out[2] = failures;
    out[3] = (uint32_t)last_error;
    out[4] = s->transactions;
    out[5] = s->timeouts;
    out[6] = s->naks;
    out[7] = s->crc_errors;
    out[8] = s->bad_packets;
    out[9] = s->retries;
}
