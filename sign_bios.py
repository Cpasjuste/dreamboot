#!/usr/bin/env python3
"""
Make a bios file pass the check of the console over its whole size.

When a program writes a size to 0xa05f74e4, the console locks the bus of the gdrom and of the hard drive, until this size
was read from the bios chip with the right checksum. If it's wrong, the bus stays locked until the console is turned off.
The start code of the custom bioses only has the right checksum for its first 1024 bytes, but some programs (Star Wars
Episode I Racer, Xenocider...) check the 2 MB, as with an original bios. This changes the last bytes, which are not used.

Checksum: https://github.com/mathieulh/HOLLY-G1-CHECKSUM, and g1sum by SWAT (DreamShell)
"""
import sys

BIOS_SIZE = 0x200000
# the checksum is stored at the end
CHECKSUM_SIZE = 2
# always enough, see sign
PATCH_SIZE = 8
FOLD = 0x1104


def spread(value):
    """the bits of a byte, one of two: 0b1011 -> 0b1000101"""
    return sum((value >> i & 1) << (i * 2) for i in range(8))


SPREAD = [spread(i) for i in range(256)]
BYTE = {value: i for i, value in enumerate(SPREAD)}


def checksum(data, total=0, fold=0):
    for byte in data:
        total += SPREAD[byte] ^ fold
        if total > 0xffff:
            total &= 0xffff
            fold ^= FOLD
    return total, fold


def is_valid(data):
    return checksum(data[:-CHECKSUM_SIZE]) == (int.from_bytes(data[-CHECKSUM_SIZE:], "little"), 0)


def sign(data):
    """return the data with a checksum of 0"""
    end = len(data) - CHECKSUM_SIZE - PATCH_SIZE
    if any(data[end:]):
        raise ValueError("the last bytes are used")
    total, fold = checksum(data[:end])
    patch = []
    while fold == 0:
        # until the first overflow: 4 bytes at most
        patch.append(0xff)
        total, fold = checksum(patch[-1:], total, fold)
    # then the exact missing value: any 16 bits value is the sum of its even bits, and of two times half of its odd bits.
    # the bits of FOLD are even ones, so there is always a byte for the result
    if total == 0:
        # too much for 3 bytes
        patch.append(BYTE[1 ^ fold])
        total = 1
    missing = 0x10000 - total
    # sorted: the last one must not be 0, or the sum would be complete before it
    for value in sorted((missing & 0x5555, missing >> 1 & 0x5555, missing >> 1 & 0x5555)):
        patch.append(BYTE[value ^ fold])
    return data[:end] + bytes(patch).ljust(PATCH_SIZE, b"\0") + bytes(CHECKSUM_SIZE)


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: %s file.bios" % sys.argv[0])
    with open(sys.argv[1], "rb") as f:
        data = f.read()
    if len(data) != BIOS_SIZE:
        sys.exit("%s: unexpected size (%d bytes)" % (sys.argv[1], len(data)))
    if is_valid(data):
        return
    # the first 1024 bytes are checked at startup, a wrong file would not start
    if not is_valid(data[:1024]):
        sys.exit("%s: wrong start code" % sys.argv[1])
    try:
        data = sign(data)
    except ValueError as e:
        sys.exit("%s: %s" % (sys.argv[1], e))
    if not is_valid(data):
        sys.exit("%s: wrong checksum" % sys.argv[1])
    with open(sys.argv[1], "wb") as f:
        f.write(data)


if __name__ == "__main__":
    main()
