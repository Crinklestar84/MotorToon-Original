"""Does each function in C call what the original one calls?  check_calls.py main|r|tank|sub
Comparing results cannot see a forgotten call whose effect happens to be nothing in the situations tried (weapon_end once forgot to give the car back
to the player). This reads both sides: the calls in the machine code (from gen/), and those in the C, through helpers the original does not have.
tools/calls_known.txt lists differences that were read and are right, each with the reason."""
import re, subprocess, sys, glob, os
prog = sys.argv[1]; os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..')
lists = {'main': ['game/replaced.txt'], 'r': ['game/replaced.txt', 'game/r/replaced.txt'], 'tank': ['game/bonus/tank/replaced.txt'], 'sub': ['game/bonus/sub/replaced.txt']}[prog]
name = {}                                                          # address in this program -> name
if prog == 'r':
    move = {}
    for l in open('game/r/addresses.txt'):
        w = l.split()
        if len(w) >= 3 and w[2].endswith('()'): name[w[1].lower()] = w[2][:-2]
else:
    for f in lists:
        for l in open(f, encoding='utf-8'):
            m = re.match(r'(?:- )?(\w+) (80[0-9a-f]{6}) ([^#]*?)(\w+)\(', l)
            if m: name[m[2] if m[1] == prog else m[1] + '_' + m[2]] = m[4]
old = {}
for f in glob.glob('gen/*.c'):
    cur = None
    for l in open(f):
        m = re.match(r'void (\w+)_(80[0-9a-f]{6})\(void\) \{', l)
        if m: cur = m[2] if m[1] == prog else m[1] + '_' + m[2]; old.setdefault(cur, set()); continue
        if l[0] == '}': cur = None
        if cur: old[cur] |= {a if p == prog else p + '_' + a for p, a in re.findall(r'\b(\w+?)_(80[0-9a-f]{6})\b', l)} - {cur}
lib = glob.glob('platform/ps1/*.c'); gen = 'gen_check' + {'main': ''}.get(prog, '_' + prog)
src = {'main': glob.glob('game/*.c') + glob.glob('game/tracks/*.c') + lib, 'r': glob.glob('game/*.c') + lib + glob.glob('game/r/*.c'), 'tank': glob.glob('game/bonus/common/*.c') + glob.glob('game/bonus/tank/*.c') + lib, 'sub': glob.glob('game/bonus/common/*.c') + glob.glob('game/bonus/sub/*.c') + lib}[prog]
new = {}
for f in src:
    inc = ['-I' + gen, '-Igame/include', '-Igame', '-Iplatform', '-Igame/r', '-Igame/bonus', '-Igame/bonus/' + prog, '-I' + os.path.dirname(f)] + (['-DGP_R'] if prog == 'r' else [])
    e = subprocess.run(['clang', '-m32', '-E', '-P'] + inc + [f], capture_output=True, text=True)
    t = re.sub(r'"(\\.|[^"\\])*"', '""', e.stdout); i = 0
    if e.returncode: print(f, e.stderr[:200], file=sys.stderr)
    while i < len(t):                                              # what stands before each { on the outermost level, and up to its }
        b = t.find('{', i)
        if b < 0: break
        d, j = 1, b + 1
        while d and j < len(t): d += (t[j] == '{') - (t[j] == '}'); j += 1
        m = re.search(r'(\w+)\s*\(([^{};]|\(\w*\))*\)\s*$', t[i:b])
        if m: new.setdefault(m[1], set()).update(re.findall(r'\b[a-z_]\w*\b', t[b:j]))
        i = j
known = {}
if os.path.exists('tools/calls_known.txt'):
    for l in open('tools/calls_known.txt', encoding='utf-8'):
        w = l.split('#')[0].split()
        if len(w) == 3: known[w[0], w[1], w[2]] = 1
ours = set(name.values())
def reach(n, direct):
    seen, todo = set(), [n]
    while todo:
        for c in new.get(todo.pop(), ()):
            if c in seen: continue
            seen.add(c)
            if c in new and (c not in ours or c not in direct): todo.append(c)          # our own way to do it: look through it
    return seen
bad = total = 0; used = set().union(*new.values()) if new else set()
for a, n in sorted(name.items()):
    if a not in old or n not in new: continue
    total += 1; r = reach(n, {name.get(c) for c in old[a]})
    miss = sorted(name[c] for c in old[a] if c in name and name[c] != n and name[c] not in r)
    miss = [c for c in miss if (prog, n, c) not in known]
    if miss: bad += 1; print('%-22s does not call %s' % (n, ', '.join(c + ('' if c in used else ' (NOBODY DOES)') for c in miss)))
if '-v' in sys.argv: print('not in the C:', ' '.join(sorted(n for n in name.values() if n not in new)))
print('%s: %d functions read on both sides, %d with a missing call; %d names not found in the C, %d not in the original code' % (prog, total, bad, sum(1 for n in name.values() if n not in new), sum(1 for a in name if a not in old)))
