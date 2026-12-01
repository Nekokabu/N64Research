#!/usr/bin/env python3
"""tt107strips.py CONSOLE MODEL...: task_timing v107, the strips and triangles of v104 to v106 again (waiting without a
pause). Clocks a strip or triangle = (row - s_none) x 4/3 / count, console and every model (model - console); then,
from the strips of 8 and 30 rows, the clocks a row and the clocks a strip beyond its rows. The last run of every row.
Author: Nekokabu <nekokabu@gmail.com>"""
import sys, collections
N = {'s': 588, 'x': 606, 'y': 164, 'b': 191, 'c': 196}
def load(fn):
    r = collections.OrderedDict()
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: r.setdefault(f[2], []).append(int(f[6]))
    return r
c = load(sys.argv[1]); ms = [load(x) for x in sys.argv[2:]]
per = lambda r, row, n: (r[row][-1] - r['s_none'][-1]) * 4 / 3 / n
for row in c:
    if row[:2] not in ('v_', 'u_', 't_'): continue
    n = N[row.split('_')[1]]; a = per(c, row, n)
    print('%-20s %8.1f ' % (row, a) + ' '.join('%8.1f (%+6.1f, %+5.1f%%)' % (per(m, row, n), per(m, row, n) - a, 100 * (per(m, row, n) / a - 1)) for m in ms) + '   runs %+.1f' % ((c[row][0] - c[row][-1]) * 4 / 3 / n))
print('\ntwo heights: clocks a line and the rest a strip: console | ' + ' | '.join(sys.argv[2:]).replace(sys.argv[2].rsplit('/',1)[0] + '/', ''))
for k, ws in (('s', (1, 4, 8)), ('x', (1, 4, 8)), ('y', (1, 4, 8)), ('b', (1, 4, 8)), ('c', (1, 4, 8))):
    for w in ws:
        h8 = 'v_%s_h08_w%02d' % (k, w) if 'v_%s_h08_w%02d' % (k, w) in c else 'f_%s_w%d_t0b0' % (k, w); h30 = 'v_%s_h30_w%02d' % (k, w)
        if h8 not in c or h30 not in c: continue
        o = []
        for r in [c] + ms:
            a, b = per(r, h30, N[k]), per(r, h8, N[k]); o.append('%6.2f %+7.1f' % ((a - b) / 22, b - 8 * (a - b) / 22))
        print('   %s w%-2d ' % (k, w) + ' | '.join(o))
for k in 'sxc':
    o = []
    for p in (0, 2):
        for r in [c] + ms:
            a, b = per(r, 'u_%s_w4_p%d' % (k, p), N[k]), per(r, 'u_%s_h08_w4_p%d' % (k, p), N[k]); o.append('%6.2f %+7.1f' % ((a - b) / 22, b - 8 * (a - b) / 22))
    print('   %s half a pixel: p0 ' % k + ' | '.join(o[:len(ms) + 1]) + '   p2 ' + ' | '.join(o[len(ms) + 1:]))
