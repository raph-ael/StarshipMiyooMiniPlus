#!/usr/bin/env python3
"""Derives the asset descriptions of the European ROM from those of the US ROM.

  eu_yaml.py <US 1.1 ROM> <EU ROM>

Writes assets/yaml/eu/rev0/*.yaml (English) and the subfolders de and fr with everything that is
translated. The files only hold names, positions and sizes. They are part of the repository, so this
script is only needed to change them.

Most of the data is the same in both ROMs, but sits elsewhere. It is found by its content; pointers count
as equal if both point into the segment itself. Translated pictures are listed in tables of the European
program, once per language. The positions of these tables are below.
"""
import collections, importlib.util, os, re, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
spec = importlib.util.spec_from_file_location('guard', os.path.join(ROOT, 'miyoo/tools/n64rom.py'))
rom = importlib.util.module_from_spec(spec); spec.loader.exec_module(rom)
US, EU = [rom.segments(rom.to_z64(open(p, 'rb').read())) for p in sys.argv[1:3]]
SRC, DST = [os.path.join(ROOT, 'assets/yaml', d) for d in ('us/rev1', 'eu/rev0')]
LANG = ('en', 'fr', 'de')
BPP = {'CI4': 4, 'I4': 4, 'IA4': 4, 'CI8': 8, 'I8': 8, 'IA8': 8, 'RGBA16': 16, 'TLUT': 16, 'IA16': 16, 'RGBA32': 32}

# file: [(segment number in the game, index in the ROM's file table)], the first one is the default
FILES = {'ast_%s' % n: [(s, i)] for i, n, s in [
    (6, 'common', 1), (7, 'bg_space', 2), (8, 'bg_planet', 2), (9, 'arwing', 3), (10, 'landmaster', 3), (11, 'blue_marine', 3),
    (12, 'versus', 3), (13, 'enmy_planet', 4), (14, 'enmy_space', 4), (15, 'great_fox', 14), (16, 'star_wolf', 15), (17, 'allies', 13),
    (18, 'corneria', 6), (19, 'meteo', 6), (20, 'titania', 6), (21, '7_ti_2', 7), (22, '8_ti', 8), (23, '9_ti', 9), (24, 'A_ti', 10),
    (25, '7_ti_1', 7), (26, 'sector_x', 6), (27, 'sector_z', 6), (28, 'aquas', 6), (29, 'area_6', 6), (30, 'venom_1', 6), (31, 'venom_2', 6),
    (32, 've1_boss', 9), (33, 'bolse', 6), (34, 'fortuna', 6), (35, 'sector_y', 6), (36, 'solar', 6), (37, 'zoness', 6), (38, 'katina', 6),
    (39, 'macbeth', 6), (40, 'warp_zone', 7), (41, 'title', 6), (42, 'map', 6), (46, 'option', 8), (50, 'vs_menu', 7), (54, 'text', 5),
    (55, 'font_3d', 9), (56, 'andross', 12), (57, 'logo', 15), (58, 'ending', 7), (59, 'ending_award_front', 8), (60, 'ending_award_back', 8),
    (61, 'ending_expert', 8), (62, 'training', 6)]}
# English part of the segment that is loaded per language: number, index for en, fr, de
PER_LANG = {'ast_map': (11, 43, 44, 45), 'ast_option': (10, 47, 48, 49), 'ast_vs_menu': (12, 51, 52, 53)}
for f, (s, en, _, _) in PER_LANG.items():
    FILES[f].append((s, en))
FILES['ast_vs_menu'].append((3, 12))
RADIO = {'en': None, 'fr': None, 'de': None}

