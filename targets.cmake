#set(CMAKE_VERBOSE_MAKEFILE ON)

if (NOT PLATFORM_LINUX)
    # romdisk handling (tricky..)
    add_custom_target(
            ${PROJECT_NAME}.romdisk ALL
            DEPENDS dummy_romdisk
    )
    add_custom_command(OUTPUT
            dummy_romdisk ${CMAKE_BINARY_DIR}/romdisk.o
            COMMAND ${KOS_BASE}/utils/genromfs/genromfs -V dreamboot -f ${CMAKE_BINARY_DIR}/romdisk.img -d ${CMAKE_CURRENT_SOURCE_DIR}/romdisk -v
            COMMAND ${CMAKE_COMMAND} -E env "KOS_ARCH=$ENV{KOS_ARCH}" "KOS_AS=$ENV{KOS_AS}" "KOS_AFLAGS=$ENV{KOS_AFLAGS}"
            "KOS_LD=$ENV{KOS_LD}" "KOS_OBJCOPY=$ENV{KOS_OBJCOPY}"
            /bin/bash ${KOS_BASE}/utils/bin2o/bin2o ${CMAKE_BINARY_DIR}/romdisk.img romdisk ${CMAKE_BINARY_DIR}/romdisk.o
            )
    target_sources(${PROJECT_NAME} PRIVATE ${CMAKE_BINARY_DIR}/romdisk.o)
    add_custom_target(${PROJECT_NAME}.bin
            DEPENDS ${PROJECT_NAME}
            COMMAND ${CMAKE_OBJCOPY} -R .stack -O binary ${PROJECT_NAME}${CMAKE_EXECUTABLE_SUFFIX} ${PROJECT_NAME}.bin
            # from 0x10000 to 0x90000 in the bios
            COMMAND ${CMAKE_COMMAND} -DFILE=${PROJECT_NAME}.bin -DMAX_SIZE=524288 -P ${CMAKE_CURRENT_SOURCE_DIR}/check_size.cmake
            )
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    # bios files: "boot_loader_retail" start code, or "devkit", without gdrom drive, with 32 MB of ram
    set(BIOS_FILES)
    foreach (variant "" -nogdrom -devkit -devkit-nogdrom -32mb -nogdrom-32mb -devkit-32mb -devkit-nogdrom-32mb)
        set(loader retail${variant})
        if (variant MATCHES "devkit")
            string(SUBSTRING "${variant}" 1 -1 loader)
        endif ()
        string(REPLACE "-" "_" loader ${loader})
        set(bios ${PROJECT_NAME}${variant}.bios)
        add_custom_target(${bios}
                DEPENDS ${PROJECT_NAME}.bin
                COMMAND cp -f ${CMAKE_SOURCE_DIR}/res/boot_loader_${loader}.bios ${bios}
                COMMAND dd if=${PROJECT_NAME}.bin of=${bios} bs=1 seek=65536 conv=notrunc
                # some programs ask the console to check the whole bios
                COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/sign_bios.py ${bios}
                )
        list(APPEND BIOS_FILES ${bios})
    endforeach ()
    # all of them
    add_custom_target(${PROJECT_NAME}.release DEPENDS ${BIOS_FILES})
    add_custom_target(${PROJECT_NAME}-nogdrom.bios-lx
            DEPENDS ${PROJECT_NAME}-nogdrom.bios
            COMMAND cp ${PROJECT_NAME}-nogdrom.bios ~/.lxdream/dcboot.rom
            )
    add_custom_target(${PROJECT_NAME}-nogdrom.bios-reicast
            DEPENDS ${PROJECT_NAME}-nogdrom.bios
            COMMAND cp ${PROJECT_NAME}-nogdrom.bios ~/.local/share/reicast/data/dc_boot.bin
            )
endif ()
