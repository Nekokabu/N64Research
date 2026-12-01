#!/usr/bin/env python3
"""cpu_timing v22: console result against the model (ares_reference.txt, or a second result file).
usage: compare.py console.txt [model.txt]
C cases: CPU cycles per round of the body beyond four nops = (ticks - base ticks) * 2 / 256, console | model | difference.
X cases: median ticks, console | model, and the round trip (case - its base) in CPU cycles."""
import sys, statistics as st, collections
def load(p):
    t = collections.defaultdict(list); x = collections.defaultdict(list); d = {}; order = []
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'C' and len(f) >= 5: t[f[2]].append(int(f[4]))
        elif f[0] == 'X' and len(f) >= 4: x[f[1]].append(int(f[3]))
        elif f[0] == 'D' and len(f) >= 6: d[f[1]] = (int(f[3]), f[4], f[5]); order.append(f[1])
    return t, x, d, order
def main():
    h, hx, d, order = load(sys.argv[1]); a, ax, _, _ = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
    print('== cycles per round beyond the base loop: console | model | console - model   (ticks: console (spread) | model)')
    for c in order:
        if c not in h: continue
        ev, base, what = d[c]; hv = st.median(h[c]); av = st.median(a[c]) if c in a else float('nan')
        if not base: print('  %-16s base loop %5.0f (%d) | %5.0f   %s' % (c, hv, max(h[c]) - min(h[c]), av, what)); continue
        hp = (hv - st.median(h[base])) * 2.0 / ev; ap = (av - st.median(a[base])) * 2.0 / ev if c in a else float('nan')
        print('  %-16s %6.2f | %6.2f | %+5.2f %s  (%5.0f (%d) | %5.0f)   %s' % (c, hp, ap, hp - ap, '<<' if abs(hp - ap) >= 0.4 else '  ', hv, max(h[c]) - min(h[c]), av, what))
    print('== SP DMA started by the CPU (ticks, median; min - max): console | model')
    for c in hx:
        av = ax.get(c, [0])
        print('  %-14s %6.0f (%d - %d) | %6.0f (%d - %d)' % (c, st.median(hx[c]), min(hx[c]), max(hx[c]), st.median(av), min(av), max(av)))
if __name__ == '__main__': main()
