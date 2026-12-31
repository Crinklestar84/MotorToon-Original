# pokes.py from length address=value/bytes... : the -w text that keeps numbers in the game's memory at these values. address, value: hex. The runs use it to end races at the start line
import sys
f,l=sys.argv[1:3]; o=[]
for p in sys.argv[3:]:
    a,v=p.split('='); v,n=(v.split('/')+['1'])[:2]; v=int(v,16)
    o+=['%s:%s:%x:%x'%(f,l,int(a,16)+i,v>>8*i&255) for i in range(int(n))]
print(','.join(o))
