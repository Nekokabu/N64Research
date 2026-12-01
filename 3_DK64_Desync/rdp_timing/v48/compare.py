#!/usr/bin/env python3
"""rdp_timing v48: cut spans by major-edge side, gap, slope, both sides. usage: compare.py <console results>
Columns: clk/span on the console, ares v13 (nothing charged outside the scissor), and the provisional model of v47
(pixels cut on the major-edge side at the pipeline rate, the far side free)."""
import sys
def load(p):
    d = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'D' and len(f) >= 11: d[(f[1], f[2])] = float(f[10])
    return d
hw = load(sys.argv[1]); a = load('ares_reference.txt'); m = load('ares_clipmodel.txt')
print('%-10s %-24s %9s %9s %9s %9s' % ('case', 'geometry', 'console', 'ares v13', 'model', 'hw-model'))
for k in hw:
    print('%-10s %-24s %9.2f %9.2f %9.2f %+9.2f' % (k[0], k[1], hw[k], a.get(k, 0), m.get(k, 0), hw[k] - m.get(k, 0)))
