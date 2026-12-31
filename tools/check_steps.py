"""The main game and Grand Prix R share most of the C, but Grand Prix R runs 60 steps a second instead of 30, and some of its functions were changed or emptied.
Compares the two original programs function by function (helpers without a name are paired by their place in the caller) and lists where they differ
although the C between them has nothing about it (TIME, PER_SECOND, GP_R...):
  numbers   a number twice or half as large
  changed   other instructions
Read those by hand; tools/steps_known.txt has the ones that were ("name  reason"). Use after check_gen_r.sh.  check_steps.py [-v: also those the C knows of]"""
import re, glob, os, sys, difflib
os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..')
def code(p):
    r = {}
    for f in glob.glob('gen/%s_*.c' % p):
        for m in re.finditer(r'\nvoid %s_(80\w{6})\(void\) \{(.*?)\n\}' % p, open(f).read(), re.S): r[m[1]] = m[2]
    return r
def names(p, f):
    d = {}
    for l in open(f, encoding='utf-8'):
        m = re.match(r'(?:- )?(\w+) (80\w+) ([^#]*?)(\w+)\(', l)
        if m and m[1] == p: d[m[2]] = m[4]
    return d
def lines(t, p):
    t = re.sub(r'\s*CYC\(\d+\);|POLL\(0x\w+u\);|R\(31\) = 0x\w+u;', '', t); t = re.sub(p + r'_80\w{6}', 'F', t); t = re.sub(r'L_80\w{6}|0x80\w{6}u', 'L', t)
    return [re.sub(r'\s+', ' ', l).strip() for l in t.split('\n') if l.strip()]
number = re.compile(r'0x[0-9a-f]+u')
def shape(l): return re.sub(r'R\(\d+\)', 'R', number.sub('N', l))
def value(x): return (int(x[:-1], 16) ^ 1 << 31) - (1 << 31)
def twice(u, v): return abs(u) > 1 and abs(v) > 1 and abs(u) < 20000 and abs(v) < 40000 and u != v and (v in (2 * u, 2 * u + 1, 2 * u - 1) or u in (2 * v, 2 * v + 1))
A, B = code('main'), code('r'); na, nb = names('main', 'game/replaced.txt'), names('r', 'work/lists_r/replaced.txt'); rb = {v: k for k, v in nb.items()}
pairs = {a: rb[n] for a, n in na.items() if n in rb and a in A and rb[n] in B}; todo = list(pairs.items()); owner = {a: na[a] for a in pairs}
while todo:
    a, b = todo.pop(); x, y = re.findall(r'CALLF\(main_(80\w{6})\)', A[a]), re.findall(r'CALLF\(r_(80\w{6})\)', B[b])
    if len(x) != len(y): continue
    for i, j in zip(x, y):
        if i not in pairs and i in A and j in B: pairs[i] = j; owner[i] = na.get(i, owner[a] + ' > ' + i); todo.append((i, j))
text = '\n' + '\n'.join(open(f, encoding='utf-8').read() for f in glob.glob('game/*.c'))
def knows(f):
    """the C function, or a part of the file between #ifdefs for one game only"""
    for m in re.finditer(r'\n[^\n;=#]*\b%s\([^;{]*\)\s*\{' % f, text):
        d, j = 1, m.end()
        while d: d += (text[j] == '{') - (text[j] == '}'); j += 1
        if re.search(r'TIME\(|PER_SECOND|GP_R|SECOND|STEP|LOW', text[m.start():j]): return True
        depth = 0
        for l in reversed(text[:m.start()].split('\n')[-400:]):
            if l.startswith('#endif'): depth += 1
            elif re.match(r'#if', l):
                if depth: depth -= 1
                else: return 'GP_R' in l
    return False
known = {l.split()[0] for l in open('tools/steps_known.txt', encoding='utf-8') if l.strip()} if os.path.exists('tools/steps_known.txt') else set(); n = 0
for a, b in sorted(pairs.items(), key=lambda p: owner[p[0]]):
    x, y = lines(A[a], 'main'), lines(B[b], 'r'); f = owner[a]; d = []
    if [shape(l) for l in x] == [shape(l) for l in y]:
        for l, m in zip(x, y):
            if 'R(29)' in l or 'rd' in l or 'wr' in l: continue
            d += ['%d -> %d' % (value(u), value(v)) for u, v in zip(number.findall(l), number.findall(m)) if twice(value(u), value(v))]
        why = 'numbers ' + ', '.join(d[:10])
    else:
        r = difflib.SequenceMatcher(None, [shape(l) for l in x], [shape(l) for l in y], False).ratio(); d = [r]; why = 'changed %d%% alike, %d and %d lines' % (r * 100, len(x), len(y))
    if not d: continue
    k = knows(f.split(' ')[0])
    if (k or f.split(' ')[0] in known) and '-v' not in sys.argv: continue
    if '-d' in sys.argv:
        for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, [shape(l) for l in x], [shape(l) for l in y], False).get_opcodes():
            if t != 'equal' and (i2 - i1 or j2 - j1): print('      -', ' | '.join(x[i1:i2])[:300], '\n      +', ' | '.join(y[j1:j2])[:300])
    n += 1; print('%-34s %s %s%s' % (f, b, why, '  (known)' if k else ''))
print(len(pairs), 'pairs of functions,', n, 'to read')
