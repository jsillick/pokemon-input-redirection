// SPDX-License-Identifier: GPL-3.0-or-later
// Remote input next to the official Wi-Fi binaries of nds-bootstrap, see official.c.
#pragma once

#include "types.h"

typedef enum
{
	PHASE_NONE = 0, // It never ran.
	PHASE_SLEEP, PHASE_LOCK, PHASE_OPEN, PHASE_STOP, PHASE_SCAN, PHASE_SLOT_0, PHASE_SLOT_1, PHASE_SLOT_2, PHASE_SEND
} OfficialPhase;

// For RAM dumps. No network names, keys or addresses in here.
typedef struct
{
	u32 magic;
	u32 patched;      // The binary is a known one and calls us.
	u32 boots;        // Starts of the game including soft resets.
	u32 link;         // 4: Connected.
	u32 tries, openErrors, links;
	s32 networks;     // Found by our last scan, -1: failed.
	u32 received, dropped, sent, sendErrors;
	u32 gameOpens, gameScans, gameJoins, gameStops;
	u32 sharedJoins;  // The game got the connection that we already had.
	u32 toGame, fromGame;
	u32 steps;        // Of our thread. It sleeps after each one.
	u32 phase;        // OfficialPhase, what the thread is doing.
	u32 frames;       // All that we got from the chip.
} OfficialStatus;

extern OfficialStatus g_officialStatus;

// Makes the binary use our functions. False: Not there or an unknown version, nothing has changed.
bool officialPatch(void);

// Call in each VBlank. Starts our thread.
void officialVblank(void);

// The state in 32 bits for the in-game menu while there is no connection, the bits are in official.c.
u32 officialSummary(void);

const u8* officialMac(void); // In host.c.
