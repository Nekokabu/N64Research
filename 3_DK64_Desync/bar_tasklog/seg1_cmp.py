#!/usr/bin/env python3
"""seg1_cmp.py HW_NORMAL HW_IDLE ARES_NORMAL ARES_IDLE: BAR intro, second scene, by frame number counted from the scene's first frame
(a scene starts after a pause of more than 10 VI without a graphics task; in the emulator the RDP work of the scene's frames is the
same in the normal and the CPU-waiting run from its first frame on). Per 20 frames: go -> RSP done with the CPU waiting, console and
ares; normal minus waiting (the CPU's part); the frame period of the normal run."""
import sys, statistics as st
def load(p):
    r = []
    for l in open(p):
        if l.startswith('#'): continue
        f = l.split()
        if len(f) >= 9: r.append((float(f[3]), float(f[6]), float(f[7]), int(f[5])))          # RSP busy, go -> DP, period, yields
    out = []; cur = []
    for x in r:
        cur.append(x)
        if x[2] != x[2] or x[2] > 10: out.append(cur); cur = []
    if cur: out.append(cur)
    return [s for s in out if len(s) > 20]
hn, hi, an, ai = (load(p) for p in sys.argv[1:5])
k = int(sys.argv[5]) if len(sys.argv) > 5 else 1
hn, hi, an, ai = hn[k], hi[k], an[k], ai[k]
print('scene %d: frames console normal %d, waiting %d; ares normal %d, waiting %d' % (k, len(hn), len(hi), len(an), len(ai)))
print('frames  | CPU waiting, go -> RSP done: console ares diff | normal: console ares diff | normal - waiting: console ares ares/console | period console ares')
n = min(len(hn), len(hi), len(an), len(ai))
for b in range(0, n - 19, 20):
    m = lambda x, i=0: st.mean(r[i] for r in x[b:b + 20])
    print('%3d-%3d |  %.3f %.3f %+.3f (%+.1f%%) | %.3f %.3f %+.3f (%+.1f%%) | %.3f %.3f %.2f | %.2f %.2f' % (b, b + 19, m(hi), m(ai), m(ai) - m(hi), 100 * (m(ai) / m(hi) - 1),
          m(hn), m(an), m(an) - m(hn), 100 * (m(an) / m(hn) - 1), m(hn) - m(hi), m(an) - m(ai), (m(an) - m(ai)) / (m(hn) - m(hi)) if m(hn) != m(hi) else 0, m(hn, 2), m(an, 2)))
m = lambda x, i=0: st.mean(r[i] for r in x[:n - 1])
print('all     |  %.3f %.3f (%+.1f%%) | %.3f %.3f (%+.1f%%) | %.3f %.3f %.2f' % (m(hi), m(ai), 100 * (m(ai) / m(hi) - 1), m(hn), m(an), 100 * (m(an) / m(hn) - 1), m(hn) - m(hi), m(an) - m(ai), (m(an) - m(ai)) / (m(hn) - m(hi))))
