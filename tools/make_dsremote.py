#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes DSREMOTE.BIN (core and Wi-Fi firmware) and an empty DSREMOTE.LOG for the root of the SD card.
Never share DSREMOTE.BIN, the firmware belongs to Nintendo.
usage: make_dsremote.py core_3ds.bin wifi_fw.bin out_dir"""
import struct, sys, os

core, fw, out = sys.argv[1:]
c = open(core, 'rb').read(); c += b'\0' * (-len(c) % 4)
w = open(fw, 'rb').read()
open(os.path.join(out, 'DSREMOTE.BIN'), 'wb').write(struct.pack('<4I', 0x46525344, len(c), len(w), 0) + c + w)
open(os.path.join(out, 'DSREMOTE.LOG'), 'wb').write(bytes(6144)) # 3 snapshots of 2048 bytes.
