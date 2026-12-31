"""Overview of the runner's screenshots: sheet.py out.png columns shot.png..."""
import struct, sys, zlib
def load(f):
    d = open(f, 'rb').read(); w, h = struct.unpack('>2I', d[16:24]); n = struct.unpack('>I', d[33:37])[0]
    raw = zlib.decompress(d[41:41+n]); return w, h, [raw[y*(w*3+1)+1:(y+1)*(w*3+1)] for y in range(h)]
out, cols, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
W, H = 320, 240; rows = []
for r in range(0, len(files), cols):
    im = [load(f) for f in files[r:r+cols]]
    for y in range(H):
        line = b''
        for w, h, px in im:
            s = px[y*h//H]; line += s if w == W else b''.join(s[x*w//W*3:x*w//W*3+3] for x in range(W))
        rows.append(b'\0' + line.ljust(W*cols*3, b'\0'))
def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t+d))
open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>2I5B', W*cols, len(rows), 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows))) + ch(b'IEND', b''))
