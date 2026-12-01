#!/usr/bin/env python3
"""counters_cmp.py IDLE_V6_FRAMES NORMAL_V5_FRAMES TASK_TIMING_V26: the RDP's counters of a frame in the game (bar_tasklog v5: clocks since
the previous DP interrupt) beside the same task replayed (task_timing v26, last run). Frames: s1716 = 10, s1727 = 21, s1745 = 39,
s1772 = 66 (see idle_cmp.py). Times in VI, counters in RDP clocks."""
import sys
def frames(p):
    r = []
    for l in open(p):
        if l.startswith('#'): continue
        f = l.split()
        if len(f) >= 13: r.append((float(f[3]), float(f[6]), int(f[10]), int(f[12])))
    return r
hi, hn = frames(sys.argv[1]), frames(sys.argv[2])
tt = {}
for l in open(sys.argv[3], errors='replace'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'T' and f[4] == '2': tt[(f[1], f[2])] = (int(f[5]) / 781250, int(f[6]) / 781250, int(f[17]), int(f[15]))
print('task (frame)   | go->RSP done  go->DP  BUFBUSY     TMEM')
for s, fr in (('bar_s1716', 10), ('bar_s1727', 21), ('bar_s1745', 39), ('bar_s1772', 66)):
    for v in ('game', 'game_own', 'game_own+ai'):
        print('%s %-12s |  %.3f  %.3f  %8d  %7d' % ((s, v) + tt[(s, v)]))
    print('%s %-12s |  %.3f  %.3f  %8d  %7d   minus game_own+ai: %+.3f %+.3f %+6d %+5d' % ((s, 'in the game, CPU waiting') + hi[fr] + tuple(a - b for a, b in zip(hi[fr], tt[(s, 'game_own+ai')]))))
    print('%s %-12s |  %.3f  %.3f  %8d  %7d' % ((s, 'in the game, normal') + hn[fr]))
