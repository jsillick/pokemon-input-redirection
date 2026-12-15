// SPDX-License-Identifier: GPL-3.0-or-later
/*
    Test 18. Replaces wifi.c in the core. Doesn't connect to anything.

    In test 14-16 the firmware that the 3DS side left in the RAM of the chip had wrong bits. We only looked after turning
    function 1 off and on, so we don't know if that was the reason. Here we upload the firmware ourselves and compare the
    RAM before and after. The time between off and on is different each time because dsiwifi warns about it.

    Result on a New 2DS XL (2 runs, 1142 words): The time is the reason. No wrong words after 15 us, 14-43 after 53 us (the
    normal code) and all of them after 2 ms. Selecting the radio of the DS and back is harmless.
*/

#ifndef SDIO_C
#define SDIO_C "../../core/source/wifi/ar6k_sdio.c"
#endif
#include SDIO_C // For the static functions.
#include "../../core/source/wifi/ar6k_boot.c"
#include "wifi/wifi.h"
#include "ramtest.h"

#define MAIN_ADDR   (0x524C00u)
#define MAIN_SIZE   (0x3FC0u)  // Decompressed, rounded down.
#define MAIN_STEP   (16u)      // Reading is slow so only compare every 4th word.
#define DATA_ADDR   (0x53FE18u)
#define DATA_SIZE   (0x1E8u)
#define SWITCH_NONE (0xFFFFFFFFu)
#define MAIN_WORDS  (MAIN_SIZE / MAIN_STEP)
#define NUM_WORDS   (MAIN_WORDS + DATA_SIZE / 4)

static RamTest g_test = {.magic = RAM_TEST_MAGIC};
static WifiStatus g_status = {0};
static u32 g_ref[NUM_WORDS], g_before[NUM_WORDS], g_after[NUM_WORDS];



static u32 wordAddr(const u32 i)
{
	return (i < MAIN_WORDS ? MAIN_ADDR + i * MAIN_STEP : DATA_ADDR + (i - MAIN_WORDS) * 4);
}

static u32 readRam(u32 *const out)
{
	for(u32 i = 0; i < NUM_WORDS; i++) TRY(AR6K_diagRead32(wordAddr(i), &out[i]));
	return 0;
}

static void compare(RamResult *const res, const u32 *const before, const u32 *const after)
{
	for(u32 i = 0; i < NUM_WORDS; i++)
	{
		if(before[i] != g_ref[i]) continue; // Changed by the running firmware.
		res->compared++;
		if(after[i] == g_ref[i]) continue;
		res->wrong++;
		for(u32 bit = 0; bit < 32; bit++)
		{
			const u32 mask = 1u<<bit;
			if((g_ref[i] ^ after[i]) & mask) (*(g_ref[i] & mask ? &res->cleared : &res->set))++;
		}
	}
}

#ifdef IO_MAP
static u32 ticks(void) { return 0; }
#else
// The system timer of calico. We only read it.
static u32 ticks(void)
{
	for(u32 i = 0; i < 4; i++)
	{
		const vu16 *const timer = (const vu16*)(0x04000100 + i * 4);
		if((timer[1] & 0x87) == 0x81) return timer[0]; // Enabled, 1.9 us.
	}
	return 0;
}
#endif

// Function 1 off and on as fast as possible: Without the checks in between.
static u32 switchFast(RamResult *const res)
{
#ifdef IO_MAP
	(void)res;
	TRY(AR6K_write8(0, CCCR_IO_ENABLE, 0));
	return AR6K_write8(0, CCCR_IO_ENABLE, 1u<<1);
#else
	u8 unused;
	TRY(AR6K_read8(0, CCCR_IO_ENABLE, &unused)); // Sets up the controller.

	Tmio *const regs = getTmioRegs(0);
	vu16 *const status = (vu16*)&regs->sd_status;
	vu16 *const arg    = (vu16*)&regs->sd_arg;
	const u32 off = ARG_WRITE | ARG_FUNC(0) | ARG_ADDR(CCCR_IO_ENABLE);
	const u16 on  = (off | 1u<<1) & 0xFFFF;
	status[0] = 0;
	status[1] = 0;
	arg[0] = off & 0xFFFF;
	arg[1] = off>>16;
	regs->sd_cmd = CMD52_IO_RW_DIRECT;
	const u32 start = ticks();
	// The controller has its own timeout, which also sets bit 0 or an error.
	for(u32 tries = 0x100000; (status[0] & STATUS_RESP_END) == 0 && (status[1] & STATUS_MASK_ERR>>16) == 0;)
		if(--tries == 0) return AR6K_ERR_TIMEOUT;
	const u32 err = (status[1] & STATUS_MASK_ERR>>16)<<16;
	// It ignores commands while it's busy.
	for(u32 tries = 0x1000; (status[1] & STATUS_CMD_BUSY>>16) != 0 && tries > 0; tries--);
	status[0] = 0;
	status[1] = 0;
	arg[0] = on;
	regs->sd_cmd = CMD52_IO_RW_DIRECT;
	res->gap = (ticks() - start) & 0xFFFF;
	for(u32 tries = 0x100000; (status[0] & STATUS_RESP_END) == 0 && (status[1] & STATUS_MASK_ERR>>16) == 0;)
		if(--tries == 0) return AR6K_ERR_TIMEOUT;
	return err | (status[1] & STATUS_MASK_ERR>>16)<<16;
#endif
}

