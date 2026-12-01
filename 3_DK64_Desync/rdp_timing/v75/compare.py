#!/usr/bin/env python3
"""rdp_timing v75: what a primitive costs behind its predecessor, nine replayed lists (VI_CTRL = 0).
usage: compare.py console.txt [ares_reference.txt] [-v]
unit = a primitive with the state commands in front of it (units.txt: list, unit, offset, code, first word). RDP clocks = ticks x 4/3.
behind = pair(j-1, j) - single(j-1): unit j run straight after its predecessor.   alone = single(j) - (a Sync_Full alone).
Printed: the whole lists; per list and kind of primitive (triangles by rows from YH to YL) the means console | ares; with -v every unit."""
import sys, os, collections
args = [a for a in sys.argv[1:] if a != '-v']; verbose = '-v' in sys.argv
TRI = {0x08: 'tri', 0x09: 'tri z', 0x0a: 'tri tex', 0x0b: 'tri tex z', 0x0c: 'tri shade', 0x0d: 'tri shade z', 0x0e: 'tri shade tex', 0x0f: 'tri shade tex z'}
NAME = {0x24: 'tex rect', 0x25: 'tex rect flip', 0x30: 'Load_TLUT', 0x33: 'Load_Block', 0x34: 'Load_Tile', 0x36: 'Fill_Rectangle', 0: '(state only)'}
def s14(v):
    v &= 0x3fff
    return v - 0x4000 if v & 0x2000 else v
def kind(code, word):
    if code in TRI:
        w = int(word, 16); rows = ((s14(w >> 32) - 1) >> 2) - (s14(w) >> 2) + 1
        return TRI[code] + ', ' + ('1 row' if rows <= 1 else '2 rows' if rows == 2 else '3-4 rows' if rows <= 4 else '5-8 rows' if rows <= 8 else '9-16 rows' if rows <= 16 else '17+ rows'), (code, min(rows, 17) if rows <= 2 else 4 if rows <= 4 else 8 if rows <= 8 else 16 if rows <= 16 else 17)
    return NAME.get(code, '%02x' % code), (code, 0)
units = collections.defaultdict(list)
for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'units.txt')):
    f = l.rstrip('\n').split('\t'); units[f[0]].append((int(f[3], 16), f[4], int(f[2])))
def load(p):
    u, w, note = {}, {}, []
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'U': u[(f[1], f[2])] = (int(f[4]), int(f[5], 16), int(f[6]), [int(x) for x in f[7:]])
        if f[0] == 'UW': w[f[1]] = (int(f[2]), int(f[4]), int(f[5]))
        if l.startswith('# VI probe') or 'TIMEOUT' in l or 'does not parse' in l or 'no DP interrupt' in l: note.append(l.strip())
    return u, w, note
def behind(u, name):
    """-> (alone[j], behind[j] or None) in RDP clocks"""
    if any((name, v) not in u for v in ('single', 'pairs_a', 'pairs_b')): return None
    n, fl, base, s = u[(name, 'single')]
    if len(s) != n: return None
    al = [(x - base) * 4 / 3 for x in s]; be = [None] * n
    pa, pb = u[(name, 'pairs_a')][3], u[(name, 'pairs_b')][3]
    for q, x in enumerate(pa):
        if 2 * q + 1 < n: be[2 * q + 1] = (x - s[2 * q]) * 4 / 3
    for q, x in enumerate(pb[1:]):
        if 2 * q + 2 < n: be[2 * q + 2] = (x - s[2 * q + 1]) * 4 / 3
    return al, be, sum(u[(name, v)][1] for v in ('single', 'pairs_a', 'pairs_b'))
sets = [load(p) for p in args[:2]]
for i, x in enumerate(sets):
    for nline in x[2]: print(('console: ', 'ares: ')[i] + nline)
print('the whole list, DPC_CLOCK: console | ares (ares - console)')
for name in units:
    v = [w[name][0] for u, w, n in sets if name in w]
    if v: print('  %-18s %s%s' % (name, ' | '.join(str(x) for x in v), ' (%+.2f%%)' % ((v[1] / v[0] - 1) * 100) if len(v) > 1 else ''))
for name in units:
    c = behind(sets[0][0], name); a = behind(sets[1][0], name) if len(sets) > 1 else None
    if not c: print('%s: no complete data on the console' % name); continue
    print('\n%s: %d units, flags %X%s' % (name, len(c[0]), c[2], '' if a else ' (console only)'))
    if not a: continue
    agg = collections.defaultdict(lambda: [0, 0.0, 0.0, 0.0, 0.0, ''])
    for j, (code, word, off) in enumerate(units[name]):
        if c[1][j] is None or a[1][j] is None: continue
        k, key = kind(code, word); g = agg[key]; g[0] += 1; g[1] += c[1][j]; g[2] += a[1][j]; g[3] += c[0][j]; g[4] += a[0][j]; g[5] = k
        if verbose: print('  %5d %7d  %-26s %s  behind %8.0f | %8.0f (%+6.0f)   alone %8.0f | %8.0f' % (j, off, k, word, c[1][j], a[1][j], a[1][j] - c[1][j], c[0][j], a[0][j]))
    print('  kind: count; behind its predecessor console | ares (ares - console); alone console | ares; total of ares - console')
    tot = 0.0
    for key, g in sorted(agg.items()):
        print('  %-28s %5d   %8.1f | %8.1f (%+7.1f)   %8.1f | %8.1f   %+9.0f' % (g[5], g[0], g[1] / g[0], g[2] / g[0], (g[2] - g[1]) / g[0], g[3] / g[0], g[4] / g[0], g[2] - g[1])); tot += g[2] - g[1]
    print('  all units behind a predecessor: ares - console %+.0f clocks' % tot)
