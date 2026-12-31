//
// Created by cpasjuste on 28/01/2020.
//

#include "uthash/utlist.h"
#include "retrodream.h"
#include "drawing.h"
#include "utility.h"
#include "retrolog.h"
#include "biosboot.h"
#include "devices.h"
#include "elf.h"

#define G1_ATA_ALT_STATUS_REG   (*(vuint8 *) 0xa05f7018)
#define G1_ATA_DEVICE_REG       (*(vuint8 *) 0xa05f7098)
#define G1_ATA_STATUS_REG       (*(vuint8 *) 0xa05f709c)
#define G1_SYSTEM_MODE_REG      (*(vuint32 *) 0xa05f74b0)

KOS_INIT_FLAGS(INIT_DEFAULT);
extern uint8 romdisk[];
KOS_INIT_ROMDISK(romdisk);

// select the gd-rom drive on the g1 bus. do not wait for it: the console may not have one
void select_gdrom() {
    G1_ATA_DEVICE_REG = 0;
    for (int i = 0; i < 5; i++) {
        // 400ns
        (void) G1_ATA_ALT_STATUS_REG;
    }
}

// the hard drive may still be selected after a soft reboot. kos doesn't select the gd-rom drive before using the
// bios functions, which can then wait forever. called before the bss is cleared: only use registers
static void early_init() {
    // retail consoles only
    if (((G1_SYSTEM_MODE_REG >> 4) & 0x0f) != 0) {
        return;
    }
    // wait for the end of the last transfer (BSY | DRQ), with a limit
    for (int i = 0; i < 0x100000 && (G1_ATA_ALT_STATUS_REG & 0x88); i++) {}
    // clear the drive interrupt
    (void) G1_ATA_STATUS_REG;
    select_gdrom();
}

KOS_INIT_EARLY(early_init);

// kos devices to hide in the root directory
static int is_hidden_device(const char *name) {
    static const char *devices[] = {"pty", "ram", "pc", "cd", "dev"};
    for (size_t i = 0; i < sizeof(devices) / sizeof(devices[0]); i++) {
        if (strncmp(name, devices[i], strlen(devices[i])) == 0) {
            return 1;
        }
    }
    return strcmp(name, "vmu") == 0 && maple_enum_type(0, MAPLE_FUNC_MEMCARD) == NULL;
}

static int has_extension(const char *name, const char *ext) {
    const char *pos = strrchr(name, '.');
    return pos != NULL && strcasecmp(pos, ext) == 0;
}

void get_dir(List *list, const char *path) {

    const dirent_t *ent;
    file_t fd;
    ListItem *entry;

    memset(list, 0, sizeof(List));
    strncpy(list->path, path, MAX_PATH - 1);

    if ((fd = fs_open(path, O_RDONLY | O_DIR)) != FILEHND_INVALID) {
        while ((ent = fs_readdir(fd)) != NULL) {

            // skip "."
            if (ent->name[0] == '.') {
                continue;
            }

            if (strcmp(path, "/") == 0 && is_hidden_device(ent->name)) {
                continue;
            }

            entry = (ListItem *) malloc(sizeof(ListItem));
            memset(entry, 0, sizeof(ListItem));

            strncpy(entry->name, ent->name, MAX_PATH - 1);
            if (list->path[strlen(list->path) - 1] != '/') {
                snprintf(entry->path, MAX_PATH - 1, "%s/%s", list->path, ent->name);
            } else {
                snprintf(entry->path, MAX_PATH - 1, "%s%s", list->path, ent->name);
            }

            entry->type = ent->attr == O_DIR ? TYPE_DIR : TYPE_FILE;
            if (entry->type == TYPE_FILE) {
                if (ent->size == BIOS_SIZE && (has_extension(entry->name, ".bin")
                                               || has_extension(entry->name, ".bios")
                                               || has_extension(entry->name, ".rom"))) {
                    entry->type = TYPE_BIOS;
                } else if (has_extension(entry->name, ".bin") || has_extension(entry->name, ".elf")) {
                    entry->type = TYPE_BIN;
                }
            }

            DL_APPEND(list->head, entry);
            list->size++;
        }

        DL_SORT(list->head, list_cmp);
        fs_close(fd);
    }
}

int file_exists(const char *fn) {
    file_t f;

    f = fs_open(fn, O_RDONLY);

    if (f == FILEHND_INVALID) {
        return 0;
    }

    fs_close(f);
    return 1;
}

int dir_exists(const char *dir) {
    file_t f;

    f = fs_open(dir, O_DIR | O_RDONLY);

    if (f == FILEHND_INVALID) {
        return 0;
    }

    fs_close(f);
    return 1;
}

