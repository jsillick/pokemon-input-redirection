// SPDX-License-Identifier: GPL-3.0-or-later
// ARM9 part: Only shows what the ARM7 reports.
#include <calico.h>
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include "test.h"
#include "core_3ds_bin.h"
#include "core_dsi_bin.h"
// Not part of the source code. See the README for how to make the file. Set WIFI_FW in CMake and never share the
// result. Without it the program uses what is left in the RAM of the chip, which often doesn't work.
#if __has_include("wifi_fw_bin.h")
#include "wifi_fw_bin.h"
#define HAS_FIRMWARE
#endif

#define CONTROL_SIZE  (offsetof(TestBlock, status))

static TestBlock s_block;

static const char* stepText(const u32 step)
{
	switch(step)
	{
		case 2:  return "Searching for your network";
		case 3:  return "Connecting";
		case 4:
		case 5:  return "Checking the password";
		case 6:
		case 20: return "Getting an IP address";
		case 10: return "Looking for the Wi-Fi chip";
		case 11: return "Restarting the Wi-Fi chip";
		case 12:
		case 13: return "Starting the Wi-Fi chip";
		default: return "Starting";
	}
}

static const char* errorText(const u32 error)
{
	switch(error)
	{
		case 1:   return "No answer in time";
		case 5:   return "Wi-Fi chip didn't restart";
		case 9:   return "Network not found";
		case 10:  return "Network needs WPA2 (AES)";
		case 11:  return "Disconnected";
		case 13:  return "No access to the Wi-Fi chip";
		case DSR_ERR_NO_CONFIG: return "No usable networks";
		case 0x400000: return "Chip doesn't answer";
		default:  return "Error";
	}
}

#define LOG_PATH       "sd:/ds_remote_log.txt"
#define LOG_INTERVAL   (900u) // Frames.
#define LOG_MAX        (20u)

// Appends everything that is on the screens. There are no keys or network names in the status.
static bool writeLog(const u32 frame, const u32 allPressed)
{
	FILE *const file = fopen(LOG_PATH, "a");
	if(file == NULL) return false;

	const DsrShared *const s = &s_block.status.shared;
	fprintf(file, "\nTest 20, %lu seconds\n", frame / 60);
	fprintf(file, "host %lu, connected %lu, stopped %lu, IP %u.%u.%u.%u\n", s_block.status.host, s->connected, s->stopped,
	        s->ip[0], s->ip[1], s->ip[2], s->ip[3]);
	fprintf(file, "packets %lu, all buttons so far %03lX, now %03lX, touch %08lX\n", s->packets, allPressed, s->pressed, s->touch);
	fprintf(file, "step %lu.%lu, frames %lu, error %lX in step %lu, failures %lu, left %lX, cmd %lX\n", s->step, s->bootStep,
	        s->frames, s->error, s->errorStep, s->failures, s->disconnectReason, s->rejectedCmd);
	fprintf(file, "SDIO %lu %08lX, chip %08lX, networks %lX\n", s->badCmd, s->badStatus,
	        s->chipId, s_block.status.networks);
	fprintf(file, "ext %08lX, start G%04lX P%lX W%lX, now G%04lX P%lX\n", s_block.status.scfgExt, s_block.status.early[0],
	        s_block.status.early[1], s_block.status.early[2], s_block.status.gpioWifi, s_block.status.powcnt);
	fprintf(file, "code %08lX-%08lX, connected after %lu frames\n", s_block.status.coreAddr, s_block.status.coreEnd, s->connectFrames);
	fprintf(file, "lines: limit %lu, now %lu, max %lu, stack %lu\n", s_block.control.lines, s->lines, s->maxLines, s->stackUsed);
	fprintf(file, "first failure: error %lX in step %lu.%lu after %lu commands (cmd, arg, resp, status):\n", s->firstError,
	        s->firstStep>>8, s->firstStep & 0xFF, s->traceCount);
	fprintf(file, "RAM:");
	for(u32 i = 0; i < 8; i++) fprintf(file, " %08lX", s->ram[i]);
	fprintf(file, ", blocked for %lu frames, firmware %lu, stub %lX\n", s->blockFrames, s_block.control.firmwareSize, s->stubResult);
	for(u32 i = (s->traceCount > DSR_TRACE_SIZE ? s->traceCount - DSR_TRACE_SIZE : 0); i < s->traceCount; i++)
	{
		const u32 pos = i % DSR_TRACE_SIZE;
		fprintf(file, "%lu: %04lX %08lX %08lX %08lX\n", i, s->trace[pos].cmd, s->trace[pos].arg, s->trace[pos].resp, s->trace[pos].status);
	}
	fprintf(file, "probes:");
	for(u32 i = 0; i < NUM_PROBES; i++) fprintf(file, " %c %08lX", (int)('A' + i), s_block.status.probes[i]);
	fprintf(file, "\n");

	return fclose(file) == 0;
}

