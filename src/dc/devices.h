//
// Mount the partitions of the hard drive (/ide, /ide1...) and of the SD card (/sd, /sd1...)
//

#ifndef DREAMBOOT_DEVICES_H
#define DREAMBOOT_DEVICES_H

void devices_mount_ide();

void devices_mount_sd();

// write everything and release the hard drive, before starting a program
void devices_release();

#endif //DREAMBOOT_DEVICES_H