# Translated pictures: file, symbols, (program file, offset) of the pointers, 'lang' or 'sym' = what the outer index is,
# sizes: None = as US, ('t', w offset, h offset) = byte tables, or a list of (w, h) in the same order as the pointers
S = lambda *a: list(a)
same = None
TABLES = [
    ('ast_text', S('aTextMissionNo'), 1, 0xD2390, 'lang', same),
    ('ast_text', S('aTextEnd'), 70, 0x2A274, 'lang', [(32, 8), (24, 8), (32, 8)]),
    ('ast_text', S('aTextMISSION', 'aTextACCOM', 'aTextPLISHED', 'aTextCOMP', 'aTextLETE'), 1, 0xD2A20, 'sym', same),
    ('ast_text', S('aTextPeppy', 'aTextSlippy', 'aTextFalco'), 1, 0xD2AC0, 'lang', same),
    ('ast_text', S('aTextEnemiesDown', 'aTextAccumTotal', 'aTextStatusOfTeam'), 1, 0xD2AFC, 'sym', same),
    ('ast_option', S('aMainGameCardTex', 'aTrainingCardTex', 'aVsCardTex', 'aRankingCardTex', 'aSoundCardTex', None, 'aDataCardTex'),
     70, 0x2915C, 'lang', ('t', 0x291B0, 0x291C8)),
    ('ast_option', S('aExpertCardTex'), 70, 0x291E0, 'lang', ('t', 0x291EC, 0x291F0)),
    ('ast_option', S('aVsPointMatchCardTex', 'aVsBattleRoyalCardTex', 'aVsTimeTrialCardTex'), 70, 0x29468, 'lang', ('t', 0x294D4, 0x294E0)),
    ('ast_option', S('D_OPT_8005CD0', 'D_OPT_8006280', 'D_OPT_80064F0', 'D_OPT_80069C0', 'D_OPT_8006D10', 'D_OPT_800CD90', 'D_OPT_80076E0',
                     'D_OPT_8007210', 'aBtoCancelTex'), 70, 0x29ACC, 'lang', ('t', 0x29B38, 0x29B54)),
    ('ast_option', S('D_OPT_80079F0'), 70, 0x29C74, 'lang', ('t', 0x29C80, 0x29C84)),
    ('ast_option', S('D_OPT_80084B0', 'D_OPT_8009980', 'D_OPT_8009B00', 'D_OPT_8008DA0', 'D_OPT_8009CE0', 'D_OPT_800B680'),
     70, 0x29DA4, 'lang', ('t', 0x29DEC, 0x29E00)),
    ('ast_option', S('aAtoConfirmTex'), 70, 0x2A1F4, 'lang', [(96, 10), (120, 8), (104, 10)]),
    ('ast_option', S('D_OPT_8000000', 'D_OPT_80006A0', 'D_OPT_80017C0'), 70, 0x2A390, 'lang',
     [(128, 26), (256, 34), (256, 66), (128, 26), (256, 27), (256, 66), (128, 26), (256, 34), (256, 66)]),
    ('ast_option', S('D_OPT_8000680', 'D_OPT_80017A0', 'D_OPT_80038C0'), 70, 0x2A3B4, 'lang', same),
    ('ast_option', S('D_OPT_800E170'), 70, 0x2A3D8, 'lang', same),
    ('ast_map', S('D_MAP_600D590'), 70, 0x2E424, 'lang', [(168, 19), (184, 14), (168, 19)]),
    ('ast_map', S('aMapProceedNextCourseTex', 'aMapChangeCourseTex', 'aMapRetryCourseLose1UPTex', 'aMapRetryCourseGameOverTex'), 70, 0x2E530,
     'sym', [(96, 22), (112, 22), (96, 22), (96, 10), (112, 10), (96, 10), (96, 22), (104, 18), (96, 22), (96, 22), (80, 20), (96, 22)]),
    ('ast_vs_menu', S('D_VS_MENU_7001030'), 70, 0x29FC4, 'lang', same),
    ('ast_vs_menu', S('aVsFoxNameTex', 'aVsPeppyNameTex', 'aVsSlippyNameTex', 'aVsFalcoNameTex'), 70, 0x29F44, 'lang', same),
    ('ast_vs_menu', S('aVsFoxNameTLUT', 'aVsPeppyNameTLUT', 'aVsSlippyNameTLUT', 'aVsFalcoNameTLUT'), 70, 0x29F74, 'lang', same),
    ('ast_vs_menu', S('D_VS_MENU_7001DF0'), 70, 0x2A000, 'lang', ('t', 0x2A00C, 0x2A010)),
    ('ast_vs_menu', S('D_VS_MENU_70024D0', 'D_VS_MENU_7002730', 'D_VS_MENU_7002990', 'D_VS_MENU_7002BF0', 'D_VS_MENU_7002E50'), 70, 0x2A128,
     'lang', [(40, 15)] * 5 + [(40, 10)] * 5 + [(40, 15)] * 5),
    ('ast_vs_menu', S('D_VS_MENU_7002110'), 70, 0x2A164, 'lang', [(80, 12), (56, 9), (80, 12)]),
    ('ast_vs_menu', S('D_VS_MENU_7001270'), 70, 0x2A170, 'lang', [(112, 12), (56, 11), (112, 12)]),
    ('ast_vs_menu', S('aVsTextKatinaTex', 'aVsTextSectorZTex'), 70, 0x2A190, 'lang', [(48, 10), (56, 10), (48, 10), (64, 10), (48, 10), (56, 10)]),
    ('ast_vs_menu', S('aVsTextCorneriaTex'), 70, 0x2A1CC, 'pairs', same),
    ('ast_title', S('aTitlePressStartTex'), 70, 0x28D34, 'lang', [(120, 13), (168, 13), (128, 13)]),
    ('ast_title', S('aTitleNoControllerTex'), 70, 0x28D48, 'lang', [(176, 24), (176, 18), (176, 24)]),
    ('ast_title', S('gTitleSlippyCard', 'gTitlePeppyCard', 'gTitleFalcoCard', 'gTitleFoxCard'), 70, 0x28D70, 'sym', same),
    ('ast_title', S('aTitleGreatFoxCardTex', 'aTitleArwingCardTex'), 70, 0x28F00, 'sym', same),
    ('ast_title', S('aIntroStarfoxLogoTex'), 70, 0x28E70, 'lang', [(256, 13), (144, 31), (144, 47)]),
    ('ast_title', S('aIntroStarfoxLogoTLUT'), 70, 0x28E7C, 'lang', same),
    ('ast_title', S('aIntroInTex'), 70, 0x28E88, 'lang', [(32, 13), (144, 16), (80, 14)]),
    ('ast_title', S('aIntroInTLUT'), 70, 0x28E94, 'lang', same),
    ('ast_versus', S('D_versus_30003A0', 'D_versus_30004E0'), 1, 0xD5928, 'sym', [(64, 10), (96, 10), (112, 10)] + [None] * 3),
    ('ast_versus', S('D_versus_3000510', 'D_versus_30006A0'), 1, 0xD594C, 'sym', [(80, 10), (96, 10), (80, 10)] + [None] * 3),
    ('ast_versus', S('D_versus_30006D0', 'D_versus_3000810'), 1, 0xD5964, 'sym', [(64, 10), (64, 10), (64, 10)] + [None] * 3),
]
LEVELS = [('ast_' + f, s) for f, s in (l.split(':') for l in
    'corneria:aCoTitleCardTex meteo:aMeTitleCardTex sector_y:aSyTitleCardTex fortuna:aFoTitleCardTex katina:aKaTitleCardTex aquas:aAqTitleCardTex '
    'sector_x:aSxTitleCardTex solar:aSoTitleCardTex zoness:aZoTitleCardTex titania:aTiTitleCardTex macbeth:aMaTitleCardTex sector_z:aSzTitleCardTex '
    'bolse:aBoTitleCardTex area_6:aA6TitleCardTex venom_1:aVe1TitleCardTex venom_2:aVe2TitleCardTex andross:aAndTitleCardTex text:aTrTitleCardTex'.split())]
