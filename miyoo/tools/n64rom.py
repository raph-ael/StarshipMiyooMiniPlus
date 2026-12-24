"""Reads N64 ROMs of Star Fox 64: byte orders, MIO0 compression, file table"""
import struct

ROM_MAGIC = (b'\x80\x37\x12\x40', b'\x37\x80\x40\x12', b'\x40\x12\x37\x80', b'\x12\x40\x80\x37')


def swap16(b):
    b = bytearray(b)
    b[0::2], b[1::2] = b[1::2], b[0::2]
    return bytes(b)


def to_z64(b):
    if b[:4] == ROM_MAGIC[1]:
        return swap16(b)
    if b[:4] == ROM_MAGIC[2]:
        return b''.join(b[i:i + 4][::-1] for i in range(0, len(b), 4))
    return b if b[:4] == ROM_MAGIC[0] else None


def mio0(d):
    size, cpos, upos = struct.unpack('>III', d[4:16])
    out, pos, left, bits = bytearray(), 16, 0, 0
    while len(out) < size:
        if not left:
            bits, left, pos = int.from_bytes(d[pos:pos + 4], 'big'), 32, pos + 4
        left -= 1
        if bits >> left & 1:
            out.append(d[upos]); upos += 1
        else:
            v = d[cpos] << 8 | d[cpos + 1]; cpos += 2
            n, p = (v >> 12) + 3, len(out) - (v & 0xfff) - 1
            for i in range(n):
                out.append(out[p + i])
    return bytes(out[:size])


def segments(rom):
    """(vrom, content) of each file in the ROM's DMA table"""
    i = rom.find(struct.pack('>IIII', 0, 0, 0x1050, 0))
    res = []
    while i >= 0:
        v, s, e, c = struct.unpack('>IIII', rom[i:i + 16])
        if e == 0 or (res and v == 0):
            break
        res.append((v, mio0(rom[s:e]) if c else rom[s:e]))
        i += 16
    return res
