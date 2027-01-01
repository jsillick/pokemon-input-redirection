// SPDX-License-Identifier: GPL-3.0-or-later
/*
    Remote input for DS games. Runs on the ARM7 next to the game.

    There are no threads and we must not use any of the game's hardware (timers, DMA, interrupts). So everything runs on
    a separate stack that gets a bit of time once per frame. The LCD's line counter is the only clock.
*/

#include <string.h>
#include "types.h"
#include "platform.h"
#include "wifi/input_redirection.h"
#include "wifi/wifi.h"

#define REG_VCOUNT     (*(vu16*)0x04000006)
#define LINES          (263u)
#define STACK_WORDS    (0x2000u / 4)
#define STACK_PATTERN  (0x5AC3C35Au)
#define RETRY_MS       (1000u) // The game isn't disturbed by this, and the thread in official.c waits between its tries.

void coSwitch(void **oldSp, void *newSp);

DsrShared g_shared = {0};

alignas(8) static u32 g_stack[STACK_WORDS];
static void *g_sp = NULL, *g_hostSp;

static void publish(void)
{
	g_shared.step = wifiGetStep();

	const u8 *const ip = wifiGetIp();
	if(ip != NULL) for(u32 i = 0; i < 4; i++) g_shared.ip[i] = ip[i];
	g_shared.connected = ip != NULL;
	g_shared.pressed   = inputRedirectionGetPressed();
	g_shared.touch     = inputRedirectionGetTouch();
	g_shared.packets   = inputRedirectionGetPackets();
	if(inputRedirectionHomePressed()) g_shared.home++;
	if(inputRedirectionPowerPressed()) g_shared.power++;
}

void coYield(void)
{
	publish();
	coSwitch(&g_sp, g_hostSp);
}

u32 getMs(void)
{
	return g_shared.frames * 67 / 4; // 59.83 frames per second.
}

u32 PRNG_GetRand0(void)
{
	// The counters only make sure that numbers are different when they are used again.
	static u32 pos = 0;
	const u32 val = g_shared.random[pos % 16];
	pos++;

	return val ^ g_shared.frames ^ (u32)REG_VCOUNT<<16 ^ pos<<25;
}

static void stopIfRequested(void)
{
	if(g_shared.stop == 0) return;

	wifiStop();
	publish();
	g_shared.stopped = 1;
	while(true) coYield();
}

static bool isConfigured(void)
{
	for(u32 i = 0; i < DSR_MAX_NETWORKS; i++)
		if(g_shared.networks[i].ssidSize != 0) return true;

	return false;
}

static void coMain(void)
{
	if(!isConfigured()) g_shared.error = DSR_ERR_NO_CONFIG;

	while(true)
	{
		stopIfRequested();
		if(!isConfigured())
		{
			coYield();
			continue;
		}

		const u32 start = g_shared.frames;
		g_shared.numTries++;
		u32 res = wifiStart();
		if(res == 0)
		{
			g_shared.connectFrames = g_shared.frames - start;
			g_shared.maxLines = 0;

			u32 last = getMs();
			while(res == 0)
			{
				coYield();
				stopIfRequested();

				const u32 now = getMs();
				res = wifiUpdate(now - last);
				last = now;
			}
		}

		// Keep the state for debugging.
		g_shared.error     = res;
		g_shared.errorStep = wifiGetStep();
		if(g_shared.failures == 0)
		{
			g_shared.firstError = res;
			g_shared.firstStep  = wifiGetStep()<<8;
		}
		g_shared.failures++;

		const u32 failed = getMs();
		while(getMs() - failed < RETRY_MS && g_shared.stop == 0) coYield();
	}
}

// Everything takes much less than a frame, so the number of lines in the argument isn't needed.
void run(uint32_t lines)
{
	const u32 startLine = REG_VCOUNT;
	g_shared.frames += (lines>>16 == 0 ? 1 : (lines>>16) - 1); // See DSR_RUN().

	const bool first = g_sp == NULL;
	if(first)
	{
		for(u32 i = 0; i < STACK_WORDS; i++) g_stack[i] = STACK_PATTERN;

		// What coSwitch() expects: r4-r11 and the address to continue at.
		u32 *const sp = &g_stack[STACK_WORDS - 9];
		memset(sp, 0, 8 * 4);
		sp[8] = (u32)coMain;
		g_sp = sp;
	}
	coSwitch(&g_hostSp, g_sp);

	// Check a bit of the stack per frame.
	static u32 unused = 0;
	for(u32 i = 0; i < 16; i++)
	{
		if(unused < STACK_WORDS && g_stack[unused] == STACK_PATTERN) unused++;
		else
		{
			g_shared.stackUsed = (STACK_WORDS - unused) * 4;
			unused = 0;
			break;
		}
	}

	const u32 line = REG_VCOUNT;
	const u32 used = (line >= startLine ? line - startLine : line + LINES - startLine);
	g_shared.lines = used;
	if(!first && used > g_shared.maxLines) g_shared.maxLines = used;
}
