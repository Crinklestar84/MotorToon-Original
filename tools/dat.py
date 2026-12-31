"""MTGPX2.DAT archive: entries are length-prefixed names, big-endian sector and size."""
import struct
def entries(d):
    o, out = 0, []
    while o < 2048 * 16 and d[o]:
        n = d[o]; name = d[o+1:o+1+n]
        if not all(32 < c < 127 for c in name): break
        sec, size = struct.unpack_from('>2I', d, o+1+n); out.append((name.decode(), sec * 2048, size)); o += 9 + n
    return out, o
