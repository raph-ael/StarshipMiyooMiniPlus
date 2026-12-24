#!/usr/bin/env python3
"""Refuses game data. Looks at content, not only at names.

  check-no-gamedata.py            every file git tracks or would add
  check-no-gamedata.py --staged   what the next commit contains
  check-no-gamedata.py --history  every blob of every commit
  check-no-gamedata.py --zip F    a release archive

If ROM dumps lie next to the repository (or in $SF64_ROMS, separated by ':'),
all files are compared with their unpacked content as well.
"""
import glob, hashlib, io, os, re, struct, subprocess, sys, zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tools'))
sys.dont_write_bytecode = True
from n64rom import ROM_MAGIC, segments, to_z64

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BAD_EXT = re.compile(r'\.(n64|z64|v64|u64|rom|o2r|otr|sav|srm|state|eep|eeprom|mio0|bin|aifc?|aiff|wav|ogg|m64|ppm|zip|7z|gz|xz|rar)$', re.I)
IMAGE_EXT = re.compile(r'\.(png|jpe?g|gif|bmp|webp|ico|tga)$', re.I)
IMAGE_MAGIC = (b'\x89PNG', b'\xff\xd8\xff', b'GIF8', b'BM')
# drawn for Starship or for this port, no game graphics
IMAGES_OK = re.compile(r'^(logo\.png|starship\.ico|docs/poweredbylus\.(dark|light)mode\.png|miyoo/onion/StarFox64\.png'
                       r'|port/assets/textures/(buttons/\w+|icons/gIcon|virtual/gEmptyTexture\.rgba32)\.png'
                       r'|libultraship/.*)$')
CHUNK = 64
# Tables that Starship's published C source contains as numbers, found again in the compiled game (made by known_tables.py)
KNOWN = {l.split()[0] for l in open(os.path.join(ROOT, 'miyoo/tools/known-tables.txt')) if not l.startswith('#')}


def is_counting(c):
    """Nothing but 1, 2, 3 ... in 8, 16 or 32 bits: fonts and libraries have such tables, too"""
    return any(all(b == a + 1 for a, b in zip(v, v[1:]))
               for v in (struct.unpack(f, c) for f in ('64B', '>32H', '<32H', '>16I', '<16I')))


def rom_index():
    paths = os.environ.get('SF64_ROMS', '').split(':') if os.environ.get('SF64_ROMS') else \
        [p for d in (ROOT, os.path.dirname(ROOT)) for e in ('n64', 'z64', 'v64') for p in glob.glob(glob.escape(d) + '/*.' + e)]
    index = set()
    for p in paths:
        raw = open(p, 'rb').read()
        z = to_z64(raw)
        if z is None:
            continue
        for part in [raw, z] + [x for _, x in segments(z)]:
            for i in range(0, len(part) - CHUNK, CHUNK):
                c = part[i:i + CHUNK]
                if len(set(c)) >= 14 and not is_counting(c):
                    index.add(c)
    return index, len(paths)


def check(name, data, index, depth=0):
    if BAD_EXT.search(name) and not (depth == 0 and OK_ARCHIVE and name.endswith('/starship.o2r')):
        yield 'forbidden file type'
    if any(data.startswith(m) for m in ROM_MAGIC):
        yield 'N64 ROM header'
    if b'MIO0\x00' in data:
        yield 'MIO0 data'
    if (IMAGE_EXT.search(name) or data.startswith(IMAGE_MAGIC)) and depth == 0 and not OK_ARCHIVE and not IMAGES_OK.match(name):
        yield 'picture that is not on the list of allowed ones'
    if data[:4] == b'PK\x03\x04':
        if not OK_ARCHIVE:
            yield 'archive'
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                for r in check(n, z.read(n), index, depth + 1):
                    yield f'{n}: {r}'
    if index:
        for i in range(len(data) - CHUNK + 1):
            c = data[i:i + CHUNK]
            if c in index and not (OK_ARCHIVE and name.endswith('/Starship') and hashlib.sha256(c).hexdigest()[:24] in KNOWN):
                yield f'same bytes as the game at offset {i:#x}'
                break


def git(*a, **k):
    return subprocess.run(['git', '-C', ROOT, *a], check=True, stdout=subprocess.PIPE, **k).stdout


def blobs(ids):
    out = git('cat-file', '--batch', input='\n'.join(i for i, _ in ids).encode())
    pos = 0
    for i, name in ids:
        end = out.index(b'\n', pos)
        size = int(out[pos:end].split()[2])
        yield name, out[end + 1:end + 1 + size]
        pos = end + size + 2


def files(mode):
    if mode == '--staged':
        names = git('diff', '--cached', '--name-only', '--no-renames', '--diff-filter=d', '-z').decode().split('\0')[:-1]
        ids = [(l.split()[1], l.split('\t', 1)[1]) for l in git('ls-files', '-s', '-z', '--', *names).decode().split('\0')[:-1]
               if not l.startswith('160000')] if names else []
        return blobs(ids)
    if mode == '--history':
        objs = [l.split(' ', 1) for l in git('rev-list', '--objects', '--all').decode().splitlines() if ' ' in l]
        kinds = git('cat-file', '--batch-check=%(objecttype)', input='\n'.join(o[0] for o in objs).encode()).decode().split()
        return blobs([o for o, k in zip(objs, kinds) if k == 'blob'])
    names = git('ls-files', '-co', '--exclude-standard', '-z').decode().split('\0')[:-1]
    return ((n, open(os.path.join(ROOT, n), 'rb').read()) for n in names if os.path.isfile(os.path.join(ROOT, n)))


mode = sys.argv[1] if len(sys.argv) > 1 else ''
OK_ARCHIVE = mode == '--zip'
index, roms = rom_index()
if OK_ARCHIVE:
    with zipfile.ZipFile(sys.argv[2]) as z:
        todo = [(n, z.read(n)) for n in z.namelist() if not n.endswith('/')]
else:
    todo = files(mode)
count = bad = 0
for name, data in todo:
    count += 1
    for reason in check(name, data, index):
        bad += 1
        print(f'REFUSED {name}: {reason}')
print(f'{count} files checked, {bad} problems, ' + (f'compared with {roms} ROM(s)' if index else 'no ROM present to compare with'))
sys.exit(1 if bad else 0)
