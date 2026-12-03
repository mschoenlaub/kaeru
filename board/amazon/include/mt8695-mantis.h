//
// SPDX-FileCopyrightText: 2026 Manuel Schoenlaub
// SPDX-License-Identifier: AGPL-3.0-or-later
//

#pragma once

#define BOARD_NAME                         "Fire TV Stick 4K (1st Gen)"

#define BOOT_ARG_PTR_ADDR                  0x41E5D904
#define BOOT_ARG_USB_EXTCONN_OFF           0x16C
#define BOOT_ARG_Y_CABLE_OFF               0x16D
#define BOOT_ARG_BOOT_REASON_OFF           0x110

#define UNLOCK_CHECK_FUNC_ADDR             0x41E0D854
#define UNLOCK_CODE_VERIFY_FUNC_ADDR       0x41E01D38

#define FASTBOOT_INIT_PRINTF_CALL_ADDR     0x41E25ACA

#define FB_CMD_FLASH_FUNC_ADDR             0x41E26F10
#define FB_CMD_ERASE_FUNC_ADDR             0x41E27058
#define FB_CMD_REBOOT_FUNC_ADDR            0x41E26070
#define FB_CMD_REBOOT_BOOTLOADER_FUNC_ADDR 0x41E26088

#define FB_REGISTER_GETVAR_ADDR            0x41E25B14
#define FB_REGISTER_FLASH_ADDR             0x41E25B6C
#define FB_REGISTER_ERASE_ADDR             0x41E25B80
#define FB_REGISTER_REBOOT_ADDR            0x41E25BAA
#define FB_REGISTER_REBOOT_BOOTLOADER_ADDR 0x41E25BBE
#define FB_REGISTER_RELOCK_ADDRS           0x41E25C74
#define LK_IDME_REGISTER_CALL_ADDR         0x41E25434

#define VIDEO_SET_CURSOR_FUNC_ADDR         0x41E279C4
#define VIDEO_GET_ROWS_FUNC_ADDR           0x41E27A00
#define VIDEO_ROW_ADDR                     0x41E5D220

#define CMDLINE_GET_FUNC_ADDR              0x41E24698
#define CMDLINE_APPEND_FUNC_ADDR           0x41E246A4
#define CMDLINE_GET_CALL_ADDR              0x41E25376

#define RAM_CONSOLE_BASE                   0x44400000
#define RAM_CONSOLE_SIZE                   0x10000
#define RAM_CONSOLE_SIG                    0x43474244

#define BOOT_HDR_PTR_ADDR                  0x41E5C198
#define BOOT_HDR_READ_SIZE                 0x260
#define BOOTIMG_SIZE_ADDR                  0x41E55464
#define BOOTIMG_STAGE_BASE                 0x45000000
#define BOOT_LINUX_FUNC_ADDR               0x41E2523C
#define BOOT_LINUX_CALL_ADDR               0x41E25392
#define BOOT_LINUX_MACH_TYPE               0x21F7

#define KERNEL_64BIT_FLAG_ADDR             0x41E5C19C
#define KERNEL_64BIT_ALIGN                 0x80000
