# SPDX-License-Identifier: GPL-3.0-or-later
# usage: copies_test.py ds-remote-input nds-bootstrap
# Some files exist in both projects because nds-bootstrap needs them in DS mode. They must be the same.
import os, re, sys
here, retail = sys.argv[1], os.path.join(sys.argv[2], 'retail')
read = lambda *path: open(os.path.join(*path)).read()
inc = os.path.join(retail, 'cardenginei/arm7/include')

assert read(here, 'include/ds_remote.h') == read(inc, 'ds_remote.h'), 'ds_remote.h is different'
for name in ('ds_remote_wl.h', 'ds_remote_keys.h', 'ds_remote_touch.h'):
    assert read(here, 'core/source/arm7', name) == read(inc, name), name + ' is different'

# Both must look at the same register before opening the in-game menu.
reg = lambda text: int(re.search(r'^#define\s+REG_WIFIIRQ.*?(0x[0-9A-Fa-f]{8})', text, re.M)[1], 16)
assert reg(read(here, 'core/source/arm7/host.c')) == reg(read(retail, 'cardenginei/arm7/source/cardengine.c')), 'REG_WIFIIRQ is different'
print('Copies in nds-bootstrap OK')
