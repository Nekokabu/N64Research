#!/usr/bin/env python3
"""activity.py: what a CPU transfer costs beside a list, predicted from the loss per activity measured directly
(rdp_timing v60 / v63: triangles by kind and span width, fills, loads, texture rectangles, state commands),
weighted by where the list's time goes (the harness's FEAT / FMODE lines), against the console (v61 / v62 / v63)."""
import numpy as np, collections, sys, os
from feat import feats, j61, R, H
from fm import fmodes, featidx, bits, lists61
# data fill / instruction fill, span width up to 2, 4, 8, 16, 32, 64 (and beyond)
T = {
 'Zrd2': ([12.7,12.0,10.9, 9.6, 7.2, 5.9], [7.3,6.6,6.4,6.0,4.9,3.8]),   # depth compare + update, image read, 2-cycle (v60 base)
 'Zrd1': ([11.0,12.0,10.9, 9.5, 8.2, 7.0], [5.5,6.8,6.4,6.0,5.6,4.5]),   # the same, 1-cycle
 'Zwr':  ([ 9.8,11.2,10.1, 8.7, 5.2, 3.1], [5.6,6.6,6.1,5.5,3.2,1.8]),   # no image read
 'Zfail':([ 9.7, 9.3, 8.6, 8.4, 6.3, 5.2], [5.1,6.3,6.1,5.8,4.5,3.4]),   # every pixel fails
 'Zcmp': ([10.7,11.7,11.1,10.4, 9.0, 9.2], [6.7,7.3,7.4,6.5,5.8,5.6]),   # compare only
 'Nrd':  ([10.3,11.0,10.9,10.8, 9.6,10.4], [5.9,6.2,6.3,6.9,5.9,6.3]),   # blended, no depth
 'Nwr':  ([10.0,10.0,10.0,10.0, 8.8, 8.8], [6.0,6.0,6.0,6.0,4.6,4.6]),   # write-only (MGC p4's lists up to 16 pixels, v63 texrect_1cyc beyond)
}
FILL_WIDE, FILL_NARROW, COPY, LOAD, OTHER = (12.0, 10.0), (7.0, 6.0), (6.5, 4.5), (4.2, 4.0), (4.6, 4.4)
def k6x(path, tag):
    k = collections.OrderedDict()
    for line in open(path, errors='replace'):
        f = line.rstrip('\n').split('\t')
        if f[0] == 'K' and len(f) >= 13: k.setdefault((f[1].replace('.bin', ''), f[2]), {})[f[3]] = dict(clock=int(f[5]), ops=int(f[6]), loss=float(f[7]), tmem=int(f[10]))
    return k
def lists6x(featfile, hwfile, arfile, first):
    F = feats(featfile); idx = featidx(featfile); M = fmodes(featfile); hw = k6x(hwfile, ''); ar = k6x(arfile, ''); rows = []
    for ki, key in enumerate(ar.keys()):
        if key not in hw or len(hw[key]) < 7: continue
        k = first + ki * 21 + 2
        rows.append(dict(name='%s/%s' % key, f=F[k], modes=M[idx[k]], hw=hw[key]))
    return rows
def predict(row, zpass=0.9):
    t = row['f']['total']; acc = np.zeros(2); used = 0.0
    for om, tri, n, sp in row['modes']:
        b = bits(om); cyc = b['cyc']; s = np.zeros(2); c0 = 0.0
        for (r, w), (cost, m) in sp.items():
            i = min(w, 5)
            if cyc == 3: L = FILL_WIDE if w >= 6 else FILL_NARROW
            elif cyc == 2: L = COPY
            else:
                z = b['zcmp'] or b['zupd']; rd = b['imrd']
                if not z: key = 'Nrd' if rd else 'Nwr'
                elif b['zcmp'] and not b['zupd']: key = 'Zcmp'
                elif not rd: key = 'Zwr'
                else: key = 'Zrd2' if cyc == 1 else 'Zrd1'
                L = (T[key][0][i], T[key][1][i])
                if z and b['zcmp']: L = (zpass * L[0] + (1 - zpass) * T['Zfail'][0][i], zpass * L[1] + (1 - zpass) * T['Zfail'][1][i])
            acc += cost * np.array(L); used += cost
            if r == 0: s += cost * np.array(L); c0 += cost
        fix = tri - c0
        if cyc < 2 and fix:
            acc += fix * (s / c0 if c0 else np.array(OTHER)); used += fix
    acc += row['f']['load'] * np.array(LOAD); used += row['f']['load']
    acc += (t - used) * np.array(OTHER)
    return acc / t
def slope(h, keys):
    pts = [(h[c]['ops'], h[c]['clock'] - h['none']['clock']) for c in keys]
    return np.polyfit([p[0] for p in pts], [p[1] for p in pts], 1)[0]
if __name__ == '__main__':
    D = os.path.dirname(os.path.abspath(__file__))
    sets = [('v61', lists61())]
    for v, first in (('v62', 3), ('v63', 3 + 9 * 21 + 8 * 42)):
        ff = D + '/%s_feat.txt' % v
        if os.path.exists(ff): sets.append((v, lists6x(ff, H + '%s_ntsc_001.txt' % v, D + '/../../rdp_timing/%s/ares_reference.txt' % v, first)))
    tot = collections.defaultdict(list)
    for v, rows in sets:
        print('== %s: list | data fill: console back to back / sparse slope, predicted | instruction fill: console back to back / sparse, predicted' % v)
        for r in rows:
            p = predict(r); h = r['hw']
            sp = slope(h, ('chase_gap250', 'chase_gap1000')) if 'chase_gap1000' in h else slope(h, ('chase_gap125', 'chase_gap250', 'chase_gap500'))
            ig = h['icache_gap250']['loss'] if 'icache_gap250' in h else float('nan')
            print('   %-26s | %5.1f %5.1f  %5.1f | %5.1f %5.1f  %5.1f' % (r['name'], h['chase']['loss'], sp, p[0], h['icache']['loss'], ig, p[1]))
            g = v if v != 'v61' else ('MGC' if r['name'].startswith('mgc') else 'DK64' if r['name'].startswith('dk') else 'BAR first' if any(x in r['name'] for x in ('1716','2274','1745','1767','2316','1800','1840','1905')) else 'BAR second')
            tot[g].append((p[0] - h['chase']['loss'], p[0] - sp, p[1] - h['icache']['loss'], 9.95 - h['chase']['loss'], 9.95 - sp, 6.1 - h['icache']['loss']))
    print('== mean of predicted - console (data back to back, data sparse, instruction back to back) | the same for the constants 9.95 / 6.1 of series v23')
    allr = []
    for g, v in tot.items():
        a = np.array(v); allr.append(a)
        print('   %-11s n=%2d | %+5.2f %+5.2f %+5.2f | %+5.2f %+5.2f %+5.2f' % (g, len(v), *a.mean(0)))
    a = np.vstack(allr); print('   rms over all %d lists | %.2f %.2f %.2f | %.2f %.2f %.2f' % (len(a), *np.sqrt((a ** 2).mean(0))))
