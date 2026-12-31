//
// hard drive detection, with time limits: after a soft reboot the drive may not answer, and kos would wait forever
//

#include <arch/types.h>
#include <kos.h>
#include "retrodream.h"
#include "retrolog.h"
#include "utility.h"
#include "g1_probe.h"

#define REG8(a) (*(vuint8 *) (a))
#define REG16(a) (*(vuint16 *) (a))
#define REG32(a) (*(vuint32 *) (a))

#define G1_ALT_STATUS   0xa05f7018 // read
#define G1_CONTROL      0xa05f7018 // write
#define G1_DATA         0xa05f7080
#define G1_ERROR        0xa05f7084
#define G1_COUNT        0xa05f7088
#define G1_LBA_LOW      0xa05f708c
#define G1_LBA_MID      0xa05f7090
#define G1_LBA_HIGH     0xa05f7094
#define G1_DEVICE       0xa05f7098
#define G1_STATUS       0xa05f709c // read
#define G1_COMMAND      0xa05f709c // write
#define G1_UNLOCK       0xa05f74e4
#define G1_UNLOCK_STATUS 0xa05f74ec // 3: unlocked

#define ST_ERR  0x01
#define ST_DRQ  0x08
#define ST_DF   0x20
#define ST_BSY  0x80

#define CMD_READ        0x20
#define CMD_IDENTIFY    0xec
#define CTL_NIEN        0x02
#define CTL_SRST        0x04
#define DRIVE           0xf0

static uint8 status() {
    // 400ns
    for (int i = 0; i < 5; i++) {
        (void) REG8(G1_ALT_STATUS);
    }
    return REG8(G1_ALT_STATUS);
}

static int is_empty(uint8 st) {
    return st == 0 || st == 0xff;
}

// read one sector of data. nothing is ever written to the drive
static int read_command(uint8 cmd, uint16 *data, int timeout) {
    uint8 st;

    REG8(G1_DEVICE) = DRIVE;
    st = status();
    for (int ms = 0; ms < timeout && !is_empty(st) && (st & (ST_BSY | ST_DRQ)); ms++) {
        thd_sleep(1);
        st = status();
    }
    if (is_empty(st) || (st & (ST_BSY | ST_DRQ))) {
        return -1;
    }

    REG8(G1_COUNT) = cmd == CMD_READ ? 1 : 0;
    REG8(G1_LBA_LOW) = 0;
    REG8(G1_LBA_MID) = 0;
    REG8(G1_LBA_HIGH) = 0;
    REG8(G1_COMMAND) = cmd;

    st = status();
    for (int ms = 0; ms < timeout && ((st & ST_BSY) || !(st & (ST_DRQ | ST_ERR | ST_DF))); ms++) {
        thd_sleep(1);
        st = status();
    }
    if ((st & (ST_BSY | ST_DRQ | ST_ERR | ST_DF)) != ST_DRQ) {
        return -1;
    }

    for (int i = 0; i < 256; i++) {
        data[i] = REG16(G1_DATA);
    }
    status();
    // clear the interrupt
    (void) REG8(G1_STATUS);

    return 0;
}

static int probe(const char *step, int timeout) {
    static uint16 data[256];
    const int identify = read_command(CMD_IDENTIFY, data, timeout);
    const int read = identify < 0 ? -1 : read_command(CMD_READ, data, timeout);

    REG8(G1_DEVICE) = DRIVE;
    const uint8 st = status();
    dbglog(read < 0 ? DBG_ERROR : DBG_INFO, "IDE %s: %s (%02x %02x)\n", step,
           read == 0 ? "OK" : identify == 0 ? "READ FAILED" : "NO ANSWER", st, REG8(G1_ERROR));

    return read;
}

// the bus is unlocked when the bios chip is read
static void unlock() {
    const vuint32 *bios = (const vuint32 *) 0xa0000000;
    const int irq = irq_disable();
    // same sizes as kos: 1 KB for a custom bios
    const uint32 size = REG16(0xa0000000) == 0xe6ff ? 0x400 : 0x200000;
    REG32(G1_UNLOCK) = size - 1;
    for (uint32 i = 0; i < size / 4; i++) {
        (void) bios[i];
    }
    irq_restore(irq);
}

static void reset() {
    REG8(G1_DEVICE) = DRIVE;
    REG8(G1_CONTROL) = CTL_SRST | CTL_NIEN;
    thd_sleep(5);
    REG8(G1_CONTROL) = CTL_NIEN;
    thd_sleep(50);
    REG8(G1_CONTROL) = 0;
}

int g1_probe() {
    const uint8 device = REG8(G1_DEVICE);
    int found = probe("START", 1000);

    if (found < 0) {
        unlock();
        found = probe("UNLOCK", 1000);
    }
    if (found < 0) {
        reset();
        found = probe("RESET", 5000);
    }
    if (found < 0) {
        dbglog(DBG_ERROR, "IDE BUS: %02x\n", (int) (REG32(G1_UNLOCK_STATUS) & 0xff));
    }

    REG8(G1_DEVICE) = device;
    status();

    return found;
}
