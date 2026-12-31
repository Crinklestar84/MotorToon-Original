"""Draws app.ico: a red toon car on a chequered flag. Own drawing, nothing from the game.  python setup/icon.py"""
import struct, zlib, os
def inside(x, y):                                   # colour at (x, y) in 0..1, or None
    def disc(cx, cy, r): return (x - cx) ** 2 + (y - cy) ** 2 < r * r
    for cx in (.30, .72):
        if disc(cx, .73, .055): return (230, 230, 230)
        if disc(cx, .73, .125): return (30, 30, 35)
    if ((x - .50) / .17) ** 2 + ((y - .46) / .15) ** 2 < 1 and y < .47: return (150, 215, 255) if ((x - .50) / .125) ** 2 + ((y - .47) / .105) ** 2 < 1 else (150, 15, 20)
    if ((x - .51) / .42) ** 2 + ((y - .62) / .17) ** 2 < 1 and y < .75: return (255, 225, 90) if disc(.87, .60, .04) else (225, 30, 35)
    r = .18; dx = max(r - x, 0, x - 1 + r); dy = max(r - y, 0, y - 1 + r)
    if dx * dx + dy * dy > r * r: return None
    return (245, 245, 245) if (int(x * 6) + int(y * 6)) % 2 else (55, 60, 75)
def png(n):
    rows = b''
    for y in range(n):
        rows += b'\0'
        for x in range(n):
            c = [inside((x + (i + .5) / 4) / n, (y + (j + .5) / 4) / n) for i in range(4) for j in range(4)]; k = [q for q in c if q]
            rows += bytes(sum(q[i] for q in k) // len(k) for i in range(3)) + bytes([len(k) * 255 // 16]) if k else b'\0\0\0\0'
    def part(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows, 9)) + part(b'IEND', b'')
sizes = [16, 24, 32, 48, 64, 256]; p = [png(n) for n in sizes]; at = 6 + 16 * len(p); head = struct.pack('<HHH', 0, 1, len(p))
for n, d in zip(sizes, p): head += struct.pack('<BBBBHHII', n & 255, n & 255, 0, 0, 1, 32, len(d), at); at += len(d)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'app.ico'), 'wb').write(head + b''.join(p)); open('work/icon.png', 'wb').write(p[-1])
