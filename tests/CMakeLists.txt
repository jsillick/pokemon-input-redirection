# SPDX-License-Identifier: GPL-3.0-or-later
# Tests for the PC: ctest --test-dir build --output-on-failure
set(ROOT "${PROJECT_SOURCE_DIR}")
set(INC "${CMAKE_CURRENT_BINARY_DIR}")
set(WIFI ar6k_boot ar6k_htc ar6k_sdio ar6k_wmi input_redirection net wifi wpa wpa_crypto)
list(TRANSFORM WIFI PREPEND "${ROOT}/core/source/wifi/")
list(TRANSFORM WIFI APPEND ".c")

function(add_test_program name)
	add_executable(${name} ${ARGN})
	set_target_properties(${name} PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
	target_include_directories(${name} PRIVATE "${ROOT}/core/include" "${ROOT}/include" "${INC}")
	# The same for all build types: The checks use assert() and the sanitizers need symbols for line numbers.
	target_compile_options(${name} PRIVATE -g -O1 -UNDEBUG -w)
endfunction()

function(sanitize name)
	target_compile_options(${name} PRIVATE ${ARGN} -fno-sanitize=alignment)
	target_link_options(${name} PRIVATE ${ARGN})
endfunction()

function(extract output input)
	add_custom_command(OUTPUT "${INC}/${output}"
		COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/extract.py" "${input}" "${INC}/${output}" ${ARGN}
		DEPENDS "${input}" "${CMAKE_CURRENT_SOURCE_DIR}/extract.py"
		VERBATIM
	)
endfunction()

function(add_python_test name script)
	add_test(NAME ${name} COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/${script}" ${ARGN})
	set_property(TEST ${name} PROPERTY SKIP_RETURN_CODE 77)
endfunction()

# The WiFi code against a simulated chip and router.
add_test_program(sim sim.c ${WIFI})
add_test_program(sim_arm11 sim.c ${WIFI})
target_compile_definitions(sim_arm11 PRIVATE __ARM11__)
foreach(name sim sim_arm11)
	sanitize(${name} -fsanitize=address,undefined)
	add_test(NAME ${name} COMMAND ${name})
endforeach()

# When it connects again and what it does without settings.
add_test_program(arm7_test arm7_test.c)
sanitize(arm7_test -fsanitize=undefined)
add_test(NAME reconnect_arm7 COMMAND arm7_test)
add_test(NAME reconnect_arm7_no_networks COMMAND arm7_test config)
add_test_program(arm11_test arm11_test.c)
target_compile_definitions(arm11_test PRIVATE __ARM11__)
add_test(NAME reconnect_arm11 COMMAND arm11_test)
add_test(NAME reconnect_arm11_no_networks COMMAND arm11_test config)
add_test(NAME reconnect_arm11_no_firmware COMMAND arm11_test fw)

# HOME, POWER and the in-game menu in DSi mode.
set(HOST_C "${ROOT}/core/source/arm7/host.c")
extract(host.inc "${HOST_C}" --defines "(?!REG_)[A-Z_]+ *(\\(|BIT\\()")
extract(host2.inc "${HOST_C}" "static void callCore" "static void checkHomePower" "static void openMenu" "static void lostConnection"
	"static void updateMenuStatus" "static void connect" "static uint32_t menuFrame")
add_test_program(host_test host_test.c "${INC}/host.inc" "${INC}/host2.inc")
sanitize(host_test -fsanitize=address,undefined)
add_test(NAME menu_dsi_mode COMMAND host_test)

# How games are changed when they are started without nds-bootstrap.
extract(launcher.inc "${ROOT}/core/source/arm7/launcher.c" --defines "(VENEER|LDR_|BX_)" "static u32* findVblank"
	"static bool isWram" "static u32* findVblankTitle" "static u32 patchKeysTitle" "static u32* findResetTitle" "static bool patchKeysArm" "static bool patchKeysThumb" "static u32 patchKeys" "static bool usesSdk5")
add_test_program(launcher_test launcher_test.c "${INC}/launcher.inc")
add_test(NAME launcher COMMAND launcher_test)

# The finished files.
add_python_test(core_header header_test.py "${BIN_DIR}/core_3ds.bin" "${ROOT}/include")
add_python_test(gbaremote_file gbaremote_test.py "${BIN_DIR}")

# These need the fork of nds-bootstrap.
set(RETAIL "${NDS_BOOTSTRAP_DIR}/retail")
set(HOST_H "${RETAIL}/cardenginei/arm7/include/ds_remote_host.h")
set(BOOTSTRAP_TESTS menu_ds_mode rom_map copies hooks_twlsdk hooks_twlsdk3)
if(NOT EXISTS "${HOST_H}")
	message(STATUS "The nds-bootstrap fork was not found in ${NDS_BOOTSTRAP_DIR}. Its tests are skipped.")
	foreach(name ${BOOTSTRAP_TESTS})
		add_test(NAME ${name} COMMAND Python3::Interpreter -c
			"print('Needs the nds-bootstrap fork. Set NDS_BOOTSTRAP_DIR and run cmake again.'); raise SystemExit(77)")
		set_property(TEST ${name} PROPERTY SKIP_RETURN_CODE 77)
	endforeach()
else()
	extract(twice.inc "${HOST_H}" "static bool dsrPressedTwice")
	extract(menu.inc "${HOST_H}" --defines DSR_MENU "static void dsrCheckPower" "static void dsrEndPowerOff"
		"static void dsrCheckLost" "u32 dsrMenuStatus" "u32 dsrMenuFrame")
	add_test_program(exit_test exit_test.c "${ROOT}/core/source/wifi/input_redirection.c" "${INC}/twice.inc" "${INC}/menu.inc")
	sanitize(exit_test -fsanitize=address,undefined)
	add_test(NAME menu_ds_mode COMMAND exit_test)
	add_python_test(rom_map rom_map_test.py "${RETAIL}/bootloaderi/source/arm7/main.arm7.c"
		"${RETAIL}/common/include/locations.h" "${CMAKE_CURRENT_BINARY_DIR}")
	add_python_test(copies copies_test.py "${ROOT}" "${NDS_BOOTSTRAP_DIR}")
	foreach(sdk twlsdk twlsdk3)
		set(dir "${CMAKE_CURRENT_BINARY_DIR}/${sdk}") # They run at the same time with ctest -j.
		file(MAKE_DIRECTORY "${dir}")
		add_python_test(hooks_${sdk} hook_test.py "${RETAIL}/cardenginei/arm7_${sdk}/build/cardenginei_arm7_${sdk}.elf"
			"${DEVKITPRO}/devkitARM/bin/arm-none-eabi-nm" "${dir}")
	endforeach()
endif()

get_property(names DIRECTORY PROPERTY TESTS)
set_property(TEST ${names} PROPERTY TIMEOUT 60)
