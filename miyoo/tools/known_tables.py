#!/usr/bin/env python3
"""known_tables.py <Starship, stripped> <Starship, with symbols> <ROM...>
Lists the parts of the compiled game that also exist in the ROM, as checksum and name of the C table they come from.
Look at every new name before it goes into known-tables.txt: it has to be a table of Starship's published source.
"""
import bisect, hashlib, struct, subprocess, sys

sys.dont_write_bytecode = True
from n64rom import segments, to_z64

CHUNK = 64
index = set()
for p in sys.argv[3:]:
    raw = open(p, 'rb').read()
    for x in [raw, to_z64(raw)] + [x for _, x in segments(to_z64(raw))]:
        index |= {x[i:i + CHUNK] for i in range(0, len(x) - CHUNK, CHUNK) if len(set(x[i:i + CHUNK])) >= 14}
b = open(sys.argv[1], 'rb').read()
phoff, = struct.unpack_from('<I', b, 28)
size, n = struct.unpack_from('<HH', b, 42)
load = [h for h in (struct.unpack_from('<IIIII', b, phoff + i * size) for i in range(n)) if h[0] == 1]
symbols = []
for line in subprocess.run(['nm', '-C', '--defined-only', sys.argv[2]], stdout=subprocess.PIPE, text=True).stdout.splitlines():
    a, _, name = line.split(' ', 2)
    if not name.startswith('$'):
        symbols.append((int(a, 16), name))
symbols.sort()
starts = [a for a, _ in symbols]
for i in range(len(b) - CHUNK + 1):
    c = b[i:i + CHUNK]
    if c in index:
        address = next(h[2] + i - h[1] for h in load if h[1] <= i < h[1] + h[4])
        print(hashlib.sha256(c).hexdigest()[:24], symbols[bisect.bisect(starts, address) - 1][1])
