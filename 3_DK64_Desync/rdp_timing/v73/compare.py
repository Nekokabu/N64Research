#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v73, series Q (spans blended with the colour buffer, without depth; VI off, loads at 0x600000).
RDP clocks lost per CPU cache line transfer, read from DPC_CLOCK (which runs on until the load loop notices the end of the list)
and from DPC_PIPEBUSY (which stops with the RDP). ares does not count DPC_PIPEBUSY: its column is the DPC_CLOCK value."""
import sys, collections
LOADS = ('chase', 'chase_gap125', 'chase_gap250', 'chase_gap500', 'icache', 'icache_gap250')
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in ('M', 'N', 'P', 'Q') and len(f) >= 6 and f[3].isdigit():
            x = 1 if f[0] == 'M' else 0                      # M rows carry DPC_TMEM before the two new columns
            pipe = int(f[6 + x]) if len(f) > 7 + x else 0
            d.setdefault((f[0], f[1]), {})[f[2]] = (int(f[3]), int(f[4]), float(f[5]), pipe, float(f[7 + x]) if len(f) > 7 + x else 0.0)
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
def slope(v, k):
    pts = [(v[c][1], v[c][k] - v['none'][k]) for c in ('chase_gap125', 'chase_gap250', 'chase_gap500') if c in v]
    if len(pts) < 2: return 0.0
    n = len(pts); sx = sum(p[0] for p in pts); sy = sum(p[1] for p in pts); sxx = sum(p[0] ** 2 for p in pts); sxy = sum(p[0] * p[1] for p in pts)
    return (n * sxy - sx * sy) / (n * sxx - sx * sx)
print('== case | list clock, clock - pipebusy without load | per transfer from DPC_PIPEBUSY (from DPC_CLOCK): ' + ' / '.join(LOADS) + ' | sparse slope from PIPEBUSY (CLOCK) | ares: chase, icache')
for (s, n), v in hw.items():
    if 'none' not in v: continue
    cells = ' '.join('%5.2f (%5.2f)' % (v[c][4], v[c][2]) if c in v else '      -      ' for c in LOADS)
    a = ar.get((s, n), {})
    print('   %s %-26s %8d %5d | %s | %5.2f (%5.2f) | %s' % (s, n, v['none'][0], v['none'][0] - v['none'][3], cells, slope(v, 3), slope(v, 0),
          ' '.join('%5.2f' % a[c][2] if c in a else '    -' for c in ('chase', 'icache'))))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:120])
