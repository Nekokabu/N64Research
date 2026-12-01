#!/usr/bin/env python3
"""task_timing v47: the triangles of one piece of a list, from the harness's ARES_CMD_LOG=2 lines (task address code clocks words...).
usage: tt47tri.py cmdlog_full.txt segs.txt task piece [max lines]
per triangle: offset, code, model clocks, rows (YH..YL), rows above / below the scissor, widest span, pixels inside the scissor,
pixels of the unclipped spans, other modes"""
import sys
def s14(v):
    v &= 0x3fff
    return v - 0x4000 if v & 0x2000 else v
def s32(v): return v - (1 << 32) if v & (1 << 31) else v
def tri(w, sc):
    yl, ym, yh = s14(w[0] >> 32), s14(w[0] >> 16), s14(w[0])
    xl, dxl = s32(w[1] >> 32), s32(w[1] & 0xffffffff); xh, dxh = s32(w[2] >> 32), s32(w[2] & 0xffffffff); xm, dxm = s32(w[3] >> 32), s32(w[3] & 0xffffffff)
    x0, y0, x1, y1 = sc
    ycur = yh & ~3; inside = total = widest = rows = above = below = 0
    for k0 in range(ycur, yl, 4):
        row = k0 >> 2; lx = rx = None
        for k in range(k0, k0 + 4):
            if k < yh or k >= yl: continue
            xr = xh + (dxh >> 2) * (k - ycur)
            xe = xm + (dxm >> 2) * (k - ycur) if k < ym else xl + (dxl >> 2) * (k - ym)
            a, b = min(xr, xe) >> 16, max(xr, xe) >> 16
            lx = a if lx is None else min(lx, a); rx = b if rx is None else max(rx, b)
        if lx is None: continue
        rows += 1
        if row < y0: above += 1; continue
        if row >= y1: below += 1; continue
        total += rx - lx + 1
        cl, cr = max(lx, x0), min(rx, x1 - 1)
        if cr >= cl: inside += cr - cl + 1; widest = max(widest, cr - cl + 1)
    return rows, above, below, widest, inside, total
log, segf, task, piece = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]); maxn = int(sys.argv[5]) if len(sys.argv) > 5 else 400
a = b = None
for l in open(segf):
    f = l.split('\t')
    if f[0] == task and int(f[1]) == piece: a, b = int(f[2]), int(f[3])
sc = (0, 0, 320, 240); om = 0; n = 0; tot = [0.0, 0, 0, 0, 0]
for l in open(log):
    p = l.split()
    if p[0] != task: continue
    off, code, cost, w = int(p[1], 16) - 0x500000, int(p[2], 16), float(p[3]), [int(x, 16) for x in p[4:]]
    if code == 0x2d: sc = ((w[0] >> 44 & 0xfff) >> 2, (w[0] >> 32 & 0xfff) >> 2, (w[0] >> 12 & 0xfff) >> 2, (w[0] & 0xfff) >> 2)
    if code == 0x2f: om = w[0]
    if not (a <= off < b): continue
    if 0x08 <= code <= 0x0f:
        r = tri(w, sc); tot[0] += cost; tot[1] += r[0]; tot[2] += r[1] + r[2]; tot[3] += r[4]; tot[4] += r[5]
        if n < maxn: print('%6d %02x %8.1f rows %4d above %4d below %4d widest %4d inside %6d unclipped %7d  y %7.2f..%7.2f om %016x scissor %s' % (off, code, cost, r[0], r[1], r[2], r[3], r[4], r[5], s14(w[0]) / 4, s14(w[0] >> 32) / 4, om, sc)); n += 1
    elif code in (0x24, 0x25, 0x36, 0x33, 0x34, 0x30) and n < maxn: print('%6d %02x %8.1f %016x' % (off, code, cost, w[0])); n += 1
print('triangles: model %.0f clocks, rows %d, rows outside the scissor in Y %d, pixels inside %d, unclipped %d' % tuple(tot))
