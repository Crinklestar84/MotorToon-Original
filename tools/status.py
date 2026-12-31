"""Writes the small progress file that status.cmd shows:  status.py percent functions_done functions_total "what is happening now" """
import sys, time, os
p, d, t, what = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(os.sep, '/').split('/.claude/worktrees/')[0]   # the window reads the main folder's file
f = os.path.join(root, 'work', 'status.txt')
open(f, 'w', encoding='ascii', errors='replace').write('\n  MOTOR TOON - full decompilation\n\n  [%s%s] %d%%\n\n  Functions rewritten and checked: %s of %s\n  Now: %s\n  Updated: %s\n' % ('#' * (p * 30 // 100), '.' * (30 - p * 30 // 100), p, d, t, what, time.strftime('%H:%M:%S')))
