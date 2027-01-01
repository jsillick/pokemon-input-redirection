// SPDX-License-Identifier: GPL-3.0-or-later
// Runs main.c of the ARM7 binary on a PC like a host would do it: When does it try to connect again and what does
// it tell the host? The WiFi code is replaced.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include "pc.h"

// Same job as coSwitch() in start.s. The saved stack pointers are replaced by contexts.
static ucontext_t g_hostCtx, g_coCtx;
static int g_inCo = 0;
#include "arm7_main.inc"

static char g_coStack[65536];
void coSwitch(void **oldSp, void *newSp)
{
	(void)oldSp; (void)newSp;
	g_inCo = !g_inCo;
	if(g_inCo) swapcontext(&g_hostCtx, &g_coCtx);
	else swapcontext(&g_coCtx, &g_hostCtx);
}

#define CHECK(x) do { if(!(x)) { printf("check failed: %s (line %d)\n", #x, __LINE__); exit(1); } } while(0)

// ---- WiFi ----
static WifiStep g_step;
static u32 g_starts, g_stops, g_startError, g_updateError, g_msSum;
static bool g_on;
static const u8 IP[4] = {192, 168, 1, 77};
WifiStep wifiGetStep(void) { return g_step; }
const u8* wifiGetIp(void) { return g_on ? IP : NULL; }
u32 wifiStart(void)
{
	const u32 res = g_startError;
	g_starts++;
	g_step = WIFI_STEP_CONNECT;
	coYield();
	if(res != 0) return res;
	g_step = WIFI_STEP_IP;
	g_on = true;
	return 0;
}
u32 wifiUpdate(const u32 ms)
{
	g_msSum += ms;
	if(g_updateError == 0) return 0;
	const u32 res = g_updateError;
	g_updateError = 0;
	g_on = false;
	return res;
}
void wifiStop(void) { g_stops++; g_on = false; }
u16 inputRedirectionGetPressed(void) { return g_on ? 0x805 : 0; }
u32 inputRedirectionGetTouch(void) { return 0; }
u32 inputRedirectionGetPackets(void) { return 0; }
static bool g_home;
bool inputRedirectionHomePressed(void) { const bool h = g_home; g_home = false; return h; }
bool inputRedirectionPowerPressed(void) { return false; }

// ---- Host ----
static void frames(const u32 n) { for(u32 i = 0; i < n; i++) run(DSR_RUN(1, 20)); }

// Seconds until the next try, rounded. The game runs at about 60 frames per second.
static u32 secondsToNextTry(void)
{
	const u32 old = g_starts;
	u32 n = 0;
	while(g_starts == old && n < 10000) { frames(1); n++; }
	CHECK(g_starts == old + 1);
	return (n + 30) / 60;
}

static void connectNow(void)
{
	g_startError = 0;
	frames(5);
	CHECK(g_shared.connected);
}

int main(int argc, char **argv)
{
	mapIo(0x4000000, 0x1000);
	getcontext(&g_coCtx); g_coCtx.uc_stack.ss_sp = g_coStack; g_coCtx.uc_stack.ss_size = sizeof(g_coStack); makecontext(&g_coCtx, coMain, 0);
	if(argc > 1) // Without networks.
	{
		frames(1000);
		CHECK(g_starts == 0 && g_shared.error == DSR_ERR_NO_CONFIG);
		return 0;
	}
	g_shared.networks[1].ssidSize = 4;

	// It never worked. The thread in official.c has its own pauses, so this one is short.
	g_startError = WIFI_ERR_NOT_FOUND; frames(2); CHECK(g_starts == 1 && g_shared.failures == 1);
	for(u32 i = 0; i < 5; i++)
	{
		CHECK(secondsToNextTry() == 1);
		frames(1); CHECK(g_shared.failures == i + 2 && !g_shared.connected && g_shared.error == WIFI_ERR_NOT_FOUND);
	}
	g_startError = 0; CHECK(secondsToNextTry() == 1); connectNow();
	CHECK(g_shared.pressed == 0x805 && memcmp((void*)g_shared.ip, IP, 4) == 0);
	g_home = true; frames(1); CHECK(g_shared.home == 1);

	// The host may not call it in every frame.
	u32 ms = g_msSum; frames(60); CHECK(g_msSum - ms >= 990 && g_msSum - ms <= 1020);
	ms = g_msSum; for(u32 i = 0; i < 20; i++) run(DSR_RUN(3, 20)); CHECK(g_msSum - ms >= 990 && g_msSum - ms <= 1020);
	ms = g_msSum; for(u32 i = 0; i < 20; i++) run(DSR_RUN(0, 20)); CHECK(g_msSum == ms);

	// The connection is lost.
	g_updateError = WIFI_ERR_LOST; g_startError = WIFI_ERR_NOT_FOUND;
	CHECK(secondsToNextTry() == 1); CHECK(g_shared.pressed == 0 && !g_shared.connected);
	g_startError = 0; CHECK(secondsToNextTry() == 1); connectNow();

	// Never again after the host has asked to stop.
	g_shared.stop = 1; frames(2); CHECK(g_shared.stopped && g_stops == 1 && !g_shared.connected);
	const u32 starts = g_starts; frames(10000); CHECK(g_starts == starts);
	printf("ARM7 reconnect test OK\n");
	return 0;
}
