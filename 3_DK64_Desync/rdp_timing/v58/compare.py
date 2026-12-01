#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v58, series G.
RDP clocks lost per CPU bus transfer (data cache fill 'chase', instruction cache fill 'icache', random store 'rwrite')
beside synthetic triangle lists, by what the triangles do; VI off and BAR's VI mode. Rows whose VI could not be
confirmed running are marked '!'."""
import sys, collections
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'G' or len(f) < 11: continue
        d[f[1], int(f[2]), f[3], f[4]] = (float(f[8]), int(f[6]), int(f[10]))
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
def cell(d, k):
    if k not in d: return '    -'
    return '%5.1f%s' % (d[k][0], '' if d[k][2] else '!')
print('case            w  | VI off: chase icache rwrite (ares)                  | BAR VI mode: chase icache rwrite (ares)             | list clock: VI off, VI on / off')
seen = []
for (case, w, vi, load_) in hw:
    if (case, w) in seen: continue
    seen.append((case, w))
    parts = []
    for v in ('vi_off', 'bar'):
        parts.append(' '.join(cell(hw, (case, w, v, c)) for c in ('chase', 'icache', 'rwrite')) + ' (' + ' '.join(cell(ar, (case, w, v, c)) for c in ('chase', 'icache', 'rwrite')) + ')')
    off = hw.get((case, w, 'vi_off', 'none')); on = hw.get((case, w, 'bar', 'none'))
    print('%-15s %-2d | %s | %s | %8d x%.3f' % (case, w, parts[0], parts[1], off[1] if off else 0, on[1] / off[1] if on and off and off[1] else 0))
