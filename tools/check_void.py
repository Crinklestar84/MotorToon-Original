"""Finds converted functions declared void whose leftover result (register v0) the original code still uses.
The checker cannot see these: it compares results only where one is declared. Prints them and fails when there are any."""
import os,re,struct,sys,bisect
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
b=open('work/exe/main.exe','rb').read(); B=0x80010000
W=lambda a:struct.unpack_from('<I',b,a-B+0x800)[0]
fs=sorted({int(m,16) for l in open('work/decomp/main_funcs.txt') for m in re.findall(r'^\s*(800[0-9a-f]{5})',l)})
void={};done={};bad=set()
for l in open('game/replaced.txt'):
    m=re.match(r'main (\w+) (.*?)(\w+)\(',l)
    if m:
        done[int(m[1],16)]=m[3]
        if m[2].strip()=='void': void[int(m[1],16)]=m[3]
def rw(w):
    op=w>>26; rs,rt,rd,fn=(w>>21)&31,(w>>16)&31,(w>>11)&31,w&63
    if op==0:
        if fn in(8,9): return {rs},0
        if fn in(16,18): return set(),rd
        if fn in(24,25,26,27,17,19): return {rs,rt},0
        return ({rt} if fn<4 else {rs,rt}),rd
    if op in(4,5): return {rs,rt},0
    if op in(1,6,7): return {rs},0
    if op in(2,3,16,17,18,19): return ({rt} if op>=16 and rs in(4,6) else set()),(rt if op>=16 and rs in(0,2) else 0)
    if op in(40,41,42,43,46): return {rs,rt},0
    if op in(50,58): return {rs},0
    return {rs},rt
for a in range(fs[0],0x80082000,4):
    w=W(a)
    if w>>26!=3: continue
    t=0x80000000|(w&0x3ffffff)<<2
    f=fs[bisect.bisect(fs,a)-1]
    if t not in void: continue
    seen=set(); todo=[a+8]
    while todo:
        p=todo.pop()
        while p not in seen and len(seen)<200:
            seen.add(p); x=W(p); r,d=rw(x); op=x>>26
            if 2 in r: bad.add('%s: result used in %x %s at %x'%(void[t],f,done.get(f,'(not converted)'),p)); todo=[]; break
            if op==3 or (op==0 and x&63 in(8,9)):
                if op==0 and x&63==8 and 2!=rw(W(p+4))[1] and f not in void and f in done: 0
                break
            if d==2: break
            if op in(1,2,4,5,6,7):                          # the instruction after a jump runs before it
                r,d=rw(W(p+4)); to=0x80000000|(x&0x3ffffff)<<2 if op==2 else p+4+(((x&0xffff)^0x8000)-0x8000)*4
                if 2 in r: bad.add('%s: result used in %x %s at %x'%(void[t],f,done.get(f,'(not converted)'),p+4)); todo=[]; break
                if d==2: break
                if op==2 or (op==4 and (x>>16)&0x3ff==0): p=to; continue
                todo.append(to)
            p+=4
print('\n'.join(sorted(bad)) or 'no void function has a result that is used')
sys.exit(bool(bad))
