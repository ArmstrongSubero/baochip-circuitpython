// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 Armstrong Subero
//
// SPDX-License-Identifier: MIT

// The nvm range and the /saves drive, both in RRAM runtime storage.
// Every write goes through a compare, so untouched pages are skipped.

#include <string.h>

#include "extmod/vfs.h"
#include "extmod/vfs_fat.h"
#include "lib/oofatfs/ff.h"
#include "py/mpstate.h"
#include "py/runtime.h"

#include "supervisor/filesystem.h"
#include "supervisor/rram_user.h"

#include "hardware/rram.h"

#define PAGE            RRAM_PAGE_SIZE
#define BLOCK           FILESYSTEM_BLOCK_SIZE
#define SAVES_BLOCKS    (BAOCHIP_SAVES_SIZE / BLOCK)

_Static_assert(BAOCHIP_NVM_BASE >= BAOCHIP_STORE_END, "nvm starts above the saved drive");
_Static_assert((BAOCHIP_NVM_BASE % PAGE) == 0, "nvm is page aligned");
_Static_assert((BAOCHIP_NVM_SIZE % PAGE) == 0, "nvm is whole pages");
_Static_assert((BAOCHIP_SAVES_BASE % PAGE) == 0, "saves is page aligned");
_Static_assert((BAOCHIP_SAVES_SIZE % BLOCK) == 0, "saves is whole blocks");
_Static_assert(BAOCHIP_SAVES_END <= RRAM_USER_TOP, "saves ends below the security region");

static bool in_user_range(uint32_t addr, uint32_t len) {
    if (len > BAOCHIP_SAVES_END - BAOCHIP_NVM_BASE) {
        return false;
    }
    return addr >= BAOCHIP_NVM_BASE && addr <= BAOCHIP_SAVES_END - len;
}

bool baochip_rram_user_write(uint32_t addr, const uint8_t *data, uint32_t len) {
    if (!in_user_range(addr, len)) {
        return false;
    }
    uint32_t end = addr + len;
    uint32_t page_addr = addr - (addr % PAGE);

    while (page_addr < end) {
        uint8_t page[PAGE];
        memcpy(page, (const void *)(uintptr_t)page_addr, PAGE);

        uint32_t from = page_addr < addr ? addr : page_addr;
        uint32_t to = page_addr + PAGE < end ? page_addr + PAGE : end;
        memcpy(&page[from - page_addr], &data[from - addr], to - from);

        if (memcmp(page, (const void *)(uintptr_t)page_addr, PAGE) != 0) {
            if (rram_write_page(page_addr, page) != 0) {
                return false;
            }
        }
        page_addr += PAGE;
    }
    return true;
}

static fs_user_mount_t saves_mount;
static mp_vfs_mount_t saves_vfs;
static bool saves_ready;
static bool saves_listed;

static mp_uint_t saves_read_blocks(mp_obj_t self_in, uint8_t *dest, uint32_t block, uint32_t count) {
    (void)self_in;
    if (block >= SAVES_BLOCKS || count > SAVES_BLOCKS - block) {
        return 1;
    }
    memcpy(dest, (const void *)(uintptr_t)(BAOCHIP_SAVES_BASE + block * BLOCK), count * BLOCK);
    return 0;
}

static mp_uint_t saves_write_blocks(mp_obj_t self_in, const uint8_t *src, uint32_t block, uint32_t count) {
    (void)self_in;
    if (block >= SAVES_BLOCKS || count > SAVES_BLOCKS - block) {
        return 1;
    }
    return baochip_rram_user_write(BAOCHIP_SAVES_BASE + block * BLOCK, src, count * BLOCK) ? 0 : 1;
}

static bool saves_ioctl(mp_obj_t self_in, size_t cmd, size_t arg, mp_int_t *out_value) {
    (void)self_in;
    (void)arg;
    if (out_value != NULL) {
        *out_value = 0;
    }
    switch (cmd) {
        case MP_BLOCKDEV_IOCTL_INIT:
        case MP_BLOCKDEV_IOCTL_DEINIT:
        case MP_BLOCKDEV_IOCTL_SYNC:
            return true;
        case MP_BLOCKDEV_IOCTL_BLOCK_COUNT:
            *out_value = SAVES_BLOCKS;
            return true;
        case MP_BLOCKDEV_IOCTL_BLOCK_SIZE:
            *out_value = BLOCK;
            return true;
        default:
            return false;
    }
}

static void saves_init_vfs(void) {
    fs_user_mount_t *vfs = &saves_mount;
    memset(vfs, 0, sizeof(*vfs));
    vfs->base.type = &mp_fat_vfs_type;
    vfs->blockdev.flags = MP_BLOCKDEV_FLAG_NATIVE | MP_BLOCKDEV_FLAG_HAVE_IOCTL;
    vfs->blockdev.block_size = BLOCK;
    vfs->fatfs.drv = vfs;
    vfs->fatfs.part = 0;
    vfs->blockdev.readblocks[0] = mp_const_none;
    vfs->blockdev.readblocks[1] = (mp_obj_t)&vfs->blockdev;
    vfs->blockdev.readblocks[2] = (mp_obj_t)saves_read_blocks;
    vfs->blockdev.writeblocks[0] = mp_const_none;
    vfs->blockdev.writeblocks[1] = (mp_obj_t)&vfs->blockdev;
    vfs->blockdev.writeblocks[2] = (mp_obj_t)saves_write_blocks;
    vfs->blockdev.u.ioctl[0] = mp_const_none;
    vfs->blockdev.u.ioctl[1] = (mp_obj_t)&vfs->blockdev;
    vfs->blockdev.u.ioctl[2] = (mp_obj_t)saves_ioctl;
    filesystem_set_concurrent_write_protection((supervisor_vfs_t *)vfs, true);
    filesystem_set_writable_by_usb((supervisor_vfs_t *)vfs, false);
}

// The entry goes at the head of the mount table. CIRCUITPY stays last,
// which is where the supervisor expects the root to be.
static void saves_list(void) {
    if (saves_listed || MP_STATE_VM(vfs_mount_table) == NULL) {
        return;
    }
    saves_vfs.str = "/saves";
    saves_vfs.len = 6;
    saves_vfs.obj = MP_OBJ_FROM_PTR(&saves_mount);
    saves_vfs.next = MP_STATE_VM(vfs_mount_table);
    MP_STATE_VM(vfs_mount_table) = &saves_vfs;
    saves_listed = true;
}

bool baochip_saves_mounted(void) {
    return saves_ready && saves_listed;
}

bool baochip_saves_mount(void) {
    if (baochip_saves_mounted()) {
        return true;
    }
    if (!saves_ready) {
        saves_init_vfs();
        if (f_mount(&saves_mount.fatfs) != FR_OK) {
            return false;
        }
        saves_ready = true;
    }
    saves_list();
    return baochip_saves_mounted();
}

bool baochip_saves_format(void) {
    uint8_t work[FF_MAX_SS];

    if (!saves_ready) {
        saves_init_vfs();
    }
    if (f_mkfs(&saves_mount.fatfs, FM_FAT | FM_SFD, 0, work, sizeof(work)) != FR_OK) {
        return false;
    }
    if (f_mount(&saves_mount.fatfs) != FR_OK) {
        saves_ready = false;
        return false;
    }
    f_setlabel(&saves_mount.fatfs, "SAVES");
    saves_ready = true;
    saves_list();
    return baochip_saves_mounted();
}
