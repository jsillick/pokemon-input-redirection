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
#include "twice.inc" // dsrPressedTwice() taken from the host by run.sh.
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
	puts("exit test OK");
}
