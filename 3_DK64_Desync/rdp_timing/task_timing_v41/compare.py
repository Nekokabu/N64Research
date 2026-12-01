#!/usr/bin/env python3
"""task_timing v41: what one SP DMA transfer costs the RSP (RSP cycles; row - the skip row with the same path).
usage: compare.py console.txt [ares_reference.txt]"""
import sys
def load(p):
    g, t = {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'K': g[(f[1], f[2], int(f[3]), f[4], int(f[5]), int(f[6]), f[7], f[8], f[9])] = min(int(x) for x in f[11:14]) * 4 / 3 / int(f[10])
        elif f[0] == 'T' and len(f) > 8: t.setdefault(f[1], []).append(int(f[5]) * 4 / 3)
    return g, t
sets = [load(p) for p in sys.argv[1:3]]
def cost(g, k):
    ref = g.get((k[0], 'skip', 8, k[3], k[4], k[5], 'same', k[7], k[8]))
    return g[k] - ref if k in g and ref is not None else None
print('RSP cycles per transfer (the row - the same path without the transfer)%s' % (': console | ares' if len(sets) > 1 else ''))
for k in sets[0][0]:
    if k[1] == 'skip': continue
    c = [cost(g, k) for g, _ in sets]
    if c[0] is None: continue
    print('   %-6s %-10s %4d B  %-6s nops %2d delay %2d %-4s work %-14s at %s  %s' % (k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7], k[8], ' | '.join('%7.2f' % x if x is not None else '   -   ' for x in c) + ('   (%+.2f)' % (c[1] - c[0]) if len(c) > 1 and c[1] is not None else '')))
print('skip rows, RSP cycles per entry%s:' % (' (console / ares)' if len(sets) > 1 else ''))
for k, v in sets[0][0].items():
    if k[1] == 'skip': print('   %-6s %-6s delay %2d work %-14s at %s  %7.2f' % (k[0], k[3], k[5], k[7], k[8], v) + (' / %7.2f' % sets[1][0][k] if len(sets) > 1 and k in sets[1][0] else ''))
for name in sets[0][1]:
    r = [min(t[name]) for _, t in sets if name in t]
    print('   %s RSP alone %s' % (name, ' | '.join('%.0f' % x for x in r) + (' (%+.2f%%)' % ((r[1] / r[0] - 1) * 100) if len(r) > 1 else '')))
