//
// ELF programs: only the parts to load are read, files with debug information can be very big
//

#include <arch/types.h>
#include <kos.h>
#include <malloc.h>
#include <string.h>
#include "elf.h"

#define ELF_EXEC 2
#define ELF_SH 42
#define SEGMENT_LOAD 1
#define MAX_SEGMENTS 32
#define RAM_START 0x0c004000
#define RAM_END 0x0cff0000
#define PHYSICAL(a) ((a) & 0x1fffffff)
// jump to the entry point, when it's not the start of the program
#define JUMP_SIZE 32

typedef struct {
    uint8_t ident[16];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint32_t entry;
    uint32_t segments;
    uint32_t sections;
    uint32_t flags;
    uint16_t header_size;
    uint16_t segment_size;
    uint16_t segment_count;
    uint16_t section_size;
    uint16_t section_count;
    uint16_t section_names;
} ElfHeader;

typedef struct {
    uint32_t type;
    uint32_t offset;
    uint32_t address;
    uint32_t physical;
    uint32_t file_size;
    uint32_t memory_size;
    uint32_t flags;
    uint32_t align;
} ElfSegment;

static const uint16_t jump[] = {
        0xd001, // mov.l entry, r0
        0x402b, // jmp @r0
        0x0009, // nop
        0x0009, // nop
        // entry (4)
};

static int read_at(file_t fd, uint32_t offset, void *data, size_t size) {
    return fs_seek(fd, (off_t) offset, SEEK_SET) == (off_t) offset && fs_read(fd, data, size) == (ssize_t) size;
}

int elf_check(const char *path) {
    uint8_t magic[4] = {0};
    file_t fd = fs_open(path, O_RDONLY);
    if (fd == FILEHND_INVALID) {
        return 0;
    }
    fs_read(fd, magic, sizeof(magic));
    fs_close(fd);
    return memcmp(magic, "\x7f" "ELF", 4) == 0;
}

static void *read_program(file_t fd, uint32_t *size, uint32_t *address) {
    ElfHeader header;
    ElfSegment segments[MAX_SEGMENTS];
    uint32_t start = RAM_END, end = RAM_START;

    // 32 bits, little endian
    if (!read_at(fd, 0, &header, sizeof(header)) || header.ident[4] != 1 || header.ident[5] != 1
        || header.type != ELF_EXEC || header.machine != ELF_SH || header.segment_size != sizeof(ElfSegment)
        || header.segment_count == 0 || header.segment_count > MAX_SEGMENTS
        || !read_at(fd, header.segments, segments, header.segment_count * sizeof(ElfSegment))) {
        return NULL;
    }

    for (int i = 0; i < header.segment_count; i++) {
        ElfSegment *s = &segments[i];
        if (s->type != SEGMENT_LOAD || s->file_size == 0) {
            // the program clears its bss itself
            s->file_size = 0;
            continue;
        }
        s->address = PHYSICAL(s->address);
        if (s->address < RAM_START || s->address >= RAM_END || s->file_size > RAM_END - s->address) {
            return NULL;
        }
        if (s->address < start) {
            start = s->address;
        }
        if (s->address + s->file_size > end) {
            end = s->address + s->file_size;
        }
    }

    const uint32_t entry = PHYSICAL(header.entry);
    if (start >= end || (start & 3) || entry < start || entry >= end) {
        return NULL;
    }

    const uint32_t extra = entry == start ? 0 : JUMP_SIZE;
    *size = (extra + end - start + 3) & ~3;
    uint8_t *data = memalign(32, *size);
    if (data == NULL) {
        return NULL;
    }

    memset(data, 0, *size);
    if (extra) {
        memcpy(data, jump, sizeof(jump));
        memcpy(data + sizeof(jump), &header.entry, 4);
    }
    for (int i = 0; i < header.segment_count; i++) {
        const ElfSegment *s = &segments[i];
        if (s->file_size && !read_at(fd, s->offset, data + extra + s->address - start, s->file_size)) {
            free(data);
            return NULL;
        }
    }
    *address = 0xa0000000 | (start - extra);

    return data;
}

void *elf_read(const char *path, uint32_t *size, uint32_t *address) {
    file_t fd = fs_open(path, O_RDONLY);
    if (fd == FILEHND_INVALID) {
        return NULL;
    }
    void *data = read_program(fd, size, address);
    fs_close(fd);

    // the program is copied from start to end once everything is stopped: it must not overwrite what is left to copy
    if (data != NULL && PHYSICAL(*address) > PHYSICAL((uint32_t) data)
        && PHYSICAL(*address) < PHYSICAL((uint32_t) data) + *size) {
        free(data);
        return NULL;
    }
    return data;
}
