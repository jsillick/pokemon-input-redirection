# SPDX-License-Identifier: GPL-3.0-or-later
#
#   cmake -B build
#   cmake --build build                          The program (build/bin) and the tests
#   ctest --test-dir build --output-on-failure   Runs the tests
#
# The program needs devkitARM and the tests the compiler of the PC. CMake can only use one at a time, so this file is
# used twice: The normal build starts another one for the program.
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
	add_subdirectory(core)
	return()
endif()

set(default "/opt/devkitpro")
if(NOT "$ENV{DEVKITPRO}" STREQUAL "")
	set(default "$ENV{DEVKITPRO}")
endif()
set(DEVKITPRO "${default}" CACHE PATH "Folder of devkitPro")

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
	BUILD_ALWAYS TRUE
	USES_TERMINAL_BUILD TRUE
	INSTALL_COMMAND ""
	BUILD_BYPRODUCTS "${BIN_DIR}/pokemon-input-redirection.bin"
)

enable_testing()
add_subdirectory(tests)
