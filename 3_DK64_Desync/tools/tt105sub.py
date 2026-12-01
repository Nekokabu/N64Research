#!/usr/bin/env python3
"""tt105sub.py CONSOLE MODEL: task_timing v105, strips narrower than a pixel. Clocks a span = (row - s_none) x 4/3 /
(strips x 30) for the upright strips by width and position (eighths of a pixel), console and model; the leaning strips
in clocks a triangle. Strips per kind: x 606, y 164, b 191, c 196. The last run of every row.
Author: Nekokabu <nekokabu@gmail.com>"""
import sys, collections
N = {'x': 606, 'y': 164, 'b': 191, 'c': 196}
def load(fn):
    r = collections.OrderedDict()
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: r.setdefault((f[1], f[2]), []).append(int(f[6]))
    return r
c, m = load(sys.argv[1]), load(sys.argv[2])
g = lambda r, row: r[('mgc_e7790', row)][-1] * 4 / 3
for k in (('mgc_e7790', 'q_off_frozen'), ('mgc_e7790', 's_none')):
    print('%-10s %-13s console %s | model %s  (%+.2f%%)' % (k[0], k[1], '/'.join(map(str, c[k])), '/'.join(map(str, m[k])), 100 * (m[k][-1] / c[k][-1] - 1)))
for k in 'xc':
    print('\nkind %s, upright, clocks a span; rows = width in eighths, columns = left edge 0..7 eighths right of a whole pixel (model: %.1f everywhere)' % (k, (g(m, 'v_%s_w8_p0' % k) - g(m, 's_none')) / (N[k] * 30)))
    for w8 in (2, 4, 6, 8):
        print('   w%-2d ' % w8 + ' '.join('%6.1f' % ((g(c, 'v_%s_w%d_p%d' % (k, w8, p)) - g(c, 's_none')) / (N[k] * 30)) for p in range(8)))
    print('   w12 ' + ' '.join('p%d %6.1f (model %.1f)' % (p, (g(c, 'v_%s_w12_p%d' % (k, p)) - g(c, 's_none')) / (N[k] * 30), (g(m, 'v_%s_w12_p%d' % (k, p)) - g(m, 's_none')) / (N[k] * 30)) for p in (0, 4)))
print('\nleaning strips, clocks a triangle: console | model, by width in eighths')
for k in 'xybc':
    print('   %s  ' % k + '  '.join('w%-2d %7.1f|%7.1f' % (w, (g(c, 'l_%s_w%d' % (k, w)) - g(c, 's_none')) / N[k], (g(m, 'l_%s_w%d' % (k, w)) - g(m, 's_none')) / N[k]) for w in (2, 4, 6, 8, 16)) + '   h8 w8: %6.1f|%6.1f' % ((g(c, 'v_%s_w8_p0_h08' % k) - g(c, 's_none')) / N[k], (g(m, 'v_%s_w8_p0_h08' % k) - g(m, 's_none')) / N[k]))
