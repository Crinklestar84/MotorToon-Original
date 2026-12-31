# Packs play_linux into dist/MotorToon-linux.tar.gz, with nothing about the computer or person that made it
import gzip,io,os,struct,sys,tarfile
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); os.makedirs('dist',exist_ok=True)
ico=open('setup/app.ico','rb').read(); best=max((struct.unpack_from('<BBBBHHII',ico,6+16*i) for i in range(struct.unpack_from('<H',ico,4)[0])),key=lambda e:e[0] or 256)
png=ico[best[7]:best[7]+best[6]]; assert png[:4]==b'\x89PNG'
F=[('MotorToon','setup/linux/MotorToon',1),('add-to-menu.sh','setup/linux/add-to-menu.sh',1),('README.txt','setup/linux/README.txt',0),('motortoon.x86','play_linux/motortoon.x86',1),('libSDL3.so.0','play_linux/libSDL3.so.0',0),('SDL3-LICENSE.txt','ext/sdl3_linux/share/licenses/SDL3/LICENSE.txt',0),('motortoon.png',None,0)]
b=io.BytesIO(); t=tarfile.open(fileobj=b,mode='w',format=tarfile.USTAR_FORMAT)
def put(name,data,mode,kind=tarfile.REGTYPE):
    i=tarfile.TarInfo(name); i.size=len(data); i.mode=mode; i.type=kind; i.mtime=1798675200; t.addfile(i,io.BytesIO(data))
put('MotorToon',b'',0o755,tarfile.DIRTYPE)
for n,p,x in F:
    d=open(p,'rb').read() if p else png
    if p and p.startswith('setup'): d=d.replace(b'\r\n',b'\n')
    put('MotorToon/'+n,d,0o755 if x else 0o644)
t.close(); o=gzip.GzipFile('','wb',9,open('dist/MotorToon-linux.tar.gz','wb'),1798675200); o.write(b.getvalue()); o.close(); print(os.path.getsize('dist/MotorToon-linux.tar.gz'),'bytes')
