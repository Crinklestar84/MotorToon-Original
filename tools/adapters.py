"""Connects clean C to the old code while both exist.  adapters.py <gen folder> <out folder>
game/replaced.txt   main 80050250 s32 str_cmp(const char *a, const char *b)     finished function
                    - main 80012345 void foo(s32 a)                              not converted yet, but called from clean C
                    a trailing `# try ...` says how the checker may alter real inputs: aN:lo..hi, aN:~n (add up to +-n),
                    aN:+n (add 0..n), aN:h4-10:lo..hi or aN:w0-4:lo..hi (16/32-bit value inside what aN points to), aN:w0-4:~n (change it by up to n);
                    mADDRESS-ADDRESS:lo..hi or MADDRESS:lo..hi (16/32-bit global), MADDRESS:~n (change it by up to n)
                    bADDRESS-ADDRESS:lo..hi or aN:b4-10:lo..hi (one byte); cADDRESS:FROM,n (copy n words there, e.g. a car's place)
                    call:v,v,... = the checker also calls it itself with these arguments (`-` for none), then altered as above
                    work:from-to = fast memory used only as work space, not compared (up to four times)
                    loop = runs whole screens (waits for pictures, the disc or the card): only what it calls is compared; the new version runs in the `swap` runs
game/globals.txt    800dd228 Car *player_car           a global variable at its original address"""
import os, re, sys
SIZE = {'u8': 1, 's8': -1, 'char': -1, 'u16': 2, 's16': -2, 'void': 0}
def alters(text):
    out = []
    for t in text.split():
        if t.startswith(('work:', 'call:', 'loop')): continue
        f = t.split(':'); rng = lambda s: tuple(x - (1 << 32) if x >> 31 == 1 else x for x in (int(x, 0) for x in s.split('..')))
        s32 = lambda x: x - (1 << 32) if x >> 31 else x
        if f[0][0] == 'c': src, n = f[1].split(','); out.append(('c', 0, int(n), 0, s32(int(f[0][1:], 16)), s32(int(src, 16)))); continue
        if f[0][0] == 'M' and f[1][0] == '~': out.append(('D', 0, -int(f[1][1:]), int(f[1][1:]), s32(int(f[0][1:], 16)), 0)); continue
        if f[0][0] in 'bmM': o = [int(x, 16) for x in f[0][1:].split('-')]; out.append((f[0][0], 0) + rng(f[1]) + tuple(x - (1 << 32) if x >> 31 else x for x in (o[0], o[-1]))); continue
        a = int(f[0][1:])
        if f[1][0] in '~+': out.append((f[1][0], a, int(f[1][1:]), 0, 0, 0))
        elif f[1][0] == 'w' and f[2][0] == '~': o = f[1][1:].split('-'); out.append(('W', a, -int(f[2][1:]), int(f[2][1:]), int(o[0], 0), int(o[-1], 0)))
        elif f[1][0] in 'bhw': o = f[1][1:].split('-'); out.append(({'b': 'B'}.get(f[1][0], f[1][0]), a) + rng(f[2]) + (int(o[0], 0), int(o[-1], 0)))
        else: out.append(('v', a) + rng(f[1]) + (0, 0))
    return out
def parse(line):
    line, _, tries = line.partition('# try'); pending = line.startswith('-'); prog, addr, decl = line.lstrip('- ').split(None, 2); m = re.match(r'(.*?)(\w+)\((.*)\)\s*$', decl.strip()); ret, name, args = m[1].strip(), m[2], m[3].strip()
    types = [] if args in ('', 'void') else [re.sub(r'\s*\w+$', '', a.strip()) if not a.strip().endswith('*') else a.strip() for a in args.split(',')]
    return dict(pending=pending, prog=prog, addr=addr.lower(), ret=ret, name=name, types=types, decl=decl.strip(), alter=alters(tries), call=[int(x, 0) for x in re.findall(r'call:(\S+)', tries)[0].split(',') if x != '-'] if 'call:' in tries else None, loop='loop' in tries.split(), work=tuple(int(x) for r in (re.findall(r'work:(\d+)-(\d+)', tries) + [(0, 0)] * 4)[:4] for x in r))
def read(f): return [parse(l) for l in open(f, encoding='utf-8') if l.strip() and l[0] != '#'] if os.path.exists(f) else []
def branches(gen):
    n = {}
    for f in os.listdir(gen):
        if f.endswith('.c'):
            for m in re.finditer(r'COND\((\d+),', open(os.path.join(gen, f)).read()): i = int(m[1]); n[i >> 12] = max(n.get(i >> 12, 0), (i & 4095) + 1)
    return n