MAPNAMES = 'D_MAP_6007B90 D_MAP_60030D0 D_MAP_60131A0 D_MAP_6009AD0 D_MAP_600B9B0 D_MAP_6001C80 D_MAP_6011660 D_MAP_6010010 D_MAP_6017640 ' \
    'D_MAP_6015CE0 D_MAP_600E210 D_MAP_6014360 D_MAP_6004AC0 D_MAP_6006320 D_MAP_6008990 D_MAP_6003B50 D_MAP_60139E0 D_MAP_600AD30 D_MAP_600CC10 ' \
    'D_MAP_6002160 D_MAP_6011EA0 D_MAP_60105C0 D_MAP_6018280 D_MAP_6016760 D_MAP_600F390 D_MAP_6014BA0 D_MAP_6005740 D_MAP_6006E80'.split()
# In the European game only
EXTRA = {'ast_map': ['ast_map_seg6_vtx_47F00:\n  { type: VTX, count: 8, offset: 0x602E6B0, symbol: ast_map_seg6_vtx_47F00 }'],
         'ast_title': ['aTitleFoxLogoDL:\n  { type: GFX, offset: 0x60127F0, symbol: aTitleFoxLogoDL }',
                       '# Lylat Wars\naTitleStarfoxLogoTex:\n  { type: TEXTURE, ctype: u16, format: RGBA16, width: 216, height: 43, offset: 0x601DD30, symbol: aTitleStarfoxLogoTex }',
                       'aTitleTrademarkTex:\n  { type: TEXTURE, ctype: u8, format: IA8, width: 32, height: 10, offset: 0x60126B0, symbol: aTitleTrademarkTex }']}



