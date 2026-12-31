//
// Start a stock (sega) bios from the ram, nothing is ever written to the bios chip (same code as retrodream)
//
// At startup, the stock bios configures the hardware, copies itself from the chip to the start of the ram, and runs
// from there. The same code is used here, but patched to copy a bios image which is already in ram.
//

#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "retrodream.h"
#include "retrolog.h"
#include "drawing.h"
#include "utility.h"
#include "biosboot.h"
#include "devices.h"

// everything checked is at the start of the bios
#define HEADER_SIZE 0x1200
// space for the loader, before the bios
#define LOADER_SIZE 0x40

// address of the bios chip, used by the copy
#define OFFSET_SOURCE 0x3a4
// address of the drive bus protection register, and code writing to it (depends on the bios version)
#define OFFSET_PROTECT 0x3a0
#define OFFSET_PROTECT_CODE_1 0x34c
#define OFFSET_PROTECT_CODE_2 0x34e
#define PROTECT_CODE 0x2122
// gdrom functions
#define OFFSET_GDROM 0x10e8

// dreamboot copy, to come back from the bios: in a part of the ram not used by the bios menus, after a small program
// copied by the bios to 8ce00000 (the address is also in the biosReturn code)
#define RETURN_ADDRESS 0x0ce10000
#define RETURN_END 0x0cfd0000
#define RETURN_HEADER 0x200
#define RETURN_MAX (RETURN_END - RETURN_ADDRESS - RETURN_HEADER)

// dreamboot on the bios chip
#define CHIP_ADDRESS 0xa0000000
#define CHIP_PROGRAM 0x10000
#define CHIP_PROGRAM_SIZE 0xf0000

// file reads
#define CHUNK_SIZE (128 * 1024)

#define NOP 0x0009
#define RTS_NOP 0x0009000b

static const uint16_t gdromCode[] = {
        0x0000, 0x0000, 0x0000, 0x0000, 0xe110, 0x3712, 0x8906, 0x4708,
        0xc721, 0x370c, 0x6772, 0x307c, 0x402b, 0x0009
};

static void write16(uint8_t *data, size_t offset, uint16_t value) {
    memcpy(data + offset, &value, sizeof(value));
}

static void write32(uint8_t *data, size_t offset, uint32_t value) {
    memcpy(data + offset, &value, sizeof(value));
}

static uint16_t read16(const uint8_t *data, size_t offset) {
    uint16_t value;
    memcpy(&value, data + offset, sizeof(value));
    return value;
}

static uint32_t read32(const uint8_t *data, size_t offset) {
    uint32_t value;
    memcpy(&value, data + offset, sizeof(value));
    return value;
}

// modified bios (dreamshell, dreamboot...) don't start the same way
static int isSupported(const uint8_t *data) {
    return read32(data, OFFSET_SOURCE) == 0xa0000000 && read32(data, OFFSET_PROTECT) == 0xa05f74e4
           && (read16(data, OFFSET_PROTECT_CODE_1) == PROTECT_CODE
               || read16(data, OFFSET_PROTECT_CODE_2) == PROTECT_CODE)
           && memcmp(data + OFFSET_GDROM, gdromCode, sizeof(gdromCode)) == 0
           && read32(data, 0x1104) == RTS_NOP && read32(data, 0x1110) == RTS_NOP;
}

// copy the start of the bios, then jump to its startup code (runs uncached)
static const uint16_t loader[] = {
        0xd007,         // 00 mov.l 20,r0
        0xd108,         // 02 mov.l 24,r1
        0xd208,         // 04 mov.l 28,r2
        0x6306,         // 06 mov.l @r0+,r3
        0x2132,         // 08 mov.l r3,@r1
        0x4210,         // 0a dt r2
        0x8ffb,         // 0c bf/s 06
        0x7104,         // 0e add #4,r1
        0xe400,         // 10 mov #0,r4
        0xd006,         // 12 mov.l 2c,r0
        0x402b,         // 14 jmp @r0
        NOP,            // 16
        NOP, NOP, NOP, NOP,
        0x0000, 0x0000, // 20 source (see start)
        0x0000, 0xac00, // 24 destination
        0x1000, 0x0000, // 28 count (32 bits words)
        0x02c8, 0xac00  // 2c startup code
};
#define LOADER_SOURCE 0x20

// is the bios on the chip patched for a console without gdrom drive (dreamshell or dreamboot "nogdrom" version) ?
static int isNoGdromChip() {
    static const uint16_t code[] = {
            0xe002, 0x2502, 0x000b, 0xe0ff, 0x6073, 0x8804, 0x8902, 0x8801,
            0x89f6, 0x8b01, 0xe007, 0x2402, 0x000b, 0xe000
    };
    for (size_t i = 0; i < sizeof(code) / 2; i++) {
        if (((const volatile uint16_t *) (0xa0000000 + OFFSET_GDROM))[i] != code[i]) {
            return 0;
        }
    }
    return 1;
}

