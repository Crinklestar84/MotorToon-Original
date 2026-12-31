"""Rough C drafts to read from; never used as they are:  draft.py main 80010000 [more addresses]
Gives m2c (ext/m2c, fetched separately) a function's code, the names found so far and our structures."""
import os, re, struct, subprocess, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
tools = os.path.join(root, 'tools')
sys.path[:] = [q for q in sys.path if os.path.abspath(q or '.') != tools] + [tools]     # last: our dis.py must not hide Python's own
import capstone as cs, recomp as r, adapters
game = os.path.join(root, 'game'); out_dir = os.path.join(root, 'work', 'draft'); os.makedirs(out_dir, exist_ok=True)
md = cs.Cs(cs.CS_ARCH_MIPS, cs.CS_MODE_MIPS32 | cs.CS_MODE_LITTLE_ENDIAN)

GP = {'tank': 0x800697e4, 'sub': 0x80047a1c}                 # the two bonus games find small variables through a register

def s16(x): return x - 65536 if x & 0x8000 else x
def lists(prog): return os.path.join(game, 'bonus', prog) if prog in GP else game

def rs_gp(x): return x >> 21 & 31 == 28 and (x >> 26 == 9 or x >> 26 >= 32)
def names(prog):
    """names of finished functions and known variables, and the variables' declarations"""
    n = {int(i['addr'], 16): i['name'] for i in adapters.read(os.path.join(lists(prog), 'replaced.txt')) if i['prog'] == prog}; decl = []
    for l in open(os.path.join(lists(prog), 'globals.txt'), encoding='utf-8'):
        if not l.strip() or l[0] == '#': continue
        a, d = l.split('#')[0].strip().split(None, 1); m = re.match(r'(.*?)(\w+)((?:\[\w+\])*)$', d.strip())
        n.setdefault(int(a, 16), m[2]); decl.append('extern %s;' % d.strip())
    return n, decl

def context(decl, header='game.h'):
    """our structures and prototypes as one plain C file"""
    open(os.path.join(out_dir, 'globals_at.h'), 'w').write('')
    t = subprocess.run(['clang', '-E', '-DM2CTX', '-P', '-m32', '-ffreestanding', '-I' + out_dir, '-I' + os.path.join(game, 'include'), '-I' + os.path.join(root, 'platform'),
                        os.path.join(game, 'include', header)], capture_output=True, text=True, check=True).stdout
    i = t.index('typedef uint8_t u8;')                       # skip the compiler's own integer types
    base = ('typedef unsigned char uint8_t; typedef unsigned short uint16_t; typedef unsigned int uint32_t;\n'
            'typedef signed char int8_t; typedef short int16_t; typedef int int32_t;\n')
    open(os.path.join(out_dir, 'ctx.c'), 'w').write(base + t[i:] + '\n' + '\n'.join(decl) + '\n')

