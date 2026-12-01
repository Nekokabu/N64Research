#!/usr/bin/env python3
"""task_timing v49: what a primitive costs behind its predecessor (VI_CTRL = 0).
usage: compare.py console.txt [ares_reference.txt] [-v]
unit = a primitive (triangle, rectangle, texture load) with the state commands in front of it. RDP clocks = ticks x 4/3, mean of the runs.
behind = (the pair of units j-1, j as one piece) - (unit j-1 alone): unit j run straight after its predecessor; the piece's own Sync_Full and start cancel.
alone  = (unit j alone) - (a Sync_Full alone).
Printed: whole lists; per kind of primitive (triangles by their number of rows) the means, console | ares; the 30 units with the largest difference (-v: all)."""
import sys, os, collections
VI = 781250.0
args = [a for a in sys.argv[1:] if a != '-v']; verbose = '-v' in sys.argv
NAME = {0x24: 'tex rect', 0x25: 'tex rect flip', 0x30: 'Load_TLUT', 0x33: 'Load_Block', 0x34: 'Load_Tile', 0x36: 'Fill_Rectangle', 0: '(state only)'}
TRI = {0x08: 'tri', 0x09: 'tri z', 0x0a: 'tri tex', 0x0b: 'tri tex z', 0x0c: 'tri shade', 0x0d: 'tri shade z', 0x0e: 'tri shade tex', 0x0f: 'tri shade tex z'}
VAR = {'vi_off_seg1': 0, 'vi_off_seg2a': 1, 'vi_off_seg2b': 2}
def load(p):
    t, s, note = {}, {}, []
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2], f[3]), []).append((int(f[5]), int(f[6])))
        if f[0] == 'S' and f[2] in VAR: s.setdefault((VAR[f[2]], f[1]), []).append((int(f[4]), [(int(e.split(':')[0]), int(e.split(':')[1]), int(e.split(':')[-1], 16)) for e in f[7:]]))
        if l.startswith('# VI_CTRL = 0') or l.startswith('# TIMEOUT') or l.startswith('# VI switched on at the end'): note.append(l.strip())
    return t, s, note
segs = collections.defaultdict(list)
for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'segs.txt')):
    f = l.rstrip('\n').split('\t')
    segs[(int(f[0]), f[1])].append([tuple(u.split(':')) for u in f[7:] if u])
def s14(v):
    v &= 0x3fff
    return v - 0x4000 if v & 0x2000 else v
def kind(code, word):
    if code in TRI:
        w = int(word, 16); rows = ((s14(w >> 32) - 1) >> 2) - (s14(w) >> 2) + 1
        return '%s, %s' % (TRI[code], '%d row%s' % (rows, '' if rows == 1 else 's') if rows <= 4 else '5-8 rows' if rows <= 8 else '9-16 rows' if rows <= 16 else '17+ rows'), rows
    return NAME.get(code, '%02x' % code), 0
def units(t, s, task):
    """-> {unit: (alone, behind or None, code, word, offset, flags)} in RDP clocks"""
    raw = {}
    for v in range(3):
        runs = [r for r in s.get((v, task), []) if len(r[1]) == r[0] + 1]
        if not runs: return None
        raw[v] = ([sum(r[1][k][0] for r in runs) / len(runs) * 4 / 3 for k in range(len(runs[0][1]))], sum(1 for r in runs for e in r[1] if e[2]))
    alone, info, out = {}, {}, {}
    for j, us in enumerate(segs[(0, task)]):
        for u in us: alone[int(u[0])] = raw[0][0][j + 1]; info[int(u[0])] = u
    base = raw[0][0][0]
    for u in alone: out[u] = [alone[u] - base, None, int(info[u][2], 16), info[u][3], int(info[u][1])]
    for v in (1, 2):
        for j, us in enumerate(segs[(v, task)]):
            if len(us) == 2: out[int(us[1][0])][1] = raw[v][0][j + 1] - alone[int(us[0][0])]
    return out, sum(raw[v][1] for v in raw), base
sets = [load(p) for p in args[:2]]
for i, x in enumerate(sets):
    for n in x[2]: print(('console: ', 'ares: ')[i] + n)
tasks = sorted({k[1] for k in sets[0][1]})
print('console | ares (ares - console), RDP alone, the whole list, VI (781250 ticks)')
for task in tasks:
    key = (task, 'vi_off', 'idle+bigfifo+frozen'); v = [min(x[1] for x in t[key]) for t, s, n in sets if key in t]
    print('  %-10s %s%s' % (task, ' | '.join('%.4f' % (x / VI) for x in v), ' (%+.2f%%)' % ((v[1] / v[0] - 1) * 100) if len(v) > 1 else ''))
agg = collections.defaultdict(lambda: [0, 0.0, 0.0, 0.0, 0.0, 0]); rows = []
for task in tasks:
    c = units(sets[0][0], sets[0][1], task); a = units(sets[1][0], sets[1][1], task) if len(sets) > 1 else None
    if not c: print('%s: no complete run on the console' % task); continue
    print('%s: %d units; Sync_Full alone %.0f%s clocks; entries with a flag %d' % (task, len(c[0]), c[2], ' | %.0f' % a[2] if a else '', c[1]))
    if not a: continue
    for u, (al, be, code, word, off) in sorted(c[0].items()):
        k, r = kind(code, word); g = agg[(code, r if r <= 4 else 8 if r <= 8 else 16 if r <= 16 else 17, k)]
        if be is None: continue
        g[0] += 1; g[1] += be; g[2] += a[0][u][1]; g[3] += al; g[4] += a[0][u][0]
        rows.append((a[0][u][1] - be, task, u, off, k, word, be, a[0][u][1], al, a[0][u][0]))
print('\nkind of primitive: count; behind its predecessor console | ares (ares - console); alone console | ares; total of ares - console (behind)')
for (code, r, k), g in sorted(agg.items(), key=lambda x: (x[0][0], x[0][1])):
    if g[0]: print('  %-28s %5d   %8.1f | %8.1f (%+7.1f)   %8.1f | %8.1f   %+9.0f' % (k, g[0], g[1] / g[0], g[2] / g[0], (g[2] - g[1]) / g[0], g[3] / g[0], g[4] / g[0], g[2] - g[1]))
print('\n' + ('every unit' if verbose else 'the 30 units with the largest difference') + ': task, unit, offset, kind, first word, behind console | ares (ares - console), alone console | ares')
for d, task, u, off, k, word, be, abe, al, aal in (sorted(rows, key=lambda x: (x[1], x[2])) if verbose else sorted(rows, key=lambda x: -abs(x[0]))[:30]):
    print('  %-10s %4d %6d  %-26s %s  %8.0f | %8.0f (%+6.0f)   %8.0f | %8.0f' % (task, u, off, k, word, be, abe, d, al, aal))
