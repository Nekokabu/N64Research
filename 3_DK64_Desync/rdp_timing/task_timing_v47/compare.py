#!/usr/bin/env python3
"""task_timing v47: the RDP alone piece by piece (VI off), by two methods, and the task with a 1 MiB FIFO.
usage: compare.py console.txt [ares_reference.txt] [-v]     (-v: every piece; default: summary and the 12 largest differences per task)
T rows in VI (781250 COP0 ticks), smallest of the runs.
S (each piece ends in a Sync_Full; ticks x 4/3) and Q (DPC_END steps; the increase of DPC_BUFBUSY): RDP clocks per piece, mean
of the runs, minus (sum of the pieces - whole list) / pieces so that the pieces of a method add up to the whole list of the
same side. Pieces as cut in segs.txt (offset range, model clocks, commands)."""
import sys, os
VI = 781250.0
args = [a for a in sys.argv[1:] if a != '-v']; verbose = '-v' in sys.argv
def load(p):
    t, s, q = {}, {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2], f[3]), []).append((int(f[5]), int(f[6])))
        if f[0] == 'S': s.setdefault(f[1], []).append((int(f[4]), [tuple(int(x, 16 if i == 5 else 10) for i, x in enumerate(e.split(':'))) for e in f[7:]]))
        if f[0] == 'Q': q.setdefault(f[1], []).append((int(f[4]), [tuple(int(x, 16 if i == 6 else 10) for i, x in enumerate(e.split(':'))) for e in f[6:-1]], f[-1]))
    return t, s, q
segs = {}
try:
    for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'segs.txt')):
        f = l.split('\t'); segs.setdefault(f[0], []).append((int(f[2]), int(f[3]), float(f[4]), int(f[5])))
except OSError: pass
sets = [load(p) for p in args[:2]]
def pct(v): return ' (%+.2f%%)' % ((v[1] / v[0] - 1) * 100) if len(v) > 1 else ''
def row(label, v): return '%s %s%s' % (label, ' | '.join('%.4f' % (x / VI) for x in v), pct(v))
print('console | ares (ares - console)')
names = []
for k in sets[0][0]:
    if k[0] not in names: names.append(k[0])
KF = lambda n: (n, 'vi_off', 'idle+bigfifo+frozen')
for name in names:
    kb = (name, 'game_own+ai_l44', 'idle+bigfifo'); out = []
    have = [t for t, s, q in sets if KF(name) in t]
    if have: out += [row('VI off: RSP alone', [min(x[0] for x in t[KF(name)]) for t in have]), row('RDP alone', [min(x[1] for x in t[KF(name)]) for t in have])]
    have = [t for t, s, q in sets if kb in t]
    if have: out += [row('1 MiB FIFO, VI on: RSP done', [min(x[0] for x in t[kb]) for t in have]), row('DP done', [min(x[1] for x in t[kb]) for t in have])]
    print('%-10s %s' % (name, '; '.join(out)))
