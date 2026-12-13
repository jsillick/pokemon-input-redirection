# SPDX-License-Identifier: GPL-3.0-or-later
# Runs the code of nds-bootstrap that places small games in RAM for all sizes. None may overlap the Wi-Fi program.
# usage: rom_map_test.py main.arm7.c locations.h temp_dir
import re, subprocess, sys

src, loc, tmp = open(sys.argv[1]).read(), open(sys.argv[2]).read(), sys.argv[3]

def function(head):
    start = src.index(head)
    return src[start:src.index('\n}', start) + 2]

names = ('ROM_LOCATION', 'ROM_LOCATION_ALT', 'ROM_LOCATION_DSIMODE', 'ROM_LOCATION_TWLSDK', 'REMOTE_INPUT_LOCATION',
         'REMOTE_INPUT_SIZE', 'retail_CACHE_ADRESS_SIZE')
defines = ''.join(m.group(0) + '\n' for n in names for m in [re.search(rf'^#define {n}[ \t].*$', loc, re.M)] if m)
limit = function('static bool isROMLoadableInRAM(')
limit = limit[limit.index('u32 romSizeLimit ='):limit.index('const bool nandSave')]

open(f'{tmp}/rom_map.c', 'w').write('''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32;
typedef struct { u8 unitCode; } tNDSHeader;
typedef int module_params_t;
static bool dsiModeConfirmed, sharedWramEnabled; bool hasVramWifiBinary, pkmnGen5;
static int consoleModel; static u32 romMapLines, romMap[64][3];
static u32 baseArm9OvlSrc, baseArm9OvlSize, baseArm7Off, baseArm7Size, baseArm9Off, baseArm9Size, baseRomSize, overlaysSize;
static u32 dataToPreloadAddr[4], dataToPreloadSize[4];
static bool scfgBios9i(void) { return false; } static bool isSdk5(const int *p) { return *p; }
static bool dataToPreloadFound(const tNDSHeader *h) { return false; }
''' + defines + function('u32 getRomPartLocation(') + '\n' + function('u32 getRomLocation(') + '\n' +
function('bool romLocationAdjust(') + '\n' + function('static void buildRomMap(') + '''
int main(void)
{
	u32 biggest = 0, loaded = 0, overlaps = 0, maxLines = 0, wram = 0, tooBig = 0, perFlags[64] = {0};
	for(consoleModel = 2; consoleModel <= 3; consoleModel++) for(int flags = 0; flags < 64; flags++)
	{
		const tNDSHeader header = {flags & 1 ? 2 : 0}; const bool laterSdk = flags>>1 & 1; const int sdk5 = flags>>2 & 1;
		hasVramWifiBinary = flags>>3 & 1; sharedWramEnabled = flags>>4 & 1; pkmnGen5 = flags>>5 & 1;
		const u32 wramSize = 0x80000 + (sharedWramEnabled ? 0x8000 : 0);
''' + limit + '''
		romSizeLimit += wramSize;
		for(u32 size = 0x4000; size <= romSizeLimit; size += 0x1A00)
		{
			baseArm9Off = 0x4000; baseArm9Size = 0x80000; baseArm9OvlSrc = baseArm9OvlSize = overlaysSize = 0;
			baseArm7Off = 0x90000; baseArm7Size = 0x28000; baseRomSize = baseArm7Off + baseArm7Size + size;
			romMapLines = 0; buildRomMap(&header, &sdk5, laterSdk, false, true);
			loaded++; if(size > biggest) biggest = size; if(romMapLines > maxLines) maxLines = romMapLines;
			u32 sum = 0; bool overlap = false;
			for(u32 i = 0; i < romMapLines; i++)
			{
				const u32 start = romMap[i][1], end = romMap[i][2]; sum += end - start;
				if(start < 0x0E000000 && end > 0x0DFCC000) overlap = true;
				if(start < 0x03800000) { wram++; if(end > 0x03780000) { tooBig++; perFlags[flags]++; } }
			}
			overlaps += overlap;
			if(sum != size) { printf("incomplete: %X\\n", size); return 1; }
		}
	}
	printf("%u layouts, up to %.1f MB, %u lines, %u use WRAM, %u overlap, %u too big for the WRAM\\n", loaded, biggest / 1048576.0, maxLines, wram, overlaps, tooBig);
	if(VERBOSE) for(int i = 0; i < 64; i++) if(perFlags[i]) printf("  DSi-enhanced %d, later SDK %d, SDK 5 %d, VRAM Wi-Fi %d, shared WRAM %d, gen 5 %d: %u\\n", i&1, i>>1&1, i>>2&1, i>>3&1, i>>4&1, i>>5&1, perFlags[i]);
	return overlaps != 0 || maxLines > 8;
}
''')
subprocess.run(['gcc', '-w', '-O1', f'-DVERBOSE={int(len(sys.argv) > 4)}', '-o', f'{tmp}/rom_map', f'{tmp}/rom_map.c'], check=True)
sys.exit(subprocess.run([f'{tmp}/rom_map']).returncode)
