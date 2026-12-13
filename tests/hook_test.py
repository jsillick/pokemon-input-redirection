# usage: hook_test.py cardenginei_arm7_twlsdk.elf nm temp_dir
# Finds the places changed by remote_input.c of nds-bootstrap in the real card engine, with the same steps.
import os, struct, subprocess, sys
elf, nm = sys.argv[1:3]
if not os.path.exists(elf):
    print('Skipped: Build nds-bootstrap first')
    sys.exit(77)
bin = sys.argv[3] + '/ce7.bin'
subprocess.run([nm.replace('nm', 'objcopy'), '-O', 'binary', elf, bin], check=True)
d = open(bin, 'rb').read()
syms = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run([nm, elf], capture_output=True, text=True, check=True).stdout.splitlines() if len(l.split()) == 3}
base = syms['__text_start']
w = lambda a: struct.unpack_from('<I', d, a - base)[0]
h = lambda a: struct.unpack_from('<H', d, a - base)[0]
patches = w(base + 5 * 4)
arm, thumb = w(patches + 7 * 4), w(patches + 8 * 4) & ~1
assert w(arm) & 0xFF7FF000 == 0xE51FC000 and h(thumb) & 0xFF00 == 0x4B00
l1, l2 = arm + 8 + (w(arm) & 0xFFF) * (1 if w(arm) >> 23 & 1 else -1), ((thumb + 4) & ~3) + (h(thumb) & 0xFF) * 4
assert w(l1) == w(l2) == syms['patchKeyInputs'] | 1 or w(l1) == w(l2) == syms['patchKeyInputs']
assert l1 != l2 and w(base + 6 * 4) == 0 # intr_vblank_orig_return
# The menu and the save timer are only in these versions of the card engine. Must match cardengineArm7Patches.
assert w(patches + 20 * 4) & ~1 == syms['reset'] & ~1
assert w(patches + 21 * 4) == syms['remoteMenu'] and w(patches + 22 * 4) == syms['saveTimer']
print('DSi mode hooks OK')