// see biosreturn.S
extern const uint8_t biosReturn[], biosReturnEnd[];
#define RETURN_FRAME 0x00
#define RETURN_SIZE 0x04
// the low 16 bits of this address (0008) are also executed as a harmless "clrt", see patchReturn
#define RETURN_PLAY 0x08
#define RETURN_SUM 0x0c
#define RETURN_FUNCTION 0x10
// "play" text of the menu, and where to put the new one (unused memory)
#define LABEL_PLAY 0x101f5
#define LABEL_OFFSET 0xc660

static uint8_t *find(uint8_t *data, size_t start, size_t end, const void *pattern, size_t size) {
    for (size_t i = start; i + size <= end; i++) {
        if (memcmp(data + i, pattern, size) == 0) {
            return data + i;
        }
    }
    return NULL;
}

// come back to dreamboot with a+b+x+y+start (like the iso loader), and/or with the "play" button of the menu
static int patchReturn(uint8_t *bios, uint8_t *header, int patches) {
    // the ram is cleared at startup: r0 = end, r1 = count (8 bytes)
    static const uint16_t clearCall[] = {0xd159, 0xb09f, 0x6023};
    // "play": change the state of the menu
    static const uint16_t play[] = {0xe302, 0x2e31, 0xa008, NOP, 0xe208, 0xa005, 0x2e21, 0xe20a};
    // main loop: call r11 (wait for the next frame), then r9 with an argument
    static const uint16_t loop[] = {0x4b0b, NOP, 0x490b, 0x64d2};

    static const uint16_t clearCode[] = {
            0xd105, 0x4110, 0x8ffd, 0xf00b, // 00 mov.l 18,r1; dt r1; bf/s 02; fmov fr0,@-r0
            0xd104, 0x3018, 0xd104, 0x4110, // 08 mov.l 1c,r1; sub r1,r0; mov.l 20,r1; dt r1
            0x8ffd, 0xf00b, 0x000b, NOP,    // 10 bf/s 0e; fmov fr0,@-r0; rts; nop
            (0x0d000000 - RETURN_END) / 8 & 0xffff, (0x0d000000 - RETURN_END) / 8 >> 16,
            (RETURN_END - RETURN_ADDRESS) & 0xffff, (RETURN_END - RETURN_ADDRESS) >> 16,
            (RETURN_ADDRESS - 0x0c200008) / 8 & 0xffff, (RETURN_ADDRESS - 0x0c200008) / 8 >> 16
    };

    uint8_t *playCode = find(bios, 0x10000, 0x30000, play, sizeof(play));
    uint8_t *loopCode = find(bios, 0x10000, 0x10400, loop, sizeof(loop));
    if (playCode == NULL || loopCode == NULL || ((playCode - bios) & 3)
        || memcmp(bios + 0xb574, clearCall, sizeof(clearCall)) != 0 || read32(bios, 0xb6dc) != 0x1bffff) {
        return 0;
    }

    // address of the function called by the main loop: "mov.l @(x,pc),r11", just before the loop
    size_t function = 0;
    for (size_t i = loopCode - bios; !function && i > (size_t) (loopCode - bios) - 0x20; i -= 2) {
        if ((read16(bios, i) & 0xff00) == 0xdb00) {
            function = ((i + 4) & ~3) + (read16(bios, i) & 0xff) * 4;
        }
    }
    if (!function || (read32(bios, function) & 0xfff00000) != 0x8c000000) {
        return 0;
    }

    // unused memory
    static const uint8_t zero[0x40] = {0};
    if (memcmp(bios + 0xc068, zero, sizeof(clearCode)) != 0 || memcmp(bios + LABEL_OFFSET, zero, 16) != 0) {
        return 0;
    }

    // don't clear the dreamboot copy
    memcpy(bios + 0xc068, clearCode, sizeof(clearCode));
    const uint16_t call = 0xb000 | ((0xc068 - 0xb576 - 4) / 2 & 0xfff);
    memcpy(bios + 0xb576, &call, sizeof(call));

    // check the buttons on each frame, then call the original function
    const uint32_t frame = (0xa0000000 | RETURN_ADDRESS) + RETURN_FRAME;
    if (patches & BIOS_RETURN) {
        memcpy(header + RETURN_FUNCTION, bios + function, 4);
        memcpy(bios + function, &frame, sizeof(frame));
    }

    if (!(patches & BIOS_PLAY)) {
        return 1;
    }

    // mov.l 04,r3; jmp @r3; clrt (low part of the address)
    const uint16_t jump[] = {0xd300, 0x432b, RETURN_PLAY, 0xa000 | (RETURN_ADDRESS >> 16)};
    memcpy(playCode, jump, sizeof(jump));

    // "play" label: in each language, replace the pointer to the text (id, text, 0, 0, 0, next id)
    memcpy(bios + LABEL_OFFSET, " DreamBoot ", 12);
    const uint32_t label = 0x8c000000 | LABEL_OFFSET;
    for (size_t i = 0x30000; i < 0x40000; i += 4) {
        if (read32(bios, i) == LABEL_PLAY && read32(bios, i + 8) == 0 && read32(bios, i + 20) == LABEL_PLAY + 1) {
            memcpy(bios + i + 4, &label, sizeof(label));
        }
    }

    return 1;
}

