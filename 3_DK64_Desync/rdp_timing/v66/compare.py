#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v66, series K.
RDP clocks lost per CPU cache line transfer beside depth-buffered spans whose pixels all pass (P)
and beside game lists with the depth buffer preset far / near (K). Loads in an unused megabyte, VI off.
'sparse' = the slope of the lost clocks over the three sparse rates (one data fill every ~125 / ~250 / ~500 CPU cycles),
which leaves out what a run loses whatever the number of transfers."""
import sys, collections
LOADS = ('chase', 'chase_gap125', 'chase_gap250', 'chase_gap500', 'icache', 'icache_gap250')
def slope(v):
    pts = [(v[c][1], v[c][0] - v['none'][0]) for c in ('chase_gap125', 'chase_gap250', 'chase_gap500') if c in v]
    if len(pts) < 2: return None
    n = len(pts); sx = sum(p[0] for p in pts); sy = sum(p[1] for p in pts); sxx = sum(p[0] * p[0] for p in pts); sxy = sum(p[0] * p[1] for p in pts)
    return (n * sxy - sx * sy) / (n * sxx - sx * sx)
def load(p):
    k = collections.OrderedDict(); l = collections.OrderedDict()
    for line in open(p, errors='replace'):
        f = line.rstrip('\n').split('\t')
        if f[0] == 'K' and len(f) >= 13: k.setdefault((f[1].replace('.bin', ''), f[2]), {})[f[3]] = (int(f[5]), int(f[6]), float(f[7]), int(f[10]))
        if f[0] == 'P' and len(f) >= 6: l.setdefault(f[1], {})[f[2]] = (int(f[3]), int(f[4]), float(f[5]))
    return k, l
hk, hl = load(sys.argv[1]); ak, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
def row(name, v, a, full):
    s = slope(v); sa = slope(a) if a else None
    cells = ' '.join('%5.1f' % v[c][2] if c in v else '    -' for c in LOADS)
    rel = ''
    if full and full is not v:
        sf = slope(full)
        rel = ' | vs full: clock x%.3f chase x%.2f sparse x%.2f icache x%.2f icache_gap x%.2f' % (v['none'][0] / full['none'][0], v['chase'][2] / full['chase'][2], s / sf if s and sf else 0,
              v['icache'][2] / full['icache'][2], v['icache_gap250'][2] / full['icache_gap250'][2])
    print('   %-34s %8d | %s | sparse %5.2f%s%s' % (name, v['none'][0], cells, s if s else 0, ' (ares %5.2f)' % sa if sa else '', rel))
print('== K: list, variant | list clock | lost per transfer: ' + ' / '.join(LOADS) + ' | slope over the sparse rates')
for (n, var), v in hk.items():
    if 'none' not in v or len(v) < 7: continue
    row('%s %s' % (n, var), v, ak.get((n, var)), hk.get((n, 'full')))
print('== share of the way from "nothing written" (z_near) to "everything written" (om_no_zcmp) at which the list as it is lies: by the list\'s time, by the loss per data fill, per instruction fill')
for (n, var), v in hk.items():
    a, b = hk.get((n, 'om_no_zcmp')), hk.get((n, 'z_near'))
    if var != 'full' or not a or not b: continue
    f = lambda x: (x(v) - x(b)) / (x(a) - x(b)) if x(a) != x(b) else float('nan')
    print('   %-14s %5.2f %5.2f %5.2f' % (n, f(lambda q: q['none'][0]), f(lambda q: q['chase'][2]), f(lambda q: q['icache'][2])))
