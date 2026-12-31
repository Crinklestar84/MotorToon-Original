"""Makes two memory cards for the test runs: 1 with files of (imagined) other games, 2 with a video folder holding one tiny video.  test_cards.py folder"""
import struct, sys, os
def card(files):
    c = bytearray(0x20000); c[0:2] = b'MC'; at = 1
    for i in range(1, 16): c[i*128] = 0xa0; c[i*128+8:i*128+10] = b'\xff\xff'
    for i in range(16, 36): c[i*128:i*128+4] = b'\xff'*4; c[i*128+8:i*128+10] = b'\xff\xff'
    for name, data in files:
        n = (len(data) + 8191) // 8192
        for k in range(n):
            d = (at + k) * 128
            c[d:d+128] = struct.pack('<IIH20s', 0x51 if k == 0 else 0x53 if k == n - 1 else 0x52, n * 8192 if k == 0 else 0, 0xffff if k == n - 1 else at + k, name.encode() if k == 0 else b'').ljust(128, b'\0')
        c[at*8192:at*8192+len(data)] = data; at += n
    for i in range(36):
        x = 0
        for b in c[i*128:i*128+127]: x ^= b
        c[i*128+127] = x
    return bytes(c)
def head(title, blocks): return (b'SC\x11' + bytes([blocks]) + title).ljust(96, b'\0') + struct.pack('<16H', *range(0, 0x7fff, 0x7ff)[:16]) + bytes(128)
def crc(d):
    s = 0xffffffff
    for b in d:
        s ^= b << 24
        for _ in range(8): s = (s << 1 ^ 0x04c11db7 if s >> 31 else s << 1) & 0xffffffff
    return s ^ 0xffffffff
def folder(blocks):
    free = blocks * 8192 - 0x600; own = bytearray(b'\xff' * 1000); own[0] = 4
    body = struct.pack('<iBBbBiii16s', 1, 3, 2, -2, 0, -1, 100, 12, b'Copied'.ljust(16)); body = body.ljust(120, b'\0')
    f = struct.pack('<Iiiii', 0x30564f4d, free - 128, 128, blocks, free // 128) + own
    return head(b'Videos', blocks).ljust(512, b'\0') + f + struct.pack('<I', crc(f)) + struct.pack('<II', 0x31564f4d, crc(body)) + body
o = sys.argv[1]; os.makedirs(o, exist_ok=True)
one = [('BESLES-00000A', head('ＳＡＶＥ　Ａ１'.encode('shift_jis'), 1).ljust(8192, b'\1')), ('BASLUS-00001LONGNAME', head(b'Other game 2: abc', 3).ljust(3 * 8192, b'\2')), ('BISLPS-00002', head(b'\xb1 kana', 2).ljust(2 * 8192, b'\3')),
       ('BASLUS-00003', head(b'Four', 1).ljust(8192, b'\4')), ('BASLUS-00004', head(b'Five', 1).ljust(8192, b'\5'))]
open(o + '/card1.mcd', 'wb').write(card(one)); open(o + '/card2.mcd', 'wb').write(card([('BASCUS-94355VIDEO', folder(2).ljust(2 * 8192, b'\0'))]))
