// SPDX-License-Identifier: GPL-3.0-or-later
/*
    Start without nds-bootstrap, see include/remote_input_twl.h. Does what nds-bootstrap does for host.c: Keeps the Wi-Fi
    chip accessible and makes the game call us once per frame and each time it updates its buttons.
*/

#include <string.h>
#include "types.h"
#include "launcher.h"
#include "remote_input_twl.h"

#define REG_VCOUNT      (*(vu16*)0x04000006)
#define REG_KEYINPUT    (*(vu16*)0x04000130)
#define REG_EXTKEYIN    (*(vu16*)0x04000136) // Bits 0-1: X, Y.
#define REG_CARDCNT     (*(vu16*)0x040001A0)
#define CARD_SPI        (BIT(15) | BIT(13)) // Enabled and used for the save chip.
#define REG_SCFG_CLK    (*(vu16*)0x04004004)
#define REG_SCFG_EXT    (*(vu32*)0x04004008)
#define REG_SCFG_WL     (*(vu16*)0x04004020)
#define CLK_SDIO        (7u)                // The Wi-Fi chip doesn't answer with only bit 0.
#define EXT_RAM         (BIT(14) | BIT(15))
#define EXT_SDIO        BIT(19)
#define EXT_I2C         BIT(22)
#define EXT_GPIO        BIT(23)
#define EXT_OPEN        BIT(31)

#define HEADER          ((const u32*)0x027FFE00)
#define HEADER_ARM9     (0x28u / 4)
#define HEADER_ARM7     (0x38u / 4)
#define HEADER_ARM7SIZE (0x3Cu / 4)

// A jump to our function. The game's code can't reach our memory directly. DS games only know the first 4 MB and the
// last part of 0x02400000-0x027FFFFF, which is the same memory on a DS.
#define VENEER          ((vu32*)0x02E00000)
#define LDR_PC          (0xE51FF004u) // ldr pc, [pc, #-4]. Only for Arm code, the ARM7 can't switch to Thumb with it.
#define LDR_R12         (0xE59FC000u) // ldr r12, [pc]
#define BX_R12          (0xE12FFF1Cu)

#define SAVE_FRAMES     (60u)

typedef void (*KeysFunc)(u16 *extKeys, u16 value);

void launcherBoot(void);
void launcherArm7(void);
void launcherArm9(void);
void launcherKeysThumb(void);
extern vu16 launcherKeysThumbPop[];
extern u32 __run_start__[], __data_end__[], __run_end__[]; // See linker_arm7.ld.

KeysFunc launcherNewKeys;

static u32 g_firmwareSize;
static u32 g_sum;                        // Of the program and the firmware.
static bool g_sdk5, g_keysHook;
static void (*g_vblank)(void);
static u32 g_valueBits;
static u32 g_saveTimer;
static bool g_keysWritten = false;
static DsrMenu g_menu;

__attribute__((section(".info"), used)) const DslInfo g_info =
{
	.magic = DSL_MAGIC,
	.boot  = (u32)launcherBoot
};

static u32 addSum(u32 sum, const u32 *const start, const u32 *const end)
{
	for(const u32 *ptr = start; ptr < end; ptr++) sum = (sum<<1 | sum>>31) + *ptr;
	return sum;
}

static u32 calcSum(void)
{
	return addSum(addSum(0, __run_start__, __data_end__), __run_end__, __run_end__ + g_firmwareSize / 4);
}

// Called by launcher.s after it has copied us here. firmware: In the file, at any address.
void launcherInstall(const u8 *const firmware, const u32 size)
{
	memcpy(__run_end__, firmware, size);
	g_firmwareSize = size;

	static const u32 entries[2] = {DSL_ARM7_ENTRY, DSL_ARM9_ENTRY};
	((vu32*)entries[0])[0] = LDR_PC;
	((vu32*)entries[0])[1] = (u32)launcherArm7;
	((vu32*)entries[1])[0] = LDR_PC;
	((vu32*)entries[1])[1] = (u32)launcherArm9;
	g_sum = calcSum();
}

static void waitLines(u32 lines)
{
	while(lines-- > 0)
	{
		const u32 line = REG_VCOUNT;
		while(REG_VCOUNT == line);
	}
}

// What the replaced instruction has done, and the other buttons for the game's ARM9 code. See ds_remote_keys.h.
static void writeKeys(u16 *const extKeys, const u16 value)
{
	*(vu16*)((u32)extKeys - 0x30) = REG_KEYINPUT;
	*(vu16*)extKeys = value;
	g_keysWritten = true;
}

static void vblank(void)
{
	g_vblank();

	if((REG_CARDCNT & CARD_SPI) == CARD_SPI)
		g_saveTimer = 1;
	else if(g_saveTimer > 0 && ++g_saveTimer >= SAVE_FRAMES) g_saveTimer = 0;

	vu16 *const extKeys = (vu16*)(g_sdk5 ? 0x02FFFFA8 : 0x027FFFA8);
	if(!g_keysHook)         launcherNewKeys((u16*)extKeys, (*extKeys & ~0xC00) | (REG_EXTKEYIN & 3)<<10);
	else if(!g_keysWritten) *(vu16*)((u32)extKeys - 0x30) = REG_KEYINPUT; // The ARM9 may already read this.
}

