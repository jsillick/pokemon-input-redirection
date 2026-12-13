# SPDX-License-Identifier: GPL-3.0-or-later
# Toolchain file for devkitARM. The targets choose the CPU themselves because there are programs for 3 different ones.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(DEVKITPRO "/opt/devkitpro" CACHE PATH "Folder of devkitPro")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES DEVKITPRO)

set(CMAKE_C_COMPILER   "${DEVKITPRO}/devkitARM/bin/arm-none-eabi-gcc${CMAKE_HOST_EXECUTABLE_SUFFIX}")
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY) # Normal programs need a linker script.

set(CMAKE_FIND_ROOT_PATH "${DEVKITPRO}/devkitARM")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
