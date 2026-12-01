#!/usr/bin/env python3
"""task_timing v44: what a transfer running beside the RSP's work costs that work (RSP cycles per transfer).
usage: compare.py console.txt [ares_reference.txt]"""
import sys
def load(p):
    g, t = {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'W': g[(f[6], f[2], int(f[3]))] = min(int(x) for x in f[8:11]) * 4 / 3 / int(f[7])
        elif f[0] == 'T' and len(f) > 8: t.setdefault(f[1], []).append(int(f[5]) * 4 / 3)
    return g, t
sets = [load(p) for p in sys.argv[1:3]]
cols = [('write', 352), ('write', 1000), ('read', 352), ('read', 1000)]
print('RSP cycles: one entry without a transfer (41 iterations of the work), then what a transfer adds (row - skip)%s' % ('; console | ares' if len(sets) > 1 else ''))
print('   %-9s %-19s %s' % ('work', 'entry', '   '.join('%-17s' % ('%s %d B' % c) for c in cols)))
for k in sets[0][0]:
    if k[1] != 'skip': continue
    w = k[0]
    print('   %-9s %-19s %s' % (w, ' | '.join('%7.2f' % g[k] for g, _ in sets if k in g), '   '.join('%-17s' % ' | '.join('%6.2f' % (g[(w, c[0], c[1])] - g[k]) for g, _ in sets if (w, c[0], c[1]) in g) for c in cols)))
for name in sets[0][1]:
    r = [min(t[name]) for _, t in sets if name in t]
    print('   %s RSP alone %s' % (name, ' | '.join('%.0f' % x for x in r) + (' (%+.2f%%)' % ((r[1] / r[0] - 1) * 100) if len(r) > 1 else '')))