char *read_file(const char *file, int *size) {

    file_t fd;
    ssize_t fsize;
    char *buffer = NULL;

    fd = fs_open(file, O_RDONLY);
    if (fd == FILEHND_INVALID) {
        printf("read_file: can't open %s\n", file);
        if (size != NULL) {
            *size = 0;
        }
        return NULL;
    }

    fsize = fs_total(fd);
    // rounded up to 4 bytes to start programs
    buffer = (char *) calloc(1, fsize + 4);
    if (buffer == NULL) {
        fs_close(fd);
        printf("read_file: not enough memory for %s\n", file);
        if (size != NULL) {
            *size = 0;
        }
        return NULL;
    }

    if (fs_read(fd, buffer, fsize) != fsize) {
        fs_close(fd);
        free(buffer);
        printf("read_file: can't read %s\n", file);
        if (size != NULL) {
            *size = 0;
        }
        return NULL;
    }

    fs_close(fd);

    if (size != NULL) {
        *size = fsize;
    }

    return buffer;
}

int flash_get_region() {

    int start, size;
    uint8 region[6] = {0};
    region[2] = *(uint8 *) 0x0021A002;

    /* Find the partition */
    if (flashrom_info(FLASHROM_PT_SYSTEM, &start, &size) < 0) {
        dbglog(DBG_ERROR, "%s: can't find partition %d\n", __func__, FLASHROM_PT_SYSTEM);
    } else {
        /* Read the first 5 characters of that partition */
        if (flashrom_read(start, region, 5) < 0) {
            dbglog(DBG_ERROR, "%s: can't read partition %d\n", __func__, FLASHROM_PT_SYSTEM);
        }
    }

    if (region[2] == 0x58 || region[2] == 0x30) {
        return FLASHROM_REGION_JAPAN;
    } else if (region[2] == 0x59 || region[2] == 0x31) {
        return FLASHROM_REGION_US;
    } else if (region[2] == 0x5A || region[2] == 0x32) {
        return FLASHROM_REGION_EUROPE;
    } else {
        dbglog(DBG_ERROR, "%s: Unknown region code %02x\n", __func__, region[2]);
        return FLASHROM_REGION_UNKNOWN;
    }
}

int is_hacked_bios() {
    return (*(uint16 *) 0xa0000000) == 0xe6ff;
}

int is_custom_bios() {
    return (*(uint16 *) 0xa0000004) == 0x4318;
}

int is_no_syscalls() {
    return (*(uint16 *) 0xac000100) != 0x2f06;
}

int setup_syscalls() {

    file_t fd;
    size_t fd_size;
    int (*sc)(int, int, int, int);

    dbglog(DBG_INFO, "Loading and setup syscalls...\n");
    fd = fs_open(ROMDISK_PATH"/syscalls.bin", O_RDONLY);

    if (fd != FILEHND_INVALID) {

        fd_size = fs_total(fd);
        dbgio_dev_select("null");
        dcache_wback_range(0x8c000000, fd_size);
        icache_sync_range(0x8c000000, fd_size);

        if (fs_read(fd, (uint8 *) 0x8c000000, fd_size) < 0) {
            fs_close(fd);
            //dbgio_dev_select("fb");
            dbglog(DBG_ERROR, "Error at loading syscalls\n");
            return -1;

        } else {
            fs_close(fd);
            dcache_wback_range(0x8c000000, fd_size);
            icache_sync_range(0x8c000000, fd_size);
            //dbgio_dev_select("fb");
            *((uint32 *) &sc) = *((uint32 *) 0x8c0000b0);
            if (sc(0, 0, 0, 0)) {
                dbglog(DBG_ERROR, "Error in sysinfo syscall\n");
                return -1;
            }
            dbglog(DBG_INFO, "Syscalls successfully installed\n");
            return 0;
        }
    } else {
        dbglog(DBG_ERROR, "Can't open file with syscalls\n");
    }

    return -1;
}

void exec(const char *path) {

    draw_printf(DBG_INFO, "LOADING: %s\n", path);

    int size = 0;
    uint32_t address = 0xac010000;
    char *bin;
    if (elf_check(path)) {
        uint32_t elf_size = 0;
        bin = elf_read(path, &elf_size, &address);
        size = (int) elf_size;
    } else {
        bin = read_file(path, &size);
    }
    if (bin == NULL || size < 1) {
        retro_log(DBG_ERROR, "COULD NOT START %s\n", path);
        // about 2 seconds
        for (int i = 0; i < 120; i++) {
            draw_printf(DBG_ERROR, "COULD NOT START %s", path);
        }
        return;
    }

    devices_release();

    // copied by blocks of 4 bytes
    arch_exec_at(bin, (size + 3) & ~3, address);
}

void dc_load_serial(void) {

    exec(ROMDISK_PATH"/dcload-serial.bin");
}

void dc_load_ip(void) {

    exec(ROMDISK_PATH"/dcload-ip.bin");
}

void loader_init() {

    bios_check_chip();

    if (is_custom_bios()) {
        setup_syscalls();
    }

#ifndef __DEBUG_EMU__
    devices_mount_ide();
    devices_mount_sd();
#endif
}

void wait_ms(int ms) {

    thd_sleep(ms);
}
