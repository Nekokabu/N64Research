#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v61, series J.
RDP clocks lost per CPU cache line transfer beside 29 game display lists (loads in a megabyte the list does not use, VI off):
chase = data cache fills back to back, chase_gap250 / chase_gap1000 = one fill every ~250 / ~1000 CPU cycles,
icache = instruction cache fills, rwrite = random stores (fill + write-back).
Printed with what the harness counted in each list (list_stats.txt) and the console's DPC counters."""
import sys, os, collections
LOADS = ('chase', 'chase_gap250', 'chase_gap1000', 'icache', 'rwrite')
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'J' or len(f) < 12: continue
        d.setdefault(f[1].replace('.bin', ''), {})[f[2]] = dict(clock=int(f[4]), ops=int(f[5]), loss=float(f[6]), ticks=int(f[7]),
                                                                  pipebusy=int(f[8]), tmem=int(f[9]), bufbusy=int(f[10]), list_ticks=int(f[11]))
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
st = {}
sp = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'list_stats.txt')
if os.path.exists(sp):
    for l in open(sp):
        if l[0] == '#': continue
        f = l.split(); st[f[0]] = [int(x) for x in f[1:]]
print('== clocks lost per transfer: console (ares) | console / ares')
print('   %-13s %8s | %s' % ('list', 'clock', '  '.join('%-13s' % c for c in LOADS)))
for n, v in hw.items():
    if 'none' not in v: continue
    cells = []; ratios = []
    for c in LOADS:
        a = ar.get(n, {}).get(c)
        cells.append('%5.1f (%5.1f)' % (v[c]['loss'], a['loss']) if c in v and a else ('%5.1f        ' % v[c]['loss'] if c in v else '      -      '))
        ratios.append('%.2f' % (v[c]['loss'] / a['loss']) if c in v and a and a['loss'] else '  - ')
    print('   %-13s %8d | %s | %s' % (n, v['none']['clock'], '  '.join(cells), ' '.join(ratios)))
print('== the list alone: console clock / ares clock, console DPC_PIPEBUSY, DPC_TMEM, DPC_BUFBUSY as a share of DPC_CLOCK | harness: pixels per span, spans per primitive, pipe / mem / fill share of the list')
for n, v in hw.items():
    if 'none' not in v: continue
    m = v['none']; a = ar.get(n, {}).get('none'); s = st.get(n)
    print('   %-13s %5s | %5.3f %5.3f %5.3f | %s' % (n, '%.3f' % (m['clock'] / a['clock']) if a else '-', m['pipebusy'] / m['clock'], m['tmem'] / m['clock'], m['bufbusy'] / m['clock'],
          '%6.1f %5.1f  %4.2f %4.2f %4.2f' % (s[1] / max(1, s[2]), s[2] / max(1, s[3]), s[6] / s[0], s[7] / s[0], s[5] / s[0]) if s else '-'))
print('== how long one operation takes the CPU (COP0 ticks per operation): console (ares)')
for n, v in hw.items():
    print('   %-13s %s' % (n, '  '.join('%6.1f (%6.1f)' % (v[c]['ticks'] / max(1, v[c]['ops']), ar[n][c]['ticks'] / max(1, ar[n][c]['ops'])) if c in v and c in ar.get(n, {}) else '%6.1f' % (v[c]['ticks'] / max(1, v[c]['ops'])) for c in LOADS if c in v)))
