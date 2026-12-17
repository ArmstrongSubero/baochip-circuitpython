// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

#include "py/obj.h"
#include "py/objproperty.h"
#include "py/runtime.h"

#include "shared-bindings/microcontroller/Pin.h"
#include "shared-bindings/util.h"
#include "common-hal/baousb/Keyboard.h"

//| """A USB keyboard on two pins of the Dabao
//|
//| One BIO core bit bangs a low speed USB host port. A keyboard plugged
//| into it is found and set up in the background, and what is typed goes to
//| the REPL, the same as a PS/2 keyboard on `baovga`.
//|
//| Wiring: D+ and D- to two pins through 27 ohm each, a 15 k resistor from
//| each line to ground, 5 V and ground to the socket. Low speed devices
//| only, which covers most keyboards."""
//|
//| class Keyboard:
//|     """The USB host port, with a keyboard on it"""
//|
//|     def __init__(self, dp: microcontroller.Pin, dm: microcontroller.Pin) -> None:
//|         """Start the port on BIO core 3. ``dp`` and ``dm`` are the D+ and
//|         D- pins, on port B or C. No other BIO core may be in use. To have
//|         the keyboard next to a VGA screen, pass the pins to
//|         `baovga.Framebuffer` as ``usb_keyboard`` instead."""
//|         ...
//|
static mp_obj_t baousb_keyboard_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *all_args) {
    enum { ARG_dp, ARG_dm };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_dp, MP_ARG_REQUIRED | MP_ARG_OBJ },
        { MP_QSTR_dm, MP_ARG_REQUIRED | MP_ARG_OBJ },
    };
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    const mcu_pin_obj_t *dp = validate_obj_is_free_pin(args[ARG_dp].u_obj, MP_QSTR_dp);
    const mcu_pin_obj_t *dm = validate_obj_is_free_pin(args[ARG_dm].u_obj, MP_QSTR_dm);

    baousb_keyboard_obj_t *self = mp_obj_malloc_with_finaliser(baousb_keyboard_obj_t, &baousb_keyboard_type);
    self->open = false;
    common_hal_baousb_keyboard_construct(self, dp, dm);
    return MP_OBJ_FROM_PTR(self);
}

//|     def deinit(self) -> None:
//|         """Stop the port and free the pins and the core."""
//|         ...
//|
static mp_obj_t baousb_keyboard_deinit(mp_obj_t self_in) {
    common_hal_baousb_keyboard_deinit(MP_OBJ_TO_PTR(self_in));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(baousb_keyboard_deinit_obj, baousb_keyboard_deinit);

static const mp_rom_map_elem_t baousb_keyboard_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&baousb_keyboard_deinit_obj) },
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&baousb_keyboard_deinit_obj) },
};
static MP_DEFINE_CONST_DICT(baousb_keyboard_locals_dict, baousb_keyboard_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    baousb_keyboard_type,
    MP_QSTR_Keyboard,
    MP_TYPE_FLAG_NONE,
    locals_dict, &baousb_keyboard_locals_dict,
    make_new, baousb_keyboard_make_new
    );

//| def connected() -> bool:
//|     """True when a keyboard is plugged in and set up."""
//|     ...
//|
static mp_obj_t baousb_connected(void) {
    return mp_obj_new_bool(common_hal_baousb_connected());
}
static MP_DEFINE_CONST_FUN_OBJ_0(baousb_connected_obj, baousb_connected);

//| def report() -> bytes:
//|     """The last 8 byte report from the keyboard: modifier keys in byte 0,
//|     up to six keys held in bytes 2 to 7."""
//|     ...
//|
static mp_obj_t baousb_report(void) {
    uint8_t report[8];
    common_hal_baousb_report(report);
    return mp_obj_new_bytes(report, 8);
}
static MP_DEFINE_CONST_FUN_OBJ_0(baousb_report_obj, baousb_report);

//| def stats() -> tuple:
//|     """Counts for checking the link: ``(times set up, reports, failures,
//|     last error, transactions, no answer, naks, crc errors, bad packets,
//|     retries)``."""
//|     ...
//|
static mp_obj_t baousb_stats(void) {
    uint32_t s[10];
    mp_obj_t items[10];
    common_hal_baousb_stats(s);
    for (size_t i = 0; i < 10; i++) {
        items[i] = i == 3 ? mp_obj_new_int((int32_t)s[i]) : mp_obj_new_int_from_uint(s[i]);
    }
    return mp_obj_new_tuple(10, items);
}
static MP_DEFINE_CONST_FUN_OBJ_0(baousb_stats_obj, baousb_stats);

static const mp_rom_map_elem_t baousb_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_baousb) },
    { MP_ROM_QSTR(MP_QSTR_Keyboard), MP_ROM_PTR(&baousb_keyboard_type) },
    { MP_ROM_QSTR(MP_QSTR_connected), MP_ROM_PTR(&baousb_connected_obj) },
    { MP_ROM_QSTR(MP_QSTR_report), MP_ROM_PTR(&baousb_report_obj) },
    { MP_ROM_QSTR(MP_QSTR_stats), MP_ROM_PTR(&baousb_stats_obj) },
};
static MP_DEFINE_CONST_DICT(baousb_module_globals, baousb_module_globals_table);

const mp_obj_module_t baousb_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&baousb_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_baousb, baousb_module);
