#!/usr/bin/env python3
"""task_timing v43: the RSP alone with the microcode's output transfer changed (RSP cycles; smallest of the runs).
usage: compare.py console.txt [ares_reference.txt]"""
import sys
WRITES = {'bar_s1716': 185, 'bar_s1727': 181, 'bar_s1745': 243, 'bar_s1767': 473, 'bar_s1772': 484, 'bar_s1905': 218}   # output writes of the task (v39's F lines)
def load(p):
    t = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2].replace('game_own+ai_l44', '') or '(none)'), []).append((int(f[5]) * 4 / 3, int(f[6]) * 4 / 3))
    return t
sets = [load(p) for p in sys.argv[1:3]]
for name in WRITES:
    base = [min(x[0] for x in t[(name, '(none)')]) for t in sets]
    print('%s (%d output writes): RSP alone %s' % (name, WRITES[name], ' | '.join('%.0f' % b for b in base) + (' (ares %+.2f%%)' % ((base[1] / base[0] - 1) * 100) if len(base) > 1 else '')))
    for var in ('_nowrite', '_tinywrite', '_waitwrite'):
        if (name, var) not in sets[0]: continue
        v = [min(x[0] for x in t[(name, var)]) for t in sets]; d = [(a - b) / WRITES[name] for a, b in zip(v, base)]
        rd = [min(x[1] for x in t[(name, var)]) / min(x[1] for x in t[(name, '(none)')]) for t in sets]
        print('   %-11s %s; less the unchanged run, per output write: %s%s; RDP alone / unchanged %s' % (var, ' | '.join('%.0f' % a for a in v), ' | '.join('%+.2f' % x for x in d),
              ' (console - ares %+.2f)' % (d[0] - d[1]) if len(d) > 1 else '', ' | '.join('%.4f' % x for x in rd)))