def write(items, gen, out, header):
    for i in items: i['real'] = i['name'] if i.setdefault('made', True) else 'real_' + i['name']
    done = [i for i in items if not i['pending']]; br = branches(gen)
    c = ['#include "cpu.h"', '#include "check.h"', 'void logf_(const char *, ...);', '#include "%s"' % header]
    if keep: c.append('static u32 ARG(u32 a) { return a >> 23 == 0x100 ? a & 0x801fffffu : a; }     /* the bonus games put their stack at the end of 8 MB, where the PS1 shows its 2 MB again */')
    for i in items:
        if i['addr'] != '0': c.append('void %s_%s(void);%s' % (i['prog'], i['addr'], '' if i['pending'] else ' void old_%s_%s(void);' % (i['prog'], i['addr'])))
    for i in done:
        a = ', '.join('(%s)%s' % (t, ('ARG(%s)' if keep and t.endswith('*') else '%s') % ('R(%d)' % (4 + k) if k < 4 else 'rd32(R(29) + %d)' % (k * 4))) for k, t in enumerate(i['types']))
        c.append('%s %s(%s); static void a_%s(void) { %s%s(%s); }' % (i['ret'], i['real'], ', '.join(i['types']) or 'void', i['name'], '' if i['ret'] == 'void' else 'R(2) = (u32)', i['real'], a))
    # clean C calls old functions, and other clean ones, through these. A clean one is compared too when a clean `loop` calls it
    for i in items:
        if i['made'] and not i['pending']: continue
        vals = ', '.join('a%d' % k for k in range(len(i['types'])))
        if i['pending']: b = ''
        elif i['loop'] and i['ret'] == 'void': b = 'if (1) { %s(%s); %scheck_charge("%s"); return; } ' % (i['real'], vals, 'check_n = a1; ' if i['name'] == 'order_clear' else '', i['name'])
        elif i['loop']: b = 'if (1) { %s result = %s(%s); check_charge("%s"); return result; } ' % (i['ret'], i['real'], vals, i['name'])
        else: b = 'if (check_phase || check_mode != 3) { %s%s(%s); return%s; } ' % ('' if i['ret'] == 'void' else 'return ', i['real'], vals, '' if i['ret'] == 'void' else ' 0')
        b += 'u32 sp = R(29), ra = R(31); R(29) -= %d; ' % (max(16, 4 * len(i['types'])) + (24 if i['name'] != 'program_run' else 280))      # program_run copies the file's name to the top of the stack before it reads its fifth argument: it needs the room its caller's locals take on the PS1
        b += ' '.join(('R(%d) = (u32)a%d;' % (4 + k, k)) if k < 4 else 'wr32(R(29) + %d, (u32)a%d);' % (k * 4, k) for k in range(len(i['types'])))
        go = 'logf_("%s is not in this program"); __builtin_trap();' % i['name'] if i['addr'] == '0' else '%s_%s();' % (i['prog'], i['addr']) if i['pending'] else 'native_from = (u32)__builtin_frame_address(0) + %d; hook(%d);' % (8 + 4 * len(i['types']), done.index(i))
        c.append('%s %s(%s) { %s %s R(29) = sp; R(31) = ra;%s }' % (i['ret'], i['name'], ', '.join('%s a%d' % (t, k) for k, t in enumerate(i['types'])) or 'void', b, go, '' if i['ret'] == 'void' else ' return (%s)R(2);' % i['ret']))
    for i in done:
        if i['alter']: c.append('static const Alter t_%s[] = {%s {0}};' % (i['name'], ' '.join("{'%s', %d, %d, %d, %d, %d}," % a for a in i['alter'])))
    for i in done:
        if i['call'] is not None: c.append('static const unsigned c_%s[] = {%s};' % (i['name'], ', '.join('%du' % (x & 0xffffffff) for x in i['call'] + [0])))
    c.append('const Hooked hooked[] = {' + ''.join('\n  {"%s", old_%s_%s, a_%s, %d, %d, %d, %s, {%d, %d, %d, %d, %d, %d, %d, %d}, %s, %d, %d},' % ((i['name'], i['prog'], i['addr'], i['name'], SIZE.get(i['ret'], 4), len(i['types']), br.get(k, 0), 't_' + i['name'] if i['alter'] else '0') + i['work'] + (('c_' + i['name'], len(i['call'])) if i['call'] is not None else ('0', 0)) + (int(i['loop']),)) for k, i in enumerate(done)) + ' {0}};\nconst int nhooked = %d;' % len(done))
    os.makedirs(out, exist_ok=True); open(os.path.join(out, 'adapters.c'), 'w', newline='\n').write('\n'.join(c) + '\n')
