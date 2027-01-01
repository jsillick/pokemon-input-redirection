// SPDX-License-Identifier: GPL-3.0-or-later
// Remote input next to the official Wi-Fi binaries of nds-bootstrap, see official.c.
#pragma once

#include "types.h"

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
} OfficialStatus;

extern OfficialStatus g_officialStatus;

// Makes the binary use our functions. False: Not there or an unknown version, nothing has changed.
bool officialPatch(void);

const u8* officialMac(void); // In host.c.
