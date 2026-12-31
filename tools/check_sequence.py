"""seq.py OLD NEW: compares two sequences of distinct pictures (-c), whatever the time between them"""
import sys, difflib
r=lambda f:[(int(a),b) for a,b in (l.split() for l in open(f))]
a,b=r(sys.argv[1]),r(sys.argv[2]); A=[x[1] for x in a]; B=[x[1] for x in b]
m=difflib.SequenceMatcher(None,A,B,autojunk=False); same=0
for t,i,j,k,l in m.get_opcodes():
    if t=='equal': same+=j-i; continue
    e=lambda s,i,j:f'{s[i][0]}..{s[j-1][0]}' if j>i else '-'
    print(f'{t:8} old {j-i:4} pictures at {e(a,i,j):13} new {l-k:4} at {e(b,k,l)}')
print(f'{len(A)} old, {len(B)} new, {same} the same in the same order')
