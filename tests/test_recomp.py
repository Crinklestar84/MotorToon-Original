"""Translator tests: small MIPS programs are assembled, translated, compiled and run natively.
Each program must return the expected value in v0.   python tests/test_recomp.py"""
import os, struct, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(root, 'tools'))
import recomp
R = {n: i for i, n in enumerate('zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split())}
RR = {'addu': 0x21, 'subu': 0x23, 'and': 0x24, 'or': 0x25, 'xor': 0x26, 'nor': 0x27, 'slt': 0x2a, 'sltu': 0x2b}
II = {'addiu': 9, 'slti': 10, 'sltiu': 11, 'andi': 12, 'ori': 13, 'xori': 14}
MM = {'lb': 0x20, 'lh': 0x21, 'lwl': 0x22, 'lw': 0x23, 'lbu': 0x24, 'lhu': 0x25, 'lwr': 0x26, 'sb': 0x28, 'sh': 0x29, 'swl': 0x2a, 'sw': 0x2b, 'swr': 0x2e}
BASE = 0x80010000

def assemble(src):
    lines, labels = [], {}
    for l in src.strip().splitlines():
        l = l.split('#')[0].strip()
        while ':' in l: n, l = l.split(':', 1); labels[n.strip()] = BASE + 4 * len(lines); l = l.strip()
        if l: lines.append(l)
    def val(x): return labels[x] if x in labels else int(x, 0)
    out = []
    for i, l in enumerate(lines):
        op, _, rest = l.partition(' '); a = [x.strip() for x in rest.split(',')] if rest else []; pc = BASE + 4 * i
        rel = lambda x: (val(x) - pc - 4 >> 2) & 0xffff
        if op == 'nop': w = 0
        elif op == '.word': w = val(a[0])
        elif op in RR: w = R[a[1]] << 21 | R[a[2]] << 16 | R[a[0]] << 11 | RR[op]
        elif op in II: w = II[op] << 26 | R[a[1]] << 21 | R[a[0]] << 16 | val(a[2]) & 0xffff
        elif op in ('sll', 'srl', 'sra'): w = R[a[1]] << 16 | R[a[0]] << 11 | val(a[2]) << 6 | {'sll': 0, 'srl': 2, 'sra': 3}[op]
        elif op == 'lui': w = 15 << 26 | R[a[0]] << 16 | (val(a[1]) if a[1] not in labels else 0)
        elif op == 'hi': v = val(a[1]); w = 15 << 26 | R[a[0]] << 16 | (v + 0x8000) >> 16        # hi/lo load an address
        elif op == 'lo': w = 9 << 26 | R[a[0]] << 21 | R[a[0]] << 16 | val(a[1]) & 0xffff
        elif op in MM: o, r = a[1].rstrip(')').split('('); w = MM[op] << 26 | R[r] << 21 | R[a[0]] << 16 | int(o, 0) & 0xffff
        elif op in ('beq', 'bne'): w = {'beq': 4, 'bne': 5}[op] << 26 | R[a[0]] << 21 | R[a[1]] << 16 | rel(a[2])
        elif op in ('blez', 'bgtz'): w = {'blez': 6, 'bgtz': 7}[op] << 26 | R[a[0]] << 21 | rel(a[1])
        elif op in ('bltz', 'bgez', 'bltzal', 'bgezal'): w = 1 << 26 | R[a[0]] << 21 | {'bltz': 0, 'bgez': 1, 'bltzal': 16, 'bgezal': 17}[op] << 16 | rel(a[1])
        elif op in ('j', 'jal'): w = (2 if op == 'j' else 3) << 26 | (val(a[0]) & 0xfffffff) >> 2
        elif op == 'jr': w = R[a[0]] << 21 | 8
        elif op == 'jalr': w = R[a[0]] << 21 | 31 << 11 | 9
        elif op in ('mult', 'multu', 'div', 'divu'): w = R[a[0]] << 21 | R[a[1]] << 16 | {'mult': 0x18, 'multu': 0x19, 'div': 0x1a, 'divu': 0x1b}[op]
        elif op in ('mfhi', 'mflo'): w = R[a[0]] << 11 | {'mfhi': 0x10, 'mflo': 0x12}[op]
        else: raise ValueError(l)
        out.append(w)
    return struct.pack('<%dI' % len(out), *out), labels

T = {}
T['delay slot runs before a taken branch'] = (7, '''
start: beq zero, zero, x
 addiu v0, zero, 7
 addiu v0, zero, 1
x: jr ra
 nop''')
T['branch condition uses the value from before its delay slot'] = (5, '''
start: addiu t0, zero, 1
 addiu v0, zero, 5
 bne t0, zero, x
 addu t0, zero, zero
 addiu v0, zero, 9
x: jr ra
 nop''')
T['delay slot that is also a branch target runs once'] = (3, '''
start: addiu v0, zero, 0
 bne v0, zero, shared
 addiu t0, zero, 2
 bne v0, zero, end
shared: addiu v0, v0, 3
end: jr ra
 nop''')
T['same, entered through the target'] = (13, '''
start: addiu v0, zero, 10
 bne v0, zero, shared
 nop
 bne v0, zero, end
shared: addiu v0, v0, 3
end: jr ra
 nop''')
T['load delay: next instruction sees the old value'] = (11, '''
start: hi t1, data
 lo t1, data
 addiu t0, zero, 11
 lw t0, 0(t1)
 addu v0, t0, zero
 jr ra
 nop
data: .word 99''')
T['unaligned load'] = (0x55443322, '''
start: hi t1, data
 lo t1, data
 lwr v0, 1(t1)
 lwl v0, 4(t1)
 jr ra
 nop
data: .word 0x44332211
 .word 0x88776655''')
T['unaligned store'] = (0x33112277, '''
start: hi t1, data
 lo t1, data
 lui t0, 0x1122
 ori t0, t0, 0x3344
 swr t0, 3(t1)
 swl t0, 6(t1)
 lw v0, 4(t1)
 lui t2, 0x3300
 or v0, v0, t2
 lbu t3, 3(t1)
 nop
 or v0, v0, t3
 jr ra
 nop
data: .word 0
 .word 0x00000000''')
T['division by zero'] = (0xffffffff, '''
start: addiu t0, zero, 5
 div t0, zero
 mflo v0
 jr ra
 nop''')
T['signed high product'] = (0xffffffff, '''
start: addiu t0, zero, -2
 addiu t1, zero, 3
 mult t0, t1
 mfhi v0
 jr ra
 nop''')
T['code below the function entry'] = (4, '''
start: addu s0, ra, zero
 jal f
 nop
 jr s0
 nop
back: addiu v0, zero, 4
 jr ra
 nop
f: beq zero, zero, back
 addiu v0, zero, 1''')
T['return address built by hand'] = (6, '''
start: addiu sp, sp, -8
 sw ra, 4(sp)
 addiu v0, zero, 1
 hi ra, there
 beq zero, zero, helper
 lo ra, there
 addiu v0, zero, 100
there: addiu v0, v0, 3
 lw ra, 4(sp)
 nop
 jr ra
 addiu sp, sp, 8
helper: jr ra
 addiu v0, v0, 2''')
T['helper that abandons its call and jumps into the caller'] = (21, '''
start: addiu sp, sp, -8
 sw ra, 4(sp)
 addiu s0, zero, 3
 addiu v0, zero, 0
loop: jal helper
 addiu v0, v0, 1
 addiu v0, v0, 5
next: addiu s0, s0, -1
 bne s0, zero, loop
 addiu v0, v0, 1
 lw ra, 4(sp)
 nop
 jr ra
 addiu sp, sp, 8
helper: addiu t0, zero, 2
 beq s0, t0, next
 addiu v0, v0, 1
 jr ra
 addiu v0, v0, 1''')
T['switch: limit belongs to the index register'] = (42, '''
start: addiu a0, zero, 4
 addiu a1, zero, 1
 sltiu at, a0, 5
 beq at, zero, no
 sll t0, a0, 2
 sltiu t1, a1, 2
 hi t2, table
 lo t2, table
 addu t2, t2, t0
 lw t2, 0(t2)
 nop
 jr t2
 nop
no: jr ra
 addiu v0, zero, 1
c0: jr ra
 addiu v0, zero, 2
c4: jr ra
 addiu v0, zero, 42
table: .word c0
 .word c0
 .word c0
 .word c0
 .word c4''')
T['conditional call'] = (8, '''
start: addu s0, ra, zero
 bgezal zero, f
 addiu v0, zero, 1
 jr s0
 addiu v0, v0, 3
f: jr ra
 addiu v0, v0, 4''')
T['division with the older compilers\' overflow trap'] = (6, '''
start: addu s0, ra, zero
 jal f
 addiu a0, zero, 42
 jr s0
 nop
f: addiu v1, zero, 7
 div a0, v1
 addiu at, zero, -1
 bne v1, at, ok
 lui at, 0x8000
 bne a0, at, ok
 nop
 .word 0x1770
ok: mflo v0
 jr ra
 nop''')
T['hand-made return address, then running on into another function'] = (47, '''
start: addu s0, ra, zero
 jal f
 addiu a0, zero, 5
 jr s0
 nop
f: addiu sp, sp, -8
 sw ra, 4(sp)
 jal g
 nop
 addu a0, v0, zero
 hi ra, back
 lo ra, back
g: addiu v0, a0, 20
 jr ra
 nop
back: lw ra, 4(sp)
 addiu v0, v0, 2
 jr ra
 addiu sp, sp, 8''')

def main():
    work = os.path.join(root, 'build', 'test_recomp'); os.makedirs(work, exist_ok=True)
    names = []; main_c = ['#define modules modules_', '#include "psx.h"', '#undef modules', 'void logf_(const char *f, ...) {}', 'void host_fatal(const char *m) { puts(m); }',
        'void hw_poll(void) { cpu.cyc = 1 << 30; }', 'void hw_check_irq(void) {}', 'void bios_call(u32 a, u32 b) {}', 'u32 i_stat, i_mask;', 'const Program *modules[2]; void bios_unwound(void) {}',
        'u32 rd_slow(u32 a, int s) { return 0; }', 'void wr_slow(u32 a, u32 v, int s) {}']
    body = []; stubs = 'u32 gte_read(int n) { return 0; } u32 gte_readc(int n) { return 0; } void gte_write(int n, u32 v) {} void gte_writec(int n, u32 v) {} void gte_cmd(u32 o) {}'
    for i, (name, (want, src)) in enumerate(T.items()):
        code, lab = assemble(src); n = 't%d' % i; names.append(n)
        ce = min([a for l, a in lab.items() if l in ('data', 'table')] or [BASE + len(code)])
        code_len = len(code); pad = code.ljust(2048, b'\0')
        exe = b'PS-X EXE'.ljust(16, b'\0') + struct.pack('<5I', lab['start'], 0, BASE, len(pad), ce); exe = exe.ljust(2048, b'\0') + pad
        p = recomp.Prog(exe, n); sys.stdout = open(os.devnull, 'w'); recomp.generate(p, work); sys.stdout = sys.__stdout__
        main_c += ['extern const Program prog_%s;' % n, 'static const u8 code_%s[] = {%s};' % (n, ','.join(map(str, code)))]
        body.append('  memcpy(ram + 0x10000, code_%s, sizeof code_%s); memset(&cpu, 0, sizeof cpu); cpu.cyc = 1 << 30; R(29) = 0x801fff00; R(31) = 0xdead; cpu_forget_programs(); modules[0] = &prog_%s; cpu_run(0x%08xu); '
                    'if (R(2) != 0x%08xu || R(29) != 0x801fff00) { printf("FAIL %s: got %%x\\n", R(2)); bad++; } else puts("ok   %s");' % (n, n, n, lab['start'], want & 0xffffffff, name, name))
    main_c += [stubs, 'int main(void) { int bad = 0;'] + body + ['  printf("%d of %d failed\\n", bad, ' + str(len(T)) + '); return bad; }']
    f = os.path.join(work, 'main.c'); open(f, 'w').write('\n'.join(main_c)); exe = os.path.join(work, 'test.exe')
    files = [os.path.join(work, x) for x in os.listdir(work) if x.endswith('.c') and (x == 'main.c' or x.split('_')[0] in names)]
    subprocess.run(['clang', '-O1', '-w', '-I' + os.path.join(root, 'src'), *files, os.path.join(root, 'src', 'cpu.c'), '-o', exe], check=True)
    sys.exit(subprocess.run([exe]).returncode)

if __name__ == '__main__': main()
