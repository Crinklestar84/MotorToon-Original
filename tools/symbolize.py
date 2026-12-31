import bisect, re, subprocess, sys
t = open(sys.argv[1]).read(); print(t.split('\n')[0])
o = subprocess.run(['llvm-nm', '-n', sys.argv[2]], capture_output=True, text=True).stdout
s = [(int(l.split()[0], 16), l.split()[-1]) for l in o.splitlines() if len(l.split()) == 3]; k = [a for a, _ in s]
m = re.search(r'at \+(\w+)', t)
if m:
    for v in [0x140000000 + int(m[1], 16)] + [int(x, 16) for x in t.split('\n')[1].split()]:
        i = bisect.bisect(k, v) - 1; print('  %x %s+%x' % (v, s[i][1], v - s[i][0]))
