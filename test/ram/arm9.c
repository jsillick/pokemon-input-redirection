// SPDX-License-Identifier: GPL-3.0-or-later
// ARM9 part of test 18: Asks which switch to use first and shows the results.
#include <calico.h>
#include <nds.h>
#include <stdio.h>
#include "test.h"
#include "core_ramtest_bin.h"
#include "wifi_fw_bin.h"

static TestBlock s_block;

int main(void)
{
	videoSetMode(MODE_0_2D);
	videoSetModeSub(MODE_0_2D);
	vramSetBankA(VRAM_A_MAIN_BG);
	vramSetBankC(VRAM_C_SUB_BG);
	static PrintConsole top, bottom;
	consoleInit(&top, 3, BgType_Text4bpp, BgSize_T_256x256, 31, 0, true, true);
	consoleInit(&bottom, 3, BgType_Text4bpp, BgSize_T_256x256, 31, 0, false, true);

	// Give the ARM7 access to the extra RAM of the 3DS.
	if(systemIsTwlMode() && scfgIsPresent()) REG_SCFG_EXT |= SCFG_EXT_RAM_32MB;

	consoleSelect(&top);
	iprintf("\x1b[1;1HDS remote input test 18");
	iprintf("\x1b[3;1HWi-Fi chip memory");
	iprintf("\x1b[6;1HA: Normal switch first");
	iprintf("\x1b[7;1HB: Fast switch first");
	u32 down = 0;
	while(pmMainLoop() && (down & (KEY_A | KEY_B)) == 0)
	{
		threadWaitForVBlank();
		scanKeys();
		down = keysDown();
	}
	const u32 first = (down & KEY_B) ? SWITCH_FAST : SWITCH_NORMAL;
	iprintf("\x1b[6;1HFirst switch: %s\x1b[K\x1b[7;1H\x1b[K", first == SWITCH_FAST ? "FAST (B)" : "NORMAL (A)");

	for(u32 i = 0; i < 2; i++)
	{
		s_block.control.core[i]     = (u32)core_ramtest_bin;
		s_block.control.coreSize[i] = core_ramtest_bin_size;
	}
	s_block.control.firmware     = (u32)wifi_fw_bin;
	s_block.control.firmwareSize = wifi_fw_bin_size;
	s_block.control.lines        = 8;
	s_block.control.firstSwitch  = first;
	armDCacheFlush((void*)wifi_fw_bin, wifi_fw_bin_size);
	armDCacheFlush((void*)core_ramtest_bin, core_ramtest_bin_size);
	armDCacheFlush(&s_block, sizeof(s_block));
	pxiWaitRemote(PxiChannel_User0);
	pxiSend(PxiChannel_User0, ((u32)&s_block - 0x02000000u) / 32);

	while(pmMainLoop())
	{
		threadWaitForVBlank();
		armDCacheInvalidate(&s_block.status, sizeof(TestBlock) - offsetof(TestBlock, status));
		const u32 host = s_block.status.host;
		const RamTest *const test = &s_block.status.ram;

		consoleSelect(&top);
		iprintf("\x1b[10;1H");
		if(host == HOST_NO_DSI)                    iprintf("Not started in DSi mode\x1b[K");
		else if(host == HOST_BAD_CORE)             iprintf("Can't load the Wi-Fi code\x1b[K");
		else if(test->magic != RAM_TEST_MAGIC)     iprintf("Starting\x1b[K");
		else if(test->failed != 0)                 iprintf("STOPPED. Take a photo!\x1b[K");
		else if(test->current >= NUM_RAM_RESULTS)  iprintf("FINISHED. Take a photo!\x1b[K");
		else                                       iprintf("Test %lu of %u...\x1b[K", test->current + 1, NUM_RAM_RESULTS);
		iprintf("\x1b[13;1HChip %08lX  Start G%04lX", s_block.status.shared.chipId, s_block.status.early[0]);
		iprintf("\x1b[14;1HRef  %08lX", test->hash);
		iprintf("\x1b[15;1HOld  %08lX %08lX", test->old[0], test->old[1]);
		iprintf("\x1b[16;1H     %08lX", test->old[2]);
		iprintf("\x1b[17;1HSDIO %lu %08lX\x1b[K", s_block.status.shared.badCmd, s_block.status.shared.badStatus);
		iprintf("\x1b[21;1HHOME: Exit");

		static const char *const names[NUM_RAM_RESULTS] = {"Old", "Reread", "R none", "R fast", "R norm", "R 2", "R 10", "R 100",
		                                                   "B norm", "B 100", "DSmode"};
		consoleSelect(&bottom);
		iprintf("\x1b[0;0HTest    gap  bad/ all  1>0 0>1");
		for(u32 i = 0; i < NUM_RAM_RESULTS; i++)
		{
			const RamResult *const res = &test->results[i];
			iprintf("\x1b[%lu;0H%-6s", 2 + i * 2, names[i]);
			if(res->done == 0)       iprintf(" -\x1b[K");
			else if(res->error != 0) iprintf(" Error %lX\x1b[K", res->error);
			else iprintf("%5lu%5lu/%4lu%5lu%4lu", res->gap, res->wrong, res->compared, res->cleared, res->set);
		}
	}
	return 0;
}
