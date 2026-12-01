#!/usr/bin/env python3
"""tt104spans.py CONSOLE MODEL: task_timing v104, the synthetic strips. The time of a span = (row - s_none) x 4/3 /
(strips x lines), in RDP clocks, console and model, for every kind and width; then the per-triangle part from the two
heights (30 and 8 lines) and the sliver row beside the strip of one pixel. Strips per kind: x 606, y 164, b 191, c 196.
The last run of every row is used. Author: Nekokabu <nekokabu@gmail.com>"""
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
print('rows without strips (ticks, runs): console | model')
for k in (('mgc_e7790', 'q_off'), ('mgc_e7790', 'q_off_frozen'), ('mgc_e7790', 's_none'), ('bar_m2810', 'q_off')):
    print('  %-10s %-13s %s | %s  (%+.2f%%)' % (k[0], k[1], '/'.join(map(str, c[k])), '/'.join(map(str, m[k])), 100 * (m[k][-1] / c[k][-1] - 1)))
W = (1, 2, 3, 4, 6, 8, 12)
print('\nclocks a span, 30 lines: console | model | model - console')
for k in 'xybc':
    cc = [(g(c, 's_%s_h30_w%02d' % (k, w)) - g(c, 's_none')) / (N[k] * 30) for w in W]; mm = [(g(m, 's_%s_h30_w%02d' % (k, w)) - g(m, 's_none')) / (N[k] * 30) for w in W]
    print('  %s  ' % k + ' '.join('w%-2d %5.1f|%5.1f|%+5.1f ' % (w, a, b, b - a) for w, a, b in zip(W, cc, mm)))
print('\nper triangle and per span from the two heights (clocks): T(h) = strips x (tri + h x span)')
for k in 'xybc':
    out = []
    for w in (1, 4):
        r = []
        for src in (c, m):
            t30 = (g(src, 's_%s_h30_w%02d' % (k, w)) - g(src, 's_none')) / N[k]; t8 = (g(src, 's_%s_h08_w%02d' % (k, w)) - g(src, 's_none')) / N[k]
            span = (t30 - t8) / 22; tri = t8 - 8 * span; r.append((tri, span))
        out.append('w%d: console tri %+6.1f span %5.2f | model tri %+6.1f span %5.2f' % (w, r[0][0], r[0][1], r[1][0], r[1][1]))
    print('  %s  ' % k + '   '.join(out))
print('\nthe sliver (half a pixel wide, leaning) beside the strip of one pixel, clocks a triangle: console | model')
for k in 'xybc':
    a = [(g(src, 's_%s_h30_sl' % k) - g(src, 's_none')) / N[k] for src in (c, m)]; b = [(g(src, 's_%s_h30_w01' % k) - g(src, 's_none')) / N[k] for src in (c, m)]
    print('  %s  sliver %7.1f | %7.1f   w01 %7.1f | %7.1f   sliver - w01 %+6.1f | %+6.1f' % (k, a[0], a[1], b[0], b[1], a[0] - b[0], a[1] - b[1]))
