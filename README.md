# dreamboot

A custom bios for the dreamcast.

![](https://github.com/Cpasjuste/dreamboot/raw/master/res/screen1.png)

#### How does it works ?
The bios will try to boot stuff in this order:
- If the text file "/sd/boot.cfg" exists, the bios will try to boot the defined binary path in this file.
- If the text file "/ide/boot.cfg" exists, the bios will try to boot the defined binary path in this file.
- If the file "/sd/RD/retrodream.bin" exists, the bios will boot that.
- If the file "/ide/RD/retrodream.bin" exists, the bios will boot that.
- If the file "/sd/DS/DS_CORE.BIN" exists, the bios will boot that.
- If the file "/ide/DS/DS_CORE.BIN" exists, the bios will boot that.
#### More options ?
- If none of the previous cases succeed, the bios will enter the boot menu
- If "START" is pressed during boot up, the boot menu will be displayed
- If "A" + "B" is pressed during boot up, dc-load-serial will be launched
- If "X" + "Y" is pressed during boot up, dc-load-ip will be launched
#### File browser
- "A" on a ".bin" or ".elf" file starts this program
- "A" on a stock (sega) bios file (".bin", ".bios" or ".rom", 2 MB) opens a window to start this bios from the ram,
  nothing is written to the bios chip. The bios can be patched:
  - no gdrom drive: without this patch, the bios hangs if there is no drive. Enabled by default with a "nogdrom" dreamboot
  - "A" + "B" + "X" + "Y" + "START" comes back to dreamboot. Enabled by default
  - the "play" button comes back to dreamboot. Enabled by default with a "nogdrom" dreamboot
#### Which file to flash ?
- `dreamboot.bios`: standard console
- `dreamboot-nogdrom.bios`: console without gdrom drive
- `-devkit`: devkit boot animation
- `-32mb`: console with 32 MB of ram
#### Building
- install dreamcast (KallistiOS) sdk with "[pacbrew-pacman](https://github.com/PacBrew/pacbrew-packages/blob/master/README.md)"
- add toolchain file to your cmake build command or ide:
  - `-DCMAKE_TOOLCHAIN_FILE=/opt/pacbrew/dc/target/sh-elf/usr/lib/cmake/dc-toolchain.cmake`
- build the `dreamboot.release` target to get all the bios files
- pushing a version tag (the same as in `CMakeLists.txt`) builds and publishes a release on github
