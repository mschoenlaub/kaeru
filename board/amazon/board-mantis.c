//
// SPDX-FileCopyrightText: 2026 Manuel Schoenlaub
// SPDX-License-Identifier: AGPL-3.0-or-later
//

#include <board_ops.h>

#define BOARD_NAME "Fire TV Stick 4K (1st Gen)"

#define BOOT_ARG_PTR             0x41E5D904
#define BOOT_ARG_USB_EXTCONN_OFF 0x16C
#define BOOT_ARG_Y_CABLE_OFF     0x16D

#define RAM_CONSOLE_BASE 0x44400000
#define RAM_CONSOLE_SIZE 0x10000
#define RAM_CONSOLE_SIG  0x43474244

enum mode_reason {
    MODE_REASON_NONE = 0,
    MODE_REASON_MISC = 1,
    MODE_REASON_FACTORY = 2,
    MODE_REASON_Y_CABLE = 3,
};

static struct {
    enum mode_reason reason;
    bool unlocked_critical;
    int banner_row;
} gd;

static const char *modereason2str(enum mode_reason reason) {
    switch (reason) {
        case MODE_REASON_NONE:    return "None";
        case MODE_REASON_MISC:    return "BCB";
        case MODE_REASON_FACTORY: return "Factory";
        case MODE_REASON_Y_CABLE: return "Y-cable";
        default:                  return NULL;
    }
}

static inline void cmdline_append(const char *arg) {
    ((void (*)(const char *))(0x41E246A4 | 1))(arg);
}

static inline char *get_cmdline(void) {
    return ((char *(*)(void))(0x41E24698 | 1))();
}

static inline void cmd_flash(const char *arg, void *data, unsigned sz) {
    ((void (*)(const char *, void *, unsigned))(0x41E26F10 | 1))(arg, data, sz);
}

static inline void cmd_erase(const char *arg, void *data, unsigned sz) {
    ((void (*)(const char *, void *, unsigned))(0x41E27058 | 1))(arg, data, sz);
}

static inline void cmd_reboot(const char *arg, void *data, unsigned sz) {
    ((void (*)(const char *, void *, unsigned))(0x41E26070 | 1))(arg, data, sz);
}

static inline void cmd_reboot_bootloader(const char *arg, void *data, unsigned sz) {
    ((void (*)(const char *, void *, unsigned))(0x41E26088 | 1))(arg, data, sz);
}

static inline void arch_disable_ints(void) {
    ((void (*)(void))(0x41E2334C | 1))();
}

static inline void arch_disable_cache(uint32_t flags) {
    ((void (*)(uint32_t))(0x41E230FC | 1))(flags);
}

static inline void platform_uninit(void) {
    ((void (*)(void))(0x41E0EA6C | 1))();
}

static inline void video_set_cursor(int row, int col) {
    ((void (*)(int, int))(0x41E279C4 | 1))(row, col);
}

static inline int video_get_rows(void) {
    return ((int (*)(void))(0x41E27A00 | 1))();
}

static const struct {
    char name[12];
    uint32_t base;
    uint32_t size;
} mem_regions[] = {
    { "ramconsole", RAM_CONSOLE_BASE, RAM_CONSOLE_SIZE },
};

bool mem_region_find(const char *name, uint32_t *base, uint32_t *size) {
    for (uint32_t i = 0; i < ARRAY_SIZE(mem_regions); i++) {
        if (strcmp(name, mem_regions[i].name) == 0) {
            *base = mem_regions[i].base;
            *size = mem_regions[i].size;
            return true;
        }
    }
    return false;
}

static int cmdline_hook(void) {
    char *cl = get_cmdline();
    if (!cl)
        return 0;

    for (char *p = strstr(cl, "androidboot.veritymode="); p;
         p = strstr(p, "androidboot.veritymode=")) {
        while (*p && *p != ' ')
            *p++ = ' ';
    }

    char *r = cl;
    char *w = cl;
    while (*r) {
        if (*r == ' ' && (w == cl || w[-1] == ' ')) {
            r++;
            continue;
        }
        *w++ = *r++;
    }
    while (w > cl && w[-1] == ' ')
        w--;
    *w = '\0';

    cmdline_append("androidboot.veritymode=disabled");
    return 1;
}

static void blank_string(char *s, const char *name) {
    if (!s) {
        printf("Could not find the %s string\n", name);
        return;
    }

    printf("Found the %s string at 0x%08X\n", name, (uint32_t)(uintptr_t)s);
    WRITE8(s, '\0');
}

static bool is_partition_protected(const char* partition) {
    if (strcasecmp(partition, "boot0") == 0 ||
        strcasecmp(partition, "preloader") == 0 ||
        strcasecmp(partition, "singlebootloader") == 0)
        return !gd.unlocked_critical;

    return false;
}

static void critical_op_fail(const char *msg) {
    fastboot_info("");
    fastboot_info(msg);
    fastboot_info("This may BRICK your device with NO WAY TO RECOVER!");
    fastboot_info("You may allow this if you know what you're doing with:");
    fastboot_info("'fastboot flashing unlock_critical'");
    fastboot_info("You will be on your own from then on.");
    fastboot_fail("Partition is protected");
}