// The start and end of OS_IrqHandler(). Behind it are the runtime addresses of the table with the functions for all
// interrupts and of the next function. That tells us where the table is before the game has copied everything.
static u32* findVblank(u32 *const code, const u32 words, s32 *const toRuntime)
{
	for(u32 i = 0; i + 64 < words; i++)
	{
		if(code[i] != 0xE92D4000 || code[i + 1] != 0xE3A0C301 || code[i + 2] != 0xE28CCE21) continue;
		for(u32 j = i + 3; j < i + 50; j++)
		{
			if(code[j] != 0xE12FFF10) continue; // bx r0

			const u32 table = code[j + 1], next = code[j + 2];
			if(next < 0x037F0000 || next >= 0x03810000 || table < 0x037F0000 || table >= 0x03810000) return NULL;
			const u32 pos = j + 3 + (s32)(table - next) / 4;
			if((table & 3) != 0 || pos >= words) return NULL;
			const u32 func = code[pos];
			if(func < 0x037F0000 || func >= 0x03810000) return NULL;
			*toRuntime = next - (u32)&code[j + 3];
			return &code[pos];
		}
	}
	return NULL;
}

static bool patchKeysArm(u32 *const instr, const s32 toRuntime)
{
	VENEER[0] = LDR_R12;
	VENEER[1] = BX_R12;
	VENEER[2] = (u32)launcherNewKeys;

	const s32 distance = (s32)((u32)VENEER - ((u32)instr + toRuntime + 8)) / 4;
	if(distance < -0x800000 || distance >= 0x800000) return false;
	*instr = 0xEB000000 | (distance & 0xFFFFFF); // bl
	return true;
}

// strh r1, [r0]; pop {...}; pop {r3}; bx r3; nop
static bool patchKeysThumb(u16 *const instr)
{
	if((((u32)instr + 2) & 3) != 0 || (instr[1] & 0xFF00) != 0xBC00 || instr[2] != 0xBC08 || instr[3] != 0x4718) return false;

	launcherKeysThumbPop[0] = instr[1];
	instr[0] = 0x46C0; // nop
	instr[1] = 0x4B00; // ldr r3, [pc, #0]
	instr[2] = 0x4718; // bx r3
	const u32 func = (u32)launcherKeysThumb | 1;
	memcpy(&instr[3], &func, 4);
	return true;
}

// The game's function that reads X, Y and the pen on the ARM7 and writes them for the ARM9.
static bool patchKeys(u32 *const code, const u32 words, const s32 toRuntime)
{
	for(u32 i = 16; i + 1 < words; i++)
	{
		if(code[i] != 0x04000136 || (code[i + 1] != 0x027FFFA8 && code[i + 1] != 0x02FFFFA8)) continue;

		for(u32 *instr = &code[i - 1]; instr > &code[i - 10]; instr--)
			if(*instr == 0xE1C010B0 && patchKeysArm(instr, toRuntime)) return true; // strh r1, [r0]
		for(u16 *instr = (u16*)&code[i] - 4; instr > (u16*)&code[i] - 14; instr--)
			if(*instr == 0x8001 && patchKeysThumb(instr)) return true;              // The same in Thumb
	}
	return false;
}

static bool usesSdk5(const u32 *const code, const u32 words)
{
	for(u32 i = 0; i + 1 < words; i++)
		if(code[i] == 0x04000136 && code[i + 1] == 0x02FFFFA8) return true;
	return false;
}

static bool prepare(void)
{
	if(calcSum() != g_sum) return false; // Something has overwritten us.

	u32 *const code = (u32*)HEADER[HEADER_ARM7];
	const u32 size  = HEADER[HEADER_ARM7SIZE];
	if(((u32)code & 3) != 0 || (u32)code < 0x02000000 || (u32)code >= 0x03810000 || size < 0x1000 || size > 0x50000) return false;

	const u32 words = size / 4;
	s32 toRuntime;
	u32 *const hook = findVblank(code, words, &toRuntime);
	if(hook == NULL) return false;
	g_sdk5 = usesSdk5(code, words);

	DsrHostConfig config =
	{
		.sdk5      = g_sdk5,
		.arm9      = (const void*)HEADER[HEADER_ARM9],
		.vblank    = vblank,
		.keys      = writeKeys,
		.valueBits = &g_valueBits,
		.saveTimer = &g_saveTimer,
		.menu      = &g_menu
	};
	g_shared.firmware     = (const u8*)__run_end__;
	g_shared.firmwareSize = g_firmwareSize;
	hostUseLauncher();
	hostInit(&config);
	if(!hostHasNetworks()) return false;

	launcherNewKeys = config.newKeys;
	g_vblank   = (void (*)(void))*hook;
	*hook      = (u32)config.newVblank;
	g_keysHook = patchKeys(code, words, toRuntime); // Not needed for most buttons, see vblank().
	return true;
}

// Called by launcher.s instead of the game. Returns LAUNCHER_OK or LAUNCHER_FAILED.
u32 launcherMain(u32 *const newExt)
{
	const u32 ext = REG_SCFG_EXT;
	REG_SCFG_EXT = ext | EXT_SDIO | EXT_I2C | EXT_GPIO;
	if(!prepare())
	{
		*newExt = ext & ~(EXT_RAM | EXT_OPEN); // Like without us.
		return LAUNCHER_FAILED;
	}

	REG_SCFG_WL   = 1;
	REG_SCFG_CLK |= CLK_SDIO;
	waitLines(160);
	*newExt = ext | EXT_SDIO | EXT_I2C | EXT_GPIO;
	return LAUNCHER_OK;
}