// address: where the bios will be in ram (uncached)
static void patch(uint8_t *bios, uint32_t address, int patches) {
    write32(bios, OFFSET_SOURCE, address);
    // the drive bus is already unlocked, and would be locked again: that needs a full read of the chip
    write16(bios, read16(bios, OFFSET_PROTECT_CODE_1) == PROTECT_CODE ? OFFSET_PROTECT_CODE_1 : OFFSET_PROTECT_CODE_2, NOP);

    // without drive, the bios waits forever after the animation
    if (patches & BIOS_NO_GDROM) {
        // the dreamshell patch isn't enough: the bios retries each command for 100 seconds.
        // command: accepted, command status: failed (drive not ready), drive status: no disc, others: ok
        static const uint16_t code[] = {
                0xe002, 0x2502, 0x000b, 0xe0ff, // 10e8 mov #2,r0; mov.l r0,@r5; rts; mov #-1,r0
                0x2778, 0x8d0d, 0x0029, 0x6073, // 10f0 tst r7,r7; bt/s 1110 (rts); movt r0; mov r7,r0
                0x8801, 0x89f5, 0x8804, 0x8b01, // 10f8 cmp/eq #1,r0; bt 10e8; cmp/eq #4,r0; bf 1104
                0xe007, 0x2402, 0x000b, 0xe000  // 1100 mov #7,r0; mov.l r0,@r4; rts; mov #0,r0
        };
        memcpy(bios + OFFSET_GDROM, code, sizeof(code));
    }

    // the first 256 bytes aren't copied by the startup code: small handlers, and pointers to the bios functions
    static const uint32_t handlers[] = {
            0x00090009, 0x001b0009, 0x0009affd, 0x03000300, 0x00090009, 0x0009002b, 0x00090009, 0x0009000b
    };
    static const uint32_t pointers[] = {
            0xa0100000, 0xa0200000, 0xa05f7000, 0x8c003c00, 0x8c003b80, 0x8c003d00, 0x8c001000, 0x8c0010f0
    };
    memset(bios, 0, 0x100);
    memcpy(bios, handlers, sizeof(handlers));
    memcpy(bios + 0xa4, pointers, sizeof(pointers));
    write32(bios, 0xe0, 0x8c000800);
}

// copy dreamboot from the bios chip after the bios, returns its size (0 if there is another bios on the chip)
static uint32_t copyProgram(uint8_t *dst) {
    static const char name[] = "DREAMBOOT BOOTLOADER";

    if (!is_hacked_bios()) {
        return 0;
    }

    const volatile uint32_t *src = (const volatile uint32_t *) (CHIP_ADDRESS + CHIP_PROGRAM);
    for (size_t i = 0; i < CHIP_PROGRAM_SIZE; i += 4) {
        write32(dst, i, src[i / 4]);
    }

    return find(dst, 0, CHIP_PROGRAM_SIZE, name, sizeof(name) - 1) != NULL ? CHIP_PROGRAM_SIZE : 0;
}

// a frame is only visible once the next ones are drawn
static void show(const char *message) {
    for (int i = 0; i < 3; i++) {
        draw_printf(DBG_INFO, "%s", message);
    }
}