def logo_parts():
    """The pictures of the fox in the European logo, read from its display list"""
    d, o, res, tex, pal = EU[41][1], 0x127F0, [], None, None
    while True:
        a, b = struct.unpack('>II', d[o:o + 8])
        o += 8
        if a >> 24 == 0xFD:
            image = b
        elif a >> 24 == 0xF0:                               # load a palette
            pal = image, (b >> 14 & 0x3FF) + 1
        elif a >> 24 == 0xF3:                               # load a picture
            tex = image
        elif a >> 24 == 0xF2 and tex:                       # size
            res.append((tex, (b >> 14 & 0x3FF) + 1, (b >> 2 & 0x3FF) + 1) + pal)
            tex = None
        elif a >> 24 == 0xB8:                               # end
            break
    out = []
    for i, (tex, w, h, pal, n) in enumerate(res, 1):
        name = 'aTitleFoxLogo%d' % i
        out.append('%sTex:\n  { type: TEXTURE, ctype: u8, format: CI8, width: %d, height: %d, offset: %#x, symbol: %sTex, tlut: %#x }' % (name, w, h, tex, name, pal))
        out.append('%sTLUT:\n  { type: TEXTURE, ctype: u16, format: TLUT, colors: %d, offset: %#x, symbol: %sTLUT }' % (name, n, pal, name))
    return out


def entries(path):
    text = re.sub(r'^\s*#.*$', '', open(path).read(), flags=re.M)
    head, body = re.match(r'(:config:\n(?:[ ]+[^\n]*\n|\s*\n)*)(.*)', text, re.S).groups()
    res = []
    for m in re.finditer(r'^(\w+):\s*\n?((?:[ ]*\{[^}]*\})|(?:(?:[ ]+\w+:.*(?:\n|$))+))', body, re.M):
        kv = collections.OrderedDict((k, v.strip()) for k, v in re.findall(r'(\w+): *([^,}\n]+)', m[2]))
        if 'type' in kv:
            res.append((m[1], kv))
    seg = [int(x, 16) for x in re.search(r'\[\s*(0x\w+),\s*(0x\w+)\s*\]', head).groups()]
    head = re.sub(r'  segments:\n(    - .*\n)+', '', head).strip('\n').replace('yaml/us/rev1', 'yaml/eu/rev0')
    return seg[0], seg[1], head, res


def size(kv, wh=None):
    if kv['type'] == 'TEXTURE':
        if kv['format'] == 'TLUT':
            return int(kv['colors']) * 2 if 'colors' in kv else int(kv['width']) * int(kv.get('height', 1)) * 2
        w, h = wh or (int(kv['width'], 0), int(kv['height'], 0))
        return w * h * BPP[kv['format']] // 8
    return 16 * int(kv['count']) if kv['type'] == 'VTX' else int(kv['size'], 0) if kv['type'] == 'BLOB' else 4


