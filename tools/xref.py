"""Which code uses an address:  python tools/xref.py work/exe/main.exe 8008b320 [...]"""
import struct, sys
d = open(sys.argv[1], 'rb').read(); b = struct.unpack_from('<I', d, 24)[0]; t = d[2048:]; w = struct.unpack('<%dI' % (len(t) // 4), t[:len(t) // 4 * 4])
want = {int(x, 16) for x in sys.argv[2:]}
for i, x in enumerate(w):
    if x >> 26 != 15: continue
    hi, r = (x & 0xffff) << 16, x >> 16 & 31
    for j in range(i + 1, min(i + 10, len(w))):
        y = w[j]
        if y >> 21 & 31 == r and (y >> 26 == 9 or y >> 26 >= 0x20):
            a = (hi + ((y & 0xffff) ^ 0x8000) - 0x8000) & 0xffffffff
            if a in want: print('%08x used at %08x (op %02x)' % (a, b + j * 4, y >> 26))
