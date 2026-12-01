#!/usr/bin/env python3
"""rdp_timing v51 (as v46): game lists replayed with one chunk of consecutive triangles kept. usage: compare.py <console results> [ares_reference.txt]
Per chunk: clocks above the tri_none variant (the chunk's triangles alone), console and ares, their ratio and difference."""
import sys
def load(p):
    d = {}; t = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'X' and len(f) >= 6 and f[4].isdigit(): d[(f[1], f[2])] = int(f[4])
        if f[0] == 'XT': t[f[1]] = (int(f[2]), int(f[3]))
    return d, t
hw, tt = load(sys.argv[1]); ar, _ = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
for L in tt:
    if (L, 'full') not in hw: continue
    n, size = tt[L]
    hn, an = hw[(L, 'tri_none')], ar[(L, 'tri_none')]
    print('== %s: %d triangles, %d per chunk | full console %d ares %d (%.3f) | tri_none %d / %d (%.3f)' % (L, n, size, hw[(L, 'full')], ar[(L, 'full')], hw[(L, 'full')] / ar[(L, 'full')], hn, an, hn / an))
    sh = sa = 0
    for c in range(12):
        k = (L, 'chunk%02d' % c)
        if k not in hw or k not in ar: continue
        h, a = hw[k] - hn, ar[k] - an; sh += h; sa += a
        print('   chunk%02d  console %8d  ares %8d  ratio %.3f  diff %+7d  (%+.1f clk/triangle)' % (c, h, a, h / a if a > 0 else 0, h - a, (h - a) / size))
    print('   sum       console %8d  ares %8d  ratio %.3f  (full - tri_none: console %d ares %d)' % (sh, sa, sh / sa if sa else 0, hw[(L, 'full')] - hn, ar[(L, 'full')] - an))
