#!/usr/bin/env python3
"""tt75empty.py MODEL_A MODEL_B: the triangles of rdp_timing v75 timed one by one on the console (hw/v75_ntsc_001.txt)
classed by their rows without a written pixel: rows whose first sub-scanline lies in the triangle and holds no whole
pixel position between the edges (taken in eighths of a pixel: left down, right up), by where they are (the first row,
the last row, in between), and rows whose first sub-scanline lies above the triangle's top ("top"). Per kind of
triangle: model - console of the two model runs and its regression on rows / pixels / such rows.
Needs /home/claude/out/v75work/cmdlog_v75.txt and units.pkl (see tt75fit.py).
Author: Nekokabu <nekokabu@gmail.com>"""
import sys, math, collections, pickle, numpy as np
sys.path.insert(0, '/home/claude/out/final_v8/tools'); import tt75fit as T
def s14(v):
    v &= 0x3fff; return v - 0x4000 if v & 0x2000 else v
def s32(v):
    v &= 0xffffffff; return v - (1 << 32) if v >> 31 else v
def feats():
    F = collections.defaultdict(list); sc = {}
    for l in open('/home/claude/out/v75work/cmdlog_v75.txt'):
        p = l.split(); t = p[0]; c = int(p[2], 16); w = [int(x, 16) for x in p[4:]]
        if c == 0x2d: sc[t] = (w[0] >> 44 & 0xfff, w[0] >> 32 & 0xfff, w[0] >> 12 & 0xfff, w[0] & 0xfff)
        if c == 0x29: continue
        if c in T.PRIM:
            e = top = inside = 0; ef = el = em = 0; span4 = 0.0
            if 8 <= c <= 15:
                q = sc.get(t, (0, 0, 1280, 960)); sy0, sy1 = q[1] >> 2, (q[3] + 3) >> 2
                yl, ym, yh = s14(w[0] >> 32) / 4, s14(w[0] >> 16) / 4, s14(w[0]) / 4
                xl, dxl = s32(w[1] >> 32) / 65536, s32(w[1]) / 65536
                xh, dxh = s32(w[2] >> 32) / 65536, s32(w[2]) / 65536
                xm, dxm = s32(w[3] >> 32) / 65536, s32(w[3]) / 65536
                r0, r1 = max(math.floor(yh), sy0), min(math.ceil(yl), sy1)
                for row in range(r0, min(r1, r0 + 1024)):
                    if not (yh <= row + 0.5 < yl): continue
                    ys = row
                    if ys < yh: top += 1; continue
                    a = xh + dxh * (ys - yh); b = xm + dxm * (ys - yh) if ys < ym else xl + dxl * (ys - ym)
                    if a > b: a, b = b, a
                    if math.ceil(math.ceil(b * 8) / 8) - math.ceil(math.floor(a * 8) / 8) <= 0:
                        e += 1
                        lo, hi = a, b
                        for k in (1, 2, 3):
                            y2 = row + k / 4
                            if y2 >= yl: break
                            a2 = xh + dxh * (y2 - yh); b2 = xm + dxm * (y2 - yh) if y2 < ym else xl + dxl * (y2 - ym)
                            if a2 > b2: a2, b2 = b2, a2
                            lo, hi = min(lo, a2), max(hi, b2)
                        span4 += math.floor(hi) - math.floor(lo)
                        if row + 1 >= yl: el += 1
                        elif ys == yh: ef += 1
                        else: em += 1
                    else: inside += 1
            F[t].append((e, top, inside, ef, el, em, span4))
    return F

if __name__ == '__main__':
    F = feats(); U = pickle.load(open('/home/claude/out/v75work/units.pkl', 'rb'))
    A = T.table(sys.argv[1], U); B = T.table(sys.argv[2], U); kb = {(d['t'], d['j']): d['m'] for d in B}
    fam = lambda d: (d['t'][:3] if not d['t'].startswith('mgc') else 'mgc', '%02x' % d['code'], (d['om'] >> 52) & 3, 'z%d%d' % (d['om'] >> 4 & 1, d['om'] >> 5 & 1), 'rd' if d['om'] & 0x40 else '--', 'aa' if d['om'] & 8 else '--')
    by = collections.defaultdict(list)
    for d in A:
        if 8 <= d['code'] <= 15 and d['wrap'] == 0 and d['n'] >= 1:
            e, top, ins, ef, el, em, s4 = F[d['t']][d['j']]; d.update(e=e, top=top, ef=ef, el=el, em=em, m2=kb[(d['t'], d['j'])]); by[fam(d)].append(d)
    print('kind: list family, command, cycle type, Z_COMPARE / Z_UPDATE, IMAGE_READ, anti-aliasing')
    for k, v in sorted(by.items(), key=lambda x: str(x[0])):
        if len(v) < 30: continue
        tot = sum(d['c'] for d in v); X = np.array([[1, d['n'], d['px'], d['ef'], d['el'], d['em'], d['top']] for d in v], float)
        print('%-28s n %4d rows %5.1f  rows without a pixel %4.2f  top %4.2f' % (' '.join(map(str, k)), len(v), X[:, 1].mean(), X[:, 3:6].sum(1).mean(), X[:, 6].mean()))
        for nm, key in (('A', 'm'), ('B', 'm2')):
            y = np.array([d[key] - d['c'] for d in v]); cf = np.linalg.lstsq(X, y, rcond=None)[0]
            print('   %s - console %+5.1f%% rms %5.1f | %+6.1f %+5.2f/row %+5.3f/px | first %+5.1f last %+5.1f between %+5.1f | top %+5.1f | by rows without a pixel 0 / 1 / 2 / 3+: %s' % ((nm, 100 * y.sum() / tot, np.sqrt((y ** 2).mean())) + tuple(cf) + (' / '.join('%+.1f' % np.mean([d[key] - d['c'] for d in v if lo <= d['e'] <= hi] or [0]) for lo, hi in ((0, 0), (1, 1), (2, 2), (3, 999))),)))
