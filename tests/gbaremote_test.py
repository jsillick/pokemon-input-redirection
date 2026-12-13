# SPDX-License-Identifier: GPL-3.0-or-later
import os, struct, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(root, 'tools'))
from make_gbaremote import make_file, make_network

# The example of the 802.11i standard.
net = make_network('IEEE', 'password')
assert net[32:64].hex() == 'f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e'
assert net[:5] == b'IEEE\0' and net[64:] == b'\4\0\0\0'

path = os.path.join(root, 'core/bin/remote_arm11.bin')
if not os.path.exists(path):
    print('GBAREMOTE.BIN test skipped, run make -C core first')
    sys.exit()
core = open(path, 'rb').read()
fw = struct.pack('<I', 0x57463641) + bytes(range(101))
out = make_file(core, fw, [net])
magic, version, size, start, data = struct.unpack_from('<5I', out)
assert size == len(out) and size % 32 == 0 and data % 4 == 0 and start < len(core) <= data
assert out[20:len(core)] == core[20:] and not any(out[len(core):data])
assert out[data:data + 68] == net and not any(out[data + 68:data + 204])
assert struct.unpack_from('<I', out, data + 204)[0] == len(fw) and out[data + 208:data + 208 + len(fw)] == fw
for bad in (lambda: make_file(out, fw, [net]), lambda: make_file(core, b'1234', [net]), lambda: make_network('a', 'short')):
    try: bad()
    except ValueError: continue
    raise AssertionError('not rejected')
print('GBAREMOTE.BIN test OK')
