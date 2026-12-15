// SPDX-License-Identifier: GPL-3.0-or-later
// Test 18: What damages the firmware in the RAM of the Wi-Fi chip? See core.c.
#pragma once

#include <stdint.h>

#define RAM_TEST_MAGIC  (0x38315354u) // "TS18"

enum { SWITCH_NORMAL = 0, SWITCH_FAST = 1 }; // For the first result. Bigger values are ms between off and on.

enum
{
	RAM_LEFTOVER = 0, // What the 3DS side left, after the switch that was chosen.
	RAM_REREAD,       // Uploaded firmware read twice. Must be 0 or the other results mean nothing.
	RAM_RUN_CONTROL,  // Firmware running, no switch. What it changes by itself.
	RAM_RUN_FAST,     // With the firmware running, like when a game starts.
	RAM_RUN_NORMAL,
	RAM_RUN_2MS,
	RAM_RUN_10MS,
	RAM_RUN_100MS,
	RAM_ROM_NORMAL,   // Uploaded but not started.
	RAM_ROM_100MS,
	RAM_DS_MODE,      // Firmware running, only GPIO_WIFI changed to the radio of the DS and back.
	NUM_RAM_RESULTS
};

typedef struct
{
	uint32_t done;
	uint32_t error;    // See ar6k_sdio.h and ar6k_boot.h. The numbers below are invalid if it's not 0.
	uint32_t gap;      // Between off and on in timer ticks (1.9 us).
	uint32_t compared; // Words. The firmware changes some itself while it runs, these are not counted.
	uint32_t wrong;
	uint32_t cleared;  // Bits that should be 1.
	uint32_t set;      // Bits that should be 0.
} RamResult;

typedef struct
{
	uint32_t magic;
	uint32_t current;  // Running test. NUM_RAM_RESULTS: Finished.
	uint32_t failed;   // Error that stopped everything. After most errors the next test still runs.
	uint32_t hash;     // Of the reference, to compare it with wifi_fw.bin on the PC.
	uint32_t old[3];   // The leftover words that were on the screen in test 14-16: 524C00, 527000, 53FE18.
	RamResult results[NUM_RAM_RESULTS];
} RamTest;
