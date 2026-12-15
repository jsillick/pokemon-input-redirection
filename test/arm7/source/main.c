// SPDX-License-Identifier: GPL-3.0-or-later
// ARM7 part: Does what nds-bootstrap does in DS mode. Loads the core, gives it the network settings of the console and
// calls it once per frame from the VBlank interrupt handler.
#include <calico.h>
#include <nds.h>
#include <stddef.h>
#include <string.h>
#include "test.h"

// Network settings in the NVRAM (3 slots). Same layout for the DSi and the DS mode of the 3DS.
typedef struct
{
	u8 unused0[0x40];
	char ssid[32];
	u8 unused60[0xE7 - 0x60];
	u8 type;                // 0xFF = not used.
	u16 ssidSize;
	u8 unusedEA[0xFE - 0xEA];
	u16 crc0;               // Of everything before it.
	u8 pmk[32];
	u8 password[64];
	u8 unused160[0x181 - 0x160];
	u8 wpaMode;             // 5 and 7 = WPA2.
	u8 unused182[0x1FE - 0x182];
	u16 crc1;               // Of everything between both.
} WifiSlot;
_Static_assert(offsetof(WifiSlot, pmk) == 0x100 && offsetof(WifiSlot, wpaMode) == 0x181 && sizeof(WifiSlot) == 0x200, "Bad WifiSlot");

static const DsrHeader *volatile s_core = NULL;
static volatile u32 s_lines;

// The 3DS has 32 MiB. Without access to the upper half it is a mirror of the lower one.
static bool hasExtraRam(volatile u32 *const test)
{
	volatile u32 *const upper = (volatile u32*)(0x0D000000u | ((u32)test & 0xFFFFFFu));

	*test = 0x12345678;
	if(*upper != 0x12345678) return true;
	*test = 0x87654321;
	return *upper != 0x87654321;
}

static u32 loadNetworks(DsrShared *const shared)
{
	u32 found = 0;
	u16 settings = 0;
	spiLock();
	nvramWaitReady();
	nvramReadDataBytes(&settings, 0x20, 2);
	for(u32 i = 0; i < DSR_MAX_NETWORKS; i++)
	{
		static WifiSlot slot;
		nvramReadDataBytes(&slot, settings * 8 - 0x400 - (3 - i) * sizeof(WifiSlot), sizeof(slot));
		if(slot.type == 0xFF || slot.ssidSize == 0 || slot.ssidSize > 32) continue;
		if(svcGetCRC16(0, &slot, offsetof(WifiSlot, crc0)) != slot.crc0) continue;
		if(svcGetCRC16(0, slot.pmk, offsetof(WifiSlot, crc1) - offsetof(WifiSlot, pmk)) != slot.crc1) continue;
		if(slot.wpaMode != 5 && slot.wpaMode != 7) continue;

		memcpy(shared->networks[i].ssid, slot.ssid, 32);
		memcpy(shared->networks[i].pmk, slot.pmk, 32);
		shared->networks[i].ssidSize = slot.ssidSize;
		found |= 1u<<i;
		memset(&slot, 0, sizeof(slot));
	}
	spiUnlock();

	return found;
}

static void makeRandom(DsrShared *const shared)
{
	// The start time and how long the hardware takes. The core hashes it.
	RtcDateTime time;
	rtcReadDateTime(&time);
	u32 val = rtcDateTimeToUnix(&time);
	for(u32 i = 0; i < 16; i++)
	{
		rtcReadDateTime(&time);
		val = (val<<7 | val>>25) * 0x01000193u ^ (u32)tickGetCount();
		shared->random[i] = val;
	}
}

static const DsrHeader* loadCore(TestBlock *const block)
{
	for(u32 type = (hasExtraRam(&block->status.probe) ? 0 : 1); type < 2; type++)
	{
		const DsrHeader *const source = (const DsrHeader*)block->control.core[type];
		const u32 size = block->control.coreSize[type];
		if(source->magic != DSR_MAGIC) continue;

		u8 *const dest = (u8*)source->startAddr;
		memcpy(dest, source, size);
		memset(dest + size, 0, source->endAddr - source->startAddr - size);
		if(memcmp(dest, source, size) == 0) return (const DsrHeader*)dest;
	}

	return NULL;
}

