#!/usr/bin/env python3
"""tt107rows.py CONSOLE MODEL: task_timing v107. Clocks a strip or triangle = (row - base) x 4/3 / count, console | model
(base: s_none; d_none for the closed-up rows d_* / dr_*). 1: strips whose top / foot lie between two lines, against the
strip on whole lines (t0b0). 2: strips half a pixel wide at 8 lines. 3: the frame's own triangles kind by kind, their
sum against the whole frame. 4: the same strips and triangles with the list closed up. The last run of every row.
Author: Nekokabu <nekokabu@gmail.com>"""
import sys, collections
N = {'s': 588, 'x': 606, 'y': 164, 'b': 191, 'c': 196}
NR = {'r_x': 588, 'r_x0': 18, 'r_y': 164, 'r_b': 191, 'r_c': 196, 'r_s_x': 588, 'r_s_b': 191, 'r_s_c': 196}
def load(fn):
    r = collections.OrderedDict()
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: r.setdefault(f[2], []).append(int(f[6]))
    return r
c, m = load(sys.argv[1]), load(sys.argv[2])
def per(r, row, n, base='s_none'): return (r[row][-1] - r[base][-1]) * 4 / 3 / n
for k in ('q_off_frozen', 's_none', 'd_none'):
    if k in c and k in m: print('%-13s console %s | model %s  (%+.2f%%)' % (k, '/'.join(map(str, c[k])), '/'.join(map(str, m[k])), 100 * (m[k][-1] / c[k][-1] - 1)))
print('\n1. strips of 8 lines, top t / foot b quarter lines below a whole line: clocks a strip at t0b0, then the difference from it; console | model')
for k in 'sxcyb':
    for w in (1, 4):
        if 'f_%s_w%d_t0b0' % (k, w) not in c: continue
        a, b = (per(r, 'f_%s_w%d_t0b0' % (k, w), N[k]) for r in (c, m)); o = '   %s w%d  t0b0 %6.1f|%6.1f ' % (k, w, a, b)
        for tb in ('t1b0', 't2b0', 't3b0', 't0b1', 't0b2', 't0b3', 't2b2'):
            row = 'f_%s_w%d_%s' % (k, w, tb)
            if row in c: o += '  %s %+6.1f|%+6.1f' % (tb, per(c, row, N[k]) - a, per(m, row, N[k]) - b)
        print(o)
print('\n2. strips half a pixel wide, 8 lines (p0 holds a pixel position, p2 none): clocks a strip, console | model')
for k in 'sxc':
    print('   %s  ' % k + '  '.join('p%d %6.1f|%6.1f' % (p, per(c, 'u_%s_h08_w4_p%d' % (k, p), N[k]), per(m, 'u_%s_h08_w4_p%d' % (k, p), N[k])) for p in (0, 2)))
if 'u_s_h30_w8_p4' in c: print('   s one pixel wide, half a pixel off, 30 lines: %6.1f|%6.1f a strip' % (per(c, 'u_s_h30_w8_p4', 588), per(m, 'u_s_h30_w8_p4', 588)))
print('\n3. the frame\'s own triangles, one kind alone: clocks a triangle console | model (model - console); the same with the list closed up')
tc = tm = 0.0
for row, n in NR.items():
    a, b = per(c, row, n), per(m, row, n); o = '   %-6s n %3d  %8.1f|%8.1f (%+5.1f%%)' % (row, n, a, b, 100 * (b / a - 1))
    if not row.startswith('r_s'): tc += a * n; tm += b * n
    d = 'd' + row
    if d in c: a2, b2 = per(c, d, n, 'd_none'), per(m, d, n, 'd_none'); o += '   closed up %8.1f|%8.1f (%+5.1f%%)  closed up - spread %+6.1f|%+6.1f' % (a2, b2, 100 * (b2 / a2 - 1), a2 - a, b2 - b)
    print(o)
wc, wm = ((r['q_off_frozen'][-1] - r['s_none'][-1]) * 4 / 3 for r in (c, m))
print('   sum of the kinds %9.0f|%9.0f   the whole frame - s_none %9.0f|%9.0f   whole - sum %+8.0f|%+8.0f clocks (1157 triangles)' % (tc, tm, wc, wm, wc - tc, wm - tm))
print('\n4. strips with the list closed up (base d_none) against the same strips spread out (base s_none): clocks a strip, console | model')
for d, f, k in (('d_s_w1', 'f_s_w1_t0b0', 's'), ('d_s_w4', 'f_s_w4_t0b0', 's'), ('d_s_h30_w4', 'v_s_h30_w04', 's'), ('d_x_w4', 'f_x_w4_t0b0', 'x'), ('d_y_w4', 'f_y_w4_t0b0', 'y'), ('d_b_w4', 'f_b_w4_t0b0', 'b'), ('d_c_w4', 'f_c_w4_t0b0', 'c')):
    if d in c and f in c:
        a, b, a2, b2 = per(c, f, N[k]), per(m, f, N[k]), per(c, d, N[k], 'd_none'), per(m, d, N[k], 'd_none')
        print('   %-11s spread %7.1f|%7.1f  closed up %7.1f|%7.1f  closed up - spread %+6.1f|%+6.1f' % (d, a, b, a2, b2, a2 - a, b2 - b))
