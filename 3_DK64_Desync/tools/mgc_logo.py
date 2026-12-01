#!/usr/bin/env python3
"""mgc_logo.py FRAMES.txt [...]: MGC 2011, RETRO logo part, from a decoded logger log of ROM c (mgc_tasklog/decode_tasklog.py).
The part starts at the log's second frame. Fade-in: frames with a period above 1.4 VI. "@": the first of 8 frames in a row whose RSP
time is 0.03 VI above the median of the 40 frames before. Prints frames and VI of both phases and three candidate clocks at the "@":
frames, VI, VI minus frames. Author: Nekokabu <nekokabu@gmail.com>"""
import sys, statistics as st
def frames(p):
    r = []
    for l in open(p):
        if l.startswith('#') or not l.strip(): continue
        f = l.split()
        try: r.append((int(f[1]), float(f[3]), float(f[6]), float(f[7])))      # start VI, RSP busy, go -> DP, period
        except (ValueError, IndexError): pass
    return r
print('%-28s %9s %9s %8s %8s | %9s %9s %8s %8s | %6s %6s %6s' % ('log', 'fade frm', 'fade VI', 'period', 'rsp', 'still frm', 'still VI', 'period', 'rsp', 'frames', 'VI', 'VI-frm'))
for p in sys.argv[1:]:
    r = frames(p)[1:]
    t = [0.0]
    for x in r: t.append(t[-1] + x[3])
    fade = next(i for i in range(20, len(r)) if all(x[3] < 1.4 for x in r[i:i + 5]))
    at = next(i for i in range(fade + 40, len(r) - 8) if all(x[1] > st.median(y[1] for y in r[i - 40:i]) + 0.03 for x in r[i:i + 8]))
    m = lambda a, b, k: st.mean(x[k] for x in r[a:b])
    print('%-28s %9d %9.1f %8.3f %8.3f | %9d %9.1f %8.3f %8.3f | %6d %6.1f %6.1f' % (p.split('/')[-1][:28], fade, t[fade], m(0, fade, 3), m(0, fade, 1),
          at - fade, t[at] - t[fade], m(fade, at, 3), m(fade, at, 1), at, t[at], t[at] - at))
