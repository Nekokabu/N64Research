#!/usr/bin/env python3
"""idle_cmp.py HW_NORMAL HW_IDLE ARES_NORMAL ARES_IDLE [TT_HW TT_ARES]: BAR intro, first scene, by frame number (the content of a frame
is fixed by its number: the emulator's RDP work per frame is identical in the normal and the idle run).
Per 20 frames: go -> RSP done with the CPU waiting (hook_idle), console and ares; normal minus idle (= the CPU's part), console and ares.
With the two task_timing files: the replayed tasks (T rows, vi = game, cpu = idle, last run) against the same frames of the idle logs.
Frame of a task: s1716 = 10, s1727 = 21, s1745 = 39, s1772 = 66 (the task's RDP work total in the harness's ARES_FEAT_LOG output
equals that of FEAT line 1713 / 1724 / 1742 / 1769 of the normal run; the log's frame 0 is FEAT line 1703)."""
import sys, statistics as st
def load(p):
    r = []
    for l in open(p):
        if l.startswith('#'): continue
        f = l.split()
        if len(f) >= 9: r.append((float(f[3]), float(f[6])))          # RSP busy, go -> DP
    return r
hn, hi, an, ai = (load(p) for p in sys.argv[1:5])
print('frames  | CPU waiting, go -> RSP done: console ares diff | normal - waiting: console ares ares/console')
for b in range(0, 160, 20):
    m = lambda x: st.mean(r[0] for r in x[b:b + 20])
    print('%3d-%3d |  %.3f %.3f %+.3f (%+.1f%%) | %.3f %.3f %.2f' % (b, b + 19, m(hi), m(ai), m(ai) - m(hi), 100 * (m(ai) / m(hi) - 1), m(hn) - m(hi), m(an) - m(ai), (m(an) - m(ai)) / (m(hn) - m(hi))))
if len(sys.argv) > 6:
    def tt(p):
        d = {}
        for l in open(p, errors='replace'):
            f = l.rstrip('\n').split('\t')
            if f[0] == 'T' and len(f) > 7 and f[2] == 'game' and f[3] == 'idle': d[f[1]] = (int(f[5]) / 781250, int(f[6]) / 781250)
        return d
    th, ta = tt(sys.argv[5]), tt(sys.argv[6])
    print('task (frame) | replay, go -> RSP halt: console ares | in the game, CPU waiting: console ares | game - replay: console ares')
    for s, fr in (('bar_s1716', 10), ('bar_s1727', 21), ('bar_s1745', 39), ('bar_s1772', 66)):
        print('%s (%2d) | %.3f %.3f | %.3f %.3f | %+.3f %+.3f' % (s, fr, th[s][0], ta[s][0], hi[fr][0], ai[fr][0], hi[fr][0] - th[s][0], ai[fr][0] - ta[s][0]))
