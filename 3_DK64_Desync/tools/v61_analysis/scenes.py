#!/usr/bin/env python3
"""scenes.py console_v61.txt ares_v61.txt [ares_v61_b.txt ...]: rdp_timing v61, clocks lost per CPU transfer by scene
(MGC 9 lists, BAR's first scene 8, its second scene 6, DK64 6): console mean, each ares file's mean and difference, rms over the 29."""
import sys, collections, math
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'J' and len(f) >= 7 and f[2] != 'none': d.setdefault(f[1].replace('.bin', ''), {})[f[2]] = float(f[6])
    return d
FIRST = ('bar_s1716', 'bar_i2274', 'bar_s1745', 'bar_s1767', 'bar_2316', 'bar_s1800', 'bar_s1840', 'bar_s1905')
def scene(n): return 'MGC' if n.startswith('mgc') else 'DK64' if n.startswith('dk64') else 'BAR first' if n in FIRST else 'BAR second'
hw = load(sys.argv[1]); ares = [(p, load(p)) for p in sys.argv[2:]]
g = collections.OrderedDict()
for n in hw: g.setdefault(scene(n), []).append(n)
for ld in ('chase', 'chase_gap250', 'chase_gap1000', 'icache', 'rwrite'):
    print('==', ld)
    tot = [[] for _ in ares]
    for s, ns in g.items():
        m = lambda d: sum(d[n][ld] for n in ns) / len(ns)
        print('  %-11s console %5.2f' % (s, m(hw)) + ''.join(' | %5.2f (%+.2f)' % (m(a), m(a) - m(hw)) for _, a in ares))
        for i, (_, a) in enumerate(ares): tot[i] += [a[n][ld] - hw[n][ld] for n in ns]
    print('  rms over the 29: ' + ' | '.join('%.2f' % math.sqrt(sum(x * x for x in v) / len(v)) for v in tot))