def pieces_s(runs):      # -> clocks per piece, spread, TMEM clocks, notes
    runs = [r for r in runs if len(r[1]) == r[0] + 1]
    if not runs: return None
    n = runs[0][0]; note = []
    clk = [sum(r[1][k][0] for r in runs) / len(runs) * 4 / 3 for k in range(1, n + 1)]
    spr = [(max(r[1][k][0] for r in runs) - min(r[1][k][0] for r in runs)) * 4 / 3 for k in range(1, n + 1)]
    tm = [runs[0][1][k][1] - runs[0][1][k - 1][1] for k in range(1, n + 1)]
    fl = [e[5] for r in runs for e in r[1]]; re = sorted(e[4] for r in runs for e in r[1] if e[4])
    note.append('Sync_Full alone %.0f' % (sum(r[1][0][0] for r in runs) / len(runs) * 4 / 3))
    note.append('entries %d: still set after the clear %d, set after DPC_START %d, DPC_CURRENT not at the end %d, cleared early %d / later %d, again within 200 us %d%s' % (len(fl), sum(f & 1 for f in fl), sum(f >> 1 & 1 for f in fl),
                sum(f >> 2 & 1 for f in fl), sum(f >> 4 & 15 for f in fl), sum(f >> 12 & 15 for f in fl), sum(1 for f in fl if f >> 8 & 15), ' (median %d ticks after the end)' % re[len(re) // 2] if re else ''))
    return clk, spr, tm, note
def pieces_q(runs):
    n = len(runs[0][1]); note = []
    fl = [e[6] for r in runs for e in r[1]]
    idle = sum(r[1][k + 1][0] - r[1][k][1] for r in runs for k in range(n - 1)) / len(runs)
    use = 0 if all(f & 1 for f in fl) else 2 if all(f & 2 for f in fl) else 0
    clk = [sum(r[1][k][use + 1] - r[1][k][use] for r in runs) / len(runs) for k in range(n)]
    spr = [max(r[1][k][use + 1] - r[1][k][use] for r in runs) - min(r[1][k][use + 1] - r[1][k][use] for r in runs) for k in range(n)]
    tm = [runs[0][1][k][4] - (runs[0][1][k - 1][4] if k else 0) for k in range(n)]
    note.append('pieces %d: BUFBUSY stood still %d, PIPEBUSY stood still %d, DPC_CURRENT at the end %d, re-checks %d; BUFBUSY counted between the pieces %.0f; using %s; DP interrupt at the end %s' % (len(fl), sum(f & 1 for f in fl),
                sum(f >> 1 & 1 for f in fl), sum(f >> 2 & 1 for f in fl), sum(e[5] for r in runs for e in r[1]), idle, 'PIPEBUSY' if use else 'BUFBUSY', '/'.join(r[2] for r in runs)))
    return clk, spr, tm, note
print()
for name in names:
    cols, labels = [], []
    for i, (t, s, q) in enumerate(sets):
        whole = min(x[1] for x in t[KF(name)]) * 4 / 3 if KF(name) in t else None
        for kind, src, fn in (('S', s, pieces_s), ('Q', q, pieces_q)):
            if name not in src: continue
            r = fn(src[name])
            if not r: print('%s: %s %s: no complete run' % (name, ('console', 'ares')[i], kind)); continue
            clk, spr, tm, note = r
            over = (sum(clk) - whole) / len(clk) if whole else 0.0
            cols.append((i, kind, [x - over for x in clk], spr, tm)); labels.append(('console', 'ares')[i] + ' ' + kind)
            print('%s: %s %s: whole list %.0f clocks, a piece beyond its commands %+.1f; %s' % (name, ('console', 'ares')[i], kind, whole or 0, over, '; '.join(note)))
    con = [c for c in cols if c[0] == 0]; ar = [c for c in cols if c[0] == 1]
    if not con or not ar: continue
    ref = next((c for c in ar if c[1] == 'S'), ar[0])
    n = min(len(c[2]) for c in con + [ref])
    d = [(ref[2][k] - con[0][2][k], k) for k in range(n)]
    show = range(n) if verbose else sorted(k for _, k in sorted(d, key=lambda x: -abs(x[0]))[:12])
    print('  piece  offsets          cmds  ' + '  '.join('console %s (spread)' % c[1] for c in con) + '   ares %s   ' % ref[1] + '  '.join('ares - console %s' % c[1] for c in con) + '   console TMEM')
    for k in show:
        sg = segs.get(name, [(0, 0, 0, 0)] * n)[k]
        print('  %5d  %6d-%-6d  %5d  ' % (k, sg[0], sg[1], sg[3]) + '  '.join('%8.0f (%5.0f)    ' % (c[2][k], c[3][k]) for c in con) + ' %8.0f   ' % ref[2][k]
              + '  '.join('%+7.0f (%+6.1f%%)' % (ref[2][k] - c[2][k], (ref[2][k] - c[2][k]) / max(c[2][k], 1) * 100) for c in con) + '   %8d' % con[0][4][k])
