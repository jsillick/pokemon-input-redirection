// SPDX-License-Identifier: GPL-3.0-or-later
// Native test of HOME, POWER and the status line of the in-game menu. extract.py takes the functions out of host.c.
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "types.h"
#include "platform.h"
DsrShared g_shared;
static u32 dsrFrame = 1000, timer, left, runs;
static DsrMenu menu;
static struct { volatile uint32_t *saveTimer; DsrMenu *menu; } g_config = {&timer, &menu};
enum { WAITING, CONNECTING, RUNNING, OFF };
static struct { u32 state, lastRun, connectFrames; } g_hostStatus;
static bool g_worked, off, busy;
static u32 g_lostFailures, g_homeCount, g_homeFrame, g_powerCount, g_powerFrame;
static bool g_wantHome, g_wantPower;
static bool spiBusy(void) { return busy; }
static void setPowerOff(const bool o) { off = o; }
static void leaveToHome(void) { left++; g_wantHome = false; }
static void run(u32 lines) { runs++; }
#include "host.inc"
static void frame(void) { dsrFrame++; checkHomePower(); updateMenuStatus(); }
static void frames(const u32 n) { for(u32 i = 0; i < n; i++) frame(); }
int main(void)
{
	// Nothing is shown before we connect, and the buttons do nothing.
	frame(); assert(menu.status[0] == 0 && menu.status[1] == 0);
	g_shared.home = 2; g_shared.power = 1; frame(); assert(left == 0 && !off);
	g_homeCount = 2; g_powerCount = 1;
	g_hostStatus.state = CONNECTING; frame(); assert(menu.status[0] == 0 && menu.status[1] == 1<<24);
	connect(); assert(runs == 1 && g_hostStatus.state == CONNECTING && !g_worked);

	// The address is shown while connected.
	g_shared.ip[0] = 192; g_shared.ip[1] = 168; g_shared.ip[2] = 1; g_shared.ip[3] = 206;
	g_shared.connected = 1; connect(); assert(g_hostStatus.state == RUNNING && g_worked);
	frame(); assert(menu.status[0] == 0xA8C0<<8 && menu.status[1] == (0xCE01<<8 | 2<<24));

	// HOME must be pressed twice in a short time.
	g_shared.home++; frames(130); g_shared.home++; frame(); assert(left == 0);
	g_shared.home++; frame(); assert(left == 1);

	// Not while the game saves.
	frames(200); timer = 10; g_shared.home++; frame(); g_shared.home++; frames(5); assert(left == 1);
	timer = 0; frame(); assert(left == 2);

	// POWER once. Doesn't keep asking, and works again after answering no.
	for(int i = 0; i < 2; i++)
	{
		busy = true; g_shared.power++; frame(); assert(!off);
		busy = false; frame(); assert(off);
		frames(10); assert(!off);
	}

	// Connects again after losing the connection, but gives up after some tries.
	g_shared.connected = 0; g_shared.failures = 3; lostConnection(); frame(); assert(menu.status[1] == 1<<24);
	g_shared.failures += RECONNECT_TRIES - 1; connect(); assert(g_hostStatus.state == CONNECTING);
	g_shared.failures++; connect(); frame(); assert(g_hostStatus.state == OFF && menu.status[1] == 3<<24);
	puts("HOME and POWER test OK");
}
