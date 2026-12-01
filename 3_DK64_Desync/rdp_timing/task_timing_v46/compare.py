#!/usr/bin/env python3
"""task_timing v46: the RDP alone piece by piece (VI off), the whole lists with the VI off, the task with a 1 MiB FIFO.
usage: compare.py console.txt [ares_reference.txt] [-v]     (-v: every piece; default: summary and the 12 largest differences per task)
T rows in VI (781250 COP0 ticks), smallest of the runs. S rows: per piece the mean of the runs minus the Sync_Full alone,
in RDP clocks (ticks x 4/3), and minus (sum of the pieces - whole list) / pieces, so that the pieces add up to the whole
list of the same side; pieces as cut in segs.txt (offset range, model clocks, commands)."""
import sys
VI = 781250.0
args = [a for a in sys.argv[1:] if a != '-v']; verbose = '-v' in sys.argv
def load(p):
    t, s = {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2], f[3]), []).append((int(f[5]), int(f[6])))
        if f[0] == 'S': s.setdefault(f[1], []).append(([tuple(int(x) for x in e.split(':')) for e in f[7:]], int(f[6])))
    return t, s
segs = {}
try:
    for l in open(__file__.rsplit('/', 1)[0] + '/segs.txt' if '/' in __file__ else 'segs.txt'):
        f = l.split('\t'); segs.setdefault(f[0], []).append((int(f[2]), int(f[3]), float(f[4]), int(f[5])))
except OSError: pass
sets = [load(p) for p in args[:2]]
def pct(v): return ' (%+.2f%%)' % ((v[1] / v[0] - 1) * 100) if len(v) > 1 else ''
def row(label, v): return '%s %s%s' % (label, ' | '.join('%.4f' % (x / VI) for x in v), pct(v))
print('console | ares (ares - console)')
names = []
for k in sets[0][0]:
    if k[0] not in names: names.append(k[0])
for name in names:
    kf, kb = (name, 'vi_off', 'idle+bigfifo+frozen'), (name, 'game_own+ai_l44', 'idle+bigfifo')
    out = []
    have = [t for t, s in sets if kf in t]
    if have: out += [row('VI off: RSP alone', [min(x[0] for x in t[kf]) for t in have]), row('RDP alone', [min(x[1] for x in t[kf]) for t in have])]
    have = [t for t, s in sets if kb in t]
    if have: out += [row('1 MiB FIFO, VI on: RSP done', [min(x[0] for x in t[kb]) for t in have]), row('DP done', [min(x[1] for x in t[kb]) for t in have])]
    print('%-10s %s' % (name, '; '.join(out)))
print()
for name in names:
    S = [s[name] for t, s in sets if name in s]
    if not S: continue
    cols = []      # per set: clocks per piece (mean of the runs, the Sync_Full alone subtracted), run-to-run spread, console TMEM clocks
    for runs in S:
        n = min(len(r[0]) for r in runs)
        base = sum(r[0][0][0] for r in runs) / len(runs)
        clk = [(sum(r[0][k][0] for r in runs) / len(runs) - base) * 4 / 3 for k in range(1, n)]
        spr = [(max(r[0][k][0] for r in runs) - min(r[0][k][0] for r in runs)) * 4 / 3 for k in range(1, n)]
        tm = [runs[0][0][k][1] - runs[0][0][k - 1][1] for k in range(1, n)]
        cols.append((clk, spr, tm, base * 4 / 3, sum(r[1] for r in runs)))
    whole = [min(x[1] for x in t[(name, 'vi_off', 'idle+bigfifo+frozen')]) * 4 / 3 for t, s in sets if (name, 'vi_off', 'idle+bigfifo+frozen') in t and name in s]
    over = []      # what a piece costs beyond its commands (its own Sync_Full, the start): (sum of the pieces - whole list) / pieces, taken off every piece
    for i, c in enumerate(cols):
        o = (sum(c[0]) - whole[i]) / len(c[0]) if i < len(whole) else 0.0
        over.append(o); c[0][:] = [x - o for x in c[0]]
    print('%s: %d pieces; whole list %s clocks%s; a piece beyond its commands %s; Sync_Full alone %s; DPC_CURRENT mismatches %s' % (name, len(cols[0][0]), ' | '.join('%.0f' % w for w in whole), pct(whole),
          ' | '.join('%.1f' % o for o in over), ' | '.join('%.0f' % c[3] for c in cols), ' | '.join(str(c[4]) for c in cols)))
    if len(cols) < 2: continue
    n = min(len(c[0]) for c in cols)
    d = [(cols[1][0][k] - cols[0][0][k], k) for k in range(n)]
    show = range(n) if verbose else sorted(k for _, k in sorted(d, key=lambda x: -abs(x[0]))[:12])
    print('  piece  offsets          cmds   console     ares   ares-console        spread  console TMEM')
    for k in show:
        sg = segs.get(name, [(0, 0, 0, 0)] * n)[k]
        print('  %5d  %6d-%-6d  %5d  %8.0f %8.0f  %+7.0f (%+6.1f%%)  %5.0f  %8d' % (k, sg[0], sg[1], sg[3], cols[0][0][k], cols[1][0][k], d[k][0], d[k][0] / max(cols[0][0][k], 1) * 100, cols[0][1][k], cols[0][2][k]))
