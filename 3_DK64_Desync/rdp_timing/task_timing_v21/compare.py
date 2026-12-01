#!/usr/bin/env python3
"""task_timing v21: usage: compare.py <console results> [ares_reference.txt]
Per dump and VI mode (CPU idle): when the RSP halts and when the DP interrupt comes (in VI, 781250 ticks) with the game's 8 KiB FIFO,
with the 1 MiB FIFO, and the RSP alone / the RDP alone (RDP frozen while the RSP runs); how long the RDP was out of commands;
and when the RSP had handed over / the RDP had fetched 25, 50, 75 and 100% of the frame's commands. Console | ares."""
import sys
VI = 781250.0
def load(p):
    T = {}; U = {}; TR = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'T' and len(c) >= 10 and c[5].isdigit():
            k = (c[1], c[2], c[3]); v = (int(c[5]), int(c[6]), int(c[9]), c[4])
            if k not in T or v[1] < T[k][1]: T[k] = v
        if c[0] == 'U' and len(c) >= 11 and c[5].isdigit(): U[(c[1], c[2], c[3], c[4])] = tuple(int(x) for x in c[5:11])
        if c[0] == 'TR' and len(c) >= 5: TR[(c[1], c[2], c[3])] = [tuple(int(x) for x in s.split('/')) for s in c[5:] if '/' in s]
    return T, U, TR
h = load(sys.argv[1]); a = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
dumps = []
for k in h[0]:
    if k[0] not in dumps: dumps.append(k[0])
def quart(tr, col):
    if not tr: return '-'
    tot = tr[-1][col]; out = []
    for q in (0.25, 0.5, 0.75, 1.0):
        t = next((i + 1 for i, s in enumerate(tr) if s[col] >= q * tot - 1), len(tr))
        out.append('%.2f' % (t / 50.0))
    return '/'.join(out)
for d in dumps:
    for vi in ('game', 'vi_off'):
        print('== %s %s' % (d, vi))
        for name, T, U, TR in (('console', *h), ('ares   ', *a)):
            n = T.get((d, vi, 'idle')); b = T.get((d, vi, 'idle+bigfifo')); f = T.get((d, vi, 'idle+bigfifo+frozen')); c = T.get((d, vi, 'chase'))
            if not n: print('   %s -' % name); continue
            u = U.get((d, vi, 'idle', n[3]))
            row = '   %s game FIFO: RSP %.3f DP %.3f (tail %.3f)' % (name, n[0] / VI, n[1] / VI, (n[1] - n[0]) / VI)
            if b: row += ' | 1 MiB FIFO: RSP %.3f DP %.3f' % (b[0] / VI, b[1] / VI)
            if f: row += ' | RSP alone %.3f, RDP alone %.3f (clock %d)' % (f[0] / VI, f[1] / VI, f[2])
            if f: row += ' | DP - RDP alone %+.3f' % ((n[1] - f[1]) / VI)
            if u: row += ' | first DP_END %.3f, RDP out of commands %.3f VI, %d flushes, %d wraps, %d B' % (u[0] / VI, u[1] / VI, u[2], u[3], u[4])
            if c: row += ' | chase: RSP %.3f DP %.3f' % (c[0] / VI, c[1] / VI)
            print(row)
            tr = TR.get((d, vi, 'idle'))
            print('   %s game FIFO, VI at which 25/50/75/100%% of the commands were handed over by the RSP: %s, fetched by the RDP: %s' % (name, quart(tr, 0), quart(tr, 1)))
