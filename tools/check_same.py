"""check_same.py folder1 folder2 : are the pictures and the final memory of two sets of test runs equal?"""
import filecmp, glob, os, re, sys
# Words that depend on the processor's exact speed (the loops of clean C take no emulated time), or on where a local variable lies
TIMING = [(0x8008ec84, 4),              # the drawing area in use, a local variable of the menu loop
          (0x8008ec88, 8),              # clock
          (0x800a9060, 0x28),           # memory card library: its clocks
          (0x800a9f50, 0x380),          # registers saved by the interrupt handler
          (0x800edfc0, 0x1800),         # graphics library: its queue of commands, a ring of 64
          (0x800ed340, 0x40),           # disc library: the state of the drive
          (0x800e66c0, 0x40),           # sound library: its queue
          (0x8008c0c4, 4), (0x8008c1f4, 4), (0x8008c2a4, 4), (0x8008c3d4, 4), (0x8008c3e0, 4), (0x8008c3ec, 4), (0x8008c73c, 4),      # words of a menu: texts of the clean version or local variables
          (0x800e14e0, 4), (0x800e14e8, 4),        # a sound asked for by an animated picture (8005e0e4): two fields the game never sets, so what lay on the stack
          (0x80000000, 0x20),                      # the original writes here through a null pointer (stars_step); nothing reads it
          (0x8000f000, 0x20),                      # packet_short of the check build
          (0x801f6000, 0x2000),                    # sector_room of the check build
          (0x800a8f10, 4),                         # geometry_start: where it was called from
          (0x800e53fc, 8),                         # the points on show: local variables of championship_run
          (0x800e5360, 4),                         # the movie being shown, a local variable
          (0x8008c5a0, 4),                         # the address of a drawing function, old or new
          (0x800beda0, 0x40)]           # the piece of the movie being read
# The goodies run ends in Grand Prix R, which has its own memory: its clock (8004e408), and the registers it and the program that starts it were called with,
# where the old goodies_run kept the addresses of its texts
OF_RUN = {'goodies': [(0x80087f4c, 4), (0x800dfd68, 0x40)] + [(a, 4) for f in (0x800a2498, 0x801d21f8) for a in list(range(f, f + 28, 4)) +
                      [f + 0xf04, f + 0xf54, f + 0xf9c, f + 0xfbc, f + 0xfc0, f + 0xfc4, f + 0xfc8, f + 0x1060]]}      # it ends in Grand Prix R, by way of the loader: registers kept by the interrupt handlers of both, R's sound queue and clocks
R_ONLY = [(0x800a14b8, 0x30),               # sound library: the note of each voice. voices_kinds_set sets it from a variable it never filled
          (0x800a22d0, 4),                  # geometry_start: where it was called from
          (0x800e7670, 0x1800),             # graphics library: its queue of commands
          (0x800e69f0, 0x40), (0x800d6c24, 4),      # disc library: the state of the drive; when the music was last asked for its place
          (0x800d6c04, 4),                  # music_state.wait
          (0x80085764, 4)]                  # a word of a menu: a text of the clean version or a local variable
timing = lambda i, d: any(f <= 0x80000000 + i < f + n for f, n in TIMING + OF_RUN.get(d, []))
a, b = sys.argv[1:3]; bad = 0
if sys.argv[3:] == ['r']:                    # Grand Prix R: the same words at its own addresses
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from second import there
    TIMING = [(there(f) or f, n) for f, n in TIMING] + R_ONLY; OF_RUN = {}
BONUS = {'tank': [(0x80061fc0, 32), (0x8016aca8, 0x1800),     # graphics library: its queue of commands
                 (0x800679f0, 4), (0x80068e10, 4), (0x8008ec8c, 4), (0x80068cb8, 0x14), (0x80069948, 4)],    # disc and sound library: clocks
         'sub': [(0x800441f0, 4), (0x800451d8, 4), (0x80045c28, 4), (0x80045f08, 4),      # Sony's libraries: addresses of the stack and of callers, places in their queue
                 (0x80046ef0, 4), (0x80046f00, 4), (0x8008ec8c, 4),
                 (0x80052e34, 4), (0x80052e38, 0x40),        # sound library: which voices were at rest in its last 16 ticks
                 (0x80047e04, 0x4000),            # disc_room: sectors between those of the music; nothing reads them, and how many arrive depends on the moment
                 (0x80047b4c, 4), (0x80047dbc, 4)]}      # how far the disc is; the longest picture, in lines of the screen
if sys.argv[3:] and sys.argv[3] in BONUS: TIMING = BONUS[sys.argv[3]]; OF_RUN = {}
for d in sorted(os.listdir(a)):
    ps = glob.glob(os.path.join(a, d, '*.png')); diff = [p for p in ps if not os.path.exists(os.path.join(b, d, os.path.basename(p))) or not filecmp.cmp(p, os.path.join(b, d, os.path.basename(p)), False)]
    if sys.argv[3:] == ['tank']: diff = [p for p in diff if not p.endswith('vram.png')]      # a row of colours the original filled with whatever lay on its stack; only its debug texts use it
    m = [re.search(r'MEMORY (\w+)', open(os.path.join(x, d, 'log.txt'), errors='replace').read()) for x in (a, b)]
    same = m[0] and m[1] and m[0][1] == m[1][1]
    r = [os.path.join(x, d, 'ram.bin') for x in (a, b)]; where = ''
    if not same and all(map(os.path.exists, r)):
        o, n = (open(x, 'rb').read() for x in r); w = [i for i in range(0, 0x1f8000, 4) if o[i:i+4] != n[i:i+4]]; bare = [i for i in w if not timing(i, d)]
        same = not bare; where = ' but for %d clocks' % len(w) if same else ' in %d words: ' % len(bare) + ' '.join('%08x' % (0x80000000 + i) for i in bare[:int(os.environ.get('WORDS', 12))])
    bad += bool(diff) or not same or not ps
    print('%-8s pictures %d, different %d%s; final memory %s' % (d, len(ps), len(diff), ' first ' + os.path.basename(min(diff)) if diff else '', ('same' if same else 'DIFFERENT') + where))
print('all equal' if not bad else '%d runs differ' % bad); sys.exit(bad)
