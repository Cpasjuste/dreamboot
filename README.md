# DreamBoot

A custom bios for the Dreamcast. It starts [RetroDream](https://github.com/Cpasjuste/retrodream),
[DreamShell](https://github.com/DC-SWAT/DreamShell) or any other program from a hard drive (G1-ATA) or an SD card
(serial port adapter).

| Boot menu | Starting a stock bios |
|---|---|
| ![](res/screen1.png) | ![](res/screen2.png) |

## Which file to flash?

Download it from the [releases page](https://github.com/Cpasjuste/dreamboot/releases).

| File | Console |
|---|---|
| `dreamboot` | standard console |
| `dreamboot-nogdrom` | console without GD-ROM drive |
| `dreamboot-devkit`, `dreamboot-devkit-nogdrom` | same, with the devkit boot animation |
| `-32mb` versions | same, for a console with 32 MB of RAM |

A console with a flashable bios chip (hardware mod) is needed. The `.bios` file can be flashed with RetroDream or
DreamShell, or with a programmer.

**Warning:** if something goes wrong while flashing, the console will not start anymore. Do not turn it off during the
process, and keep a way to restore the chip (programmer, or a second bios).

## What is started?

The first one found, in this order:

1. the program defined in `/sd/boot.cfg` (a text file with only the path of the program, like
   `/sd/DS/DS_CORE.BIN`), or in `/ide/boot.cfg` if there is no `/sd/boot.cfg`
2. `/sd/RD/retrodream.bin`, then `/ide/RD/retrodream.bin`
3. `/sd/DS/DS_CORE.BIN`, then `/ide/DS/DS_CORE.BIN`
4. the boot menu

Keep these buttons pressed while the console starts to change that:

| Buttons | Action |
|---|---|
| START | boot menu |
| A + B | dcload-serial |
| X + Y | dcload-ip |

## Boot menu

- **File browser**: browse the devices, and start a program or a stock bios
- **DCLoad serial**, **DCLoad IP**: start [dcload-serial](https://github.com/KallistiOS/dcload-serial) or
  [dcload-ip](https://github.com/KallistiOS/dcload-ip), to send programs from a computer
- **View logs**: messages of the devices detection, useful if the hard drive or the SD card is not found

Use up and down to move (keep pressed to scroll), A to select and B to go back.

### Programs

Press A on an unscrambled `.bin` file (`.elf` files must be converted to `.bin` first).

### Stock bios

Press A on a stock (Sega) bios file: `.bin`, `.bios` or `.rom`, 2 MB. It is started from the RAM, nothing is written to
the bios chip. Modified bios files are not supported.

A window first shows the patches to use:

| Patch | Description | Enabled by default |
|---|---|---|
| No GDROM drive | without it, the bios hangs if there is no drive | with a `nogdrom` DreamBoot |
| A+B+X+Y+START | press these buttons in the bios to come back to DreamBoot | yes |
| Play button | the "Play" button of the bios comes back to DreamBoot | with a `nogdrom` DreamBoot |

## Building

Install the Dreamcast toolchain and libraries with
[pacbrew-pacman](https://github.com/PacBrew/pacbrew-packages/blob/master/README.md), then:

```bash
source /opt/pacbrew/dc/dc-env
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target dreamboot.release
```

This creates all the bios files in the `build` folder. Use `dreamboot.bin` as target to only build the program, which can
be tested without flashing it.

To publish a release, change the version in `CMakeLists.txt`, then push a tag with the same version: GitHub builds the
files.

## Credits

- DreamShell (SWAT): bios start code, hard drive, SD card and file system drivers
- [KallistiOS](https://github.com/KallistiOS/KallistiOS)
- darcagn: 32 MB and devkit versions
