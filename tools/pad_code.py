"""pad_code.py EXE KIND : the code (hexadecimal) that teaches the game a controller which answers KIND (0x73), with the layout of its built-in extra one; -w: as pokes for the test host"""
import struct, sys
b = open(sys.argv[1], 'rb').read(); base = struct.unpack_from('<I', b, 0x18)[0]
t = bytearray(b[0x8008eb80 - base + 0x800:][:44]); t[0] = int(sys.argv[2], 16)
bits = []
def number(n):
    size = 1
    while n > 2 ** (size + 1) - 2: size += 1
    bits.extend([1] * (size - 1) + [0]); rest = n - (2 ** size - 1); bits.extend(rest >> i & 1 for i in range(size - 1, -1, -1))
def value(v): bits.extend(v >> i & 1 for i in range(7, -1, -1))
number(45); number(8); i = 0
while i < 44:
    j = i
    while j < 44 and t[j] == t[i]: j += 1
    if j - i >= 2: bits.append(1); number(j - i - 1); value(t[i]); i = j; continue
    j = i + 1
    while j < 44 and not (j + 1 < 44 and t[j] == t[j + 1]): j += 1
    bits.append(0); number(j - i); [value(t[k]) for k in range(i, j)]; i = j
while len(bits) % 8: bits.append(0)
out = bytes(sum(bits[k + n] << (7 - n) for n in range(8)) for k in range(0, len(bits), 8)); v = 0xffff
for x in out:
    v ^= x << 8
    for _ in range(8): v = (v << 1 ^ 0x1021 if v & 0x8000 else v << 1) & 0xffff
out += struct.pack('>H', v); assert len(out) <= 32
print(','.join('+90:60:%x:%x' % (a, x) for a, x in [(0x800e45a0, len(out))] + [(0x800e45a4 + i, x) for i, x in enumerate(out)]) if '-w' in sys.argv else out.hex().upper())
