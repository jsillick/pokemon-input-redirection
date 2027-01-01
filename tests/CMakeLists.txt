# SPDX-License-Identifier: GPL-3.0-or-later
# Tests for the PC: ctest --test-dir build --output-on-failure
set(ROOT "${PROJECT_SOURCE_DIR}")
set(INC "${CMAKE_CURRENT_BINARY_DIR}")

function(add_test_program name)
	add_executable(${name} ${ARGN})
	set_target_properties(${name} PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
	target_include_directories(${name} PRIVATE "${ROOT}/core/include" "${ROOT}/include" "${INC}")
	# The same for all build types: The checks use assert() and the sanitizers need symbols for line numbers.
	target_compile_options(${name} PRIVATE -g -O1 -UNDEBUG -w)
	target_compile_definitions(${name} PRIVATE IO_MAP=0x400000000000ull) # See pc.h
	if(APPLE)
		target_compile_definitions(${name} PRIVATE _XOPEN_SOURCE=700 _DARWIN_C_SOURCE) # For ucontext.h
	endif()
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

# The network code and the packets of the apps against a simulated router.
if(APPLE)
	# net.c puts a variable into the section .data, which has another name there. It only matters for the console.
	set_source_files_properties("${ROOT}/core/source/wifi/net.c" PROPERTIES COMPILE_OPTIONS "-Dsection(x)=unused")
endif()
add_test_program(net_test net_test.c "${ROOT}/core/source/wifi/net.c" "${ROOT}/core/source/wifi/input_redirection.c")
sanitize(net_test -fsanitize=address,undefined)
add_test(NAME network COMMAND net_test)

# When it connects again and what it does without settings.
extract(arm7_main.inc "${ROOT}/core/source/arm7/main.c" --all --replace 0x04000006 "(IO_MAP + 0x04000006)")
add_test_program(arm7_test arm7_test.c "${INC}/arm7_main.inc")
sanitize(arm7_test -fsanitize=undefined)
add_test(NAME reconnect COMMAND arm7_test)
add_test(NAME reconnect_no_networks COMMAND arm7_test config)

# HOME, POWER and the status line of the in-game menu.
set(HOST_C "${ROOT}/core/source/arm7/host.c")
extract(host.inc "${HOST_C}" --defines "(?!REG_)[A-Z_]+ *(\\(|BIT\\()" "static void checkHomePower" "static void lostConnection"
	"static void updateMenuStatus" "static void connect")
add_test_program(host_test host_test.c "${INC}/host.inc")
sanitize(host_test -fsanitize=address,undefined)
add_test(NAME home_power COMMAND host_test)

# The finished file.
add_test(NAME header COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/header_test.py"
	"${BIN_DIR}/pokemon-input-redirection.bin" "${ROOT}/include")

# Needs the package unicorn and the binaries of https://github.com/mikelan98/DSi-Wi-Fi-binaries, which we can't include.
if(DSI_WIFI_BINARIES_DIR)
	add_test(NAME official COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/official_test.py"
		"${PROJECT_BINARY_DIR}/programs/core/pokemon-input-redirection.elf" "${DSI_WIFI_BINARIES_DIR}")
	# It uses arm-none-eabi-nm and -objcopy.
	set_property(TEST official PROPERTY ENVIRONMENT "PATH=${DEVKITPRO}/devkitARM/bin:$ENV{PATH}")
endif()

get_property(names DIRECTORY PROPERTY TESTS)
set_property(TEST ${names} PROPERTY TIMEOUT 60)