static u32 switchFunc1(const u32 kind, RamResult *const res)
{
	coBlock(true);
	u32 err;
	if(kind == SWITCH_FAST) err = switchFast(res);
	else
	{
		// Like AR6K_sdioInit().
		const u32 start = ticks();
		err = AR6K_write8(0, CCCR_IO_ENABLE, 0);
		if(kind != SWITCH_NORMAL) TIMER_sleepMs(kind);
		res->gap = (ticks() - start) & 0xFFFF;
		const u32 err2 = AR6K_write8(0, CCCR_IO_ENABLE, 1u<<1);
		if(err == 0) err = err2;
	}
	TIMER_sleepMs(7);
	coBlock(false);
	TRY(err);

	TRY(AR6K_write8(0, CCCR_INT_ENABLE, 0));
	TRY(AR6K_write8(0, CCCR_POWER_CONTROL, 2));
	TRY(AR6K_sdioSetupBus());
	return AR6K_sdioEnableFunc1();
}

// AR6K_sdioInit() until function 1 is turned off.
static u32 initBus(void)
{
	TmioPort *const port = &g_port;
	TMIO_initPort(port, 0);
	TMIO_setBuffer(port, NULL, 0);
	TMIO_setBusWidth(port, 4);
	TMIO_powerupSequence(port);

	u8 revision;
	if(AR6K_read8(0, CCCR_REVISION, &revision) != 0)
	{
		TMIO_setClock(port, 400000);
		TMIO_setBusWidth(port, 1);
		TRY(selectCard(port));
	}
	TMIO_setClock(port, DEFAULT_CLOCK);
	return 0;
}

// Same steps as restart() in ar6k_boot.c.
static u32 load(void)
{
	TRY(AR6K_diagWrite32(SOC_RESET_CONTROL, RESET_COLD));
	TIMER_sleepMs(8);
	u32 cause, version, type;
	TRY(AR6K_diagRead32(SOC_RESET_CAUSE, &cause));
	if((cause & 7u) != 2) return AR6K_ERR_RESET;

	TRY(AR6K_bmiGetTargetId(&version, &type));
	TRY(bmiWriteMem32(AR6K_HOST_INTEREST + HI_APP_HOST_INTEREST, 2));
	TRY(bmiSetRegBits(SOC_LOCAL_SCRATCH0, 1u<<3));
	TRY(bmiSetRegBits(SOC_SYSTEM_SLEEP, 1));
	TRY(bmiWriteReg(SOC_CLOCK_CONTROL, 5));
	TRY(bmiWriteReg(SOC_CPU_CLOCK, 0));

	const FwFile *const fw = getFirmware();
	if(fw == NULL) return AR6K_ERR_FW_FILE;
	return upload(fw);
}

static u32 startFirmware(void)
{
	TRY(bmiWriteMem32(AR6K_HOST_INTEREST + HI_MBOX_IO_BLOCK_SIZE, AR6K_BLOCK_SIZE));
	TRY(bmiWriteMem32(AR6K_HOST_INTEREST + HI_MBOX_YIELD_LIMIT, 0x63));
	const u32 cmd = BMI_DONE;
	TRY(bmiCmd(&cmd, 1, NULL, 0));

	const u32 start = getMs();
	while(1)
	{
		u32 ready;
		TRY(AR6K_diagRead32(AR6K_HOST_INTEREST + HI_BOARD_DATA_INITED, &ready));
		if(ready != 0) break;
		if(getMs() - start > 3000) return AR6K_ERR_TIMEOUT;
		TIMER_sleepMs(1);
	}
	TIMER_sleepMs(100); // Let it finish its own startup.
	return 0;
}