// Returns the text for the screen.
static const char* updateLog(void)
{
	static u32 frame = 0, next = 0, count = 0, wasConnected = 0, allPressed = 0;
	static bool tried = false, mounted = false;
	static const char *text = "SELECT: Save the log";

	const DsrShared *const s = &s_block.status.shared;
	frame++;
	allPressed |= s->pressed;

	// The SD driver sometimes freezes for an unknown reason. So only when the user wants it.
	static u32 started = 0;
	if(started == 0)
	{
		if((keysDown() & KEY_SELECT) == 0) return text;
		started = next = frame;
	}
	s_block.control.startSd = 1;

	if(s_block.status.sdReady == 0)
	{
		if(frame > started + 120) text = "Log: ARM7 froze. Take a photo!";
		return text;
	}
	if(!tried)
	{
		// Show the text before because this may freeze.
		static u32 wait = 0;
		text = "Log: Saving. Photo if it stops!";
		if(wait++ < 30) return text;

		tried   = true;
		mounted = fatInitDefault();
		if(!mounted) text = "Log: No access to the SD card";
	}
	if(!mounted) return text;

	if(s->connected != wasConnected && frame + 60 < next) next = frame + 60;
	wasConnected = s->connected;
	if(frame < next || count >= LOG_MAX) return text;
	next = frame + LOG_INTERVAL;
	count++;
	text = (writeLog(frame, allPressed) ? "Log: Saved to the SD card" : "Log: Can't write the file");

	return text;
}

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

	s_block.control.core[0]     = (u32)core_3ds_bin;
	s_block.control.coreSize[0] = core_3ds_bin_size;
	s_block.control.core[1]     = (u32)core_dsi_bin;
	s_block.control.coreSize[1] = core_dsi_bin_size;
	s_block.control.lines       = 8;
#ifdef HAS_FIRMWARE
	s_block.control.firmware     = (u32)wifi_fw_bin;
	s_block.control.firmwareSize = wifi_fw_bin_size;
	armDCacheFlush((void*)wifi_fw_bin, wifi_fw_bin_size);
