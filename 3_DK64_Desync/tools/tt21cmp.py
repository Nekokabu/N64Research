#!/usr/bin/env python3
"""tt21cmp.py HW RUN [RUN...]: task_timing v21, game VI and VI off, CPU idle: RSP done / DP done with the game's FIFO (VI),
RSP alone, RDP alone, what the RSP beside the RDP costs it (1 MiB FIFO DP - RDP alone), and the largest lead of the RSP
over the RDP in bytes (TR lines). Console first, then each run."""
import sys
VI = 781250.0
def load(p):
    T = {}; TR = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'T' and len(c) >= 10 and c[5].isdigit():
            k = (c[1], c[2], c[3]); v = (int(c[5]), int(c[6]))
            if k not in T or v[1] < T[k][1]: T[k] = v
        if c[0] == 'TR' and len(c) >= 5: TR[(c[1], c[2], c[3])] = max((int(s.split('/')[0]) - int(s.split('/')[1]) for s in c[5:] if '/' in s), default=0)
    return T, TR
runs = [(p.split('/')[-1].replace('.txt', '').replace('tt21_', '').replace('task_timing_v21_', ''), load(p)) for p in sys.argv[1:]]
dumps = []
for k in runs[0][1][0]:
    if k[0] not in dumps: dumps.append(k[0])
for vi in ('game', 'vi_off'):
    print('== %s: RSP done / DP done (game FIFO) | RSP alone | RDP alone | 1 MiB FIFO DP - RDP alone | largest lead [B] | chase DP' % vi)
    for d in dumps:
        for name, (T, TR) in runs:
            n = T.get((d, vi, 'idle')); b = T.get((d, vi, 'idle+bigfifo')); f = T.get((d, vi, 'idle+bigfifo+frozen')); c = T.get((d, vi, 'chase'))
            if not (n and b and f): continue
            print('  %-10s %-12s %.3f / %.3f | %.3f | %.3f | %+.3f | %6d | %.3f' % (d, name[:12], n[0] / VI, n[1] / VI, f[0] / VI, f[1] / VI, (b[1] - f[1]) / VI, TR.get((d, vi, 'idle'), 0), c[1] / VI if c else 0))
