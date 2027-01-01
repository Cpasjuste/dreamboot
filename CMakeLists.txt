cmake_minimum_required(VERSION 3.13)
#set(CMAKE_VERBOSE_MAKEFILE ON)

option(PLATFORM_LINUX "Linux platform target" OFF)
option(DEBUG_EMU "Enable emulator debug" OFF)

# toolchain: https://github.com/PacBrew/pacbrew-packages/blob/master/README.md
if (NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    include(toolchain.cmake)
endif ()

#############
# ds loader
#############
project(dreamboot)
enable_language(ASM)

set(VERSION "1.3.1")

#############
# code
#############

file(GLOB SOURCES src/*.c)
set(INCLUDES src src/uthash)
set(CFLAGS -D__DB_VERSION__="${VERSION}")

if (PLATFORM_LINUX)
    file(GLOB_RECURSE CROSS_SOURCES src/linux/*.c)
    list(APPEND SOURCES ${CROSS_SOURCES})
    list(APPEND CFLAGS -D__LINUX__)
    set(LDFLAGS SDL2 SDL2_ttf freetype)
else ()
    file(GLOB_RECURSE CROSS_SOURCES src/dc/*.c src/dc/*.cpp src/dc/*.S)
    # dreamshell fatfs driver (git submodule)
    set(FATFS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/fatfs)
    if (NOT EXISTS ${FATFS_DIR}/fatfs/src/ff.c)
        message(FATAL_ERROR "fatfs submodule missing, run: git submodule update --init")
    endif ()
    set(FATFS_SOURCES
            ${FATFS_DIR}/fatfs/src/ff.c
            ${FATFS_DIR}/fatfs/src/ffunicode.c
            ${FATFS_DIR}/fatfs/src/dc.c
            ${FATFS_DIR}/fatfs/src/dc_bdev.c
            )
    # show the messages in the logs menu
    set_source_files_properties(${FATFS_SOURCES} PROPERTIES COMPILE_OPTIONS
            "-DFATFS_USE_DMA_BUF=1;-include;kos/dbglog.h;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/retrolog.h")
    # don't use kos blocking dma transfers, they can hang (see src/dc/g1dma.c)
    set_property(SOURCE ${FATFS_DIR}/fatfs/src/dc_bdev.c
            APPEND PROPERTY COMPILE_OPTIONS "-Dg1_ata_blockdev_for_device=g1dma_blockdev_for_device")
    list(APPEND SOURCES ${CROSS_SOURCES} ${FATFS_SOURCES})
    list(APPEND INCLUDES src/dc/compat ${FATFS_DIR}/include ${FATFS_DIR}/fatfs/src)
    # the space in the bios is limited (see check_size.cmake)
    list(APPEND CFLAGS -D__DC__ -Os)
    if (DEBUG_EMU)
        list(APPEND CFLAGS -D__DEBUG_EMU__)
    endif ()
    set(LDFLAGS kosext2fs ${KOS_LIBS})
endif ()

#############
# executable
#############
add_executable(${PROJECT_NAME} ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${INCLUDES})
target_compile_options(${PROJECT_NAME} PRIVATE ${CFLAGS})
target_link_libraries(${PROJECT_NAME} ${LDFLAGS})
set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS_RELEASE -s)

include(targets.cmake)