static void cmd_flash_wrapper(const char *arg, void *data, unsigned sz) {
    const char *part = skip_spaces(arg);

    if (is_partition_protected(part)) {
        critical_op_fail("You are attempting to flash to a critical partition.");
        return;
    }

    cmd_flash(arg, data, sz);
}

static void cmd_erase_wrapper(const char *arg, void *data, unsigned sz) {
    const char *part = skip_spaces(arg);

    if (is_partition_protected(part)) {
        critical_op_fail("You are attempting to erase a critical partition.");
        return;
    }

    cmd_erase(arg, data, sz);
}

static void __attribute__((noreturn)) boot_linux_32(uint32_t entry, uint32_t tags) {
    arch_disable_ints();
    platform_uninit();
    arch_disable_cache(3);

    register uint32_t r0 __asm__("r0") = 0;
    register uint32_t r1 __asm__("r1") = ~(uint32_t)0;
    register uint32_t r2 __asm__("r2") = tags;
    register uint32_t ip __asm__("ip") = entry;
    __asm__ volatile("bx ip" : : "r"(r0), "r"(r1), "r"(r2), "r"(ip));
    __builtin_unreachable();
}

static void cmd_boot(const char *arg, void *data, unsigned sz) {
    const boot_img_hdr *hdr = data;

    if (!data || sz < sizeof(*hdr)) {
        fastboot_fail("No boot image was downloaded");
        return;
    }

    if (memcmp(hdr->magic, BOOTIMG_MAGIC, BOOTIMG_MAGIC_SZ) != 0) {
        fastboot_fail("Not a boot image");
        return;
    }

    uint32_t page = hdr->page_size;
    if (!page || (page & (page - 1))) {
        fastboot_fail("Boot image has a bogus page size");
        return;
    }

    uint32_t kernel_pages = ((hdr->kernel_size + page - 1) / page) * page;
    uint32_t ramdisk_pages = ((hdr->ramdisk_size + page - 1) / page) * page;

    if ((uint64_t)page + kernel_pages + ramdisk_pages > sz) {
        fastboot_fail("Boot image is shorter than its header claims");
        return;
    }

    uint32_t kernel_base = hdr->kernel_addr;
    uint32_t tags_addr = hdr->tags_addr;

    printf("boot: %u byte kernel @ 0x%08X, %u byte ramdisk @ 0x%08X\n",
           hdr->kernel_size, kernel_base,
           hdr->ramdisk_size, hdr->ramdisk_addr);

    memcpy((void *)(uintptr_t)kernel_base,
           (const uint8_t *)data + page, hdr->kernel_size);

    if (hdr->ramdisk_size)
        memcpy((void *)(uintptr_t)hdr->ramdisk_addr,
               (const uint8_t *)data + page + kernel_pages,
               hdr->ramdisk_size);

    fastboot_okay("");

    video_set_cursor(gd.banner_row, 0);
    video_printf(" => Booting downloaded image (%u bytes)...\n", sz);

    boot_linux_32(kernel_base, tags_addr);
}

static void cmd_oem_dmesg(const char *arg, void *data, unsigned sz) {
    char line[FASTBOOT_INFO_MAX + 1];
    uint32_t sig = READ32(RAM_CONSOLE_BASE);

    uint32_t buf_base;
    uint32_t buf_len;

    if (sig == RAM_CONSOLE_SIG) {
        uint32_t off = READ32(RAM_CONSOLE_BASE + 0x24);
        uint32_t sz_con = READ32(RAM_CONSOLE_BASE + 0x28);

        if (off < RAM_CONSOLE_SIZE && sz_con &&
            sz_con <= RAM_CONSOLE_SIZE - off) {
            buf_base = RAM_CONSOLE_BASE + off;
            buf_len = sz_con;
        } else {
            buf_base = RAM_CONSOLE_BASE + 0x100;
            buf_len = RAM_CONSOLE_SIZE - 0x100;
        }
        npf_snprintf(line, sizeof(line), "sig=DBGC, console @+0x%X (%u bytes)",
                     (unsigned)(buf_base - RAM_CONSOLE_BASE), buf_len);
    } else {
        buf_base = RAM_CONSOLE_BASE;
        buf_len = RAM_CONSOLE_SIZE;
        npf_snprintf(line, sizeof(line),
                     "no sig (0x%08X), raw dump %u bytes", sig, buf_len);
    }
    fastboot_info(line);

    const char *p = (const char *)(uintptr_t)buf_base;
    uint32_t col = 0;

    for (uint32_t i = 0; i < buf_len; i++) {
        char c = p[i];

        if (c == '\n' || col == FASTBOOT_INFO_MAX) {
            line[col] = '\0';
            fastboot_info(line);
            col = 0;
            if (c == '\n')
                continue;
        }

        line[col++] = (c >= 0x20 && c < 0x7F) ? c : (c == '\r' ? ' ' : '.');
    }

    if (col) {
        line[col] = '\0';
        fastboot_info(line);
    }

    fastboot_okay("");
}