#define REG_SCFG_WL16  (*(vu16*)0x04004020)
#define SDIO16(offset) (*(vu16*)(0x04004A00 + (offset)))

static TestBlock *s_block = NULL;
static u32 s_early[3];            // GPIO, POWCNT and SCFG_WL at the start.
static u32 s_probes[NUM_PROBES];  // Does the chip still answer? See the PROBE_ values.

// calico selects DS Wi-Fi when it starts. dsidl never does that and this may turn off the other chip on the 3DS.
void gpioSetWlModule(GpioWlModule module)
{
	if(module == GpioWlModule_Atheros) REG_GPIO_WL &= ~GPIO_WL_MITSUMI;
}

static void enableAccess(void)
{
	if(scfgIsPresent()) REG_SCFG_EXT |= SCFG_EXT7_HAS_TMIO1 | SCFG_EXT7_HAS_I2C | SCFG_EXT7_HAS_GPIO;
}

static void setMask(const u32 offset, const u16 clear, const u16 set)
{
	SDIO16(offset) = (SDIO16(offset) & ~clear) | set;
}

// Asks the chip for its SDIO version exactly like dsiwifi does it. Doesn't use any code of the core.
// Returns the upper half of the status (bit 6 = no answer) and the lower half of the response.
static u32 sendProbe(const bool fast, const u16 addr)
{
	SDIO16(0x100) = 0x0402;
	SDIO16(0x0D8) = 0x0002;
	SDIO16(0x104) = 128;
	SDIO16(0x108) = 1;
	setMask(0x0E0, 3, 0);
	setMask(0x0E0, 0, 3);
	SDIO16(0x020) = 0xFFFF;
	SDIO16(0x022) = 0xFFFF;
	setMask(0x0FC, 0, 0xDB);
	setMask(0x0FE, 0, 0xDB);
	setMask(0x002, 3, 0);
	SDIO16(0x024) = 0x20;
	SDIO16(0x028) = (fast ? 0x40EE : 0xC0EE);
	SDIO16(0x026) = 128;
	SDIO16(0x008) = 0x100;

	setMask(0x024, 0x100, 0);
	setMask(0x024, 0x2FF, (fast ? 0 : 0x20));
	setMask(0x024, 0, 0x100);
	svcWaitByLoop(0xF000);

	SDIO16(0x01C) = 0;
	SDIO16(0x01E) = 0;
	SDIO16(0x004) = addr<<9;
	SDIO16(0x006) = 0;
	SDIO16(0x00A) = 0;
	SDIO16(0x000) = 4u<<8 | 52;
	for(u32 i = 0; i < 1000; i++)
	{
		if((SDIO16(0x01E) & 0x40) != 0 || (SDIO16(0x01C) & 1) != 0) break;
		svcWaitByLoop(0x100);
	}

	const u32 res = (u32)SDIO16(0x01E)<<16 | SDIO16(0x00C);
	SDIO16(0x01C) = 0;
	SDIO16(0x01E) = 0;
	return res;
}

static void setProbe(const u32 num, const u32 res)
{
	s_probes[num] = res | 1u<<31;
	if(s_block == NULL) return;

	s_block->status.probes[num] = s_probes[num];
	threadSleep(50000);
}

static void probeChip(const u32 num)
{
	if(systemIsTwlMode()) setProbe(num, sendProbe(num != PROBE_START_SLOW, 0));
}

// Before calico changes anything.
static void earlyProbe(void)
{
	if(!systemIsTwlMode()) return;

	enableAccess();
	s_early[0] = REG_GPIO_WL;
	s_early[1] = REG_POWCNT;
	s_early[2] = REG_SCFG_WL16;
	gpioSetWlModule(GpioWlModule_Atheros);
	REG_SCFG_WL16 = 1;
	svcWaitByLoop(0x20000);
	probeChip(PROBE_START);
	probeChip(PROBE_START_SLOW);
}

