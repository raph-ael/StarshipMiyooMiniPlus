# strip.py <elf> <out>: cuts everything behind the load segments (symbols, debug info)
import struct,sys
b=bytearray(open(sys.argv[1],'rb').read())
phoff,=struct.unpack_from('<I',b,28); sz,n=struct.unpack_from('<HH',b,42)
end=max(sum(struct.unpack_from('<I',b,phoff+i*sz+o)[0] for o in (4,16)) for i in range(n))
struct.pack_into('<I',b,32,0); struct.pack_into('<HHH',b,46,0,0,0)
open(sys.argv[2],'wb').write(b[:end])
