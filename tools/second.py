"""Grand Prix R (R.EXE) is a second copy of the main program: most functions are the same, at other addresses.
second.py OUT   makes OUT/replaced.txt and OUT/globals.txt for it from the main program's lists and
game/r/addresses.txt   main's address, R's address: functions and variables (found by tools/second_find.py)
game/r/replaced.txt    lines that replace those of the same name, or are only in R;  `not NAME ...` = R has no such function;
                       `later NAME ...` = R's own version is not written yet: its old code is called;  `loop NAME ...` = not compared, see adapters.py
game/r/globals.txt     the same for variables
The addresses in the clean sources (KEEP, STEP) are translated by tools/adapters.py with the same table."""
import bisect, os, re, sys
G = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'game')
lines = lambda *f: open(os.path.join(G, *f), encoding='utf-8').read().split('\n') if os.path.exists(os.path.join(G, *f)) else []
table = {int(l.split()[0], 16): int(l.split()[1], 16) for l in lines('r', 'addresses.txt') if l and l[0] != '#'}
keys = sorted(table)
absent = {n for l in lines('r', 'globals.txt') if l.startswith('not ') for n in l.split('#')[0].split()[1:]}
absent = {int(l.split()[0], 16) for l in lines('globals.txt') if l.strip() and l[0] != '#' and re.search(r'(\w+)((\[\w+\])*)\s*$', l.split('#')[0].strip())[1] in absent}
def there(a):
    """R's address for main's address a, which may lie inside a variable"""
    if a in absent: return None                              # a variable R does not have
    if a in table: return table[a]
    if not 0x80010000 < a < 0x801f2000: return a             # where programs begin; and above: a track's own code, at the same place in both
    i = bisect.bisect_right(keys, a) - 1
    if i < 0 or a - keys[i] > 0x4000 or keys[i] in absent: return None
    lo = table[keys[i]] - keys[i]
    return a + lo if a > 0x80082000 else None
def tries(text):
    out = []
    for t in text.split():
        ok = True
        def one(m):
            nonlocal ok; r = there(int(m[0], 16))
            if r is None: ok = False; return m[0]
            return '%08x' % r
        u = re.sub(r'(?:(?<![0-9a-f])|(?<=^[bc]))80[01][0-9a-f]{5}(?![0-9a-f])', one, t)
        if ok: out.append(u)
    return ' '.join(out)
def make(out):
    os.makedirs(out, exist_ok=True); own = {}; no = set(); later = set(); loop = set()
    name = lambda l: re.search(r'(\w+)\(', l.split('#')[0])[1]
    for l in lines('r', 'replaced.txt'):
        if l.startswith('not '): no |= set(l.split('#')[0].split()[1:])
        elif l.startswith('later '): later |= set(l.split('#')[0].split()[1:])
        elif l.startswith('loop '): loop |= set(l.split('#')[0].split()[1:])
        elif l.strip() and l[0] != '#': own[name(l)] = l
    r = []; left = []
    for l in lines('replaced.txt'):
        if re.match(r'(- )?boot ', l): r.append(l)               # the loader is the same program
        m = re.match(r'(- )?main (\w+) (.*?)(\s*# try (.*))?$', l)
        if not m: continue
        n = name(m[3])
        if n in no or n in own: continue
        a = table.get(int(m[2], 16))
        if a and n in later: r.append('- r %08x %s' % (a, m[3])); continue
        if a and n in loop: r.append('r %08x %s   # try loop' % (a, m[3])); continue
        if a is None:
            left.append(n)
            if m[1]: r.append('- r 0 ' + m[3])      # old code R does not have: stops the program if it is called after all
            continue
        r.append('%sr %08x %s%s' % (m[1] or '', a, m[3], '   # try ' + tries(m[5]) if m[5] else ''))
    r += list(own.values()); done = [l for l in r if l[0] != '-']; wait = [l for l in r if l[0] == '-']
    open(os.path.join(out, 'replaced.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(done + wait) + '\n')
    own = {}; no = set()
    gname = lambda l: re.search(r'(\w+)((\[\w+\])*)\s*$', l.split('#')[0].strip())[1]
    for l in lines('r', 'globals.txt'):
        if l.startswith('not '): no |= set(l.split('#')[0].split()[1:])
        elif l.strip() and l[0] != '#': own[gname(l)] = l
    g = []; gone = []
    for l in lines('globals.txt'):
        if not l.strip() or l[0] == '#': continue
        n = gname(l); a, rest = l.split(None, 1)
        if n in own or n in no: continue
        v = int(a, 16); b = table.get(v, v if v < 0x80010000 else None)
        if b is None: gone.append(n); b = 0      # not in R: only used by what R does not do
        g.append('%08x %s' % (b, rest))
    open(os.path.join(out, 'globals.txt'), 'w', encoding='utf-8', newline='\n').write('\n'.join(g + list(own.values())) + '\n')
    return left, gone
if __name__ == '__main__':
    left, gone = make(sys.argv[1])
    if left: print('functions without a place in R:', len(left), ' '.join(left)[:3000])
    if gone: print('variables without a place in R:', len(gone), ' '.join(gone)[:3000])
