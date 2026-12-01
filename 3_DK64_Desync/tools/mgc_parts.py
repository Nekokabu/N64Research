#!/usr/bin/env python3
"""mgc_parts.py CONSOLE_FRAMES MODEL_FRAMES [BIN]: MGC 2011 with the in-game logger, console against model, frame by frame. The demo
is driven by its frame count (the same frame number shows the same content), so the two logs are compared by frame number counted
from each loading pause (5 VI and more without a graphics task). Per BIN frames (default 100): the frame period, the RSP's busy time
and go -> DP interrupt, console and model minus console, in VI. Author: Nekokabu <nekokabu@gmail.com>"""
import sys
def parts(p):
    r = []
    for l in open(p):
        if l.startswith('#') or not l.strip(): continue
        f = l.split()
        try: r.append((int(f[1]), float(f[3]), float(f[6]), float(f[7])))      # start VI, RSP busy, go -> DP, period
        except (ValueError, IndexError): pass
    out = [[]]
    for a, b in zip(r, r[1:]):
        out[-1].append(a)
        if b[0] - a[0] >= 5: out.append([])
    return out
c, m = parts(sys.argv[1]), parts(sys.argv[2]); B = int(sys.argv[3]) if len(sys.argv) > 3 else 100
print('part frames(c/m)  from    period c   m-c     rsp c    m-c    go->dp c   m-c   | sum of periods c, m-c')
for k, (pc, pm) in enumerate(zip(c, m)):
    n = min(len(pc), len(pm)); tot = [0.0, 0.0]
    for i in range(0, n, B):
        a, b = pc[i:min(i + B, n) - (1 if i + B >= n else 0)], pm[i:min(i + B, n) - (1 if i + B >= n else 0)]
        if not a: continue
        s = lambda x, j: sum(y[j] for y in x)
        tot[0] += s(a, 3); tot[1] += s(b, 3)
        print('%3d  %5d/%5d  %5d   %7.3f %+7.3f  %7.3f %+7.3f  %7.3f %+7.3f  | %8.1f %+6.1f' % (k, len(pc), len(pm), i, s(a, 3) / len(a), (s(b, 3) - s(a, 3)) / len(a),
              s(a, 1) / len(a), (s(b, 1) - s(a, 1)) / len(a), s(a, 2) / len(a), (s(b, 2) - s(a, 2)) / len(a), tot[0], tot[1] - tot[0]))
