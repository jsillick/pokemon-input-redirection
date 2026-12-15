// SPDX-License-Identifier: GPL-3.0-or-later
// Test 18 (test/ram/core.c) against a simulated chip. Its RAM loses bits if function 1 is off for too long.
#include <string.h>
#include "pc.h"
#include "../test/ram/core.c"

#define CHECK(x) do { if(!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while(0)

DsrShared g_shared;
static DsrTry simTry;
static u32 now, offSince;
static u32 decayMs, silentMs;        // Gaps that damage the RAM or the chip.
static bool dsModeHurts, silent, running;
static u8 ram[0x20000], func0[0x200], win[12], in[600], out[16];
static u32 inSize, outPos, outSize, lzPos, injected;

DsrTry* curTry(void) { return &simTry; }
void coBlock(const bool b) { (void)b; }
void coYield(void) { now++; }
void coPoll(void) {}
void coWait(void) { now++; }
u32 getMs(void) { return now; }
void TIMER_sleepMs(const u32 ms)
{
	now += ms;
	if(dsModeHurts && (REG_GPIO_WIFI & GPIO_WIFI_DS)) ram[0x7000] ^= 1;
}
void TIMER_sleepUs(const u32 us) { (void)us; }

static u32* word(const u32 a) { CHECK(a >= 0x520000 && a < 0x540000 && a % 4 == 0); return (u32*)&ram[a - 0x520000]; }
static u32 get(const u32 a)
{
	if(a == SOC_CHIP_ID) return 0x0D000001;
	if(a == SOC_RESET_CAUSE) return 2;
	if(running) (*word(0x53FE20))++; // The firmware works with its data.
	return *word(a);
}
static void put(const u32 a, const u32 v)
{
	CHECK(a == SOC_RESET_CONTROL && v == RESET_COLD);
	running = false;
	inSize = outPos = outSize = 0;
}
static void reply(const void *d, const u32 s) { if(outPos == outSize) outPos = outSize = 0; memcpy(out + outSize, d, s); outSize += s; }
static void bmi(void)
{
	u32 c[3];
	memcpy(c, in, 12);
	static const u32 sizes[15] = {0, 4, 0, 12, 12, 0, 8, 12, 4, 0, 0, 0, 0, 8, 8};
	CHECK(c[0] < 15 && sizes[c[0]] != 0);
	u32 need = sizes[c[0]];
	if(inSize < need) return;
	if(c[0] == BMI_WRITE_MEMORY) need += c[2];
	if(c[0] == BMI_LZ_DATA) need += c[1];
	if(inSize < need) return;
	inSize = 0;
	const u32 zero = 0, id[4] = {0xFFFFFFFF, 12, 0x2300006F, 3};
	if(c[0] == BMI_GET_TARGET_ID) reply(id, 16);
	if(c[0] == BMI_READ_SOC_REG || c[0] == BMI_EXECUTE) reply(&zero, 4);
	if(c[0] == BMI_WRITE_MEMORY) memcpy((u8*)word(c[1]), in + 12, c[2]);
	if(c[0] == BMI_LZ_STREAM_START) lzPos = 0;
	if(c[0] == BMI_LZ_DATA) for(u32 i = 0; i < c[1] * 4; i++, lzPos++) ram[0x4C00 + lzPos] = lzPos * 37 ^ lzPos>>8;
	if(c[0] == BMI_DONE) { running = true; *word(0x520058) = 1; *word(0x524C00) = 0; } // Changed once.
}
static void enable(const bool on)
{
	const bool was = func0[2] != 0;
	func0[2] = on ? 2 : 0;
	if(was && !on) offSince = now;
	if(was || !on) return;
	const u32 gap = now - offSince;
	if(gap >= silentMs) silent = true;
	if(gap < decayMs) return;
	// Only 1 to 0, like in the photos.
	for(u32 a = 0x527000; a < 0x527000 + gap * 16; a += 16) if(*word(a) & 0xF0) { *word(a) &= *word(a) - 1; injected++; }
}

