#!/bin/sh
# Runs the WiFi code on the PC against a simulated chip.
set -e
cd "$(dirname "$0")/.."
OUT=$(mktemp -d)
gcc -g -O1 -fsanitize=address,undefined -fno-sanitize=alignment -std=gnu11 -w -Icore/include -Iinclude -idirafter /usr/include \
	-o "$OUT/sim" tests/sim.c core/source/wifi/*.c
timeout 60 "$OUT/sim"
echo "ARM11:"
gcc -D__ARM11__ -g -O1 -fsanitize=address,undefined -fno-sanitize=alignment -std=gnu11 -w -Icore/include -Iinclude -idirafter /usr/include \
	-o "$OUT/sim11" tests/sim.c core/source/wifi/*.c
timeout 60 "$OUT/sim11"
gcc -D__ARM11__ -g -std=gnu11 -w -Icore/include -Iinclude -idirafter /usr/include \
	-o "$OUT/arm11" tests/arm11_test.c
for t in "" config fw; do timeout 60 "$OUT/arm11" $t; done
# Needs the changed nds-bootstrap (branch remote-input) next to this directory.
HOST=../nds-bootstrap/retail/cardenginei/arm7/include/ds_remote_host.h
if [ -f "$HOST" ]; then
	sed -n '/^static bool dsrPressedTwice/,/^}/p' "$HOST" > "$OUT/twice.inc"
	sed -n -e '/^#define DSR_MENU/p' -e '/^static void dsrCheckPower/,/^}/p' -e '/^static void dsrEndPowerOff/,/^}/p' -e '/^static void dsrCheckLost/,/^}/p' -e '/^u32 dsrMenuStatus/,/^}/p' -e '/^u32 dsrMenuFrame/,/^}/p' "$HOST" > "$OUT/menu.inc"
	[ -s "$OUT/menu.inc" ]
	gcc -g -fsanitize=address,undefined -std=gnu11 -w -Icore/include -Iinclude -I"$OUT" -idirafter /usr/include \
		-o "$OUT/exit" tests/exit_test.c core/source/wifi/input_redirection.c
	"$OUT/exit"
	RETAIL=../nds-bootstrap/retail
	if grep -q REMOTE_INPUT_LOCATION $RETAIL/common/include/locations.h; then
		python3 tests/rom_map_test.py $RETAIL/bootloaderi/source/arm7/main.arm7.c $RETAIL/common/include/locations.h "$OUT"
	fi
fi
# HOME, POWER and the in-game menu in DSi mode.
C=core/source/arm7/host.c
grep '^#define [A-Z_]* *\((\|BIT(\)' $C | grep -v REG_ > "$OUT/host.inc"
for f in "static void checkHomePower" "static void openMenu" "static void lostConnection" "static void updateMenuStatus" "static void connect" "static uint32_t menuFrame"; do
	sed -n "/^$f(.*[^;]\$/,/^}/p" $C
done > "$OUT/host2.inc"
gcc -g -fsanitize=address,undefined -std=gnu11 -w -Icore/include -Iinclude -I"$OUT" -idirafter /usr/include -o "$OUT/host" tests/host_test.c
"$OUT/host"
# nds-bootstrap only accepts the core if its header has the version from ds_remote.h.
python3 tests/header_test.py core/bin/core_3ds.bin include/ds_remote.h
if [ -f "$HOST" ]; then cmp include/ds_remote.h "$(dirname "$HOST")/ds_remote.h"; fi
# Both must look at the same register before opening the menu.
if [ -f "$HOST" ]; then
	REG=$(sed -n 's/^#define[[:space:]]*REG_WIFIIRQ.*\(0x[0-9A-Fa-f]*\)).*/\1/p' $C)
	[ -n "$REG" ] && grep -q "REG_WIFIIRQ.*$REG)" $RETAIL/cardenginei/arm7/source/cardengine.c
fi
# The files for patching the game exist twice: for DS mode in nds-bootstrap and for DSi mode here.
if [ -f "$HOST" ]; then
	for f in wl keys touch; do cmp core/source/arm7/ds_remote_$f.h "$(dirname "$HOST")/ds_remote_$f.h"; done
	for e in arm7_twlsdk arm7_twlsdk3; do
		ELF=$RETAIL/cardenginei/$e/build/cardenginei_$e.elf
		if [ -f "$ELF" ] && [ -n "$DEVKITARM" ]; then python3 tests/hook_test.py "$ELF" "$DEVKITARM/bin/arm-none-eabi-nm" "$OUT"; fi
	done
fi
python3 tests/gbaremote_test.py "$OUT"
rm -r "$OUT"
