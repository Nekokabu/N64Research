#!/usr/bin/env python3
"""What one SP DMA transfer of the replayed task costs the RSP, from the replay rows of task_timing v23 / v24:
(+replay) - (+replay_skip) = the transfers (the skip table has the same pauses and no transfers).
usage: tt39dma.py"""
import struct, glob, numpy as np
NAMES = ['bar_s1716', 'bar_s1727', 'bar_s1745', 'bar_s1767', 'bar_s1772', 'bar_s1905']
def table(name):
    d = open('rdp_timing/task_timing_v24/dmas/%s.dmas' % name, 'rb').read(); e = struct.unpack('>%dI' % (len(d) // 4), d)
    nr = nw = br = bw = 0; gaps = []
    for a, b in zip(e[0::2], e[1::2]):
        if a & 0x40000000: continue
        L = (b >> 16) + 1; it = b & 0xFFFF; gaps.append(it)
        if a & 0x80000000: nw += 1; bw += L / 8
        else: nr += 1; br += L / 8
    return nr, nw, br, bw, gaps
def load(p):
    t = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8 and '+replay' in f[3]: t.setdefault((f[1], f[2], f[3]), []).append(int(f[5]) * 4 / 3)
    return t
rows = []
for v in (23, 24):
    h = load(sorted(glob.glob('hw/task_timing_v%d*' % v))[0]); a = load('rdp_timing/task_timing_v%d/ares_reference.txt' % v)
    for vi in ('vi_off', 'game'):
        for n in NAMES:
            nr, nw, br, bw, gaps = table(n)
            dh = min(h[(n, vi, 'idle+replay')]) - min(h[(n, vi, 'idle+replay_skip')]); da = min(a[(n, vi, 'idle+replay')]) - min(a[(n, vi, 'idle+replay_skip')])
            rows.append((v, vi, n, nr, nw, br, bw, dh, da, sum(1 for g in gaps if g == 0)))
            print('v%d %-6s %s: %4d reads (%5.1f B) %4d writes (%5.1f B), %3d without a pause | per transfer: console %5.1f, ares %5.1f RSP cycles (%+.1f)' % (v, vi, n, nr, 8 * br / nr, nw, 8 * bw / nw, rows[-1][9], dh / (nr + nw), da / (nr + nw), (da - dh) / (nr + nw)))
for vi in ('vi_off', 'game'):
    r = [x for x in rows if x[1] == vi]
    for who, col in (('console', 7), ('ares', 8)):
        X = np.array([[x[3], x[4]] for x in r], float); y = np.array([x[col] - 1.24 * x[5] - 1.16 * x[6] for x in r])
        c, *_ = np.linalg.lstsq(X, y, rcond=None); res = y - X @ c
        print('%-6s %-7s fixed part with 1.24 / 1.16 cycles per 8 bytes (rsp_timing v16): read %5.1f, write %5.1f RSP cycles (rms %.0f per task)' % (vi, who, c[0], c[1], np.sqrt((res ** 2).mean())))
