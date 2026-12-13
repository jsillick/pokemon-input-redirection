#!/bin/sh
# Runs the WiFi code on the PC against a simulated chip.
set -e
cd "$(dirname "$0")/.."
OUT=$(mktemp -d)
gcc -g -O1 -fsanitize=address,undefined -fno-sanitize=alignment -std=gnu11 -w -Icore/include -Iinclude -idirafter /usr/include \
	-o "$OUT/sim" tests/sim.c core/source/wifi/*.c
timeout 60 "$OUT/sim"
# Needs the changed nds-bootstrap (branch remote-input) next to this directory.
HOST=../nds-bootstrap/retail/cardenginei/arm7/include/ds_remote_host.h
if [ -f "$HOST" ]; then
	sed -n '/^static bool dsrPressedTwice/,/^}/p' "$HOST" > "$OUT/twice.inc"
	gcc -g -fsanitize=address,undefined -std=gnu11 -w -Icore/include -Iinclude -I"$OUT" -idirafter /usr/include \
		-o "$OUT/exit" tests/exit_test.c core/source/wifi/input_redirection.c
	"$OUT/exit"
fi
rm -r "$OUT"
