# usage: header_test.py core_3ds.bin include_dir
# Checks that the header of the built core has the values that the loaders compare.
import os, re, struct, sys
core = open(sys.argv[1], 'rb').read()
text = ''.join(open(os.path.join(sys.argv[2], name)).read() for name in ('ds_remote.h', 'remote_input_twl.h'))
want = {n: int(re.search(r'#define %s\s+\(?(0x[0-9A-Fa-f]+)' % n, text)[1], 16) for n in ('DSR_MAGIC', 'DSR_HOST_MAGIC', 'DSL_MAGIC')}
words = struct.unpack_from('<11I', core)
assert words[0] == want['DSR_MAGIC'], 'wrong magic'
assert words[5] == want['DSR_HOST_MAGIC'], 'wrong host version: %08x, ds_remote.h has %08x' % (words[5], want['DSR_HOST_MAGIC'])
assert words[9] == want['DSL_MAGIC'], 'DslInfo is not behind the header'
boot = words[10] - words[1]
assert boot % 4 == 0 and struct.unpack_from('<I', core, boot)[0] == 0xE3A0C301, 'wrong start address' # mov r12, #0x04000000
print('Core header OK')
