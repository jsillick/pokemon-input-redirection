// Native test of the HOME/power buttons: The packets and the double press in the host.
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "types.h"
#include "platform.h"
#include "wifi/input_redirection.h"
DsrShared g_shared;
static u32 dsrFrame;
#define DSR_TWICE_FRAMES 120
typedef struct { u32 count, frame; } DsrButton;
#include "twice.inc" // dsrPressedTwice() taken from the host by extract.py.
static DsrButton dsrHome;
static u32 dsrPowerCount, dsrPowerFrame;
static u8 pmReg = 0x0D;
#define PM_CONTROL_REG 0
#define PM_SYSTEM_PWR 0x40
static bool dsrSpiBusy(void) { return false; }
static u8 readPowerManagement(int reg) { return pmReg; }
static void writePowerManagement(int reg, u8 val) { pmReg = val; }
enum { DSR_EXIT_NONE, DSR_EXIT_HOME, DSR_EXIT_POWER };
enum { DSR_WAITING, DSR_RUNNING, DSR_OFF, DSR_CONNECTING };
static int dsrError, dsrExit, saveTimer, dsrState = DSR_WAITING, left, runs;
static bool dsrMenuWanted;
static u32 dsrLostFailures;
static struct { DsrShared *shared; } header = {&g_shared};
#define dsrHeader (&header)
static void dsrConnect(void) { if(g_shared.connected) dsrState = DSR_RUNNING; }
static void dsrRun(u32 lines) { runs++; }
static void dsrLeaveGame(void) { left = dsrExit; dsrExit = DSR_EXIT_NONE; if(left == DSR_EXIT_POWER) { dsrPowerFrame = dsrFrame; pmReg |= PM_SYSTEM_PWR; } }
#include "menu.inc" // The same for dsrMenuFrame().
static void packet(u8 special, u32 size)
{
	u8 d[20] = {0xFF, 0x0F, 0, 0, 0, 0, 0, 2, 0, 8, 0x80, 0};
	d[16] = special;
	inputRedirectionHandle(d, size);
	if(inputRedirectionHomePressed()) g_shared.home++;
	if(inputRedirectionPowerPressed()) g_shared.power++;
}
static DsrButton home, power;
static int step(u8 special, u32 frames)
{
	packet(special, 20); dsrFrame += frames;
	return dsrPressedTwice(&home, g_shared.home) | dsrPressedTwice(&power, g_shared.power)<<1;
}
int main(void)
{
	dsrFrame = 500;
	assert(step(0, 3) == 0);
	for(int i = 0; i < 100; i++) assert(step(1, 3) == 0); // Held.
	inputRedirectionTick(1000);                           // Interruption while held.
	assert(step(1, 3) == 0);
	assert(g_shared.home == 1);
	assert(step(0, 200) == 0 && step(1, 3) == 0);         // Too late: Counts as the first one again.
	assert(step(0, 30) == 0 && step(1, 3) == 1);          // In time.
	assert(step(0, 300) == 0 && step(2, 3) == 0);         // HOME then power isn't twice.
	assert(step(1, 3) == 0);
	assert(step(0, 3) == 0 && step(2, 3) == 2);
	u32 h = g_shared.home; packet(1, 12); assert(g_shared.home == h); // Short packets don't have them.

	// The in-game menu.
	assert(dsrMenuFrame(true) == 0 && runs == 0);           // Remote input isn't active.
	packet(0, 20); dsrHome.count = g_shared.home; dsrPowerCount = g_shared.power;
	dsrState = DSR_RUNNING; g_shared.connected = 1; g_shared.pressed = 0xF801;
	dsrMenuWanted = true; dsrFrame += 1000;
	assert(dsrMenuFrame(true) == 0x801 && !dsrMenuWanted && runs == 1);
	packet(1, 20); packet(0, 20); assert(dsrMenuFrame(false) == 0x801 && left == 0); // Too early, an accident.
	for(int i = 0; i < 40; i++) dsrMenuFrame(false);
	assert(left == 0);
	g_shared.connected = 0; g_shared.failures = 5; assert(dsrMenuFrame(false) == 0 && dsrState == DSR_CONNECTING && dsrLostFailures == 5);
	g_shared.connected = 1; assert(dsrMenuFrame(false) == 0x801);
	saveTimer = 50; packet(1, 20); packet(0, 20); dsrMenuFrame(false); assert(left == 0); // Waits for the end of saving.
	for(int i = 0; i < 10; i++) dsrMenuFrame(false);
	assert(left == DSR_EXIT_HOME && saveTimer == 0);
	for(int i = 0; i < 2; i++)                              // Also works again after answering no.
	{
		left = 0; packet(2, 20); packet(0, 20); dsrMenuFrame(false); assert(left == DSR_EXIT_POWER && pmReg == 0x4D);
		left = 0; packet(2, 20); packet(0, 20); dsrMenuFrame(false); assert(left == 0); // Already asked.
		for(int j = 0; j < 10; j++) assert(dsrMenuFrame(false) == 0x801);
		assert(left == 0 && pmReg == 0x0D);
	}
	// Its status line. Nothing may be shown without DSREMOTE.BIN.
	u32 ip = 1;
	for(int i = 0; i < 6; i++)
	{
		dsrState = DSR_OFF; dsrError = i; assert(dsrMenuStatus(&ip) == (i == 4 ? 3 : 0) && ip == 0);
	}
	dsrError = 0; dsrState = DSR_WAITING; assert(dsrMenuStatus(&ip) == 0);
	dsrState = DSR_CONNECTING; assert(dsrMenuStatus(&ip) == 1 && ip == 0);
	g_shared.ip[0] = 192; g_shared.ip[1] = 168; g_shared.ip[2] = 1; g_shared.ip[3] = 206;
	dsrState = DSR_RUNNING; assert(dsrMenuStatus(&ip) == 2 && ip == 0xCE01A8C0);
	puts("exit test OK");
}
