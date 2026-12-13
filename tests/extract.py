# SPDX-License-Identifier: GPL-3.0-or-later
"""Takes functions and constants out of a source file, so the tests run the real code without the rest of it.
usage: extract.py input.c output.inc [--defines regex] [start of a function ...]"""
import re, sys

src, out, args = open(sys.argv[1]).read(), sys.argv[2], sys.argv[3:]
parts = []
while args:
    arg = args.pop(0)
    if arg == '--defines':
        arg = args.pop(0)
        found = [line for line in src.splitlines() if re.match('#define ' + arg, line)]
    else: # Not a declaration.
        found = re.findall(r'^%s\([^\n]*[^;\n]\n.*?^}' % re.escape(arg), src, re.M | re.S)
    if not found: sys.exit(f'{arg} was not found in {sys.argv[1]}')
    parts += found
open(out, 'w').write('\n'.join(parts) + '\n')
