#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v22.
Per dump and VI mode, in VI (781250 ticks), smallest t_dp of the runs:
  RDP alone                          = idle+bigfifo+frozen
  real task beside the RDP           = idle+bigfifo - RDP alone        (includes the time the RDP waited for commands)
  its transfers alone (own places)   = idle+replay - idle+replay_skip
  its transfers alone (neutral)      = idle+replay_neutral - idle+replay_skip
  table overhead                     = idle+replay_skip - RDP alone
and how long the replay took against the RSP alone (ticks)."""
import sys
VI = 781250.0
def load(p):
    T = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'T' and len(c) >= 13 and c[5].isdigit():
            k = (c[1], c[2], c[3]); v = (int(c[6]), int(c[5]), int(c[12], 16))
            if k not in T or v[0] < T[k][0]: T[k] = v
    return T
runs = [load(p) for p in sys.argv[1:]]
names = [p.split('/')[-1].replace('.txt', '').replace('task_timing_v22_', '')[:12] for p in sys.argv[1:]]
dumps = []
for k in runs[0]:
    if k[0] not in dumps: dumps.append(k[0])
for vi in ('vi_off', 'game'):
    print('== %s: RDP alone | real task beside the RDP | its transfers alone: own places / neutral | table overhead | replay took / RSP alone' % vi)
    for d in dumps:
        for name, T in zip(names, runs):
            g = lambda s: T.get((d, vi, 'idle' + s))
            f, b, r, n, s = g('+bigfifo+frozen'), g('+bigfifo'), g('+replay'), g('+replay_neutral'), g('+replay_skip')
            if not (f and b): continue
            line = '  %-10s %-12s %.3f | %+.4f |' % (d, name, f[0] / VI, (b[0] - f[0]) / VI)
            if r and n and s: line += ' %+.4f / %+.4f | %+.4f | %.3f / %.3f' % ((r[0] - s[0]) / VI, (n[0] - s[0]) / VI, (s[0] - f[0]) / VI, r[1] / VI, r[2] / VI)
            print(line)
