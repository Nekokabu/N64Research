#!/usr/bin/env python3
"""task_timing v45: nine tasks of the BAR intro without a load (times in VI = 781250 COP0 ticks; smallest of the runs).
usage: compare.py console.txt [ares_reference.txt] [in-game console waiting frames] [in-game ares waiting frames]"""
import sys
VI = 781250.0
FRAME = {'bar_s1716': 10, 'bar_f120': 120, 'bar_f135': 135, 'bar_f146': 146, 'bar_f152': 152, 'bar_f214': 214, 'bar_f245': 245, 'bar_f262': 262, 'bar_f300': 300}
def load(p):
    t = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2].replace('game_own+ai_l44', '') or '(none)', f[3]), []).append((int(f[5]) / VI, int(f[6]) / VI))
    return t
def frames(p):
    r = {}
    for l in open(p):
        f = l.split()
        if f and f[0].isdigit(): r[int(f[0])] = (float(f[3]), float(f[6]))
    return r
sets = [load(p) for p in sys.argv[1:3]]
game = [frames(p) for p in sys.argv[3:5]]
def row(label, vals, pct=True):
    s = ' | '.join('%.4f' % v for v in vals)
    if len(vals) > 1 and pct: s += ' (%+.2f%%)' % ((vals[1] / vals[0] - 1) * 100)
    return '%s %s' % (label, s)
print('console | ares (ares - console); VI')
for name in FRAME:
    k0, k2, ks = (name, '(none)', 'idle'), (name, '(none)', 'idle+bigfifo+frozen'), (name, '_spin_sp', 'idle')
    if k0 not in sets[0]: continue
    out = [row('task: RSP done', [min(x[0] for x in t[k0]) for t in sets if k0 in t]), row('DP done', [min(x[1] for x in t[k0]) for t in sets if k0 in t])]
    if k2 in sets[0]: out += [row('RSP alone', [min(x[0] for x in t[k2]) for t in sets if k2 in t]), row('RDP alone', [min(x[1] for x in t[k2]) for t in sets if k2 in t])]
    if ks in sets[0]:
        out.append(row('logger wait: RSP done', [min(x[0] for x in t[ks]) for t in sets if ks in t]))
        out.append('logger wait / none ' + ' | '.join('%.4f' % (min(x[0] for x in t[ks]) / min(x[0] for x in t[k0])) for t in sets if ks in t))
    if game and FRAME[name] < 200: out.append('in the game (CPU waiting) ' + ' | '.join('%.4f' % g[FRAME[name]][0] for g in game if FRAME[name] in g))   # later frames: the scene change is timed, the frame numbers of two runs do not match
    print('%-10s %s' % (name, '; '.join(out)))
