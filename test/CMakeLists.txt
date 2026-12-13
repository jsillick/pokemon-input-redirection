# SPDX-License-Identifier: GPL-3.0-or-later
# Test program for the console: cmake --build build --target test_program
# Needs libnds. These are set in the normal build, for example with cmake -B build -DWIFI_FW=...
#  WIFI_FW:      wifi_fw.bin. Never share the result if it contains this file.
#  CIA_TEMPLATE: Another homebrew CIA for the parts that can't be made here. Without it there is only a .nds file.
set(NAME ds_remote_test)
set(CALICO "${DEVKITPRO}/calico")
set(LIBNDS "${DEVKITPRO}/libnds")
set(GENERATED "${CMAKE_CURRENT_BINARY_DIR}/generated")

find_program(NDSTOOL ndstool HINTS "${DEVKITPRO}/tools/bin")
find_program(BIN2S bin2s HINTS "${DEVKITPRO}/tools/bin")
if(NOT NDSTOOL OR NOT BIN2S OR NOT EXISTS "${LIBNDS}/lib/libnds9.a" OR NOT EXISTS "${LIBNDS}/lib/libfat.a" OR NOT EXISTS "${CALICO}/lib/libcalico_ds9.a")
	message(STATUS "The test program is not available: ndstool, bin2s, libnds, libfat or calico is missing.")
	add_custom_target(test_program
		COMMAND "${CMAKE_COMMAND}" -E echo "ndstool, bin2s, libnds, libfat or calico is missing. Install them and run cmake again."
		COMMAND "${CMAKE_COMMAND}" -E false
	)
	return()
endif()

# Puts a file into the program as an array.
file(MAKE_DIRECTORY "${GENERATED}")
set(DATA)
function(add_data file)
	get_filename_component(base "${file}" NAME)
	string(MAKE_C_IDENTIFIER "${base}" id)
	add_custom_command(OUTPUT "${GENERATED}/${id}.s" "${GENERATED}/${id}.h"
		COMMAND "${BIN2S}" -a 4 -H "${GENERATED}/${id}.h" "${file}" > "${GENERATED}/${id}.s"
		DEPENDS "${file}" ${ARGN}
	)
	set_property(SOURCE "${GENERATED}/${id}.s" PROPERTY COMPILE_OPTIONS -x assembler-with-cpp)
	set(DATA ${DATA} "${GENERATED}/${id}.s" "${GENERATED}/${id}.h" PARENT_SCOPE)
endfunction()
add_data("${BIN_DIR}/core_3ds.bin" core_3ds_bin)
add_data("${BIN_DIR}/core_dsi.bin" core_dsi_bin)
if(WIFI_FW)
	if(NOT EXISTS "${WIFI_FW}")
		message(FATAL_ERROR "WIFI_FW doesn't exist: ${WIFI_FW}")
	endif()
	configure_file("${WIFI_FW}" "${CMAKE_CURRENT_BINARY_DIR}/wifi_fw.bin" COPYONLY)
	add_data("${CMAKE_CURRENT_BINARY_DIR}/wifi_fw.bin")
else()
	file(REMOVE "${GENERATED}/wifi_fw_bin.h" "${GENERATED}/wifi_fw_bin.s" "${CMAKE_CURRENT_BINARY_DIR}/wifi_fw.bin")
endif()

function(add_part cpu)
	set(target test_arm${cpu})
	add_executable(${target} EXCLUDE_FROM_ALL ${ARGN})
	target_include_directories(${target} PRIVATE . ../include "${GENERATED}")
	target_include_directories(${target} SYSTEM PRIVATE "${CALICO}/include" "${LIBNDS}/include")
	target_compile_definitions(${target} PRIVATE __NDS__ $<$<COMPILE_LANGUAGE:C>:ARM${cpu}>)
	target_compile_options(${target} PRIVATE -g ${ARCH} "$<$<COMPILE_LANGUAGE:C>:-Wall;-Werror;-ffunction-sections;-fdata-sections>")
	target_link_options(${target} PRIVATE "-specs=${CALICO}/share/ds${cpu}.specs" -g ${ARCH}
		"-L${CALICO}/lib" "-L${LIBNDS}/lib" "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${target}.map")
endfunction()

set(ARCH -march=armv4t -mtune=arm7tdmi -mthumb)
add_part(7 arm7/source/main.c)
target_compile_options(test_arm7 PRIVATE $<$<COMPILE_LANGUAGE:C>:-Os>)
target_link_libraries(test_arm7 PRIVATE nds7 calico_ds7)

set(ARCH -march=armv5te -mtune=arm946e-s)
add_part(9 ${DATA} arm9/source/main.c)
target_compile_options(test_arm9 PRIVATE $<$<COMPILE_LANGUAGE:C>:-O2>)
target_link_libraries(test_arm9 PRIVATE fat nds9 calico_ds9)

# DSi title type (homebrew) with access to the SCFG registers on the ARM7.
add_custom_command(OUTPUT "${BIN_DIR}/${NAME}.nds"
	COMMAND "${NDSTOOL}" -c "${BIN_DIR}/${NAME}.nds" -7 $<TARGET_FILE:test_arm7> -9 $<TARGET_FILE:test_arm9>
		-b "${CALICO}/share/nds-icon.bmp" "DS remote input test;Wi-Fi input receiver;Homebrew"
		-g KRMA 00 DSREMOTETEST -z 80040000 -u 00030004
	DEPENDS test_arm7 test_arm9
	VERBATIM
)
set(RESULT "${BIN_DIR}/${NAME}.nds")

if(CIA_TEMPLATE)
	add_custom_command(OUTPUT "${BIN_DIR}/${NAME}.cia"
		COMMAND "${CMAKE_COMMAND}" -E env "CIA_TEMPLATE=${CIA_TEMPLATE}"
			"${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/make_cia.py" "${BIN_DIR}/${NAME}.nds" "${BIN_DIR}/${NAME}.cia"
		DEPENDS "${BIN_DIR}/${NAME}.nds" "${CIA_TEMPLATE}" "${CMAKE_SOURCE_DIR}/tools/make_cia.py"
		VERBATIM
	)
	list(APPEND RESULT "${BIN_DIR}/${NAME}.cia")
endif()
add_custom_target(test_program DEPENDS ${RESULT})
