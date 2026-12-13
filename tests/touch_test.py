# usage: touch_test.py ds_remote_touch.h code.bin address file_offset size
# Shows where the touch hook would be installed in a game's ARM7 code. Uses the conditions from the real file.
# Needs code from your own copy of the game, so it isn't part of the automatic tests.
import re, struct, sys
src = open(sys.argv[1]).read()
body = src[src.index('static bool dsrTpPatchAt('):src.index('// In all known versions none')]
conds = {n: re.sub(r'\s+', ' ', c).replace('&&', ' and ').replace('||', ' or ') for n, c in re.findall(r'const bool (\w+) = (.*?);', body, re.S)}
data = open(sys.argv[2], 'rb').read(); ram, off, size = (int(x, 16) for x in sys.argv[3:6])
words = struct.unpack_from(f'<{size // 4}I', data, off); found = 0
for i in range(len(words) - 17):
    p = words[i:i + 17]
    if p[0] & 0xFFFFF000 != 0xE92D4000: continue
    env = {'p': p}
    for n, c in conds.items(): env[n] = bool(eval(c, {}, env))
    for n in conds:
        if n != 'newer' and env[n]: print(f'{ram + i * 4:08X}: {n}'); found += 1
sys.exit(found != 1)
