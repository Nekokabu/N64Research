#!/usr/bin/env python3
"""tt26_blank.py task_timing_v26.txt: does the RDP run at its VI-off speed while the VI is outside the picture?
The replays start at half-line 333 of 525 (VI_V_CURRENT is in the T rows); the picture is half-lines 37 to 511, so the VI is
outside it from 0.339 to 0.436 VI into a run, and again one VI later. From the TR rows (bytes the RDP has fetched, every
1/50 VI): the speed of the RDP over three windows (before / inside / after the blanking) in each run with the VI on, relative
to the vi_off run of the same task (1 = no loss), averaged over the five VI-on conditions without the AI."""
import sys, bisect, statistics as st
tr = {}
for l in open(sys.argv[1], errors='replace'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'TR': tr[(f[1], f[2])] = [int(p.split('/')[1]) for p in f[5:]]
def at(c, t):
    if t <= 0: return 0.0
    i = int(t)
    if i >= len(c): return float(c[-1])
    a = c[i - 1] if i > 0 else 0
    return a + (c[i] - a) * (t - i)
def when(c, b):
    i = bisect.bisect_left(c, b)
    if i == 0: return b / c[0] if c[0] else 0.0
    if i >= len(c): return float(len(c))
    return i + (b - c[i - 1]) / (c[i] - c[i - 1]) if c[i] != c[i - 1] else float(i)
VS = ('game', 'game_own', 'game_own_allregs', 'game_mb5', 'game_mb0')
print('task        blanking    before  inside   after')
for s in ('bar_s1767', 'bar_s1772'):
    for k in (0, 1):
        off = tr[(s, 'vi_off')]; out = []
        for a, b in ((0.24 + k, 0.339 + k), (0.339 + k, 0.436 + k), (0.436 + k, 0.533 + k)):
            out.append(st.mean((when(off, at(tr[(s, v)], b * 50)) - when(off, at(tr[(s, v)], a * 50))) / ((b - a) * 50) for v in VS))
        print('%-10s  %.3f-%.3f   %.3f   %.3f   %.3f' % (s, 0.339 + k, 0.436 + k, out[0], out[1], out[2]))
