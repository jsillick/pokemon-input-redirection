# SPDX-License-Identifier: GPL-3.0-or-later
# usage: cmake -DREADELF=... -DELF=... -P check_relocations.cmake
# start.s of the ARM11 program can only handle one type of relocation.
execute_process(COMMAND "${READELF}" -rW "${ELF}" OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "R_ARM_[A-Z0-9_]+" types "${out}")
list(REMOVE_DUPLICATES types)
if(types AND NOT types STREQUAL "R_ARM_RELATIVE")
	file(REMOVE "${ELF}")
	message(FATAL_ERROR "Only R_ARM_RELATIVE is supported, found: ${types}")
endif()
