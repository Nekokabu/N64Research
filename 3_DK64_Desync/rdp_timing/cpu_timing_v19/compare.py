#!/usr/bin/env python3
"""cpu_timing v19: console result against the model (ares_reference.txt, or a second result file).
usage: compare.py console.txt [model.txt]
Per case: CPU cycles per event beyond the base loop = (ticks - base ticks) * 2 / events, console | model | difference."""
import sys, statistics as st, collections
def load(p):
    t = collections.defaultdict(list); d = {}; order = []
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'C' and len(f) >= 5: t[(f[1], f[2])].append(int(f[4]))
        elif f[0] == 'D' and len(f) >= 6: d[f[1]] = (int(f[2]), int(f[3]), f[4], f[5]); order.append(f[1])
    return t, d, order
def per(t, d, cond, case):
    kind, ev, base, what = d[case]
    if (cond, case) not in t: return None, None, None
    v = st.median(t[(cond, case)]); spread = max(t[(cond, case)]) - min(t[(cond, case)])
    if not base: return v, None, spread
    b = st.median(t[(cond, base)])
    return v, (v - b) * 2.0 / ev, spread
def main():
    h, d, order = load(sys.argv[1]); a = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')[0]
    for cond in ('vi_off', 'vi_pic', 'vi_blank'):
        print('== %s: ticks (median of the runs; spread) and CPU cycles per event beyond the base loop: console | model | console - model' % cond)
        for c in order:
            hv, hp, hs = per(h, d, cond, c); av, ap, _ = per(a, d, cond, c)
            if hv is None: continue
            if hp is None: print('  %-20s %7.0f (%3d) | %7.0f   base loop: %+.2f cycles per round   %s' % (c, hv, hs, av if av else 0, (hv - av) * 2.0 / d[c][1] if av else 0, d[c][3]))
            else: print('  %-20s %7.0f (%3d) | %7.0f   %7.2f | %7.2f | %+6.2f   %s' % (c, hv, hs, av if av else 0, hp, ap if ap is not None else 0, hp - ap if ap is not None else 0, d[c][3]))
if __name__ == '__main__': main()
