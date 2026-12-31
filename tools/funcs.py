"""Lists a program's functions:  funcs.py work/exe/main.exe main  ->  address, instructions, callers, calls, kind.
kind: game / lib (the compiler Sony's library was built with writes `move` as addu, the game's as or) / asm / ?"""
import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import recomp as r
def functions(path, name):
    p = r.Prog(open(path, 'rb').read(), name); d = r.discover(p); hard = set(d[0] if isinstance(d, tuple) else d); out = {}
    for e in sorted(hard):
        s, c, odd = r.walk(p, e, hard - {e}); w = [p.at(a) for a in s]
        o = sum(1 for x in w if x & 0xfc1f07ff == 0x25 and x); u = sum(1 for x in w if x & 0xfc1f07ff == 0x21 and x)
        out[e] = dict(n=len(s), calls=sorted(c), gte=any(x >> 26 in (0x12, 0x32, 0x3a) for x in w), o=o, u=u,
                      hw=any(x >> 26 == 15 and x & 0xffff == 0x1f80 for x in w), loop=any((b := r.branch(a, p.at(a))) and b[0] in ('cond', 'j') and b[1] <= a for a in s if r.valid(p.at(a))))
    callers = collections.Counter(c for f in out.values() for c in f['calls'])
    for e, f in out.items(): f['callers'] = callers[e]; f['kind'] = 'game' if f['o'] > f['u'] else 'lib' if f['u'] > f['o'] else '?'
    return p, out
if __name__ == '__main__':
    p, fs = functions(sys.argv[1], sys.argv[2])
    for e, f in fs.items(): print('%08x %5d callers %3d calls %3d %-4s%s%s%s' % (e, f['n'], f['callers'], len(f['calls']), f['kind'], ' gte' * f['gte'], ' 1f80' * f['hw'], ' loop' * f['loop']))
