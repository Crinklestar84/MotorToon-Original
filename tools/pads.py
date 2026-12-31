# pads.py [r] start gap keys... : makes the -p text, counted from the main menu; keys u d l r x (ok) t (cancel) 1-4 (L1 R1 L2 R2) s (Start); w60 waits 60 frames. First Select, which only leaves the demo
import sys
r=sys.argv[1]=='r' and sys.argv.pop(1)      # r: for Grand Prix R, whose demo starts sooner
K={'u':'10','d':'40','l':'80','r':'20','x':'4000','t':'1000','1':'400','2':'800','3':'100','4':'200','s':'8','y':'4800'}     # y: R1 and ok, held; cHEX or cHEX/60: these buttons together, for 6 or 60 frames
t=int(sys.argv[1]); g=int(sys.argv[2]); o=['%d:1:6'%f for f in (range(1500,3000,50) if r else range(7000,7600,50))]
for k in sys.argv[3:]:
    if k[0]=='w': t+=int(k[1:]); continue
    if k[0]=='c': o.append('+%d:%s:%d'%(t,k[1:].split('/')[0],int(k.split('/')[1]) if '/' in k else 6)); t+=g; continue
    o.append('+%d:%s:%d'%(t,K[k],60 if k=='y' else 6)); t+=g
print(','.join(o)); print(t,file=sys.stderr)
