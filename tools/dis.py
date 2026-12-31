import sys,struct,capstone as c
f,a,n=sys.argv[1],int(sys.argv[2],16),int(sys.argv[3])
d=open(f,'rb').read(); ta=struct.unpack_from('<I',d,24)[0]
m=c.Cs(c.CS_ARCH_MIPS,c.CS_MODE_MIPS32|c.CS_MODE_LITTLE_ENDIAN)
for i in range(n):
    o=a-ta+2048+i*4; w=d[o:o+4]
    s=next(m.disasm(w,a+i*4),None)
    print(f'{a+i*4:08x} {w[::-1].hex()}',(s.mnemonic+' '+s.op_str) if s else '??')