FASTBOOT_CMD(dmesg, "oem dmesg", cmd_oem_dmesg, 1);

static void cmd_kaeru_version(const char *arg, void *data, unsigned sz) {
    video_set_cursor(video_get_rows() / 12, 0);
    cmd_version(arg, data, sz);
}

static void cmd_unlock_critical(const char *arg, void *data, unsigned sz) {
    gd.unlocked_critical = true;
    fastboot_okay("");
}

static void cmd_lock_critical(const char *arg, void *data, unsigned sz) {
    gd.unlocked_critical = false;
    fastboot_okay("");
}

static void cmd_reboot_wrapper(const char *arg, void *data, unsigned sz) {
    cmd_reboot_write_message(arg);

    if (!strcmp(arg, "-bootloader"))
        cmd_reboot_bootloader("", data, sz);
    else
        cmd_reboot("", data, sz);
}

static void fastboot_init_hook(const char *arg) {
    gd.banner_row = (int)READ32(0x41E5D220);
    video_printf(" => HACKED FASTBOOT mode\n");
    fastboot_publish("boot-reason", modereason2str(gd.reason));

    fastboot_register("flash:", cmd_flash_wrapper, 1);
    fastboot_register("erase:", cmd_erase_wrapper, 1);
    fastboot_register("reboot", cmd_reboot_wrapper, 1);
    fastboot_register("boot", cmd_boot, 1);
    fastboot_register("flashing unlock_critical", cmd_unlock_critical, 1);
    fastboot_register("flashing lock_critical", cmd_lock_critical, 1);
    fastboot_register("oem kaeru-version", cmd_kaeru_version, 1);
}

static bool is_y_cable(void) {
    uint32_t barg = READ32(BOOT_ARG_PTR);
    if (!barg)
        return false;

    return READ8(barg + BOOT_ARG_Y_CABLE_OFF) == 1;
}

static void boot_mode_select(void) {
    bootmode_t bootmode = get_bootmode();
    if (bootmode == BOOTMODE_FACTORY) {
        set_bootmode(BOOTMODE_FASTBOOT);
        gd.reason = MODE_REASON_FACTORY;
        return;
    } else if (bootmode == BOOTMODE_ATEFACT) {
        set_bootmode(BOOTMODE_RECOVERY);
        gd.reason = MODE_REASON_FACTORY;
        return;
    }

    read_and_set_bootmode_from_message();
    if (get_bootmode() != BOOTMODE_NORMAL) {
        gd.reason = MODE_REASON_MISC;
        return;
    }

    if (take_boot_system_request()) {
        printf("misc asked for a system boot, ignoring OTG\n");
        return;
    }

    if (is_y_cable()) {
        printf("OTG detected, booting into recovery\n");
        set_bootmode(BOOTMODE_RECOVERY);
        gd.reason = MODE_REASON_Y_CABLE;
    }
}

void board_early_init(void) {
    printf("Entering early init for %s\n", BOARD_NAME);

    memset(&gd, 0, sizeof(gd));

    // Amazon gates every unlock check through two predicates:
    //   sub_41E0D854: reads IDME unlock flag byte, returns 1 if set
    //   sub_41E01D38: validates IDME unlock_code blob, returns 0 if valid
    // Forcing both gives unrestricted fastboot access.
    FORCE_RETURN(0x41E0D854, 1);
    FORCE_RETURN(0x41E01D38, 0);

    blank_string(SEARCH_STRING(" => FASTBOOT mode...\n"), "fastboot mode");

    // The stock verity handler (sub_41E266B8) appends veritymode=eio on
    // unlocked devices. Redirect its call site to our hook which strips
    // the existing veritymode arg and appends disabled instead.
    PATCH_CALL(0x41E25368, &cmdline_hook, TARGET_THUMB);

    // Redirect the dprintf("fastboot_init()") call at the start of
    // aboot_init to our hook so we can register custom commands and
    // print our own banner before stock registrations run.
    PATCH_CALL(0x41E25ACA, &fastboot_init_hook, TARGET_THUMB);

    // NOP stock command registrations that we replace above.
    NOP(0x41E25B6C, 2);  // flash:
    NOP(0x41E25B80, 2);  // erase:
    NOP(0x41E25BAA, 2);  // reboot
    NOP(0x41E25BBE, 2);  // reboot-bootloader
    NOP(0x41E25B14, 2);  // getvar:
    NOP(0x41E25C74, 2);  // oem relock
}

void board_late_init(void) {
    printf("Entering late init for %s\n", BOARD_NAME);

    boot_mode_select();
    printf("Boot mode reason: %s\n", modereason2str(gd.reason));

    bootmode_t mode = get_bootmode();
    if (mode != BOOTMODE_NORMAL && mode != BOOTMODE_FASTBOOT
        && !is_unknown_mode(mode)) {
        show_bootmode(mode);
    }
}
