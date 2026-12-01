#!/usr/bin/env python3
"""rdp_timing v55: SP DMA beside the lists by the megabyte of its RDRAM side and with the VI on (D).
usage: compare.py <console results> [ares_reference.txt]
RDP clocks lost per transfer, console (ares): far / colour megabyte / depth megabyte, VI off and in the title's mode, and game / VI off."""
import sys
def load(p):
    d = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'D' and len(c) >= 9 and c[6].isdigit(): d[(c[1].replace('.bin', ''), c[2], c[3], c[4])] = (int(c[6]), int(c[7]), int(c[9]) if len(c) > 9 and c[9].isdigit() else 0)
    return d
h = load(sys.argv[1]); a = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
lists = []; conds = []
for k in h:
    if k[0] not in lists: lists.append(k[0])
    if k[2] != 'none' and k[2] not in conds: conds.append(k[2])
places = ['far(0x7D0000)', 'color_mib', 'depth_mib']
def per(d, L, vi, c, pl):
    k = (L, vi, c, pl); b = (L, vi, 'none', '-')
    return (d[k][0] - d[b][0]) / d[k][1] if k in d and b in d and d[k][1] else None
f = lambda x: '%6.1f' % x if x is not None else '    - '
for L in lists:
    b0 = h.get((L, 'vi_off', 'none', '-')); b1 = h.get((L, 'game', 'none', '-'))
    print('== %s: list VI on / off %.4f, VI probe off %d on %d' % (L, b1[0] / b0[0] if b0 and b1 else 0, b0[2] if b0 else 0, b1[2] if b1 else 0))
    print('   %-20s | VI off: far / colour / depth, console (ares)        | game VI: far / colour / depth, console (ares)       | game / off at far: console (ares)' % 'condition')
    for c in conds:
        row = '   %-20s |' % c
        for vi in ('vi_off', 'game'):
            row += ' ' + ' /'.join(f(per(h, L, vi, c, pl)) for pl in places) + '  (' + ' /'.join(f(per(a, L, vi, c, pl)) for pl in places) + ') |'
        x0, x1 = per(h, L, 'vi_off', c, places[0]), per(h, L, 'game', c, places[0]); y0, y1 = per(a, L, 'vi_off', c, places[0]), per(a, L, 'game', c, places[0])
        row += ' x%.2f (x%.2f)' % (x1 / x0 if x0 and x1 else 0, y1 / y0 if y0 and y1 else 0)
        print(row)
