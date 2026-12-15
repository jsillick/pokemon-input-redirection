// SPDX-License-Identifier: GPL-3.0-or-later
// Shared between the ARM9 and ARM7 parts of the test program.
#pragma once

#include "ds_remote.h"
#include "ram/ramtest.h"

enum { HOST_WAITING = 0, HOST_RUNNING = 1, HOST_NO_DSI = 2, HOST_BAD_CORE = 3 };

// When the test asks the chip for its version.
enum
{
	PROBE_START = 0,  // Before anything else.
	PROBE_START_SLOW, // Again with the slow clock and 1 bit bus.
	PROBE_RTC,        // After calico's RTC, power management and touch init.
	PROBE_PM,
	PROBE_TOUCH,
	PROBE_CORE,       // After copying the core.
	PROBE_CLOCK,      // After enabling the clock for the chip.
	PROBE_CORE_IDLE,  // After the core ran without doing anything.
	PROBE_FAILED,     // After the core failed for the first time.
	NUM_PROBES
};

typedef struct
{
	// Written by the ARM9.
	struct
	{
		uint32_t core[2];      // Binary for the RAM of the 3DS and for normal RAM.
		uint32_t coreSize[2];
		uint32_t firmware;     // wifi_fw.bin or NULL.
		uint32_t firmwareSize;
		volatile uint32_t lines;
		volatile uint32_t stop;
		volatile uint32_t resetMax;
		volatile uint32_t startSd;
		uint32_t firstSwitch;  // Only for test 18, see ram/ramtest.h.
	} control __attribute__((aligned(32)));

	// Written by the ARM7.
	struct
	{
		uint32_t host;
		volatile uint32_t probe;
		uint32_t coreAddr;
		uint32_t coreEnd;
		uint32_t scfgExt;
		uint32_t early[3];     // GPIO, POWCNT and SCFG_WL at the start.
		uint32_t gpioWifi;     // Now.
		uint32_t powcnt;
		uint32_t probes[NUM_PROBES]; // Bit 31: Done, bit 22: No answer, bits 0-15: Answer.
		volatile uint32_t sdReady;
		uint32_t networks;     // Bit mask of usable slots.
		DsrShared shared;      // Without keys.
		RamTest ram;           // Only for test 18.
	} status __attribute__((aligned(32)));
	uint8_t end[0] __attribute__((aligned(32)));
} TestBlock;