static u32 testSwitch(RamResult *const res, const bool run, const u32 kind)
{
	TRY(load());
	if(run) TRY(startFirmware());
	TRY(readRam(g_before));
	if(kind == SWITCH_NONE) TIMER_sleepMs(100);
	else                    TRY(switchFunc1(kind, res));
	TRY(readRam(g_after));
	compare(res, g_before, g_after);
	return 0;
}

static u32 testDsMode(RamResult *const res)
{
	TRY(load());
	TRY(startFirmware());
	TRY(readRam(g_before));
	REG_GPIO_WIFI |= GPIO_WIFI_DS;
	TIMER_sleepMs(100);
	REG_GPIO_WIFI &= ~GPIO_WIFI_DS;
	TIMER_sleepMs(10);
	TRY(readRam(g_after));
	compare(res, g_before, g_after);
	return 0;
}

static u32 runTest(const u32 num)
{
	RamResult *const res = &g_test.results[num];
	switch(num)
	{
		case RAM_LEFTOVER: // Compared as soon as there is a reference.
			TRY(AR6K_powerOn());
			TRY(initBus());
			TRY(switchFunc1(g_shared.random[0], res)); // Set by the host. Not needed for random numbers here.
			TRY(AR6K_diagRead32(SOC_CHIP_ID, (u32*)&g_shared.chipId));
			TRY(readRam(g_after));
			g_test.old[0] = g_after[0];
			g_test.old[1] = g_after[(0x527000 - MAIN_ADDR) / MAIN_STEP];
			g_test.old[2] = g_after[MAIN_WORDS];
			TRY(load());
			TRY(readRam(g_ref));
			compare(res, g_ref, g_after);
			g_test.hash = 0x811C9DC5;
			for(u32 i = 0; i < NUM_WORDS; i++) g_test.hash = (g_test.hash ^ g_ref[i]) * 0x01000193;
			return 0;
		case RAM_REREAD:
			TRY(load());
			TRY(readRam(g_after));
			compare(res, g_ref, g_after);
			return 0;
		case RAM_RUN_CONTROL: return testSwitch(res, true, SWITCH_NONE);
		case RAM_RUN_FAST:   return testSwitch(res, true, SWITCH_FAST);
		case RAM_RUN_NORMAL: return testSwitch(res, true, SWITCH_NORMAL);
		case RAM_RUN_2MS:    return testSwitch(res, true, 2);
		case RAM_RUN_10MS:   return testSwitch(res, true, 10);
		case RAM_RUN_100MS:  return testSwitch(res, true, 100);
		case RAM_ROM_NORMAL: return testSwitch(res, false, SWITCH_NORMAL);
		case RAM_ROM_100MS:  return testSwitch(res, false, 100);
		default:             return testDsMode(res);
	}
}

// After an error. The next test uploads everything again.
static u32 recover(void)
{
	TRY(initBus());
	RamResult unused;
	TRY(switchFunc1(SWITCH_NORMAL, &unused));
	u32 chipId;
	return AR6K_diagRead32(SOC_CHIP_ID, &chipId);
}

u32 wifiStart(void)
{
	g_shared.ram[6] = RAM_TEST_MAGIC;
	g_shared.ram[7] = (u32)(uintptr_t)&g_test;
	for(; g_test.current < NUM_RAM_RESULTS; g_test.current++)
	{
		RamResult *const res = &g_test.results[g_test.current];
		res->error = runTest(g_test.current);
		coBlock(false);
		res->done = 1;
		if(res->error == 0) continue;

		// Nothing works without the reference.
		if(g_test.current <= RAM_REREAD || recover() != 0)
		{
			coBlock(false);
			g_test.failed = res->error;
			break;
		}
	}
#ifdef IO_MAP
	return g_test.failed;
#else
	while(1) coYield();
#endif
}

// The rest of wifi.h that main.c needs.
u32 wifiUpdate(const u32 ms) { (void)ms; return 0; }
void wifiStop(void) {}
const WifiStatus* wifiGetStatus(void) { return &g_status; }
const u8* wifiGetIp(void) { return NULL; }
