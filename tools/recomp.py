"""Static recompiler: PlayStation EXE -> portable C.   recomp.py prog.exe name outdir

Every guest function becomes one C function working on the global `cpu` state (src/cpu.h).
Functions are found from calls, function starts after returns, and setjmp return points.
"""
import os, struct, sys
from collections import defaultdict

PER_FILE = 150
READ_STALL = 4

def s16(x): return x - 0x10000 if x & 0x8000 else x

class Prog:
    def __init__(self, data, name):
        self.name = name
        self.pc0, _, self.base, size = struct.unpack_from('<4I', data, 16)
        self.w = struct.unpack('<%dI' % (size // 4), data[2048:2048 + size])
        self.end = self.base + size
        code_end = struct.unpack_from('<I', data, 0x20)[0]
        self.code_end = code_end if self.base < code_end <= self.end else None
        self.module = data[:8] == b'SCE EXE\0'          # loaded from the data archive during the game
        self.unresolved = []
        self.tables = {}
        self.full = {}
        self.below = {}
        self.merged = 0

    def has(self, a): return self.base <= a < self.end and not a & 3
    def at(self, a): return self.w[(a - self.base) >> 2]

# ---- instruction properties ------------------------------------------------------------------
LOADS = {0x20, 0x21, 0x23, 0x24, 0x25}

def loaded_reg(w):
    """register written with a load delay, or 0"""
    op = w >> 26
    if op in LOADS or op in (0x22, 0x26): return w >> 16 & 31
    if op in (0x10, 0x12) and (w >> 21 & 31) in (0, 2): return w >> 16 & 31
    return 0

def reads(w):
    op, rs, rt, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 63
    if op == 0:
        if fn in (0, 2, 3): return {rt}
        if fn in (8, 9, 0x11, 0x13): return {rs}
        if fn in (0x10, 0x12, 0xc, 0xd): return set()
        return {rs, rt}
    if op in (1, 6, 7): return {rs}
    if op in (2, 3, 0xf): return set()
    if op in (4, 5): return {rs, rt}
    if op in (0x10, 0x12): return {rt} if rs in (4, 6) else set()
    if op in (0x22, 0x26): return {rs}            # lwl/lwr: rt is forwarded by the hardware
    if op in (0x28, 0x29, 0x2a, 0x2b, 0x2e): return {rs, rt}
    return {rs}

def writes(w):
    op, rt, rd, fn = w >> 26, w >> 16 & 31, w >> 11 & 31, w & 63
    if op == 0: return 0 if fn in (8, 0xc, 0xd, 0x11, 0x13, 0x18, 0x19, 0x1a, 0x1b) else rd
    if 8 <= op <= 0xf: return rt
    return loaded_reg(w)

def branch(a, w):
    """(kind, target) with kind in cond, call, j, jr, jalr, condcall; None if not a branch"""
    op, fn = w >> 26, w & 63
    rel = (a + 4 + s16(w & 0xffff) * 4) & 0xffffffff
    if op == 0 and fn == 8: return 'jr', None
    if op == 0 and fn == 9: return 'jalr', None
    if op == 1: return ('condcall' if (w >> 16 & 0x1e) == 0x10 else 'cond'), rel
    if op == 2: return 'j', (a & 0xf0000000) | (w & 0x3ffffff) << 2
    if op == 3: return 'call', (a & 0xf0000000) | (w & 0x3ffffff) << 2
    if op in (4, 5, 6, 7):
        return ('j' if op == 4 and (w >> 21 & 31) == (w >> 16 & 31) else 'cond'), rel
    return None

OVERFLOW_TRAP = 0x1770      # older compilers' trap for -0x80000000 / -1; not a real R3000 instruction
def valid(w):
    if w == OVERFLOW_TRAP: return True
    op, fn = w >> 26, w & 63
    if op == 0: return fn in (0, 2, 3, 4, 6, 7, 8, 9, 0xc, 0xd, 0x10, 0x11, 0x12, 0x13, 0x18, 0x19, 0x1a, 0x1b) or 0x20 <= fn <= 0x27 or fn in (0x2a, 0x2b)
    if op == 1: return (w >> 16 & 31) in (0, 1, 0x10, 0x11)
    if op == 0x10: return (w >> 21 & 31) in (0, 4, 0x10)
    if op == 0x12: return bool(w >> 25 & 1) or (w >> 21 & 31) in (0, 2, 4, 6)
    return op in (2, 3, 4, 5, 6, 7) or 8 <= op <= 0xf or 0x20 <= op <= 0x26 or op in (0x28, 0x29, 0x2a, 0x2b, 0x2e, 0x32, 0x3a)

# ---- jump tables -----------------------------------------------------------------------------
def jump_table(p, a):
    """targets of the `jr` at a when it reads a compiler-made table, else None"""
    if a in p.tables: return p.tables[a]
    rs = p.at(a) >> 21 & 31
    const, base, bound, table = {0: 0}, {}, None, None
    limit, index, idx = {}, {}, None                       # register -> compared limit, scaled -> index register
    for x in range(max(p.base, a - 80), a, 4):
        w = p.at(x); op, s, t, d, imm = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w & 0xffff
        if op == 0 and w & 63 == 8 and x + 8 <= a: const, base, bound, table = {0: 0}, {}, None, None; limit, index, idx = {}, {}, None; continue
        r = writes(w); nc = nb = ni = None; sh = w >> 6 & 31
        if op == 0xf: nc = imm << 16
        elif op in (9, 8) and s in const and s: nc = const[s] + s16(imm) & 0xffffffff
        elif op == 0xd and s in const and s: nc = const[s] | imm
        elif op == 0 and w & 63 == 0x21:
            if s in const and s and t not in const: nb = const[s]; ni = index.get(t)
            elif t in const and t and s not in const: nb = const[t]; ni = index.get(s)
        elif op == 0 and w & 63 == 0 and sh == 2: ni = limit.get(t, 0)
        elif op == 0xb: limit[s] = imm
        elif op == 0x23 and t == rs and s in base: table = base[s] + s16(imm) & 0xffffffff; bound = index.get(s)
        if op != 0x23 and r == rs: table = None
        if r:
            const.pop(r, None); base.pop(r, None); index.pop(r, None)
            if op != 0xb or r != s: limit.pop(r, None)
            if ni: index[r] = ni
            if nc is not None: const[r] = nc
            if nb is not None: base[r] = nb
    res = None
    if table is not None and p.has(table):
        res = []
        while (bound is None or len(res) < bound) and p.has(table) and p.has(p.at(table)) and valid(p.at(p.at(table))):
            res.append(p.at(table)); table += 4
        if bound is None: p.unresolved.append((a, 'table without bound, %d entries' % len(res)))
    p.tables[a] = res
    return res

# ---- function discovery ----------------------------------------------------------------------
def walk(p, entry, stops):
    """instructions reachable from entry without calls; returns (addresses, call targets, odd jr)"""
    seen, calls, odd, todo = set(), set(), False, [entry]
    while todo:
        a = todo.pop()
        while p.has(a) and a not in seen and (a == entry or a not in stops):
            w = p.at(a); seen.add(a)
            if not valid(w): break
            b = branch(a, w)
            if not b: a += 4; continue
            k, t = b
            if k in ('call', 'condcall'): calls.add(t); a += 8
            elif k == 'jalr': a += 8
            elif k == 'cond': todo.append(t); a += 8
            elif k == 'j': a = t
            else:
                if w >> 21 & 31 != 31:
                    ts = jump_table(p, a)
                    if ts: todo += ts
                    else:
                        odd = True
                break
    return seen, calls, odd

def bios_stub(p, a):
    if not p.has(a + 8): return None
    ws = [p.at(a + 4 * i) for i in range(3)]
    v = {w >> 16 & 31: w & 0xffff for w in ws if w >> 26 in (8, 9) and w >> 21 & 31 == 0}
    return (v[10], v[9]) if v.get(10) in (0xa0, 0xb0, 0xc0) and 9 in v and any(w == 0x01400008 for w in ws) else None

def discover(p):
    hard, todo = set(), [p.pc0]
    reach = set()
    def close():
        while todo:
            e = todo.pop()
            if e in hard or not p.has(e): continue
            hard.add(e)
            s, c, _ = walk(p, e, ())
            reach.update(s); todo.extend(c)
    close()
    lo, hi = min(reach), max(reach)
    if p.module: lo = p.base
    if p.code_end: hi = p.code_end - 4
    soft = {lo} if p.module and valid(p.at(lo)) else set()
    for a in range(lo, hi, 4):                       # function starts right after a return
        if p.at(a) != 0x03e00008: continue
        b = a + 8
        while b < hi and p.at(b) == 0: b += 4
        if b <= hi and b not in hard and valid(p.at(b)): soft.add(b)
    done = set()
    while soft - done:                               # calls made only from those
        for e in sorted(soft - done):
            done.add(e)
            s, c, _ = walk(p, e, ())
            if all(valid(p.at(x)) for x in s): todo.extend(t for t in c if p.has(t) and all(valid(p.at(x)) for x in walk(p, t, ())[0]))
            else: soft.discard(e)
        close()
    for a in range(p.base, p.end - 8, 4):            # code addresses built or stored as pointers
        w = p.at(a)
        cand = [w] if not lo <= a <= hi else []
        if w >> 26 == 0xf:
            for n in range(1, 5):
                y = p.at(min(a + 4 * n, p.end - 4))
                if y >> 26 == 9 and y >> 21 & 31 == w >> 16 & 31: cand.append(((w & 0xffff) << 16) + s16(y & 0xffff) & 0xffffffff); break
        for t in cand:
            if lo <= t <= hi and p.has(t) and t not in hard and (p.module and valid(p.at(t)) or t in reach and p.at(t) >> 16 == 0x27bd): soft.add(t)
    setjmp = {a for a in hard if bios_stub(p, a) == (0xa0, 0x13)}
    for a in range(lo, hi, 4):                       # setjmp can come back here later
        b = branch(a, p.at(a))
        if b and b[0] == 'call' and b[1] in setjmp: soft.add(a + 8)
    return hard, soft - hard, lo, hi

# ---- code generation -------------------------------------------------------------------------
def R(n): return 'R(%d)' % n if n else '0'
def setr(n, e): return 'R(%d) = %s;' % (n, e) if n else '(void)(%s);' % e
def ea(w):
    s, i = w >> 21 & 31, s16(w & 0xffff)
    return '%s + 0x%xu' % (R(s), i & 0xffffffff) if s else '0x%xu' % (i & 0xffffffff)

def load_expr(w):
    op, rd = w >> 26, w >> 11 & 31
    if op == 0x10: return 'cop0_read(%d)' % rd
    if op == 0x12: return ('gte_read(%d)' if w >> 21 & 31 == 0 else 'gte_readc(%d)') % rd
    if op in (0x22, 0x26): return '%s(%s, %s)' % ('mem_lwl' if op == 0x22 else 'mem_lwr', ea(w), R(w >> 16 & 31))
    f = {0x20: '(u32)(s32)(s8)rd8(%s)', 0x21: '(u32)(s32)(s16)rd16(%s)', 0x23: 'rd32(%s)', 0x24: 'rd8(%s)', 0x25: 'rd16(%s)'}[op]
    return f % ea(w)

def simple(a, w):
    """C for one non-branch instruction"""
    op, s, t, d, sh, fn, imm = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63, w & 0xffff
    si = '0x%xu' % (s16(imm) & 0xffffffff)
    if w == 0: return ''
    if not valid(w): return 'bad_op(0x%08xu);' % a
    if op == 0:
        S, T = R(s), R(t)
        if fn == 0xc: return 'cpu.pc = 0x%08xu; hle_syscall();' % a
        if w == OVERFLOW_TRAP: return 'hle_break(0x%08xu, 6);' % a
        if fn == 0xd: return 'hle_break(0x%08xu, 0x%x);' % (a, w >> 6 & 0xfffff)
        if fn == 0x11: return 'cpu.hi = %s;' % S
        if fn == 0x13: return 'cpu.lo = %s;' % S
        if fn == 0x18: return 'do_mult(%s, %s);' % (S, T)
        if fn == 0x19: return 'do_multu(%s, %s);' % (S, T)
        if fn == 0x1a: return 'do_div(%s, %s);' % (S, T)
        if fn == 0x1b: return 'do_divu(%s, %s);' % (S, T)
        e = {0: f'(u32){T} << {sh}', 2: f'(u32){T} >> {sh}', 3: f'(u32)((s32){T} >> {sh})',
             4: f'(u32){T} << ({S} & 31)', 6: f'(u32){T} >> ({S} & 31)', 7: f'(u32)((s32){T} >> ({S} & 31))',
             0x10: 'cpu.hi', 0x12: 'cpu.lo', 0x20: f'{S} + {T}', 0x21: f'{S} + {T}', 0x22: f'{S} - {T}', 0x23: f'{S} - {T}',
             0x24: f'{S} & {T}', 0x25: f'{S} | {T}', 0x26: f'{S} ^ {T}', 0x27: f'~({S} | {T})',
             0x2a: f'(s32){S} < (s32){T}', 0x2b: f'(u32){S} < (u32){T}'}[fn]
        return setr(d, e) if d else ''
    if op == 0xf: return setr(t, '0x%xu' % (imm << 16)) if t else ''
    if 8 <= op < 0xf:
        S = R(s)
        e = {8: f'{S} + {si}', 9: f'{S} + {si}', 0xa: f'(s32){S} < (s32){si}', 0xb: f'(u32){S} < {si}',
             0xc: f'{S} & 0x{imm:x}u', 0xd: f'{S} | 0x{imm:x}u', 0xe: f'{S} ^ 0x{imm:x}u'}[op]
        return setr(t, e) if t else ''
    if op == 0x28: return 'wr8(%s, (u8)%s);' % (ea(w), R(t))
    if op == 0x29: return 'wr16(%s, (u16)%s);' % (ea(w), R(t))
    if op == 0x2b: return 'wr32(%s, %s);' % (ea(w), R(t))
    if op == 0x2a: return 'mem_swl(%s, %s);' % (ea(w), R(t))
    if op == 0x2e: return 'mem_swr(%s, %s);' % (ea(w), R(t))
    if op == 0x32: return 'gte_write(%d, rd32(%s));' % (t, ea(w))
    if op == 0x3a: return 'wr32(%s, gte_read(%d));' % (ea(w), t)
    if op == 0x10:
        if s == 4: return 'cop0_write(%d, %s);' % (d, R(t))
        if s == 0x10: return 'cop0_rfe();'
    if op == 0x12:
        if w >> 25 & 1: return 'gte_cmd(0x%xu);' % (w & 0x1ffffff)
        if s == 4: return 'gte_write(%d, %s);' % (d, R(t))
        if s == 6: return 'gte_writec(%d, %s);' % (d, R(t))
    return setr(t, load_expr(w))

def cond(w):
    op, S, t = w >> 26, R(w >> 21 & 31), w >> 16 & 31
    if op == 4: return f'{S} == {R(t)}'
    if op == 5: return f'{S} != {R(t)}'
    if op == 6: return f'(s32){S} <= 0'
    if op == 7: return f'(s32){S} > 0'
    return f'(s32){S} >= 0' if t & 1 else f'(s32){S} < 0'

def calls_below(p, f):
    """every function that can be running, by calls, while f runs (f included)"""
    if f not in p.below:
        seen, todo = set(), [f]
        while todo:
            x = todo.pop()
            if x in seen or not p.has(x): continue
            seen.add(x)
            if x not in p.full: p.full[x] = walk(p, x, ())[:2]
            todo += p.full[x][1]
        p.below[f] = seen
    return p.below[f]

def manual_return(p, a, hard):
    """`lui ra / addiu ra` followed by a jump, or by running on into
    another function, is a call with a chosen return address: (return, target)"""
    w = p.at(a)
    if w >> 16 != 0x27ff: return None                       # addiu ra, ra, x
    for n in range(1, 5):
        if p.has(a - 4 * n) and p.at(a - 4 * n) >> 16 == 0x3c1f:   # lui ra, x
            ret = ((p.at(a - 4 * n) & 0xffff) << 16) + s16(w & 0xffff) & 0xffffffff
            for x in range(a - 4, a + 16, 4):
                if x > a and x in hard: return (ret, x) if p.has(ret) else None
                if p.has(x) and (b := branch(x, p.at(x))): return (ret, b[1]) if b[0] == 'j' and p.has(ret) else None
    return None

def function_code(p, entry, hard):
    """Code of a function, the helpers merged into it and extra return points.
    Hand-written helpers that jump back into a caller, one or more levels up, instead of returning, and
    those called with a hand-made return address are merged (inner): calls and returns become gotos."""
    inner, returns = set(), set()
    while True:
        code, odd, stops = set(), False, hard - {entry} - inner
        for e in {entry} | inner | returns:
            c, _, o = walk(p, e, stops); code |= c; odd |= o
        new, ret = set(), set()
        for a in code:
            b = branch(a, p.at(a)) if valid(p.at(a)) else None
            for m in (manual_return(p, a, hard), b and p.has(a + 4) and manual_return(p, a + 4, hard)):
                if m: ret.add(m[0]); new.add(m[1])
            if b and b[0] == 'call' and b[1] != entry and b[1] not in inner and b[1] not in new and p.has(b[1]):
                if any(u != entry and u not in inner and p.full[u][0] & code for u in calls_below(p, b[1])): new.add(b[1])
        if new <= inner and ret <= returns: return code, odd, inner, returns
        inner |= new; returns |= ret

def emit(p, entry, hard, entries, names):
    code, odd, inner, returns = function_code(p, entry, hard)
    order = sorted(code)
    labels, polls = set(inner), {entry} | inner
    returns |= {a + 8 for a in order if p.at(a) >> 26 == 3 and branch(a, p.at(a))[1] in inner}
    labels |= returns
    back = ''.join(' case 0x%08xu: goto L_%08x;' % (r, r) for r in sorted(returns))
    if odd: labels |= code
    for a in order:
        b = branch(a, p.at(a)) if valid(p.at(a)) else None
        if not b: continue
        ts = []
        if b[0] in ('cond', 'j'): ts = [b[1]]
        elif b[0] == 'jr' and p.at(a) >> 21 & 31 != 31: ts = jump_table(p, a) or []
        for t in ts:
            if t in code: labels.add(t)
            if t <= a: polls.add(t)
    overlap = {a for a in order if branch(a, p.at(a)) and a + 4 in code and a + 8 in code}   # slot is also a target
    labels |= {a + 8 for a in overlap}; p.overlap = getattr(p, 'overlap', 0) + len(overlap)
    out = []
    if order[0] != entry:                              # code is laid out by address; start at the entry
        labels.add(entry); out.append('goto L_%08x;' % entry); p.low = getattr(p, 'low', 0) + 1
    def go(t, frm):
        if t in code: return 'goto L_%08x;' % t
        if t in entries: names.add(t); return '{ %s_%08x(); return; }' % (p.name, t)
        return '{ jump(0x%08xu); return; }' % t
    # cycles per basic block
    leaders = {entry} | labels
    for a in order:
        if branch(a, p.at(a)): leaders.add(a + 8)
    count, cur = defaultdict(int), None
    for a in order:
        if a in leaders or cur is None or a - 4 not in code: cur = a; leaders.add(a)
        for x in ((a, a + 4) if branch(a, p.at(a)) else (a,)):    # main memory reads stall the CPU
            count[cur] += 1 + (READ_STALL if p.has(x) and p.at(x) >> 26 in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x32) else 0)
    skip = set(); nbr = 0
    prev = None
    for a in order:
        w = p.at(a)
        if prev is not None and prev + 4 != a: pass
        if a in labels: out.append('L_%08x:;' % a)
        if a in leaders and not odd: out.append('CYC(%d);%s' % (count[a], ' POLL(0x%08xu);' % a if a in polls else ''))
        elif odd and (a in polls or a == entry): out.append('CYC(%d); POLL(0x%08xu);' % (max(count[a], 8), a))
        prev = a
        if a in skip: continue
        pre = post = ''
        if not valid(w): out.append('bad_op(0x%08xu); return;' % a); continue
        b = branch(a, w)
        if not b:
            r = loaded_reg(w); nxt = a + 4
            if r and nxt in code and nxt not in labels and valid(p.at(nxt)) and r in reads(p.at(nxt)):
                # the next instruction still sees the old value
                nw = p.at(nxt); nb = branch(nxt, nw)
                if not nb:
                    keep = '' if writes(nw) == r else ' R(%d) = ld;' % r
                    out.append('{ u32 ld = %s; %s%s }' % (load_expr(w), simple(nxt, nw), keep)); skip.add(nxt)
                    p.delayed = getattr(p, 'delayed', 0) + 1
                    fall(p, out, nxt + 4, code, entries, names, go); continue
                p.branch_delayed = getattr(p, 'branch_delayed', []) + [a]
            out.append(simple(a, w))
            fall(p, out, a + 4, code, entries, names, go)
            continue
        k, t = b
        sw = p.at(a + 4); slot = simple(a + 4, sw) if not branch(a + 4, sw) else 'bad_op(0x%08xu);' % (a + 4)
        ret = a + 8
        if k == 'cond':
            cw = cond(w)
            if entry in p.hooked: cw = 'COND(%d, %s)' % (p.hooked[entry] << 12 | nbr, cw); nbr += 1
            if writes(sw) in reads(w) - {0}: out.append('{ int c = %s; %s if (c) %s }' % (cw, slot, go(t, a)))
            else: out.append('%s if (%s) %s' % (slot, cw, go(t, a)))
            fall(p, out, ret, code, entries, names, go)
        elif k == 'j': out.append('%s %s' % (slot, go(t, a)))
        elif k == 'call':
            if t in inner: out.append('R(31) = 0x%08xu; %s goto L_%08x;' % (ret, slot, t)); p.merged += 1; continue
            if t in entries: names.add(t); c = 'CALLF(%s_%08x);' % (p.name, t)
            else:
                c = 'call(0x%08xu);' % t
                if p.has(t): p.unresolved.append((a, 'calls untranslated %08x' % t))
            out.append('R(31) = 0x%08xu; %s %s' % (ret, slot, c)); fall(p, out, ret, code, entries, names, go)
        elif k == 'condcall':
            c = '%s_%08x();' % (p.name, t) if t in entries else 'call(0x%08xu);' % t
            if t in entries: names.add(t)
            out.append('{ int c = %s; R(31) = 0x%08xu; %s if (c) %s }' % (cond(w), ret, slot, c)); fall(p, out, ret, code, entries, names, go)
        elif k == 'jalr':
            rd = w >> 11 & 31
            out.append('{ u32 t = %s; %s %s call(t); }' % (R(w >> 21 & 31), setr(rd, '0x%08xu' % ret), slot)); fall(p, out, ret, code, entries, names, go)
        else:
            rs = w >> 21 & 31
            if rs == 31: out.append(('{ u32 t = R(31); %s switch (t) {%s } return; }' % (slot, back)) if back else '%s return;' % slot)
            else:
                ts = jump_table(p, a)
                cs = sorted(set(ts)) if ts else (order if not bios_stub(p, entry) else [])
                body = ''.join(' case 0x%08xu: %s' % (x, go(x, a)) for x in cs)
                sw_ = 'switch (t) {%s default: break; }' % body if body else ''
                own = ('switch (t) {%s } ' % back if back else '') + ('if (t == ra0) return; ' if odd else '')
                out.append('{ u32 t = %s; %s %s%s jump(t); return; }' % (R(rs), slot, own, sw_))
                if not ts and not bios_stub(p, entry): p.unresolved.append((a, 'computed jump in %08x' % entry))
    head = 'void %s_%08x(void) {' % (p.name, entry)
    if entry in p.hooked: head = 'HOOKED(%s_%08x, %d) {' % (p.name, entry, p.hooked[entry])
    if odd: head += ' u32 ra0 = R(31); (void)ra0;'
    return head + '\n' + '\n'.join('  ' + x for x in out if x) + '\n}\n'

def fall(p, out, nxt, code, entries, names, go):
    """the next emitted line is nxt when it belongs to this function; otherwise leave explicitly"""
    if nxt not in code or nxt - 4 in code and branch(nxt - 8, p.at(nxt - 8)): out.append(go(nxt, 0))

def hooked_list(name):
    """functions of this program that have a clean C version: address -> number"""
    f = os.path.join(os.environ.get('LISTS') or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'game'), 'replaced.txt')      # LISTS: those of Grand Prix R, see tools/second.py
    if not os.path.exists(f): return {}
    ls = [l.split(None, 2) for l in open(f) if l.strip() and l[0] not in '#-']
    return {int(l[1], 16): i for i, l in enumerate(ls) if l[0] == name}

