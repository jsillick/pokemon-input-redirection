// SPDX-License-Identifier: GPL-3.0-or-later
// Between launcher.s, launcher.c and host.c.
#pragma once

// What the ARM7 tells the ARM9. The ARM9 keeps the memory of the 3DS accessible up to LAUNCHER_NO_KEYS.
#define LAUNCHER_OK          1
#define LAUNCHER_NO_KEYS     2 // X and Y may not work well.
#define LAUNCHER_NO_NETWORK  3
#define LAUNCHER_FAILED      4
#define LAUNCHER_ARM9_DONE   5

#ifndef __ASSEMBLER__
#include "types.h"
#include "platform.h"

void hostInit(DsrHostConfig *config);
void hostUseLauncher(void); // Before hostInit(): The memory is the one of a DS.
u32 hostNetworks(void);       // Number of usable networks.

#define HOST_STATUS_SIZE  (41u * 4) // Of g_hostStatus.
#endif
