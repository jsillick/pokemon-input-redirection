#pragma once

/*
 *   This file is part of Luma3DS
 *   Copyright (C) 2026 Luma3DS contributors
 *
 *   This program is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, either version 3 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "types.h"


#ifdef __cplusplus
extern "C"
{
#endif

// The connection of remote input, see official.c.

// Errors.
#define WIFI_ERR_NOT_FOUND     (9u)  // The network was not found.
#define WIFI_ERR_DISCONNECTED  (11u)
#define WIFI_ERR_LOST          (15u) // The network doesn't answer anymore.

typedef enum
{
	WIFI_STEP_CONNECT   = 3u,
	WIFI_STEP_IP        = 20u // Connected, waiting for an address or done.
} WifiStep;

// Waits until we are connected and have an IP address. Returns an error if that takes too long.
u32 wifiStart(void);

// Handles received packets. Must be called regularly with the passed time.
// Doesn't wait for packets. Returns an error if the connection is lost.
u32 wifiUpdate(const u32 ms);

void wifiStop(void);

WifiStep wifiGetStep(void);

// Returns the IP address or NULL.
const u8* wifiGetIp(void);

#ifdef __cplusplus
} // extern "C"
#endif
