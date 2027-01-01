# SPDX-License-Identifier: GPL-3.0-or-later
# The program as a flat binary for the DS ARM7. Its address can't be changed later: behind the ROM cache of nds-bootstrap
# (retail DS games) in the extra RAM that only the 3DS has.
set(NAME pokemon-input-redirection)
set(ARM7 -mcpu=arm7tdmi -mthumb -mthumb-interwork)
set(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker_arm7.ld")

file(MAKE_DIRECTORY "${BIN_DIR}")
set_property(SOURCE source/arm7/start.s PROPERTY COMPILE_OPTIONS -x assembler-with-cpp)

add_executable(${NAME} source/arm7/host.c source/arm7/main.c source/arm7/official.c source/arm7/start.s
	source/wifi/input_redirection.c source/wifi/net.c)
target_include_directories(${NAME} PRIVATE include ../include)
target_compile_options(${NAME} PRIVATE "$<$<COMPILE_LANGUAGE:C>:-std=gnu11;-Wall;-Wextra;-Werror;-ffreestanding;-fomit-frame-pointer;-ffunction-sections;-fdata-sections>" ${ARM7})
set_property(TARGET ${NAME} PROPERTY LINK_DEPENDS "${SCRIPT}")
target_link_options(${NAME} PRIVATE ${ARM7} -nostdlib "SHELL:-T \"${SCRIPT}\"" -Wl,--gc-sections
	-Wl,--defsym=__run_start__=0x0DFCC000 "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${NAME}.map")
target_link_libraries(${NAME} PRIVATE c gcc) # Only memcpy() and similar from newlib. There is no startup code and no system.
add_custom_command(OUTPUT "${BIN_DIR}/${NAME}.bin"
	COMMAND "${CMAKE_OBJCOPY}" -O binary $<TARGET_FILE:${NAME}> "${BIN_DIR}/${NAME}.bin"
	DEPENDS ${NAME}
	VERBATIM
)
add_custom_target(${NAME}_bin ALL DEPENDS "${BIN_DIR}/${NAME}.bin")
