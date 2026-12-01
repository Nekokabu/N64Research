#!/usr/bin/env python3
"""tt106tri.py CONSOLE MODEL: task_timing v106, strips and small triangles in the mode of MGC 2011's part 3 (kind s:
blended, no texture, no depth) and triangles in kinds y (blended, textured) and x (write-only). Clocks a strip or
triangle = (row - s_none) x 4/3 / count, console | model; counts: s 588, y 164, x 606. The last run of every row.
Author: Nekokabu <nekokabu@gmail.com>"""
import sys, collections
N = {'s': 588, 'y': 164, 'x': 606}
def load(fn):
    r = collections.OrderedDict()
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: r.setdefault(f[2], []).append(int(f[6]))
    return r
c, m = load(sys.argv[1]), load(sys.argv[2])
for k in ('q_off_frozen', 's_none'):
    print('%-13s console %s | model %s  (%+.2f%%)' % (k, '/'.join(map(str, c[k])), '/'.join(map(str, m[k])), 100 * (m[k][-1] / c[k][-1] - 1)))
print('\n%-20s %9s %9s %7s   %s' % ('row', 'console', 'model', 'diff', 'clocks a strip / triangle (run 0 - run 1 of the console in clocks each)'))
for row in c:
    if row in ('q_off_frozen', 's_none'): continue
    n = N[row.split('_')[1]]
    a, b = ((r[row][-1] - r['s_none'][-1]) * 4 / 3 / n for r in (c, m))
    print('%-20s %9.1f %9.1f %+6.1f%%   %+.2f' % (row, a, b, 100 * (b / a - 1), (c[row][0] - c[row][-1]) * 4 / 3 / n))
print('\nkind s, upright strips of 30 lines: clocks a span, console | model')
for w in (1, 2, 3, 4, 6, 8, 12):
    a, b = ((r['v_s_h30_w%02d' % w][-1] - r['s_none'][-1]) * 4 / 3 / (588 * 30) for r in (c, m))
    print('   w%-2d %6.2f | %6.2f' % (w, a, b))
print('\nkind s, two heights (30 and 8 lines): clocks a line and the rest a strip, console | model')
for w in (1, 4, 8):
    o = []
    for r in (c, m):
        h30, h8 = ((r['v_s_h%02d_w%02d' % (h, w)][-1] - r['s_none'][-1]) * 4 / 3 / 588 for h in (30, 8))
        o.append('%6.2f a line, %+7.1f' % ((h30 - h8) / 22, h8 - 8 * (h30 - h8) / 22))
    print('   w%-2d ' % w + ' | '.join(o))
