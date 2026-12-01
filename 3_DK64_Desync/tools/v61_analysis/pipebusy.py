#!/usr/bin/env python3
"""pipebusy.py console_v61.txt: rdp_timing v61 on the console, clocks lost per CPU transfer read from DPC_CLOCK (which keeps
counting until the ROM reads it, i.e. until the load loop notices the end of the list) and from DPC_PIPEBUSY (which stops with
the RDP), means by scene; and the delay itself (DPC_CLOCK - DPC_PIPEBUSY beyond the run without load)."""
import sys, collections
d = collections.OrderedDict()
for l in open(sys.argv[1], errors='replace'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'J' and len(f) >= 11: d.setdefault(f[1].replace('.bin', ''), {})[f[2]] = dict(clock=int(f[4]), ops=int(f[5]), pipe=int(f[8]), buf=int(f[10]))
FIRST = ('bar_s1716', 'bar_i2274', 'bar_s1745', 'bar_s1767', 'bar_2316', 'bar_s1800', 'bar_s1840', 'bar_s1905')
def scene(n): return 'MGC' if n.startswith('mgc') else 'DK64' if n.startswith('dk64') else 'BAR first' if n in FIRST else 'BAR second'
g = collections.OrderedDict()
for n in d: g.setdefault(scene(n), []).append(n)
v = [d[n]['none']['clock'] - d[n]['none']['pipe'] for n in d]
print('without load: DPC_CLOCK - DPC_PIPEBUSY = %d to %d clocks' % (min(v), max(v)))
m = lambda x: sum(x) / len(x)
for ld in ('chase', 'chase_gap250', 'chase_gap1000', 'icache', 'rwrite'):
    print('==', ld)
    for s, ns in g.items():
        lc = [(d[n][ld]['clock'] - d[n]['none']['clock']) / d[n][ld]['ops'] for n in ns]
        lp = [(d[n][ld]['pipe'] - d[n]['none']['pipe']) / d[n][ld]['ops'] for n in ns]
        lb = [(d[n][ld]['buf'] - d[n]['none']['buf']) / d[n][ld]['ops'] for n in ns]
        lat = [d[n][ld]['clock'] - d[n][ld]['pipe'] - (d[n]['none']['clock'] - d[n]['none']['pipe']) for n in ns]
        print('  %-11s from DPC_CLOCK %5.2f | from DPC_PIPEBUSY %5.2f | from DPC_BUFBUSY %5.2f | delay: mean %6.0f, %d to %d clocks' % (s, m(lc), m(lp), m(lb), m(lat), min(lat), max(lat)))