static void enableWifi(TestBlock *const block)
{
	enableAccess();
	block->status.scfgExt = REG_SCFG_EXT;
	for(u32 i = 0; i < 3; i++) block->status.early[i] = s_early[i];

	gpioSetWlModule(GpioWlModule_Atheros);

	// 32768 Hz clock for the chip.
	rtcWriteRegister8(RtcReg_FoutHi, 0x80);
	rtcWriteRegister8(RtcReg_FoutLo, 0x00);
	probeChip(PROBE_CLOCK);

	REG_SCFG_WL16 = 1;
	threadSleep(20000);
	block->status.gpioWifi = REG_GPIO_WL;
	block->status.powcnt   = REG_POWCNT;
}

static void onVBlank(void)
{
	const DsrHeader *const core = s_core;
	if(core != NULL) core->run(s_lines);
}

static u32 start(TestBlock *const block)
{
	if(!systemIsTwlMode()) return HOST_NO_DSI;

	// The ARM9 shows every change immediately.
	s_block = block;
	for(u32 i = 0; i < NUM_PROBES; i++) block->status.probes[i] = s_probes[i];
	const DsrHeader *const core = loadCore(block);
	if(core == NULL) return HOST_BAD_CORE;
	block->status.coreAddr = core->startAddr;
	block->status.coreEnd  = core->endAddr;
	probeChip(PROBE_CORE);

	makeRandom(core->shared);
	enableWifi(block);

	core->shared->firmware     = (const u8*)block->control.firmware;
	core->shared->firmwareSize = block->control.firmwareSize;

	// The core does nothing without networks.
	s_lines = block->control.lines;
	s_core  = core;
	threadSleep(200000);
	probeChip(PROBE_CORE_IDLE);

#ifdef RAM_TEST
	core->shared->random[0] = block->control.firstSwitch;
	asm volatile("" ::: "memory"); // The interrupt handler must see the number first.
	core->shared->networks[0].ssidSize = 1; // Not used, but the core waits for a network.
	(void)loadNetworks;
#else
	block->status.networks = loadNetworks(core->shared);
#endif
	return HOST_RUNNING;
}

int main(void)
{
	earlyProbe();
	envReadNvramSettings();
	keypadStartExtServer();
	lcdSetIrqMask(DISPSTAT_IE_ALL, DISPSTAT_IE_VBLANK);
	irqSet(IRQ_VBLANK, onVBlank);
	irqEnable(IRQ_VBLANK);
	rtcInit();
	rtcSyncTime();
	probeChip(PROBE_RTC);
	pmInit();
	probeChip(PROBE_PM);
	touchInit();
	touchStartServer(80, MAIN_THREAD_PRIO);
	probeChip(PROBE_TOUCH);

	static Mailbox mailbox;
	static u32 slots[2];
	mailboxPrepare(&mailbox, slots, 2);
	pxiSetMailbox(PxiChannel_User0, &mailbox);

	TestBlock *block = NULL;
	while(pmMainLoop())
	{
		threadWaitForVBlank();

		u32 msg;
		if(block == NULL)
		{
			if(!mailboxTryRecv(&mailbox, &msg)) continue;
			block = (TestBlock*)(0x02000000u + msg * 32);
			block->status.host = start(block);
		}
		// Only at the end. The program froze when the SD card was started while the chip still answered.
		if(block->control.startSd != 0 && block->status.sdReady == 0)
		{
			// The SD driver sometimes froze. Maybe because the core delayed its interrupts.
			if(s_core != NULL && s_core->shared->failures != 0 && s_core->shared->connected == 0) s_core = NULL;
			blkInit();
			block->status.sdReady = 1;
		}
		if(s_core == NULL) continue;

		DsrShared *const shared = s_core->shared;
		if(shared->failures != 0 && s_probes[PROBE_FAILED] == 0) probeChip(PROBE_FAILED);
		s_lines      = block->control.lines;
		shared->stop = block->control.stop;
		static u32 lastReset = 0;
		if(block->control.resetMax != lastReset)
		{
			lastReset = block->control.resetMax;
			shared->maxLines = 0;
		}

		const u32 offset = offsetof(DsrShared, stop);
		memcpy((u8*)&block->status.shared + offset, (const u8*)shared + offset, sizeof(DsrShared) - offset);
#ifdef RAM_TEST
		if(shared->ram[6] == RAM_TEST_MAGIC) memcpy(&block->status.ram, (const void*)shared->ram[7], sizeof(RamTest));
#endif
	}

	return 0;
}