def assembly(p, e, hard, known):
    code, _, _ = r.walk(p, e, hard - {e}); code = set(code) | {a + 4 for a in code if r.valid(p.at(a)) and r.branch(a, p.at(a))}
    labels, tables, high, ref, lines = set(), {}, {}, {}, []
    for a in sorted(code):                                   # pair every lui with the low half that completes the address
        x = p.at(a); op, rs, rt, rd, low = x >> 26, x >> 21 & 31, x >> 16 & 31, x >> 11 & 31, s16(x & 0xffff)
        b = r.branch(a, x) if r.valid(x) else None
        if b and b[0] in ('cond', 'j') and b[1] in code: labels.add(b[1])
        if op == 15: high[rt] = (a, x & 0xffff)
        elif op == 0 and x & 63 == 0x21 and rd in high and rd in (rs, rt): pass      # adds an index to the high half
        elif (op == 9 or op >= 32 and op != 0x32) and rs in high:
            lui, h = high[rs]; v = (h << 16) + low & 0xffffffff
            if 0x80010000 <= v < 0x80200000 or 0x1f800000 <= v < 0x1f800400: ref[lui] = ('hi', v); ref[a] = ('lo', v)
            if op < 40 and rt == rs: high.pop(rs, None)
        elif r.valid(x):
            w = r.writes(x)
            for q in [w] if isinstance(w, int) else w or []: high.pop(q, None)
        if op == 0 and x & 63 == 8 and rs != 31:             # computed jump: find its table
            for back in range(a - 4, a - 40, -4):
                y = p.at(back)
                if y >> 26 == 0x23 and y >> 16 & 31 == rs and back in ref:
                    at = ref[back][1]; t = []
                    while p.at(at + 4 * len(t)) in code: t.append(p.at(at + 4 * len(t)))
                    tables[at] = t; labels.update(t); break
    def symbol(v):
        if v in tables: return 'jtbl_%08X' % v
        return known.get(v, ('func_%08X' if v in hard else 'D_%08X') % v)
    for a in sorted(code):
        x = p.at(a); i = next(md.disasm(struct.pack('<I', x), a), None); t = (i.mnemonic + ' ' + i.op_str).strip() if i else '.word 0x%08x' % x
        op = x >> 26; b = r.branch(a, x) if r.valid(x) else None
        gp = GP.get(p.name)
        if gp and rs_gp(x): t = re.sub(r'(-?(?:0x)?[0-9a-f]+)\(\$gp\)$|\$gp, (-?(?:0x)?[0-9a-f]+)$', lambda m: ('%%gp_rel(%s)($gp)' if m[1] else '$gp, %%gp_rel(%s)') % symbol(gp + s16(x & 0xffff)), t)
        elif a in ref:
            half, v = ref[a]
            if half == 'hi': t = 'lui %s, %%hi(%s)' % (t.split()[1].strip(','), symbol(v))
            else:
                base = re.search(r'\(\$\w+\)$', t)
                t = t[:t.rindex(',')] + ', %%lo(%s)%s' % (symbol(v), base[0] if base else '')
        elif op == 3: t = 'jal ' + symbol((x & 0x3ffffff) << 2 | 0x80000000)
        elif b and b[0] in ('cond', 'j') and b[1]:
            to = '.L%08X' % b[1] if b[1] in code else symbol(b[1])
            t = 'j ' + to if op == 2 else re.sub(r'0x8[0-9a-f]{7}$', to, t)
        if t.startswith('break'): t = 'break'
        lines.append(('.L%08X:\n' % a if a in labels else '') + '    ' + t)
    data = ''.join('.section .rodata\nglabel jtbl_%08X\n%s\n' % (at, '\n'.join('.word .L%08X' % q for q in t)) for at, t in tables.items())
    return '.set noat\n.set noreorder\n.section .text\nglabel %s\n%s\n%s' % (known.get(e, 'func_%08X' % e), '\n'.join(lines), data)

def main():
    prog = sys.argv[1]; p = r.Prog(open(os.path.join(root, 'work', 'exe', prog + '.exe'), 'rb').read(), prog)
    d = r.discover(p); hard = set(d[0] if isinstance(d, tuple) else d) | {int(a, 16) for a in sys.argv[2:]}; known, decl = names(prog); context(decl, prog + '.h' if prog in GP else 'game.h')
    target = 'mipsel-ido-c' if prog not in GP else 'mipsel-gcc-c'
    for a in sys.argv[2:]:
        e = int(a, 16); f = os.path.join(out_dir, '%08x.s' % e); open(f, 'w', newline='\n').write(assembly(p, e, hard, known))
        q = subprocess.run([sys.executable, os.path.join(root, 'ext', 'm2c', 'm2c.py'), '-t', target, '--context', os.path.join(out_dir, 'ctx.c'), '--no-casts', f], capture_output=True, text=True)
        text = '\n'.join(l for l in q.stdout.strip().splitlines() if not re.match(r'\s+(\?|\w+) \**(temp|var|sp|phi)_?\w*;$|\? func_|$', l))
        text = re.sub(r'typedef struct \w+ \{\n(?: .*\n)+\} \w+;.*\n', '', text); text = re.sub(r'^( +)', lambda m: ' ' * (len(m[1]) // 4), text, flags=re.M)
        print('/* %s */\n%s' % (a, text or 'FAILED ' + q.stderr[-600:]))

if __name__ == '__main__': main()
