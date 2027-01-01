# DreamBoot

A custom bios for the Dreamcast. It starts [RetroDream](https://github.com/Cpasjuste/retrodream),
[DreamShell](https://github.com/DC-SWAT/DreamShell) or any other program from a hard drive (G1-ATA) or an SD card
(serial port adapter).

- Starts RetroDream or DreamShell automatically, or any `.bin` or `.elf` program from the file browser
- Serial server: manage the files of the console from a computer, even if nothing else starts
- Starts stock (Sega) bios files without flashing them
- Includes dcload-serial and dcload-ip
- Supports FAT16, FAT32, exFAT and ext2 drives

| Boot menu | File browser |
|---|---|
| ![](res/screen1.png) | ![](res/screen2.png) |

| Serial server | Starting a stock bios |
|---|---|
| ![](res/screen3.png) | ![](res/screen4.png) |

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
- **Serial server**: access the files of the console, and send programs, from a computer (see below)
- **DCLoad serial**, **DCLoad IP**: start [dcload-serial](https://github.com/KallistiOS/dcload-serial) or
  [dcload-ip](https://github.com/KallistiOS/dcload-ip), to send programs from a computer
- **View logs**: messages of the devices detection, useful if the hard drive or the SD card is not found

Use up and down to move (keep pressed to scroll), A to select and B to go back.

### Programs

Press A on an unscrambled `.bin` file, or on an `.elf` file. Files with debug information can be used as they are.

### Stock bios

Press A on a stock (Sega) bios file: `.bin`, `.bios` or `.rom`, 2 MB. It is started from the RAM, nothing is written to
the bios chip. Modified bios files are not supported.

A window first shows the patches to use:

| Patch | Description | Enabled by default |
|---|---|---|
| No GDROM drive | without it, the bios hangs if there is no drive | with a `nogdrom` DreamBoot |
| A+B+X+Y+START | press these buttons in the bios to come back to DreamBoot | yes |
| Play button | the "Play" button of the bios comes back to DreamBoot | with a `nogdrom` DreamBoot |

### Serial server

With a serial cable (coder's cable, 1500000 bauds), the console can be used from a computer without removing the hard
drive, even if RetroDream does not start anymore. It is the same server as in RetroDream: use the
[rdserial.py](https://github.com/Cpasjuste/retrodream/blob/master/tools/rdserial.py) script of RetroDream (python 3).

Select "serial server" in the boot menu, then for example:

```bash
rdserial.py ls /ide                        # list files
rdserial.py put retrodream.bin /ide/RD     # send a file or a folder
rdserial.py get /ide/RD/retrodream.cfg .   # receive a file or a folder
rdserial.py run program.bin                # start a program without copying it to the console
rdserial.py update retrodream.bin          # replace retrodream, then start it
```

See `rdserial.py --help` for all the commands. The SD card adapter uses the same port: they can't be used together.

## Building

Install the Dreamcast toolchain and libraries with
[pacbrew-pacman](https://github.com/PacBrew/pacbrew-packages/blob/master/README.md), then:

```bash
git submodule update --init
source /opt/pacbrew/dc/dc-env
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target dreamboot.release
```

This creates all the bios files in the `build` folder. Use `dreamboot.bin` as target to only build the program, which can
be tested without flashing it.

The program must not be bigger than 512 KB: what follows it in the bios is needed to start the console. The build stops if
it is too big.

The last bytes of the bios files are a checksum, written by `sign_bios.py`. Some programs (Star Wars Episode I Racer, Xenocider...)
ask the console to check the whole bios: if its checksum is wrong, the drives are locked until the console is turned off.

To publish a release, change the version in `CMakeLists.txt`, then push a tag with the same version: GitHub builds the
files.

## Credits

- DreamShell (SWAT): bios start code, [FatFs](https://github.com/DC-SWAT/FatFs) file system driver
- [KallistiOS](https://github.com/KallistiOS/KallistiOS)
- darcagn: 32 MB and devkit versions