def generate(p, out):
    hard, soft, lo, hi = discover(p)
    entries = hard | soft
    os.makedirs(out, exist_ok=True)
    p.hooked = hooked_list(p.name)
    for f in os.listdir(out):
        if f.startswith(p.name + '_') and f.endswith('.c'): os.remove(os.path.join(out, f))
    lst = sorted(entries); files = 0; total = 0
    for i in range(0, len(lst), PER_FILE):
        names, body = set(), []
        for e in lst[i:i + PER_FILE]: body.append(emit(p, e, hard, entries, names))
        decl = ''.join('void %s_%08x(void);\n' % (p.name, n) for n in sorted(names))
        text = '#include "cpu.h"\n' + decl + '\n' + '\n'.join(body); total += text.count('\n')
        open(os.path.join(out, '%s_%02d.c' % (p.name, files)), 'w', newline='\n').write(text); files += 1
    with open(os.path.join(out, p.name + '_table.c'), 'w', newline='\n') as f:
        f.write('#include "cpu.h"\n' + ''.join('void %s_%08x(void);\n' % (p.name, n) for n in lst))
        f.write('static const FuncEntry funcs[] = {\n' + ''.join('  {0x%08xu, %s_%08x},\n' % (n, p.name, n) for n in lst) + '};\n')
        h = 0x811c9dc5                               # identifies the code in memory at run time
        for a in range(lo, hi + 4, 4): h = (h ^ p.at(a)) * 0x01000193 & 0xffffffff
        f.write('const Program prog_%s = {"%s", 0x%08xu, 0x%08xu, 0x%08xu, funcs, %d, 0x%08xu, 0x%08xu, 0x%08xu};\n'
                % (p.name, p.name, p.pc0, p.base, p.end, len(lst), lo, hi + 4, h))
    print(f'{p.name}: code {lo:08x}-{hi:08x}, {len(hard)} called + {len(soft)} other entries, {files} files, {total} lines, '
          f'{getattr(p, "delayed", 0)} load-delay uses, {p.merged} merged calls, {getattr(p, "low", 0)} with code below the entry, {getattr(p, "overlap", 0)} shared delay slots')
    for a, why in sorted(set(p.unresolved)): print('  note %08x %s' % (a, why))
    bd = getattr(p, 'branch_delayed', [])
    if bd: print('  note: branch reads a register being loaded at', ' '.join('%08x' % a for a in sorted(set(bd))))

if __name__ == '__main__':
    exe, name, out = sys.argv[1:4]
    if name != 'all': generate(Prog(open(exe, 'rb').read(), name), out)
    else:                                              # exe = folder: every program and code module
        names = sorted(f[:-4] for f in os.listdir(exe) if f.endswith('.exe'))
        for n in names: generate(Prog(open(os.path.join(exe, n + '.exe'), 'rb').read(), n), out)
        with open(os.path.join(out, 'modules.c'), 'w', newline='\n') as f:
            f.write('#include "cpu.h"\n' + ''.join('extern const Program prog_%s;\n' % n for n in names))
            f.write('const Program *const modules[] = {' + ', '.join('&prog_' + n for n in names) + ', 0};\n')
