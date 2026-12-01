#!/usr/bin/env python3
"""seg0.py HW_FRAMES ARES_FRAMES [first last]: BAR intro, the first scene, frame by frame index (the content of a frame is fixed by
its number): graphics task go -> RSP done, RSP done -> DP done and the frame period, console and ares, averaged over blocks."""
import sys, statistics as st
def load(p):
    r = []
    for l in open(p):
        if l.startswith('#'): continue
        f = l.split()
        if len(f) >= 9: r.append((float(f[2]), float(f[3]), int(f[5]), float(f[6]), float(f[7]), int(f[9]) if len(f) > 9 else 0))   # go->done, rsp_busy, yields, dp-go, period, audio
    return r
h = load(sys.argv[1]); a = load(sys.argv[2])
f0 = int(sys.argv[3]) if len(sys.argv) > 3 else 0; f1 = int(sys.argv[4]) if len(sys.argv) > 4 else 230
print('frames      | console: go->RSP done  rsp busy  RSP done->DP  period | ares: go->RSP done  rsp busy  RSP done->DP  period | RSP done ares-console   tail   period')
step = 20
for b in range(f0, min(f1, len(h), len(a)), step):
    hb = h[b:b + step]; ab = a[b:b + step]
    m = lambda x, i: st.mean(r[i] for r in x)
    t = lambda x: st.mean(r[3] - r[0] for r in x)
    print('%4d-%-4d   |  %.3f  %.3f  %.3f  %.2f |  %.3f  %.3f  %.3f  %.2f | %+.3f (%+.1f%%)  %+.3f  %+.2f' % (b, b + len(hb) - 1, m(hb, 0), m(hb, 1), t(hb), m(hb, 4), m(ab, 0), m(ab, 1), t(ab), m(ab, 4),
          m(ab, 0) - m(hb, 0), 100 * (m(ab, 0) / m(hb, 0) - 1), t(ab) - t(hb), m(ab, 4) - m(hb, 4)))
