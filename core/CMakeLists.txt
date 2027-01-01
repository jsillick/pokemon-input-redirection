# SPDX-License-Identifier: GPL-3.0-or-later
# The WiFi code as flat binaries.
# ARM7 (DS games). The address can't be changed later.
#  core_3ds: Behind the ROM cache of nds-bootstrap (retail DS games) in the extra RAM that only the 3DS has.
#  core_dsi: In normal RAM. Only for the test program.
#  pokemon-input-redirection: For nds-bootstrap with its own WPA2 support (DSI_WIFI). The one for the SD card.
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

file(MAKE_DIRECTORY "${BIN_DIR}")
set_property(SOURCE source/arm7/start.s source/arm7/launcher.s PROPERTY COMPILE_OPTIONS -x assembler-with-cpp)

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

# Uses the Wi-Fi code of nds-bootstrap's DSI_WIFI option instead of our own, see official.c. No firmware file needed.
add_executable(pokemon-input-redirection source/arm7/host.c source/arm7/main.c source/arm7/official.c source/arm7/start.s source/arm7/tmio.c
	source/wifi/input_redirection.c source/wifi/net.c)
target_include_directories(pokemon-input-redirection PRIVATE include ../include)
target_compile_options(pokemon-input-redirection PRIVATE "$<$<COMPILE_LANGUAGE:C>:${OPTIONS}>" ${ARM7})
target_compile_definitions(pokemon-input-redirection PRIVATE OFFICIAL)
target_link_options(pokemon-input-redirection PRIVATE ${ARM7} -Wl,--defsym=__run_start__=0x0DFCC000)
add_binary(pokemon-input-redirection linker_arm7.ld)
