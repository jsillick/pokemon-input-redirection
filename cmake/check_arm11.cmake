# SPDX-License-Identifier: GPL-3.0-or-later
# usage: cmake -DREADELF=... -DELF=... -P check_arm11.cmake
function(fail text)
	file(REMOVE "${ELF}")
	message(FATAL_ERROR "${text}")
endfunction()

# start.s can only handle one type of relocation.
execute_process(COMMAND "${READELF}" -rW "${ELF}" OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "R_ARM_[A-Z0-9_]+" types "${out}")
list(REMOVE_DUPLICATES types)
if(types AND NOT types STREQUAL "R_ARM_RELATIVE")
	fail("Only R_ARM_RELATIVE is supported, found: ${types}")
endif()

# Newer versions have unaligned accesses. The C library for them uses these, but they are not enabled in AGB_FIRM.
execute_process(COMMAND "${READELF}" -A "${ELF}" OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
if(NOT out MATCHES "Tag_CPU_arch: (v4T|v5T)\n")
	fail("The program or a library in it is not for ARMv5T or older:\n${out}")
endif()
