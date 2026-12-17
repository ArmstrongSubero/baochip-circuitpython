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
#include "shared-module/displayio/__init__.h"
#include "shared-module/framebufferio/FramebufferDisplay.h"
#include "common-hal/baovga/Framebuffer.h"

//| """VGA output and a PS/2 keyboard from the Baochip-1x BIO
//|
//| Three BIO cores make 640x480 VGA at 60 Hz and the fourth reads a PS/2
//| keyboard. Hand the framebuffer to `framebufferio.FramebufferDisplay`
//| and the console and `displayio` appear on the monitor::
//|
//|     import baovga, framebufferio
//|
//|     fb = baovga.Framebuffer(640, 480)
//|     display = framebufferio.FramebufferDisplay(fb)
//|
//| The pins are fixed: HSYNC PB4, VSYNC PB5, red PC12 and PC11, green
//| PC10 and PC9, blue PC8 and PC7, keyboard clock PB2 and data PB3. The
//| keyboard lines go through a level converter, never straight to the
//| pins. With ``color_depth=8`` red gains PC3 and green gains PC2 as
//| their lowest bits, for 256 colours. While it runs, `baobio` has no
//| cores to give out.
//|
//| A USB keyboard can take the place of the PS/2 one. Pass its two pins as
//| ``usb_keyboard=(dp, dm)``. See `baousb` for the wiring."""
//|

//| class Framebuffer:
//|     """The VGA picture, 64 or 256 colours"""
//|
//|     def __init__(self, width: int = 640, height: int = 480, *, keyboard: bool = True, color_depth: int = 6, usb_keyboard: Optional[Tuple[microcontroller.Pin, microcontroller.Pin]] = None) -> None:
//|         """Start the VGA signal.
//|
//|         :param int width: 640 or 320
//|         :param int height: 480 with 640, 240 with 320. At 320x240 each
//|           pixel is a 2 by 2 block on the monitor.
//|         :param bool keyboard: read a PS/2 keyboard on PB2 and PB3 and
//|           feed what is typed to the console
//|         :param int color_depth: 6 for 64 colours on six pins, or 8 for
//|           256 colours, which also takes PC2 and PC3
//|         :param tuple usb_keyboard: the D+ and D- pins of a low speed USB
//|           keyboard, read in place of the PS/2 keyboard"""
//|         ...
//|
static mp_obj_t baovga_framebuffer_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *all_args) {
    enum { ARG_width, ARG_height, ARG_keyboard, ARG_color_depth, ARG_usb_keyboard };
    static const mp_arg_t allowed_args[] = {
        { MP_QSTR_width, MP_ARG_INT, {.u_int = 640} },
        { MP_QSTR_height, MP_ARG_INT, {.u_int = 480} },
        { MP_QSTR_keyboard, MP_ARG_KW_ONLY | MP_ARG_BOOL, {.u_bool = true} },
        { MP_QSTR_color_depth, MP_ARG_KW_ONLY | MP_ARG_INT, {.u_int = 6} },
        { MP_QSTR_usb_keyboard, MP_ARG_KW_ONLY | MP_ARG_OBJ, {.u_obj = mp_const_none} },
    };
    mp_arg_val_t args[MP_ARRAY_SIZE(allowed_args)];
    mp_arg_parse_all_kw_array(n_args, n_kw, all_args, MP_ARRAY_SIZE(allowed_args), allowed_args, args);

    if (baochip_vga_active()) {
        mp_raise_RuntimeError(MP_ERROR_TEXT("VGA is already running"));
    }

    const mcu_pin_obj_t *usb_dp = NULL;
    const mcu_pin_obj_t *usb_dm = NULL;
    if (args[ARG_usb_keyboard].u_obj != mp_const_none) {
        size_t count;
        mp_obj_t *items;
        mp_obj_get_array(args[ARG_usb_keyboard].u_obj, &count, &items);
        if (count != 2) {
            mp_raise_ValueError_varg(MP_ERROR_TEXT("%q length must be %d"), MP_QSTR_usb_keyboard, 2);
        }
        usb_dp = validate_obj_is_free_pin(items[0], MP_QSTR_usb_keyboard);
        usb_dm = validate_obj_is_free_pin(items[1], MP_QSTR_usb_keyboard);
    }

    baovga_framebuffer_obj_t *self = displayio_native_init(NULL, &baovga_framebuffer_type, sizeof(*self), MP_OBJ_NULL, false);
    common_hal_baovga_framebuffer_construct(self, args[ARG_width].u_int,
        args[ARG_height].u_int, args[ARG_keyboard].u_bool,
        args[ARG_color_depth].u_int, usb_dp, usb_dm);
    return displayio_register(MP_OBJ_FROM_PTR(self));
}

