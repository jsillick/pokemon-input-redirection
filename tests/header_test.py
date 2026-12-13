# usage: header_test.py core_3ds.bin ds_remote.h
# Checks that the header of the built core has the values that the loaders compare.
import re, struct, sys
core, text = open(sys.argv[1], 'rb').read(), open(sys.argv[2]).read()
want = {n: int(re.search(r'#define %s\s+\(?(0x[0-9A-Fa-f]+)' % n, text)[1], 16) for n in ('DSR_MAGIC', 'DSR_HOST_MAGIC')}
words = struct.unpack_from('<9I', core)
assert words[0] == want['DSR_MAGIC'], 'wrong magic'
assert words[5] == want['DSR_HOST_MAGIC'], 'wrong host version: %08x, ds_remote.h has %08x' % (words[5], want['DSR_HOST_MAGIC'])
print('Core header OK')
