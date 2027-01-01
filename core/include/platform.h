// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "types.h"
#include "ds_remote.h"

extern DsrShared g_shared;


// Gives control back to the host until the next frame.
void coYield(void);

// In steps of one frame.
u32 getMs(void);

u32 PRNG_GetRand0(void);
