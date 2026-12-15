# SPDX-License-Identifier: GPL-3.0-or-later
# The WiFi code as flat binaries.
# ARM7 (DS games). The address can't be changed later.
#  core_3ds: Behind the ROM cache of nds-bootstrap (retail DS games) in the extra RAM that only the 3DS has.
#  core_dsi: In normal RAM. Only for the test program.
# ARM11 (GBA games). Works at any address. See remote_input_arm11.h
set(WIFI
	source/wifi/ar6k_boot.c
	source/wifi/ar6k_htc.c
	source/wifi/ar6k_sdio.c
	source/wifi/ar6k_wmi.c
	source/wifi/input_redirection.c
	source/wifi/net.c
	source/wifi/wifi.c
	source/wifi/wpa.c
	source/wifi/wpa_crypto.c
)
set(OPTIONS -std=gnu11 -Wall -Wextra -Werror -ffreestanding -fomit-frame-pointer -ffunction-sections -fdata-sections)
set(ARM7 -mcpu=arm7tdmi -mthumb -mthumb-interwork)
# Unaligned accesses are not enabled in the AGB_FIRM kernel. ARMv5T is the newest version without instructions that
# need 8 byte alignment in this mode (ldrd, strd), which the compiler also uses for pairs of 32 bit values.
set(ARM11 -march=armv5t -marm -mfloat-abi=soft -mtp=soft -mno-unaligned-access -fPIE -fvisibility=hidden -D__ARM11__)

file(MAKE_DIRECTORY "${BIN_DIR}")
set_property(SOURCE source/arm7/start.s source/arm7/launcher.s source/arm11/start.s PROPERTY COMPILE_OPTIONS -x assembler-with-cpp)

# Makes bin/<name>.bin from the target of the same name.
function(add_binary name script)
	set_property(TARGET ${name} PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${script}")
	target_link_options(${name} PRIVATE -nostdlib "SHELL:-T \"${CMAKE_CURRENT_SOURCE_DIR}/${script}\""
		-Wl,--gc-sections "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${name}.map")
	target_link_libraries(${name} PRIVATE c gcc) # Only memcpy() and similar from newlib. There is no startup code and no system.
	add_custom_command(OUTPUT "${BIN_DIR}/${name}.bin"
		COMMAND "${CMAKE_OBJCOPY}" -O binary $<TARGET_FILE:${name}> "${BIN_DIR}/${name}.bin"
		DEPENDS ${name}
		VERBATIM
	)
	add_custom_target(${name}_bin ALL DEPENDS "${BIN_DIR}/${name}.bin")
endfunction()

add_library(core_arm7 OBJECT source/arm7/host.c source/arm7/launcher.c source/arm7/launcher.s source/arm7/main.c source/arm7/tmio.c source/arm7/start.s ${WIFI})
target_include_directories(core_arm7 PRIVATE include ../include)
target_compile_options(core_arm7 PRIVATE "$<$<COMPILE_LANGUAGE:C>:${OPTIONS}>" ${ARM7})
foreach(variant "3ds 0x0DFCC000" "dsi 0x02D00000")
	separate_arguments(variant)
	list(GET variant 0 name)
	list(GET variant 1 address)
	add_executable(core_${name} $<TARGET_OBJECTS:core_arm7>)
	set_property(TARGET core_${name} PROPERTY LINKER_LANGUAGE C)
	target_link_options(core_${name} PRIVATE ${ARM7} -Wl,--defsym=__run_start__=${address})
	add_binary(core_${name} linker_arm7.ld)
endforeach()

# Test 18, see test/ram/core.c. It contains wifi.c, ar6k_sdio.c and ar6k_boot.c or replaces them.
set(RAM_TEST_WIFI ${WIFI})
list(REMOVE_ITEM RAM_TEST_WIFI source/wifi/wifi.c source/wifi/ar6k_sdio.c source/wifi/ar6k_boot.c)
add_executable(core_ramtest EXCLUDE_FROM_ALL ../test/ram/core.c source/arm7/host.c source/arm7/launcher.c
	source/arm7/launcher.s source/arm7/main.c source/arm7/tmio.c source/arm7/start.s ${RAM_TEST_WIFI})
target_include_directories(core_ramtest PRIVATE include ../include)
target_compile_options(core_ramtest PRIVATE "$<$<COMPILE_LANGUAGE:C>:${OPTIONS}>" ${ARM7})
target_link_options(core_ramtest PRIVATE ${ARM7} -nostdlib "SHELL:-T \"${CMAKE_CURRENT_SOURCE_DIR}/linker_arm7.ld\""
	-Wl,--gc-sections -Wl,--defsym=__run_start__=0x0DFCC000)
target_link_libraries(core_ramtest PRIVATE c gcc)
add_custom_command(TARGET core_ramtest POST_BUILD
	COMMAND "${CMAKE_OBJCOPY}" -O binary $<TARGET_FILE:core_ramtest> "${BIN_DIR}/core_ramtest.bin"
	BYPRODUCTS "${BIN_DIR}/core_ramtest.bin"
	VERBATIM
)

add_executable(remote_arm11 source/arm11/main.c source/arm11/tmio.c source/arm11/start.s ${WIFI})
target_include_directories(remote_arm11 PRIVATE include ../include)
target_compile_options(remote_arm11 PRIVATE "$<$<COMPILE_LANGUAGE:C>:${OPTIONS}>" ${ARM11})
target_link_options(remote_arm11 PRIVATE ${ARM11} -pie -Wl,--no-dynamic-linker,-z,notext)
add_binary(remote_arm11 linker_arm11.ld)
add_custom_command(TARGET remote_arm11 POST_BUILD
	COMMAND "${CMAKE_COMMAND}" -DREADELF=${CMAKE_READELF} -DELF=$<TARGET_FILE:remote_arm11>
		-P "${CMAKE_SOURCE_DIR}/cmake/check_arm11.cmake"
	VERBATIM
)
