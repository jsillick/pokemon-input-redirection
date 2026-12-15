# SPDX-License-Identifier: GPL-3.0-or-later
# usage: copies_test.py Luma3DS/remote_input nds-bootstrap
# nds-bootstrap uses the program that Luma3DS leaves in the memory, so both have copies of some files. They must be the same.
import os, re, sys
here, bootstrap = sys.argv[1], sys.argv[2]
retail = os.path.join(bootstrap, 'retail')
inc = os.path.join(retail, 'cardenginei/arm7/include')
if not os.path.isdir(inc):
    print('Needs the nds-bootstrap fork. Set NDS_BOOTSTRAP_DIR and run cmake again.')
    sys.exit(77) # Skipped.
read = lambda *path: open(os.path.join(*path)).read()

assert read(here, 'include/ds_remote.h') == read(inc, 'ds_remote.h'), 'ds_remote.h is different'
for name in ('ds_remote_wl.h', 'ds_remote_keys.h', 'ds_remote_touch.h'):
    assert read(here, 'source/arm7', name) == read(inc, name), name + ' is different'

# Both must look at the same register before opening the in-game menu.
reg = lambda text: int(re.search(r'^#define\s+REG_WIFIIRQ.*?(0x[0-9A-Fa-f]{8})', text, re.M)[1], 16)
assert reg(read(here, 'source/arm7/host.c')) == reg(read(retail, 'cardenginei/arm7/source/cardengine.c')), 'REG_WIFIIRQ is different'
print('Copies in nds-bootstrap OK')
