#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v24 (also reads v22 / v23 files).
Per dump and VI mode, in VI (781250 ticks), smallest t_dp of the runs:
  RDP alone                          = idle+bigfifo+frozen
  real task beside the RDP           = idle+bigfifo - RDP alone        (includes the time the RDP waited for commands)
  waited                             = the U line's ticks with DPC_CURRENT == DPC_END before the RSP halted
  its transfers alone (own places)   = idle+replay - idle+replay_skip
  its transfers alone (neutral)      = idle+replay_neutral - idle+replay_skip
  RSP busy, no transfers             = idle+replay_skip / +rsp_spin / +rsp_dpstatus / +rsp_dmabusy - RDP alone, each with
                                       the share of the time that RSP program ran (%)
  DP_END                             = idle+replay_dpend - idle+replay       (v24: DP_END written after each output write)
  in place (pairs)                   = idle+replay_inplace - idle+replay_pairref (v24: the output written where the task wrote it,
                                       against the same read + write pairs 0x80000 further on); pairs = idle+replay_pairref - idle+replay
Rows whose VI could not be confirmed running (last column 0) are dropped and the line is marked."""
import sys
VI = 781250.0
def load(p):
    T = {}; U = {}; bad = set()
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'T' and len(c) >= 13 and c[5].isdigit():
            k = (c[1], c[2], c[3])
            if len(c) >= 15 and c[14] == '0': bad.add(k); continue
            v = (int(c[6]), int(c[5]), int(c[12], 16))
            if k not in T or v[0] < T[k][0]: T[k] = v
        if c[0] == 'U' and len(c) >= 11:
            k = (c[1], c[2], c[3]); v = int(c[6])
            if k not in U or v < U[k]: U[k] = v
    return T, U, bad
runs = [load(p) for p in sys.argv[1:]]
names = [p.split('/')[-1].replace('.txt', '').replace('task_timing_', '')[:12] for p in sys.argv[1:]]
dumps = []
for k in runs[0][0]:
    if k[0] not in dumps: dumps.append(k[0])
for vi in ('vi_off', 'game'):
    print('== %s: RDP alone | real task beside (waited) | transfers alone: own / neutral | RSP busy without transfers: replay_skip, spin[, dp_status, dma_busy] (VI, %% of its run time) | v24: DP_END | in place' % vi)
    for d in dumps:
        for name, (T, U, bad) in zip(names, runs):
            g = lambda s: T.get((d, vi, 'idle' + s))
            f, b, r, n, s = g('+bigfifo+frozen'), g('+bigfifo'), g('+replay'), g('+replay_neutral'), g('+replay_skip')
            if any(k[0] == d and k[1] == vi for k in bad): print('  %-10s %-12s VI NOT RUNNING in: %s' % (d, name, ', '.join(sorted(k[2] for k in bad if k[0] == d and k[1] == vi))))
            if not (f and b): continue
            line = '  %-10s %-12s %.3f | %+.4f (%.4f) |' % (d, name, f[0] / VI, (b[0] - f[0]) / VI, U.get((d, vi, 'idle+bigfifo'), 0) / VI)
            if r and n and s: line += ' %+.4f / %+.4f |' % ((r[0] - s[0]) / VI, (n[0] - s[0]) / VI)
            for m in ('+replay_skip', '+rsp_spin', '+rsp_dpstatus', '+rsp_dmabusy'):
                x = g(m)
                if x: line += ' %+.4f (%.2f%%)' % ((x[0] - f[0]) / VI, 100.0 * (x[0] - f[0]) / x[1] if x[1] else 0)
            e, ip, pr = g('+replay_dpend'), g('+replay_inplace'), g('+replay_pairref')
            if r and e: line += ' | DP_END %+.4f' % ((e[0] - r[0]) / VI)
            if ip and pr and r: line += ' | in place %+.4f (pairs %+.4f)' % ((ip[0] - pr[0]) / VI, (pr[0] - r[0]) / VI)
            print(line)
