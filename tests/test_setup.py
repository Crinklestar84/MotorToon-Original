"""Tests the installer with a real disc image, in folders of its own and without touching shortcuts or Windows' list of programs.
python tests/test_setup.py "path/to/game.bin" workfolder      (needs 2.5 GB there; build MotorToonSetup and MotorToonSetupTest first)"""
import sys, os, subprocess, shutil, hashlib, tempfile, time
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); game, room = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
real, fake = here + '/dist/MotorToonSetup.exe', here + '/build_clean/MotorToonSetupTest.exe'; S = 2352; failed = total = 0
if os.path.exists(room): sys.exit(room + ' exists already')
os.makedirs(room)
def setup(source, folder, *more, exe=real, **env):
    a = [exe, '/silent', '/portable', '/source:' + source, '/dir:' + folder, *more]; r = subprocess.run(a, env={**os.environ, **env}, timeout=600).returncode
    return r, open(tempfile.gettempdir() + '/MotorToonSetup.log', encoding='utf-8').read().strip()
def check(name, ok, about=''):
    global failed, total
    total += 1; failed += not ok; print('ok  ' if ok else 'FAIL', name, '' if ok else about, flush=True)
def digest(p): return hashlib.file_digest(open(p, 'rb'), 'sha1').hexdigest()
def names(d): return sorted(os.listdir(d)) if os.path.isdir(d) else []
installed = sorted(['MotorToon.exe', 'SDL3.dll', 'SDL3 license.txt', 'disc.bin', 'disc.cue', 'disc.txt', 'uninstall.exe'])
good = digest(game); d = room + '\\a'; bad = room + '\\bad.bin'

r = setup(game, d); check('from a backup', r[0] == 0 and names(d) == installed, (r, names(d)))
check('the copy is the same', digest(d + '/disc.bin') == good); check('the game is told where it is', open(d + '/disc.txt').read() == 'disc.cue')
open(d + '/card1.mcd', 'wb').write(b'saved'); open(d + '/my own file.txt', 'w').write('x')
r = setup('keep', d); check('again, with the copy that is there', r[0] == 0 and os.path.getsize(d + '/disc.bin') == os.path.getsize(game), r)
r = setup(d + '/disc.cue', d); check('its own copy as the backup is not destroyed', r[0] == 0 and digest(d + '/disc.bin') == good, r)
f = open(d + '/MotorToon.exe', 'r+b'); import msvcrt; lock = subprocess.Popen([sys.executable, '-c', 'import ctypes,time;h=ctypes.windll.kernel32.CreateFileW(%r,0x80000000,1,None,3,0,None);print(h,flush=True);time.sleep(30)' % (d + '\\MotorToon.exe')], stdout=subprocess.PIPE); f.close(); lock.stdout.readline()
r = setup('keep', d); check('while the game runs', r[0] == 1 and 'running' in r[1], r); lock.kill(); lock.wait()
subprocess.run([d + '/uninstall.exe', '/uninstall', '/silent']); t = time.time()
while 'uninstall.exe' in names(d) and time.time() - t < 20: time.sleep(.3)
check('removed; saves and other files stay', names(d) == ['card1.mcd', 'my own file.txt'], names(d))

shutil.copy(game, bad)
with open(bad, 'r+b') as f:                              # one byte wrong in a sector with data
    at = 100000
    while True:
        f.seek(at * S); s = f.read(S)
        if not s[18] & 0x20: break
        at += 1
    f.seek(at * S + 500); f.write(bytes([s[500] ^ 1]))
d = room + '\\Jeux d\'été & Co 日本'
r = setup(bad, d); check('a damaged backup is refused', r[0] == 1 and 'sectors of this disc are damaged (the first is %d)' % at in r[1] and not os.path.exists(d), (r, names(d)))
r = setup(bad, d, '/force'); check('and taken when told to, in a folder with any letters', r[0] == 0 and names(d) == installed, (r, names(d))); shutil.rmtree(d)
os.remove(bad)
with open(game, 'rb') as f, open(bad, 'wb') as g: g.write(f.read(20000 * S))
r = setup(bad, d); check('half a backup', r[0] == 1 and 'not complete' in r[1] and not os.path.exists(d), r)
with open(game, 'rb') as f, open(bad, 'wb') as g:
    for i in range(2000): g.write(f.read(S)[24:2072])
r = setup(bad, d); check('an .iso', r[0] == 1 and '2352' in r[1], r)
with open(game, 'rb') as f, open(bad, 'wb') as g: g.write(f.read(2000 * S).replace(b'SCUS_943.55', b'SCES_000.00'))
r = setup(bad, d); check('another game', r[0] == 1 and 'is not Motor Toon' in r[1], r)
r = setup(room + '\\none.cue', d); check('no such file', r[0] == 1 and 'Cannot open' in r[1] and not os.path.exists(d), r)
r = setup(game, 'C:\\Windows\\MotorToonTest'); check('a folder Windows protects', r[0] == 1 and ('another' in r[1]), r)
r = setup(game, d, '/nocopy'); check('without copying the disc', r[0] == 0 and 'disc.bin' not in names(d) and open(d + '/disc.txt', encoding='utf-8').read() == game, (r, names(d))); shutil.rmtree(d)

r = setup('drive', d, exe=fake); check('no CD in a drive', r[0] == 1 and 'No drive' in r[1], r)
r = setup('drive', d, exe=fake, FAKE_CD=game); check('from a CD (simulated)', r[0] == 0 and digest(d + '/disc.bin') == good, r); shutil.rmtree(d, True)
r = setup('drive', d, exe=fake, FAKE_CD=game, FAKE_BAD='150000,150003'); check('a scratched CD (simulated)', r[0] == 1 and '2 sectors' in r[1] and '150000' in r[1] and not os.path.exists(d), r)
r = setup('drive', d, '/nocopy', exe=fake, FAKE_CD=game); check('to play from the CD (simulated)', r[0] == 0 and open(d + '/disc.txt').read() == 'drive', r)
shutil.rmtree(room); print(failed, 'of', total, 'failed'); sys.exit(failed > 0)