#endif
	armDCacheFlush((void*)core_3ds_bin, core_3ds_bin_size);
	armDCacheFlush((void*)core_dsi_bin, core_dsi_bin_size);
	armDCacheFlush(&s_block, sizeof(s_block));

	pxiWaitRemote(PxiChannel_User0);
	pxiSend(PxiChannel_User0, ((u32)&s_block - 0x02000000u) / 32);

	while(pmMainLoop())
	{
		threadWaitForVBlank();

		scanKeys();
		const u32 down = keysDown();
		u32 lines = s_block.control.lines;
		if((down & KEY_L) && lines > 2) lines /= 2;
		if((down & KEY_R) && lines < 64) lines *= 2;
		if(lines != s_block.control.lines || (down & KEY_X))
		{
			s_block.control.lines = lines;
			s_block.control.resetMax++;
		}
		if(down & KEY_START) s_block.control.stop = 1;
		armDCacheFlush(&s_block.control, CONTROL_SIZE);

		armDCacheInvalidate(&s_block.status, sizeof(TestBlock) - CONTROL_SIZE);
		const DsrShared *const s = &s_block.status.shared;
		const u32 host = s_block.status.host;

		const char *const logText = updateLog();

		consoleSelect(&top);
		iprintf("\x1b[19;1H%s\x1b[K", logText);
		iprintf("\x1b[1;1HDS remote input test 20\x1b[K");
		iprintf("\x1b[4;1H");
		if(host == HOST_NO_DSI)        iprintf("Not started in DSi mode\x1b[K");
		else if(host == HOST_BAD_CORE) iprintf("Can't load the Wi-Fi code\x1b[K");
		else if(host == HOST_WAITING)  iprintf("Waiting for the ARM7\x1b[K");
		else if(s->stopped)            iprintf("Stopped\x1b[K");
		else if(s->connected)          iprintf("CONNECTED\x1b[K");
		else                           iprintf("%s\x1b[K", stepText(s->step));
		iprintf("\x1b[6;1H");
		if(s->connected) iprintf("IP: %u.%u.%u.%u", s->ip[0], s->ip[1], s->ip[2], s->ip[3]);
		iprintf("\x1b[K\x1b[8;1H");
		if(s->error != 0 && !s->connected) iprintf("Last try: %s", errorText(s->error));
		iprintf("\x1b[K");

		// What was in the RAM of the chip at first. See dumpRam() in ar6k_boot.c.
		iprintf("\x1b[10;1H%08lX %08lX %08lX", s->ram[1], s->ram[2], s->ram[3]);
		if(s->connected) iprintf("\x1b[9;1HFirmware: %s\x1b[K", s->ram[5] != 0 ? "UPLOADED" : "From the 3DS");

		static const char *const names[12] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L", "X", "Y"};
		iprintf("\x1b[12;1HRemote buttons:\x1b[K\x1b[14;1H");
		for(u32 i = 0; i < 12; i++) if(s->pressed & BIT(i)) iprintf("%s ", names[i]);
		iprintf("\x1b[K\x1b[16;1H");
		if(s->touch != 0) iprintf("Touch: %lu, %lu", (s->touch & 0xFFF) * 256 / 4096, (s->touch>>12 & 0xFFF) * 192 / 4096);
		iprintf("\x1b[K\x1b[18;1HPackets: %lu\x1b[K", s->packets);

		iprintf("\x1b[20;1HL/R: Change limit  X: Reset max");
		iprintf("\x1b[21;1HSTART: Disconnect  HOME: Exit");

		consoleSelect(&bottom);
		iprintf("\x1b[1;1HStep %lu.%lu  Frames %lu\x1b[K", s->step, s->bootStep, s->frames);
		iprintf("\x1b[3;1HLast error %lX in step %lu\x1b[K", s->error, s->errorStep);
		iprintf("\x1b[4;1HFailures %lu  Left %lX Cmd %lX\x1b[K", s->failures, s->disconnectReason, s->rejectedCmd);
		iprintf("\x1b[5;1HSDIO %lu %08lX\x1b[K", s->badCmd, s->badStatus);
		iprintf("\x1b[7;1HChip %08lX  Networks %lX\x1b[K", s->chipId, s_block.status.networks);
		iprintf("\x1b[8;1HConnected after %lu frames\x1b[K", s->connectFrames);
		iprintf("\x1b[9;1HLines %lu/%lu Max %lu Stack %lu\x1b[K", s->lines, s_block.control.lines, s->maxLines, s->stackUsed);
		iprintf("\x1b[10;1HTries %lu  FW %lu  Stub %lX\x1b[K", s->numTries, s_block.control.firmwareSize, s->stubResult);
		for(u32 i = 0; i < DSR_MAX_TRIES && i < s->numTries; i++)
		{
			const volatile DsrTry *const t = &s->tries[i];
			iprintf("\x1b[%lu;0H%lu: E%lu S%lu R%lu %lX %lX\x1b[K", 11 + i * 2, t->variant, t->error, t->step, t->numRejected,
			        t->rejected[0], t->rejected[1]);
			iprintf("\x1b[%lu;3HM%lu F%lu D%lu I%lu O%lX\x1b[K", 12 + i * 2, t->keyMessages, t->keyFrames, t->dataPackets,
			        t->dhcpState, t->options);
		}
	}

	return 0;
}
