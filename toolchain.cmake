# setup toolchains

if (PLATFORM_LINUX)
    set(CMAKE_SYSTEM_NAME "Linux")
    set(TARGET_PLATFORM linux CACHE STRING "")
else ()
    # needs the kos environment (source /opt/pacbrew/dc/dc-env)
    set(TARGET_PLATFORM dreamcast CACHE STRING "" FORCE)
    include($ENV{DC_SYSROOT}/usr/lib/cmake/dc-toolchain.cmake)
endif ()