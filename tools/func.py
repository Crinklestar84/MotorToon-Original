"""Prints whole functions of a program:  func.py main 800195e8 [more addresses]   (up to the next function's start)"""
import os, sys, subprocess
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(root, 'tools')); import recomp as r
name = sys.argv[1]; p = r.Prog(open(os.path.join(root, 'work', 'exe', name + '.exe'), 'rb').read(), name); d = r.discover(p); hard = set(d[0] if isinstance(d, tuple) else d)
for a in sys.argv[2:]:
    e = int(a, 16); s, c, odd = r.walk(p, e, hard - {e}); end = max(s) + 8
    t = subprocess.run([sys.executable, '-I', os.path.join(root, 'tools', 'dis.py'), os.path.join(root, 'work', 'exe', name + '.exe'), a, str((end - e) // 4 )], capture_output=True, text=True).stdout
    print('==', a)
    for l in t.splitlines():
        w = l.split(None, 2); print(w[0][3:], w[2].replace('$', '').replace('0x800', '@').strip() if len(w) > 2 else '')
