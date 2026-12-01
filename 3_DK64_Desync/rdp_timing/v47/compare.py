#!/usr/bin/env python3
"""rdp_timing v47: spans cut by the scissor in X. usage: compare.py <console results> [ares_reference.txt]
Per case / visible width / side / cut: clk per span console and ares (ares v13 charges nothing for the cut pixels), the console's excess over ares
relative to the uncut case, and that per cut pixel."""
import sys
def load(p):
    d = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'C' and len(f) >= 11: d[(f[1], int(f[2]), f[3], int(f[4]))] = float(f[8])
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
print('%-10s %4s %-9s %4s %9s %9s %9s %9s' % ('case', 'vis', 'side', 'cut', 'hw clk/sp', 'ares', 'excess', 'per cut px'))
for k in hw:
    if k not in ar: continue
    b = (k[0], k[1], 'none', 0)
    ex = (hw[k] - ar[k]) - (hw[b] - ar[b])
    print('%-10s %4d %-9s %4d %9.2f %9.2f %+9.2f %9.4f' % (k[0], k[1], k[2], k[3], hw[k], ar[k], ex, ex / k[3] if k[3] else 0))
