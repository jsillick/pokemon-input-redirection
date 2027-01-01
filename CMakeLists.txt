# SPDX-License-Identifier: GPL-3.0-or-later
#
#   cmake -B build
#   cmake --build build                          The programs (build/bin) and the tests
#   ctest --test-dir build --output-on-failure   Runs the tests
#   cmake --build build --target test_program    Test program for the console, see test/CMakeLists.txt
#
# The programs need devkitARM and the tests the compiler of the PC. CMake can only use one at a time, so this file is
# used twice: The normal build starts another one for the programs.
cmake_minimum_required(VERSION 3.20)
project(pokemon_input_redirection LANGUAGES C)

get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT multi_config AND NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

if(CMAKE_CROSSCOMPILING)
	enable_language(ASM)
	set(CMAKE_EXECUTABLE_SUFFIX .elf)
	# The build type is for the C code. These flags do nothing useful for the few .s files.
	foreach(type DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
		set(CMAKE_ASM_FLAGS_${type} "")
	endforeach()
	find_package(Python3 REQUIRED COMPONENTS Interpreter)
	add_subdirectory(core)
	add_subdirectory(test)
	return()
endif()

set(default "/opt/devkitpro")
if(NOT "$ENV{DEVKITPRO}" STREQUAL "")
	set(default "$ENV{DEVKITPRO}")
endif()
set(DEVKITPRO "${default}" CACHE PATH "Folder of devkitPro")
set(NDS_BOOTSTRAP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../nds-bootstrap" CACHE PATH "The nds-bootstrap fork. Only needed for some tests")
set(WIFI_FW "" CACHE FILEPATH "wifi_fw.bin. Only needed for the test program")
set(CIA_TEMPLATE "" CACHE FILEPATH "Another homebrew CIA. Only needed for the test program")

if(NOT EXISTS "${DEVKITPRO}/devkitARM/bin")
	message(FATAL_ERROR "devkitARM was not found in ${DEVKITPRO}. Install it or use -DDEVKITPRO=<folder>.")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

include(ExternalProject)
set(BIN_DIR "${CMAKE_CURRENT_BINARY_DIR}/bin")
set(PROGRAMS_DIR "${CMAKE_CURRENT_BINARY_DIR}/programs")
ExternalProject_Add(programs
	SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}"
	BINARY_DIR "${PROGRAMS_DIR}"
	PREFIX "${CMAKE_CURRENT_BINARY_DIR}/programs-prefix"
	CMAKE_ARGS
		"-DCMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/devkitarm.cmake"
		"-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}"
		"-DDEVKITPRO=${DEVKITPRO}"
		"-DBIN_DIR=${BIN_DIR}"
		"-DWIFI_FW=${WIFI_FW}"
		"-DCIA_TEMPLATE=${CIA_TEMPLATE}"
		"-DPython3_EXECUTABLE=${Python3_EXECUTABLE}"
	BUILD_ALWAYS TRUE
	USES_TERMINAL_BUILD TRUE
	INSTALL_COMMAND ""
	BUILD_BYPRODUCTS "${BIN_DIR}/core_3ds.bin" "${BIN_DIR}/core_dsi.bin" "${BIN_DIR}/pokemon-input-redirection.bin"
)
add_custom_target(test_program
	COMMAND "${CMAKE_COMMAND}" --build "${PROGRAMS_DIR}" --target test_program
	DEPENDS programs
	USES_TERMINAL
	VERBATIM
)

enable_testing()
add_subdirectory(tests)
