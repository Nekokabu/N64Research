#!/usr/bin/env python3
"""rdp_timing v56: SP DMA and CPU bus traffic beside the lists with the VI on (E). usage: compare.py <console results> [ares_reference.txt]
RDP clocks lost per operation with the VI off and in the title's mode, and their ratio; console (ares). Rows measured with the VI not running are marked."""
import sys
def load(p):
    d = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'E' and len(c) >= 12 and c[7].isdigit(): d[(c[1].replace('.bin', ''), c[2], c[3], c[4], c[5])] = (int(c[7]), int(c[8]), int(c[10]), int(c[11]))
    return d
h = load(sys.argv[1]); a = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
lists = []; conds = []
for k in h:
    if k[0] not in lists: lists.append(k[0])
    if k[2] != 'none' and k[2:] not in conds: conds.append(k[2:])
def per(d, L, vi, c):
    k = (L, vi) + c; b = (L, vi, 'none', 'none', '-')
    return (d[k][0] - d[b][0]) / d[k][1] if k in d and b in d and d[k][1] else None
f = lambda x: '%6.1f' % x if x is not None else '    - '
for L in lists:
    b0 = h.get((L, 'vi_off', 'none', 'none', '-')); b1 = h.get((L, 'game', 'none', 'none', '-'))
    dead = b1 and b1[3] == 0
    print('== %s: list VI on / off %.4f, VI probe off %d on %d, vi_start attempts %d%s' % (L, b1[0] / b0[0] if b0 and b1 else 0, b0[2] if b0 else 0, b1[2] if b1 else 0, b1[3] if b1 else -1, '  ** VI NOT RUNNING: game rows invalid **' if dead else ''))
    print('   %-4s %-20s %-18s | VI off: console (ares) | game VI: console (ares) | game / off: console (ares)' % ('', 'condition', 'DMA megabyte'))
    for c in conds:
        x0, x1, y0, y1 = per(h, L, 'vi_off', c), per(h, L, 'game', c), per(a, L, 'vi_off', c), per(a, L, 'game', c)
        print('   %-4s %-20s %-18s | %s (%s)        | %s (%s)          | x%.2f (x%.2f)' % (c[0], c[1], c[2], f(x0), f(y0), f(x1), f(y1), x1 / x0 if x0 and x1 else 0, y1 / y0 if y0 and y1 else 0))
