# usage: header_test.py pokemon-input-redirection.bin include_dir
# Checks that the header of the finished file has the values that nds-bootstrap compares.
import os, re, struct, sys
core = open(sys.argv[1], 'rb').read()
text = open(os.path.join(sys.argv[2], 'ds_remote.h')).read()
want = {n: int(re.search(r'#define %s\s+\(?(0x[0-9A-Fa-f]+)' % n, text)[1], 16) for n in ('DSR_MAGIC', 'DSR_HOST_MAGIC')}
words = struct.unpack_from('<9I', core)
assert words[0] == want['DSR_MAGIC'], 'wrong magic'
assert words[1] == 0x0DFCC000 and words[2] > words[1], 'wrong address'
assert words[5] == want['DSR_HOST_MAGIC'], 'wrong host version: %08x, ds_remote.h has %08x' % (words[5], want['DSR_HOST_MAGIC'])
print('Header OK')