def words(d, seg):
    n = len(d) & ~3
    return [-1 if x >> 24 == seg and x & 0xffffff <= len(d) else x for x in struct.unpack('>%dI' % (n // 4), d[:n])]


def align(a, b, sa, sb, k=6):
    """Runs (start, end, shift) in which both segments agree"""
    a, b = words(a, sa), words(b, sb)
    ia, ib = collections.defaultdict(list), collections.defaultdict(list)
    for i in range(len(a) - k + 1):
        ia[tuple(a[i:i + k])].append(i)
    for i in range(len(b) - k + 1):
        t = tuple(b[i:i + k])
        if t in ia:
            ib[t].append(i)
    runs, seen = [], bytearray(len(a))
    for x, y in sorted((ia[t][0], v[0]) for t, v in ib.items() if len(v) == 1 and len(ia[t]) == 1 and len(set(t)) > 1):
        if seen[x]:
            continue
        s = e = x
        while s > 0 and y - (x - s) > 0 and a[s - 1] == b[y - (x - s) - 1] and not seen[s - 1]:
            s -= 1
        while e < len(a) and y + e - x < len(b) and a[e] == b[y + e - x]:
            e += 1
        seen[s:e] = b'\1' * (e - s)
        runs.append((s * 4, e * 4, (y - x) * 4))
    return runs


def table(si, off, n):
    return struct.unpack('>%dI' % n, EU[si][1][off:off + 4 * n])


def fmt(name, kv):
    return '%s:\n  { %s }' % (name, ', '.join('%s: %s' % x for x in kv.items()))


uv = {v: d for v, d in US}
us, base, local, notes = {}, {}, {'fr': collections.OrderedDict(), 'de': collections.OrderedDict()}, []
for f in FILES:
    path = os.path.join(SRC, f + '.yaml')
    us[f] = entries(path if os.path.exists(path) else path[:-5] + '.yml')

# 1. Same content, other place
for f, segs in FILES.items():
    sa, v, head, ents = us[f]
    A = uv[v]
    runs = [(sb, i, align(A, EU[i][1], sa, sb)) for sb, i in segs]

    def find(o, n, exact):
        for sb, i, rs in runs:
            for s, e, d in rs:
                if s <= o and o + max(n, 4) <= e:
                    return sb << 24 | o + d
        if exact:
            for sb, i, _ in runs:
                p = EU[i][1].find(A[o:o + n])
                if p >= 0 and len(set(A[o:o + n])) > 1:
                    return sb << 24 | p
        return None

    base[f] = collections.OrderedDict()
    for name, kv in ents:
        kv = collections.OrderedDict(kv)
        o = int(kv['offset'], 16) & 0xffffff
        n = size(kv)
        p = find(o, n, kv['type'] in ('TEXTURE', 'VTX', 'BLOB'))
        for k in ('tlut', 'mesh_offset'):
            if k in kv and p is not None:
                q = find(int(kv[k], 16) & 0xffffff, 32, k == 'tlut')
                if q is None and k == 'tlut':
                    del kv[k]
                elif q is None:
                    p = None
                else:
                    kv[k] = '%#x' % q
        kv['offset'] = None if p is None else '%#x' % p
        if p is not None and 'OFFSET' in kv.get('mesh_symbol', ''):
            # These get their names from the position. The program knows those of the US game.
            old = dict(ents)[name]
            k = 'mesh_offset' if 'mesh_offset' in kv else 'offset'
            kv['mesh_name_offset'] = str(int(old[k], 16) - int(kv[k], 16))
        base[f][name] = kv


def data(f, addr, n, lang='en'):
    sb, o = addr >> 24, addr & 0xffffff
    if f in PER_LANG and PER_LANG[f][0] == sb:
        i = PER_LANG[f][1 + LANG.index(lang)]
    else:
        i = dict(FILES[f])[sb]
    assert o + n <= len(EU[i][1]), (f, hex(addr), n, lang)
    return EU[i][1][o:o + n]


# 2. Translated pictures
def picture(f, name, lang, addr, wh, form=None):
    key = next((k for k, kv in base[f].items() if k == name or kv.get('symbol') == name), None)
    assert key, (f, name)
    old = next(kv for k, kv in us[f][3] if k == key)
    kv = collections.OrderedDict(old)
    kv['offset'] = '%#x' % addr
    kv['format'] = form or kv['format']
    if form == 'TLUT':
        kv['colors'] = '256'
    if wh and kv['format'] != 'TLUT':
        kv['width'], kv['height'] = map(str, wh)
    n = size(kv)
    new = data(f, addr, n, lang)
    kv.pop('tlut', None)
    if lang == 'en':
        have, o = base[f][key], int(old['offset'], 16) & 0xffffff
        if new == uv[us[f][1]][o:o + n]:
            if have['offset'] is None:
                have.update(kv)
        else:
            notes.append('%s/%s: the English picture differs from the US one' % (f, name))
            base[f][key] = kv
        base[f][key]['_data'] = new
    elif new != base[f][key].get('_data') or kv.get('width') != base[f][key].get('width'):
        local[lang].setdefault(f, collections.OrderedDict())[key] = kv


for f, syms, si, off, order, wh in TABLES:
    n = len(syms)
    ptr = table(si, off, 3 * n * (2 if order == 'pairs' else 1))
    bad = [hex(p) for p in ptr if p >> 24 not in [x for x, _ in FILES[f]]]
    if bad:
        sys.exit('no pointers at %#x (%s): %s' % (off, syms[0], bad))
    for l, lang in enumerate(LANG):
        for s, name in enumerate(syms):
            i = 2 * l if order == 'pairs' else l * n + s if order == 'lang' else s * 3 + l
            if name:
                d = EU[si][1]
                picture(f, name, lang, ptr[i], (d[wh[1] + i], d[wh[2] + i]) if isinstance(wh, tuple) else wh and wh[i])
for l, lang in enumerate(LANG):
    for i, (f, name) in enumerate(LEVELS):
        _, _, _, p, w, h = table(1, 0xD2494 + (l * 18 + i) * 24, 6)
        picture(f, name, lang, p, (w, h))
    for i, (f, name) in enumerate((('ast_venom_1', 'D_VE1_6001B80'), ('ast_venom_2', 'D_VE2_60020D0'))):
        picture(f, name, lang, table(1, 0xD29A4 + l * 8 + i * 4, 1)[0], (table(1, 0xD29BC + l * 8 + i * 4, 1)[0], 12 if (lang, i) == ('fr', 1) else 19))
    for i, name in enumerate(MAPNAMES):
        t, i = divmod(i, 14)
        p, wh = table(70, (0x2A788, 0x2A980)[t] + (l * 14 + i) * 12, 2)
        picture('ast_map', name, lang, p, (wh >> 16, wh & 0xffff))
for i, name in enumerate(('aVsHandicapLvl1Tex', 'aVsHandicapLvl2Tex', 'aVsHandicapLvl3Tex')):
    picture('ast_vs_menu', name, 'fr', table(70, 0x29F2C, 6)[2 * i + 1], None)
picture('ast_vs_menu', 'aVsTextContTex', 'fr', 0xC000000, (24, 7))
picture('ast_logo', 'gNintendoLogo', 'de', 0xF000000, None)
for lang, addr in ('en', 0x500C3A0), ('fr', 0x5013550), ('de', 0x5005450):
    picture('ast_text', 'aText_THE_END', lang, addr, None)
# "Camera" became "Select machine"
for lang, tex, pal in ('en', 0x3008D40, 0x3009200), ('fr', 0x300A180, 0x300A640), ('de', 0x3000480, 0x3000940):
    picture('ast_versus', 'D_versus_30001E0', lang, tex, (64, 19), 'CI8')
    picture('ast_versus', 'D_versus_3000380', lang, pal, None, 'TLUT')


# 3. Radio messages. The characters are in the main program, shared by all languages.
def message_table(d):
    for o in range(0, len(d) - 4800, 4):
        n = 0
        while True:
            a, p = struct.unpack('>iI', d[o + 8 * n:o + 8 * n + 8])
            if not (0 < a < 40000 and p >> 24 == 0x80):
                break
            n += 1
        if n > 700:
            return o, n


CHARS = EU[1][1].find(uv[us_radio] [0x1A0:0x208]) - 0x1A0 if (us_radio := 0xDE5D50) else 0
_, _, rhead, rents = entries(os.path.join(SRC, 'ast_radio.yaml'))
rhead = re.sub(r'  tables:\n(    .*\n)+', '', rhead + '\n').strip('\n')
WORDS = {'de': (b'', [58, 50, 52, 57, 69]), 'fr': (b'', [67, 58])}
radio = {}
for i in (63, 73, 74):
    d = EU[i][1]
    o, n = message_table(d)
    vram = min(p for a, p in struct.iter_unpack('>iI', d[o:o + 8 * n]))
    c = collections.Counter(struct.unpack('>%dH' % (o // 2), d[:o // 2 * 2]))
    lang = 'fr' if c[96] > 100 else 'de' if c[106] > 100 else 'en'   # e acute, u umlaut
    assert lang not in radio
    radio[lang] = (EU[i][0], o, vram)
radio_chars = []
for name, kv in rents:
    if kv['type'] == 'TEXTURE':
        kv['offset'] = '%#x' % (0x10000000 | CHARS + int(kv['offset'], 16))
        radio_chars.append(fmt(name, kv))
for i in range(24, 32):
    radio_chars.append('text_char_eu_%d:\n  { type: TEXTURE, offset: %#x, width: 16, height: 13, format: CI4, ctype: u8, symbol: gTextCharEu%d }'
                       % (i * 4, 0x10000000 | CHARS + i * 104, i * 4))

# 4. Write
source = ''
for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
    source += ''.join(open(os.path.join(d, x), errors='ignore').read() for x in fs if x.endswith(('.c', '.h', '.cpp')))
used = set(re.findall(r'\w+', source))
problems = total = 0
# The European game has another logo and other lines under the ranking; the program knows about that
REPLACED = ('aTitleStarfoxLogoTex', 'aTitleCopyrightTex', 'aTextKanjiCOMPLETE')


def write(rel, segs, head, items):
    path = os.path.join(DST, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    lines = head.split('\n')
    seg = '  segments:\n' + ''.join('    - [%#x, %#x]\n' % s for s in segs)
    open(path, 'w').write('# Made by miyoo/tools/eu_yaml.py\n' + lines[0] + '\n' + seg + '\n'.join(lines[1:]) + '\n\n' + '\n\n'.join(items) + '\n')


for f, segs in FILES.items():
    items = []
    for name, kv in base[f].items():
        total += 1
        kv.pop('_data', None)
        if kv['offset'] is None:
            u = (kv['symbol'] in used or name in used) and name not in REPLACED
            print('%s %s/%s (%s)' % ('MISSING' if u else 'left out:', f, name, kv['type']))
            problems += u
            continue
        items.append(fmt(name, kv))
    write(f + '.yaml', [(s, EU[i][0]) for s, i in segs], us[f][2], (logo_parts() if f == 'ast_title' else []) + EXTRA.get(f, []) + items)
for lang in ('de', 'fr'):
    for f, items in local[lang].items():
        segs = [(s, EU[i][0]) for s, i in FILES[f]]
        if f in PER_LANG:
            segs = [(s, EU[PER_LANG[f][1 + LANG.index(lang)]][0]) if s == PER_LANG[f][0] else (s, v) for s, v in segs]
        head = re.sub(r'  external_files:\n(    ?-.*(\n|$))+', '', us[f][2]).strip('\n')
        write('%s/%s.yaml' % (lang, f), segs, head, [fmt(k, v) for k, v in items.items()])
    print(lang, sum(map(len, local[lang].values())), 'pictures')
for lang, (v, o, vram) in radio.items():
    t = 'message_table:\n  { type: SF64:MSG_TABLE, offset: %#x, vram: %#x, ctype: u8, symbol: gMsgLookup }' % (o, vram)
    write(('' if lang == 'en' else lang + '/') + 'ast_radio.yaml', [(8, v), (16, EU[1][0])], rhead, (radio_chars if lang == 'en' else []) + [t])
print('\n'.join(notes))
print(total, 'entries,', problems, 'missing; radio', {k: hex(v[0]) for k, v in radio.items()}, 'characters', hex(CHARS))
sys.exit(problems > 0)
