#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v70, series K.
RDP clocks lost per CPU cache line transfer beside game lists (K rows, as v62 to v69), and where the run stopped (KD lines:
markers and the stepped run of the list at which v67 / v69 stopped). Loads in an unused megabyte, VI off.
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
        if f[0] == 'L' and len(f) >= 7: l.setdefault((f[1], int(f[2])), {})[f[3]] = (int(f[4]), int(f[5]), float(f[6]))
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

# v70: where the console file ends
lines = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()]
print('== where the console file ends')
for l in lines:
    if l.startswith('# CPU EXCEPTION') or l.startswith('# RDP TIMEOUT') or l.startswith('# ABORTED') or l.startswith('# the previous file'): print('   ' + l[:200])
steps = [l.split('\t') for l in lines if l.startswith('KD\t') and '\tstep\t' in l]
done = sum(1 for f in steps if len(f) > 5 and f[5] == 'done'); started = sum(1 for f in steps if len(f) > 5 and f[5] == 'starting')
print('   steps started %d, finished %d' % (started, done))
for l in lines:
    if l.startswith('KD\t') and '\ttrace\t' in l and ('end' in l or 'did not finish' in l): print('   ' + l[:160])
print('   last lines:')
for l in lines[-4:]: print('     ' + l[:200])
print('   the run %s' % ('finished (DONE is not written to the file: the last line is a K row or a trace end)' if not (lines[-1].startswith('KD') and lines[-1].endswith('starting')) and not lines[-1].startswith(('KS', 'XI', 'KC')) else 'STOPPED after the line above'))
