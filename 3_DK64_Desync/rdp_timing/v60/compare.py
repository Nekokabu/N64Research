#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v60, series I.
RDP clocks lost per CPU cache line transfer (data fill 'chase', instruction fill 'icache', random store 'rwrite')
beside synthetic triangle lists, by case and span width, with the loads in a megabyte nothing else uses;
for the base case also in the megabyte of the command list, of the colour buffer and of the depth buffer."""
import sys, collections
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'I' or len(f) < 9: continue
        d[f[1], int(f[2]), f[3], f[5]] = (float(f[8]), int(f[6]))
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
cell = lambda d, k: '%5.1f' % d[k][0] if k in d else '    -'
cases = []; places = []
for k in hw:
    if k[0] not in cases: cases.append(k[0])
    if k[2] != '-' and k[2] not in places: places.append(k[2])
for pl in places:
    print('== loads in %s: case, span width | list clock, clocks per span | chase icache rwrite: console (ares)' % pl)
    for c in cases:
        for w in sorted(set(k[1] for k in hw if k[0] == c)):
            if (c, w, pl, 'chase') not in hw: continue
            none = hw.get((c, w, '-', 'none'))
            print('   %-12s %-3d | %8d %6.1f | %s (%s)' % (c, w, none[1] if none else 0, none[1] / 16384.0 if none else 0,
                  ' '.join(cell(hw, (c, w, pl, x)) for x in ('chase', 'icache', 'rwrite')), ' '.join(cell(ar, (c, w, pl, x)) for x in ('chase', 'icache', 'rwrite'))))