static baovga_framebuffer_obj_t *native_framebuffer(mp_obj_t obj) {
    return displayio_proxy_native(obj, &baovga_framebuffer_type);
}

static void baovga_protocol_deinit(void *self) {
    common_hal_baovga_framebuffer_deinit(self);
}

static bool baovga_protocol_is_deinited(void *self) {
    return common_hal_baovga_framebuffer_deinited(self);
}

static void check_for_deinit(baovga_framebuffer_obj_t *self) {
    if (common_hal_baovga_framebuffer_deinited(self)) {
        raise_deinited_error();
    }
}

//|     def deinit(self) -> None:
//|         """Stop the VGA signal and the keyboard and give the pins, the
//|         BIO cores and the memory back."""
//|         ...
//|
static mp_obj_t baovga_framebuffer_deinit(mp_obj_t self_in) {
    displayio_bus_deinit_obj(self_in, &baovga_framebuffer_type);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_deinit_obj, baovga_framebuffer_deinit);

static mp_obj_t baovga_framebuffer___del__(mp_obj_t self_in) {
    displayio_bus_finalise(MP_OBJ_TO_PTR(self_in));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer___del___obj, baovga_framebuffer___del__);

//|     width: int
//|     """The width in pixels."""
//|
static mp_obj_t baovga_framebuffer_get_width(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    return MP_OBJ_NEW_SMALL_INT(self->width);
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_width_obj, baovga_framebuffer_get_width);
MP_PROPERTY_GETTER(baovga_framebuffer_width_obj, (mp_obj_t)&baovga_framebuffer_get_width_obj);

//|     height: int
//|     """The height in pixels."""
//|
static mp_obj_t baovga_framebuffer_get_height(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    return MP_OBJ_NEW_SMALL_INT(self->height);
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_height_obj, baovga_framebuffer_get_height);
MP_PROPERTY_GETTER(baovga_framebuffer_height_obj, (mp_obj_t)&baovga_framebuffer_get_height_obj);

//|     color_depth: int
//|     """Bits of colour on the pins, 6 or 8."""
//|
static mp_obj_t baovga_framebuffer_get_color_depth(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    return MP_OBJ_NEW_SMALL_INT(self->depth);
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_color_depth_obj, baovga_framebuffer_get_color_depth);
MP_PROPERTY_GETTER(baovga_framebuffer_color_depth_obj, (mp_obj_t)&baovga_framebuffer_get_color_depth_obj);

//|     bad_frames: int
//|     """Keyboard frames that failed the start, stop or parity check. A
//|     count that climbs means marginal keyboard signals."""
//|
static mp_obj_t baovga_framebuffer_get_bad_frames(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    return mp_obj_new_int_from_uint(common_hal_baovga_framebuffer_get_bad_frames(self));
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_bad_frames_obj, baovga_framebuffer_get_bad_frames);
MP_PROPERTY_GETTER(baovga_framebuffer_bad_frames_obj, (mp_obj_t)&baovga_framebuffer_get_bad_frames_obj);

static mp_obj_t baovga_framebuffer_get_debug(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    uint32_t d[35];
    baochip_ps2_debug(d);
    mp_obj_t items[35];
    for (size_t i = 0; i < 35; i++) {
        items[i] = mp_obj_new_int_from_uint(d[i]);
    }
    return mp_obj_new_tuple(35, items);
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_debug_obj, baovga_framebuffer_get_debug);
MP_PROPERTY_GETTER(baovga_framebuffer_debug_obj, (mp_obj_t)&baovga_framebuffer_get_debug_obj);

//|     traps: int
//|     """One bit per BIO core that has crashed, core 0 in bit 0. 0 when
//|     all is well."""
//|
static mp_obj_t baovga_framebuffer_get_traps(mp_obj_t self_in) {
    baovga_framebuffer_obj_t *self = native_framebuffer(self_in);
    check_for_deinit(self);
    return MP_OBJ_NEW_SMALL_INT(common_hal_baovga_framebuffer_get_traps(self));
}
MP_DEFINE_CONST_FUN_OBJ_1(baovga_framebuffer_get_traps_obj, baovga_framebuffer_get_traps);
MP_PROPERTY_GETTER(baovga_framebuffer_traps_obj, (mp_obj_t)&baovga_framebuffer_get_traps_obj);