there = None
keep = {}       # a bonus game: its own address for every function that is given to the game's data
def sources(items, folders, out):
    """copies of game/*.c and platform/ps1/*.c in which finished functions are called real_...: their own names are the checked calls above"""
    os.makedirs(out, exist_ok=True); names = {i['name'] for i in items if not i['pending']}; found = set()
    def new(m): found.add(m[2]); return m[1] + 'real_' + m[2] + '('
    wait = {i['name'] for i in items if i['pending']}           # Grand Prix R: the main program's version is there, but not used yet
    for src, f in ((d, f) if os.path.isdir(d) else os.path.split(d) for d in folders for f in (sorted(os.listdir(d)) if os.path.isdir(d) else '.')):
        if not f.endswith('.c'): continue
        t = open(os.path.join(src, f), encoding='utf-8').read()
        t = re.sub(r'^((?!static|typedef|return|else)[a-zA-Z][\w ]*[ *]+)(\w+)\((?=[^;\n]*$|[^;\n]*\{)', lambda m: new(m) if m[2] in names else m[1] + 'unused_' + m[2] + '(' if m[2] in wait and '{' in m.string[m.end():].split('\n', 1)[0] else m[0], t, flags=re.M)
        if keep: t = re.sub(r'KEEP\((\w+), 0x\w+\)', lambda m: 'KEEP(%s, 0x%su)' % (m[1], keep[m[1]]), t)
        if there: t = re.sub(r'(?<=0x)80[01][0-9a-f]{5}(?=u?\b)', lambda m: '%08x' % (there(int(m[0], 16)) or 0), t)      # Grand Prix R: the same function or variable at its own address
        open(os.path.join(out, 'clean_' + (f if src == folders[0] else os.path.basename(src) + '_' + f)), 'w', encoding='utf-8', newline='\n').write('#line 1 "%s/%s"\n' % (os.path.relpath(src, os.path.dirname(folders[0])).replace(os.sep, '/'), f) + t)
    for i in items: i['made'] = i['name'] not in found      # definitions made by macros keep their name and are always called straight away
def globals_header(src, out):
    h = ['/* generated from game/globals.txt: names for the original variables, at their original addresses */']
    for l in open(src, encoding='utf-8') if os.path.exists(src) else []:
        if not l.strip() or l[0] == '#': continue
        addr, decl = l.split('#')[0].strip().split(None, 1); m = re.match(r'(.*?)(\w+)((?:\[\w+\])*)$', decl.strip())
        h.append('#define %s (*(%s(*)%s)0x%su)' % (m[2], m[1], m[3], addr) if m[3] else '#define %s (*(%s*)0x%su)' % (m[2], m[1], addr))
    os.makedirs(out, exist_ok=True); open(os.path.join(out, 'globals_at.h'), 'w', newline='\n').write('\n'.join(h) + '\n')
if __name__ == '__main__':
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); g = os.path.join(root, 'game'); lists = os.environ.get('LISTS') or g; folders = [g, os.path.join(root, 'platform', 'ps1'), os.path.join(g, 'track')]
    header = 'game.h'
    if os.path.basename(os.path.dirname(lists)) == 'bonus':
        ps1 = os.path.join(root, 'platform', 'ps1', 'link.c'); header = 'bonus_game.h'; folders = [lists, os.path.join(g, 'bonus', 'common')] + [os.path.join(root, 'platform', 'check', f) for f in ('callback.c', 'geometry.c', 'moment.c')]
        keep = {i['name']: i['addr'] for i in read(os.path.join(lists, 'replaced.txt'))}
        if 'link_step' in keep: folders.append(ps1)
    elif lists != g: sys.path.insert(0, os.path.join(root, 'tools')); from second import there; folders += [os.path.join(g, 'r'), os.path.join(root, 'platform', 'check')]
    globals_header(os.path.join(lists, 'globals.txt'), sys.argv[2]); items = read(os.path.join(lists, 'replaced.txt')); sources(items, folders, sys.argv[2]); write(items, sys.argv[1], sys.argv[2], header)