static void start(uint8_t *data, uint32_t returnSize, int patches) {
    // the bios first copies itself to the first 2 MB of the ram: put the image after that, with the dreamboot copy
    // at its final address
    uint32_t address = (0xa0000000 | RETURN_ADDRESS) - BIOS_SIZE - LOADER_SIZE;
    uint8_t *bios = data + LOADER_SIZE;
    uint32_t size = LOADER_SIZE + BIOS_SIZE;

    // the image must not overlap the loaded file, which is copied by arch_exec_at once everything is stopped
    if ((((uintptr_t) data + size + RETURN_HEADER + returnSize) & 0x1fffffff) > (address & 0x1fffffff)) {
        address = 0xac400000;
        returnSize = 0;
    }

    uint8_t *header = bios + BIOS_SIZE;
    if (returnSize) {
        memset(header, 0, RETURN_HEADER);
        memcpy(header, biosReturn, biosReturnEnd - biosReturn);
    }
    if (returnSize && patchReturn(bios, header, patches)) {
        uint32_t sum = 0;
        for (size_t i = 0; i < returnSize; i += 4) {
            sum += read32(header, RETURN_HEADER + i);
        }
        write32(header, RETURN_SIZE, returnSize);
        write32(header, RETURN_SUM, sum);
        size += RETURN_HEADER + returnSize;
    }

    const uint32_t source = address + LOADER_SIZE;
    memset(data, 0, LOADER_SIZE);
    memcpy(data, loader, sizeof(loader));
    write32(data, LOADER_SOURCE, source);
    patch(bios, source, patches);

    show("STARTING BIOS...");
    // select the gdrom, as when the console is turned on: the bios sends commands to the selected drive
    select_gdrom();
    arch_exec_at(data, size, address);
}

static void error(const char *message) {
    retro_log(DBG_ERROR, "%s", message);
    // 2 seconds
    for (int i = 0; i < 120; i++) {
        draw_printf(DBG_ERROR, "%s", message);
    }
}

static int chipPatches = 0;

void bios_check_chip() {
    // the copy of dreamboot comes from the chip
    chipPatches = is_hacked_bios() ? BIOS_RETURN : 0;
    if (isNoGdromChip()) {
        chipPatches |= BIOS_NO_GDROM | (chipPatches ? BIOS_PLAY : 0);
    }
}

// the first instructions of a custom bios lock the bus of the drives after a soft reboot: start the program directly
void bios_reboot() {
    uint8_t *data = memalign(32, CHIP_PROGRAM_SIZE);
    devices_release();
    if (data != NULL && copyProgram(data)) {
        arch_exec(data, CHIP_PROGRAM_SIZE);
    }
    arch_reboot();
}

int bios_get_patches() {
    return chipPatches;
}

int bios_is_stock(const char *path) {
    int supported = 0;
    uint8_t *header = malloc(HEADER_SIZE);
    file_t fd = fs_open(path, O_RDONLY);
    if (header != NULL && fd != FILEHND_INVALID) {
        supported = fs_read(fd, header, HEADER_SIZE) == HEADER_SIZE && isSupported(header);
    }
    if (fd != FILEHND_INVALID) {
        fs_close(fd);
    }
    free(header);
    return supported;
}

void bios_boot(const char *path, int patches) {
    char message[64];

    uint8_t *data = memalign(32, LOADER_SIZE + BIOS_SIZE + RETURN_HEADER + CHIP_PROGRAM_SIZE);
    if (data == NULL) {
        error("BIOS: NOT ENOUGH MEMORY");
        return;
    }

    uint8_t *bios = data + LOADER_SIZE;
    ssize_t size = -1;
    file_t fd = fs_open(path, O_RDONLY);
    if (fd != FILEHND_INVALID) {
        size = 0;
        while (size < BIOS_SIZE) {
            snprintf(message, sizeof(message), "READING BIOS: %d%%", (int) (size * 100 / BIOS_SIZE));
            show(message);
            if (fs_read(fd, bios + size, CHUNK_SIZE) != CHUNK_SIZE) {
                break;
            }
            size += CHUNK_SIZE;
        }
        fs_close(fd);
    }

    if (size != BIOS_SIZE) {
        error("BIOS: COULD NOT READ THIS FILE");
    } else if (!isSupported(bios)) {
        const char *ext = strrchr(path, '.');
        const uint16_t code = read16(bios, 0);
        if (ext != NULL && strcasecmp(ext, ".bin") == 0 && code != 0xe3ff && code != 0xe6ff) {
            // a program with the size of a bios
            free(data);
            exec(path);
            return;
        }
        error("BIOS: NOT A STOCK DREAMCAST BIOS");
    } else {
        // the chip is on the same bus as the drives: release the hard drive first, and don't wait for a drive after
        // reading the chip (without gdrom drive, nothing answers when it's selected)
        show("RELEASING HARD DRIVE...");
        devices_release();
        uint32_t returnSize = 0;
        if (patches & (BIOS_RETURN | BIOS_PLAY)) {
            show("READING BIOS CHIP...");
            returnSize = copyProgram(bios + BIOS_SIZE + RETURN_HEADER);
            if (!returnSize) {
                error("BIOS: DREAMBOOT IS NOT ON THE CHIP, CAN'T COME BACK");
            }
        }
        start(data, returnSize, patches);
    }

    free(data);
}