static const mp_rom_map_elem_t baovga_framebuffer_locals_dict_table[] = {
    { MP_ROM_QSTR(MP_QSTR_deinit), MP_ROM_PTR(&baovga_framebuffer_deinit_obj) },
    { MP_ROM_QSTR(MP_QSTR___del__), MP_ROM_PTR(&baovga_framebuffer___del___obj) },
    { MP_ROM_QSTR(MP_QSTR_width), MP_ROM_PTR(&baovga_framebuffer_width_obj) },
    { MP_ROM_QSTR(MP_QSTR_height), MP_ROM_PTR(&baovga_framebuffer_height_obj) },
    { MP_ROM_QSTR(MP_QSTR_color_depth), MP_ROM_PTR(&baovga_framebuffer_color_depth_obj) },
    { MP_ROM_QSTR(MP_QSTR_bad_frames), MP_ROM_PTR(&baovga_framebuffer_bad_frames_obj) },
    { MP_ROM_QSTR(MP_QSTR_traps), MP_ROM_PTR(&baovga_framebuffer_traps_obj) },
    { MP_ROM_QSTR(MP_QSTR_debug), MP_ROM_PTR(&baovga_framebuffer_debug_obj) },
};
static MP_DEFINE_CONST_DICT(baovga_framebuffer_locals_dict, baovga_framebuffer_locals_dict_table);

static void baovga_framebuffer_get_bufinfo(mp_obj_t self_in, mp_buffer_info_t *bufinfo) {
    baovga_framebuffer_obj_t *self = MP_OBJ_TO_PTR(self_in);
    bufinfo->buf = self->pixels;
    bufinfo->len = (size_t)self->width * self->height;
    bufinfo->typecode = 'B';
}

static void baovga_framebuffer_swapbuffers(mp_obj_t self_in, uint8_t *dirty_row_bitmask) {
    common_hal_baovga_framebuffer_refresh(MP_OBJ_TO_PTR(self_in), dirty_row_bitmask);
}

static void baovga_framebuffer_deinit_proto(mp_obj_t self_in) {
    common_hal_baovga_framebuffer_deinit(MP_OBJ_TO_PTR(self_in));
}

static int baovga_framebuffer_get_width_proto(mp_obj_t self_in) {
    return ((baovga_framebuffer_obj_t *)MP_OBJ_TO_PTR(self_in))->width;
}

static int baovga_framebuffer_get_height_proto(mp_obj_t self_in) {
    return ((baovga_framebuffer_obj_t *)MP_OBJ_TO_PTR(self_in))->height;
}

static int baovga_framebuffer_get_color_depth_proto(mp_obj_t self_in) {
    return 8;
}

static bool baovga_framebuffer_get_grayscale_proto(mp_obj_t self_in) {
    return false;
}

static int baovga_framebuffer_get_bytes_per_cell_proto(mp_obj_t self_in) {
    return 1;
}

static int baovga_framebuffer_get_native_frames_per_second_proto(mp_obj_t self_in) {
    return 60;
}

static int baovga_framebuffer_get_row_stride_proto(mp_obj_t self_in) {
    return ((baovga_framebuffer_obj_t *)MP_OBJ_TO_PTR(self_in))->width;
}

static const framebuffer_p_t baovga_framebuffer_proto = {
    .displayio = {
        MP_PROTO_IMPLEMENT(MP_QSTR_protocol_framebuffer)
        .deinit = baovga_protocol_deinit,
        .is_deinited = baovga_protocol_is_deinited,
    },
    .get_bufinfo = baovga_framebuffer_get_bufinfo,
    .get_width = baovga_framebuffer_get_width_proto,
    .get_height = baovga_framebuffer_get_height_proto,
    .get_color_depth = baovga_framebuffer_get_color_depth_proto,
    .get_grayscale = baovga_framebuffer_get_grayscale_proto,
    .get_row_stride = baovga_framebuffer_get_row_stride_proto,
    .get_bytes_per_cell = baovga_framebuffer_get_bytes_per_cell_proto,
    .get_native_frames_per_second = baovga_framebuffer_get_native_frames_per_second_proto,
    .swapbuffers = baovga_framebuffer_swapbuffers,
    .deinit = baovga_framebuffer_deinit_proto,
};

MP_DEFINE_CONST_OBJ_TYPE(
    baovga_framebuffer_type,
    MP_QSTR_Framebuffer,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    locals_dict, &baovga_framebuffer_locals_dict,
    make_new, baovga_framebuffer_make_new,
    unary_op, displayio_unary_op,
    protocol, &baovga_framebuffer_proto
    );

static const mp_rom_map_elem_t baovga_module_globals_table[] = {
    { MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_baovga) },
    { MP_ROM_QSTR(MP_QSTR_Framebuffer), MP_ROM_PTR(&baovga_framebuffer_type) },
};
static MP_DEFINE_CONST_DICT(baovga_module_globals, baovga_module_globals_table);

const mp_obj_module_t baovga_module = {
    .base = { &mp_type_module },
    .globals = (mp_obj_dict_t *)&baovga_module_globals,
};

MP_REGISTER_MODULE(MP_QSTR_baovga, baovga_module);
