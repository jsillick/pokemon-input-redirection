#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Shows the status of remote input in a RAM dump made with the in-game menu of nds-bootstrap (DSi mode).
Never share the dump. It contains your network key and parts of the game.
usage: read_ram_dump.py ramDump.bin"""
import struct, sys

CORE, RAM = 0x0DFCC000, 0x0C000000
f = open(sys.argv[1], 'rb')
def read(addr, size):
    f.seek(addr - RAM)
    data = f.read(size)
    if len(data) != size: sys.exit('The dump is too small.')
    return data

magic, start, end, run, shared, host_magic, init, status, size_addr = struct.unpack('<9I', read(CORE, 36))
if magic != 0x31525344 or host_magic != 0x32485344: sys.exit('Remote input was not loaded.')

size, = struct.unpack('<I', read(size_addr, 4))
s = struct.unpack(f'<{size // 4}I', read(status, size))
names = ('frame', 'state', 'networks', 'key calls', 'last run', 'VBlank runs', 'connect frames')
print('state names: 0 waiting, 1 connecting, 2 running, 3 off')
for name, val in zip(names, s[1:]): print(f'{name}: {val}')
print('wireless hook: ' + ' '.join(f'{v:X}' for v in s[8:17]))
print('keys: ' + ' '.join(f'{v:X}' for v in s[17:21]))
print('touch: ' + ' '.join(f'{v:X}' for v in s[21:25]))

# Skip the random numbers, networks, firmware and stop at the start of DsrShared. No IP address either.
offset = 16 * 4 + 3 * 68 + 3 * 4
v = struct.unpack('<25I', read(shared + offset, 100))
names = ('stopped', 'connected', 'pressed', 'touch', None, 'packets', 'step', 'boot step', 'error', 'error step', 'failures',
         'disconnect reason', 'rejected command', 'chip', 'bad command', 'bad status', 'frames', 'connect frames', 'lines',
         'most lines', 'stack used', 'first error', 'first step')
for name, val in zip(names, v):
    if name: print(f'{name}: {val:X}')