bool TMIO_present(void) { return true; }
void TMIO_init(void) {}
void TMIO_deinit(void) {}
void TMIO_initPort(TmioPort *const p, const u8 n) { memset(p, 0, sizeof(*p)); p->portNum = n; }
void TMIO_powerupSequence(TmioPort *const p) { (void)p; }
u32 TMIO_sendCommand(TmioPort *const port, const u16 cmd, const u32 arg)
{
	if(silent) return STATUS_ERR_CMD_TIMEOUT;
	CHECK((cmd & 63) == 52);
	const u32 a = arg>>9 & 0x1FFFF, func = arg>>28 & 7;
	const u8 v = arg;
	u8 res = 0;
	if(func == 0)
	{
		if(arg>>31 && a == 2) enable(v != 0);
		else if(arg>>31) func0[a] = v;
		else res = func0[a == 3 ? 2 : a];
	}
	else
	{
		CHECK(func0[2] == 2);
		u32 addr, val;
		if(arg>>31 && a >= 0x474 && a < 0x480)
		{
			win[a - 0x474] = v;
			if(a == 0x478) { memcpy(&addr, win + 4, 4); memcpy(&val, win, 4); put(addr, val); }
			if(a == 0x47C) { memcpy(&addr, win + 8, 4); val = get(addr); memcpy(win, &val, 4); }
		}
		else if(arg>>31) { CHECK(a == 0xFF && !running); in[inSize++] = v; if(inSize >= 4) bmi(); }
		else if(a >= 0x474 && a < 0x478) res = win[a - 0x474];
		else if(a == 0x450) res = 1;
		else if(a == 0x405) res = outPos < outSize;
		else if(a == 0xFF) res = out[outPos++];
		else CHECK(a == 0x402);
	}
	port->resp[0] = 0x1000 | res;
	return 0;
}

#ifndef __ARM11__
u32 TMIO_sendCommandTwice(TmioPort *const port, const u16 cmd, const u32 arg1, const u32 arg2)
{
	const u32 err1 = TMIO_sendCommand(port, cmd, arg1), err2 = TMIO_sendCommand(port, cmd, arg2);
	return err1 != 0 ? err1 : err2;
}
#endif

static u32 run(const u32 decay, const u32 silence, const bool dsMode)
{
	memset(ram, 0, sizeof(ram));
	memset(&g_test, 0, sizeof(g_test));
	func0[2] = 2;
	silent = running = false;
	inSize = outPos = outSize = injected = now = 0;
	decayMs = decay;
	silentMs = silence;
	dsModeHurts = dsMode;
	g_shared.random[0] = SWITCH_NORMAL;
	return wifiStart();
}

int main(void)
{
	mapIo(0x04004000, 0x1000);
	static u8 fw[sizeof(FwFile) + 4080 + 488 + 4 + 4];
	FwFile *const f = (FwFile*)fw;
	f->magic = FW_MAGIC;
	const u32 parts[4][2] = {{0x524C00, 4080}, {0x53FE18, 488}, {0x527000, 4}, {0x524C00, 4}};
	memcpy(f->parts, parts, sizeof(parts));
	for(u32 i = 0; i < 488; i++) f->data[4080 + i] = i * 11 + 1;
	g_shared.firmware = fw;
	g_shared.firmwareSize = sizeof(fw);

	// Nothing breaks: Only the word that the firmware changes all the time may differ, and it was different before.
	CHECK(run(~0u, ~0u, false) == 0);
	const RamResult *const r = g_test.results;
	CHECK(g_test.current == NUM_RAM_RESULTS && r[RAM_LEFTOVER].wrong > 1000);
	CHECK(r[RAM_REREAD].compared == NUM_WORDS);
	CHECK(r[RAM_RUN_CONTROL].compared == NUM_WORDS - 2 && r[RAM_ROM_NORMAL].compared == NUM_WORDS);
	for(u32 i = RAM_REREAD; i < NUM_RAM_RESULTS; i++) CHECK(r[i].done && r[i].error == 0 && r[i].wrong == 0);

	// Long gaps damage it.
	CHECK(run(10, ~0u, false) == 0);
	for(u32 i = RAM_REREAD; i < NUM_RAM_RESULTS; i++)
		CHECK((r[i].wrong != 0) == (i == RAM_RUN_10MS || i == RAM_RUN_100MS || i == RAM_ROM_100MS) && r[i].set == 0);
	CHECK(r[RAM_RUN_100MS].wrong > r[RAM_RUN_10MS].wrong);
	CHECK(r[RAM_RUN_10MS].wrong + r[RAM_RUN_100MS].wrong + r[RAM_ROM_100MS].wrong == injected);
	CHECK(r[RAM_RUN_10MS].cleared == r[RAM_RUN_10MS].wrong);

	// Only the DS mode does.
	CHECK(run(~0u, ~0u, true) == 0);
	for(u32 i = RAM_REREAD; i < NUM_RAM_RESULTS; i++) CHECK((r[i].wrong != 0) == (i == RAM_DS_MODE));

	// The chip doesn't answer anymore: Keep the results so far and stop.
	CHECK(run(~0u, 100, false) == STATUS_ERR_CMD_TIMEOUT);
	CHECK(g_test.current == RAM_RUN_100MS && r[RAM_RUN_100MS].error != 0 && r[RAM_RUN_10MS].done && !r[RAM_ROM_NORMAL].done);

	// Without firmware.
	g_shared.firmware = NULL;
	CHECK(run(~0u, ~0u, false) == AR6K_ERR_FW_FILE && g_test.current == RAM_LEFTOVER);
	printf("OK\n");
	return 0;
}
