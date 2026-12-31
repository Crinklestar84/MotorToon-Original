"""Checker tests: it must accept a right function and catch each kind of wrong one."""
import os, struct, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0] = [os.path.join(root, 'tools'), os.path.join(root, 'tests')]
import recomp, adapters
from test_recomp import assemble, BASE
# abs-like function that also stores its argument: *(p) = x; if (x == 1234) return 0; return x < 0 ? -x : x
F = '''
 sw a1, 0(a0)
 addiu t0, zero, 1234
 beq a1, t0, z%d
 addu v0, a1, zero
 bgez a1, e%d
 nop
 subu v0, zero, a1
e%d: jr ra
 nop
z%d: jr ra
 addu v0, zero, zero
'''
NEW = {'right': '*p = x; if (x == 1234) return 0; return x < 0 ? -x : x;', 'wrong_result': '*p = x; if (x == 1234) return 0; return x < 0 ? -x : x + (x == 7);',
       'extra_write': '*p = x; p[1] = 5; if (x == 1234) return 0; return x < 0 ? -x : x;', 'missing_write': 'if (x == 1234) return 0; return x < 0 ? -x : x;',
       'rare_wrong': '*p = x; return x < 0 ? -x : x;'}
names = list(NEW); w = os.path.join(root, 'build', 'test_check'); os.makedirs(w, exist_ok=True)
src = 'start: jr ra\n nop\n' + ''.join('f%d:' % k + (F % (k, k, k, k)).strip('\n').replace(' sw', ' sw', 1) + '\n' for k in range(len(names)))
src = 'start: addiu sp, sp, -8\n sw ra, 4(sp)\n' + ''.join(' jal f%d\n nop\n' % k for k in range(len(names))) + ' lw ra, 4(sp)\n nop\n jr ra\n addiu sp, sp, 8\n' + src.split('nop\n', 1)[1]
code, lab = assemble(src); pad = code.ljust(2048, b'\0')
exe = (b'PS-X EXE'.ljust(16, b'\0') + struct.pack('<5I', lab['start'], 0, BASE, len(pad), BASE + len(code))).ljust(2048, b'\0') + pad
recomp.hooked_list = lambda n: {lab['f%d' % k]: k for k in range(len(names))}
sys.stdout = open(os.devnull, 'w'); recomp.generate(recomp.Prog(exe, 'c'), w); sys.stdout = sys.__stdout__
open(os.path.join(w, 'game.h'), 'w').write('#include "cpu.h"\n' + ''.join('s32 %s(s32 *p, s32 x);\n' % n for n in names))
open(os.path.join(w, 'new.c'), 'w').write('#include "game.h"\n' + ''.join('s32 %s(s32 *p, s32 x) { %s }\n' % (n, b) for n, b in NEW.items()))
adapters.write([adapters.parse('c %08x s32 %s(s32 *p, s32 x)' % (lab['f%d' % k], n)) for k, n in enumerate(names)], w, w, 'game.h')
open(os.path.join(w, 'main.c'), 'w').write('''#include "psx.h"
#include "check.h"
#include <stdarg.h>
extern const Program prog_c; void call_all(void) { for (int i = 0; i < nhooked; i++) for (int x = -20; x < 20; x++) { R(4) = 0x80100000u; R(5) = (u32)x; R(29) = 0x801ff000u; cpu.cyc = 1 << 30; hook(i); } }
const Program *const modules[] = {0}; void bios_unwound(void) {} void logf_(const char *f, ...) { va_list v; va_start(v, f); vprintf(f, v); puts(""); } void host_fatal(const char *m) { puts(m); }
const char *first_program = ""; int hw_keep_ticks; void hw_poll(void) {} u64 hw_now(void) { return 0; } void hw_check_irq(void) {} void bios_call(u32 a, u32 b) {} u32 pc_stack, i_stat, i_mask, frame_count; u32 rd_slow(u32 a, int s) { return 0; } void wr_slow(u32 a, u32 v, int s) {}
void gte_state(u32 *d, u32 *c, int put) { if (!put) { memset(d, 0, 128); memset(c, 0, 128); } }
int main(void) { pc_stack = 0; if (!mem_map()) { puts("no memory at the original addresses"); return 9; } check_mode = 2; call_all(); check_report(); return 0; }''')
o = os.path.join(w, 'test.exe'); s = os.path.join(root, 'src')
subprocess.run(['clang', '-m32', '-std=c11', '-O1', '-w', '-fno-strict-aliasing', '-DNATIVE_MEM', '-DHOOKS', '-I' + s, '-I' + w, *[os.path.join(w, x) for x in ('main.c', 'new.c', 'adapters.c', 'c_00.c', 'c_table.c')], *[os.path.join(s, x) for x in ('cpu.c', 'check.c', 'mem_win32.c')], '-Wl,--large-address-aware', '-o', o], check=True)
t = subprocess.run([o], capture_output=True, text=True).stdout; rep = {l.split()[1]: l for l in t.splitlines() if l.startswith('CHECK')}; bad = 0
def expect(what, ok):
    global bad; print('ok  ' if ok else 'FAIL', what); bad += not ok
if '-v' in sys.argv: print(t)
def wrong(n): return int(rep[n].split(' wrong ')[1].split()[0]) if n in rep else -1
expect('a right function passes', wrong('right') == 0)
expect('one wrong result in 40 is caught', wrong('wrong_result') == 1)
expect('an extra write is caught', wrong('extra_write') > 0 and 'memory 80100004' in t)
expect('a missing write is caught', wrong('missing_write') > 0)
expect('a mistake on a path never taken shows as not reached', wrong('rare_wrong') == 0 and 'never: 0T' in rep.get('rare_wrong', ''))
print('%d of 5 failed' % bad); sys.exit(bad)
