//
// ELF programs
//

#ifndef DREAMBOOT_ELF_H
#define DREAMBOOT_ELF_H

int elf_check(const char *path);

// return the memory image of the program, to be copied to "address" and started from there. NULL on error
void *elf_read(const char *path, uint32_t *size, uint32_t *address);

#endif //DREAMBOOT_ELF_H
