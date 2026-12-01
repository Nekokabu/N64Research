#!/usr/bin/env python3
"""task_timing v42: what a DP_END write costs the RSP (RSP cycles per entry).
usage: compare.py console.txt [ares_reference.txt]"""
import sys
def load(p):
    g, t = {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'D': g[tuple(f[1:10])] = (min(int(x) for x in f[11:14]) * 4 / 3 / int(f[10]), f[14], f[15])
        elif f[0] == 'T' and len(f) > 8: t.setdefault(f[1], []).append(int(f[5]) * 4 / 3)
    return g, t
sets = [load(p) for p in sys.argv[1:3]]
print('RSP cycles per entry%s; "new - same" = the row less the row that writes the same DP_END every time' % (': console | ares' if len(sets) > 1 else ''))
for k, v in sets[0][0].items():
    vals = [g[k][0] if k in g else None for g, _ in sets]
    same = k[:8] + ('0',)
    diff = [g[k][0] - g[same][0] if k in g and same in g and k[7] == 'dp_end' and k[8] != '0' else None for g, _ in sets]
    print('   %-6s %-7s %-5s %4s B %-6s delay %2s %-4s %-6s +%-4s  %s%s   DP_STATUS %s END %s' % (k + (' | '.join('%7.2f' % x for x in vals if x is not None),
          '   new - same: ' + ' | '.join('%+6.2f' % x for x in diff if x is not None) if diff[0] is not None else '', v[1], v[2])))
for name in sets[0][1]:
    r = [min(t[name]) for _, t in sets if name in t]
    print('   %s RSP alone %s' % (name, ' | '.join('%.0f' % x for x in r) + (' (%+.2f%%)' % ((r[1] / r[0] - 1) * 100) if len(r) > 1 else '')))
