"""Adds up the checker's reports of several runs: a path is reached when any run reached it."""
import re, sys
T = {}
for f in sys.argv[1:]:
    t = open(f, errors='replace').read(); seen = 0
    for m in re.finditer(r'CHECK (\S+) +calls +(\d+) checked +(\d+) altered +(\d+) wrong +(\d+) skipped +(\d+)(.*?) paths \d+/(\d+)(?: never:(.*))?', t):
        n, c, k, al, w, s, why, tot, miss = m.groups(); seen += 1
        miss = {x for y in (miss or '').split() for x in ([y[:-1] + 'T', y[:-1] + 'F'] if y[-1] == '?' else [y])} if int(c) or int(tot) else set()
        a = T.setdefault(n, [0, 0, 0, 0, int(tot), None, '', 0]); a[7] += int(al); a[0] += int(c); a[1] += int(k); a[2] += int(w); a[3] += int(s); a[5] = miss if a[5] is None else a[5] & miss; a[6] = a[6] or why.strip()
    if not seen: print(f, 'has no report:', t[-300:])
    for l in [l for l in t.splitlines() if 'DIFF' in l][:3]: print(l[:170])
for n, a in T.items(): print('%-18s calls %8d checked %6d altered %6d wrong %4d%s paths %d/%d%s' % (n, a[0], a[1], a[7], a[2], ' skipped %d %s' % (a[3], a[6]) if a[3] else '', a[4] - len(a[5]), a[4], ' never ' + ' '.join(sorted(a[5], key=lambda x: int(x[:-1]))) if a[5] else ''))
print(len(T), 'functions,', sum(1 for a in T.values() if a[2]), 'wrong')
