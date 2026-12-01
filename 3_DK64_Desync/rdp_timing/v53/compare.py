#!/usr/bin/env python3
"""rdp_timing v53: placement in RDRAM (P / F / V / Q). usage: compare.py <console results> [ares_reference.txt]
Per list: every case as clocks more than the list read from 0x700000 with the VI off (P far), console and ares."""
import sys
def load(p):
    d = {}; order = []; info = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'PI': info[c[1]] = ' '.join(c[2:])
        k = None
        if c[0] == 'P' and len(c) >= 6 and c[4].isdigit(): k = (c[1], 'P', c[2], ''); v = (int(c[4]), 0, 0.0)
        if c[0] == 'F' and len(c) >= 7 and c[5].isdigit(): k = (c[1], 'F', c[2], 'pace ' + c[4]); v = (int(c[5]), 0, 0.0)
        if c[0] == 'F' and len(c) >= 7 and c[5].isdigit() and c[4] != '0': k = (c[1], 'F', c[2], 'paced')
        if c[0] == 'F' and len(c) >= 7 and c[5].isdigit() and c[4] == '0': k = (c[1], 'F', c[2], 'back to back')
        if c[0] == 'Q' and len(c) >= 8 and c[5].isdigit(): k = (c[1], 'Q', c[3], c[2]); v = (int(c[5]), int(c[6]), float(c[7]))
        if c[0] == 'V' and len(c) >= 7 and c[4].isdigit(): k = (c[1], 'V', c[2], 'probe ' + c[6]); v = (int(c[4]), 0, 0.0); k = (c[1], 'V', c[2], '')
        if k:
            d[k] = v
            if k not in order: order.append(k)
    return d, order, info
hw, order, info = load(sys.argv[1]); ar, _, _ = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
last = None
for k in order:
    L = k[0]
    if L != last:
        print('== %s  (%s)' % (L, info.get(L, ''))); last = L
        print('   %-3s %-16s %-22s %10s %10s | %9s %9s' % ('', 'place', 'case', 'console', 'ares', 'con-far', 'ares-far'))
    b = hw.get((L, 'P', 'far(0x700000)', '')); ab = ar.get((L, 'P', 'far(0x700000)', ''))
    h = hw[k]; a = ar.get(k)
    row = '   %-3s %-16s %-22s %10d %10s |' % (k[1], k[2], k[3], h[0], a[0] if a else '-')
    if b and h[0]: row += ' %+9d' % (h[0] - b[0])
    if a and ab and a[0]: row += ' %+9d' % (a[0] - ab[0])
    if k[1] == 'Q' and h[1]:
        qb = hw.get((L, 'P', 'far(0x700000)', ''))
        row += '   per transfer: console %.1f clk (busy %.1f ticks)' % ((h[0] - qb[0]) / h[1], h[2])
        if a and a[1] and ab: row += ', ares %.1f (%.1f)' % ((a[0] - ab[0]) / a[1], a[2])
    print(row)
