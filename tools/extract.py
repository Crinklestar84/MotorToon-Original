"""Extract the game's programs from a raw MODE2/2352 image (read only): extract.py image.bin outdir"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dat import entries

PROGRAMS = {'main': 'SCUS_943.55', 'r': 'R.EXE', 'sub': 'SUB/SUB.EXE', 'tank': 'TANK/TANK.EXE'}

def main(img, out):
    f = open(img, 'rb')
    def read(lba, size):
        b = bytearray()
        for i in range((size + 2047) // 2048):
            f.seek((lba + i) * 2352 + 24); b += f.read(2048)
        return bytes(b[:size])
    def find(path):
        root = read(16, 2048)[156:]
        lba, size = struct.unpack_from('<I', root, 2)[0], struct.unpack_from('<I', root, 10)[0]
        for part in path.split('/'):
            d, o, hit = read(lba, size), 0, None
            while o < len(d):
                n = d[o]
                if not n: o = (o // 2048 + 1) * 2048; continue
                if d[o+33:o+33+d[o+32]].decode('latin1').split(';')[0] == part:
                    hit = struct.unpack_from('<I', d, o+2)[0], struct.unpack_from('<I', d, o+10)[0]
                o += n
            if not hit: sys.exit(f'{path} not found: this is not Motor Toon Grand Prix (USA)')
            lba, size = hit
        return read(lba, size)
    os.makedirs(out, exist_ok=True)
    for name, path in PROGRAMS.items():
        d = find(path)
        if d[:8] != b'PS-X EXE': sys.exit(f'{path}: not a PlayStation program')
        open(os.path.join(out, name + '.exe'), 'wb').write(d)
    dat = find('MTGPX2.DAT')                      # code modules loaded during the game
    for name, off, size in entries(dat)[0]:
        if dat[off:off+8] == b'SCE EXE\0':
            short = 'eng_' + name.split('/')[1].lower() if name.endswith('ENGINE') else os.path.basename(name).split('.')[0]
            open(os.path.join(out, short + '.exe'), 'wb').write(dat[off:off+size])

if __name__ == '__main__': main(*sys.argv[1:3])
