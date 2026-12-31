//
// Start a stock (sega) bios from the ram, nothing is ever written to the bios chip
//

#ifndef DREAMBOOT_BIOSBOOT_H
#define DREAMBOOT_BIOSBOOT_H

// select the gd-rom drive on the g1 bus
void select_gdrom();

// look at the bios on the chip, before using the drives (they are on the same bus)
void bios_check_chip();

// start dreamboot again
void bios_reboot();

#endif //DREAMBOOT_BIOSBOOT_H
