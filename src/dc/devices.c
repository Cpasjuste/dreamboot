//
// Mount the partitions of the hard drive (/ide, /ide1...) and of the SD card (/sd, /sd1...)
// FAT and exFAT: dreamshell fatfs driver. ext2: kos driver
//

#include <arch/types.h>
#include <kos.h>
#include <dc/g1ata.h>
#include <dc/scif.h>
#include <dc/sd.h>
#include <ext2/fs_ext2.h>
#include <fatfs.h>
#include "retrolog.h"
#include "biosboot.h"
#include "devices.h"
#include "g1_probe.h"

#define MAX_PARTITIONS 4
#define PARTITION_EXT2 0x83

static kos_blockdev_t ide_ext2[MAX_PARTITIONS];
static kos_blockdev_t sd_ext2[MAX_PARTITIONS];

static int get_ide_partition(int partition, kos_blockdev_t *dev, uint8_t *type) {
    return g1_ata_blockdev_for_partition(partition, 0, dev, type);
}

// the fatfs driver ignores these partitions
static int mount_ext2(const char *prefix, kos_blockdev_t *devices,
                      int (*get_partition)(int, kos_blockdev_t *, uint8_t *)) {
    int count = 0;

    for (int i = 0; i < MAX_PARTITIONS; i++) {
        kos_blockdev_t *dev = &devices[i];
        uint8_t type = 0;
        char path[8];

        if (get_partition(i, dev, &type)) {
            continue;
        }
        if (type != PARTITION_EXT2) {
            dev->shutdown(dev);
            continue;
        }

        snprintf(path, sizeof(path), i ? "%s%d" : "%s", prefix, i);
        dbglog(DBG_INFO, "Mounting EXT2 partition %d to %s...\n", i, path);
        if (fs_ext2_init() || fs_ext2_mount(path, dev, FS_EXT2_MOUNT_READWRITE)) {
            dbglog(DBG_ERROR, "Could not mount %s\n", path);
            dev->shutdown(dev);
            continue;
        }
        count++;
    }

    return count;
}

void devices_mount_ide() {
    // kos waits forever if the drive doesn't answer
    if (g1_probe() < 0 || fs_fat_mount_ide()) {
        dbglog(DBG_ERROR, "G1 ATA device not found.\n");
        return;
    }
    mount_ext2("/ide", ide_ext2, get_ide_partition);
}

void devices_mount_sd() {
    if (fs_fat_mount_sd() == 0) {
        mount_ext2("/sd", sd_ext2, sd_blockdev_for_partition);
        return;
    }
    // only succeeds if a card was found. fatfs changes the settings of the port when it can't use the card
    if (sd_shutdown()) {
        dbglog(DBG_WARNING, "SD card not found.\n");
        return;
    }
    if (sd_init() == 0 && mount_ext2("/sd", sd_ext2, sd_blockdev_for_partition) == 0) {
        dbglog(DBG_ERROR, "SD card: no FAT, exFAT or EXT2 partition\n");
        sd_shutdown();
        scif_init();
    }
}

void devices_release() {
    fs_ext2_shutdown();
    // the program expects the gd-rom drive to be selected, not the hard drive
    g1_ata_shutdown();
    select_gdrom();
}
