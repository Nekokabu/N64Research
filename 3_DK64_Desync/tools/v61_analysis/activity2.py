#!/usr/bin/env python3
"""activity2.py: what a CPU transfer costs beside a list, from the loss per activity measured directly (rdp_timing v60 / v63 / v64 / v65):
depth-buffered spans by whether their pixels pass or fail (the model's own per-frame estimate of the pass rate), spans without depth,
fills, loads, rectangles, everything else; weighted by where the list's time goes (FEAT / FMODE lines of the harness run with the
model's pass-rate estimate, *_zauto_feat.txt), against the console (v61 / v62 / v63 / v65). Nothing is fitted."""
import numpy as np, collections, sys, os
from feat import feats, j61, H
from fm import fmodes, featidx, bits
from activity import k6x, slope
D = os.path.dirname(os.path.abspath(__file__))
# data fill, instruction fill; span width up to 2, 4, 8, 16, 32, 64, more
T = {
 'Zrd_pass': ([12.4,12.4,11.9,11.2, 9.8,10.5,11.5], [6.9,6.9,6.9,7.1,6.2,6.65,8.0]),   # v65 base_pass
 'Zwr_pass': ([11.8,11.8,11.4,11.0,10.8,10.5,12.3], [7.1,7.1,6.9,6.7,6.5,6.3,8.9]),    # v65 no_imrd_pass
 'Zcmp_pass':([10.7,11.7,11.1,10.4, 9.0, 9.2, 9.6], [6.7,7.3,7.4,6.5,5.8,5.6,5.9]),    # v60 / v64 no_zupd (never fails: the depth is not written)
 'Zrd_fail': ([ 9.7, 9.3, 8.6, 8.4, 6.3, 5.2, 5.7], [5.1,6.3,6.1,5.8,4.5,3.4,2.9]),    # v60 / v64 zfail
 'Zwr_fail': ([ 9.7, 9.3, 8.6, 7.5, 5.0, 3.2, 3.0], [5.1,6.0,5.8,5.0,3.2,1.9,1.8]),    # v60 / v64 no_imrd from 32 pixels on (nearly all failing), zfail below
 'Nrd':      ([10.3,11.0,10.9,10.8, 9.6,10.5,11.6], [5.9,6.2,6.3,6.9,5.9,6.4,7.6]),    # v60 / v64 no_zcmp
 'Nwr':      ([13.6,13.6,13.3,12.9,13.4,14.0, 5.5], [9.4,9.4,8.3,7.2,6.5,5.8,3.6]),    # v64 wo_tex; beyond 64 pixels what BAR's second scene draws without depth (v68: 5.3 to 5.9 clocks; v64's sparse rows 5.4 to 6.9)
}
RECT_WR, FILL_WIDE, FILL_NARROW, COPY, LOAD, OTHER = (8.8, 4.6), (12.15, 11.9), (7.1, 5.6), (6.1, 4.6), (4.2, 4.0), (4.6, 4.4)
def span_loss(b, r, w, p):
    cyc = b['cyc']
    if cyc == 3: return FILL_WIDE if w >= 5 else FILL_NARROW
    if cyc == 2: return COPY
    z = b['zcmp'] or b['zupd']; rd = b['imrd']
    if not z:
        if rd: return (T['Nrd'][0][w], T['Nrd'][1][w])
        return RECT_WR if r else (T['Nwr'][0][w], T['Nwr'][1][w])
    kp = 'Zcmp_pass' if not b['zupd'] else 'Zrd_pass' if rd else 'Zwr_pass'
    kf = 'Zrd_fail' if rd else 'Zwr_fail'
    q = p if b['zcmp'] else 1.0
    return (q * T[kp][0][w] + (1 - q) * T[kf][0][w], q * T[kp][1][w] + (1 - q) * T[kf][1][w])
def overdraw(f):
    """the overdraw n behind the model's estimate f = H(n) / n of the pass rate"""
    import math
    if f >= 0.999: return 1.0
    lo, hi = 1.0, 50.0
    for _ in range(60):
        m = (lo + hi) / 2
        if (math.log(m) + 0.5772 + 0.5 / m) / m > f: lo = m
        else: hi = m
    return (lo + hi) / 2
def predict(row, p=None):
    t = row['f']['total']; acc = np.zeros(2); used = 0.0
    if p is None: p = 1.0 / overdraw(row['f']['zpass'])   # v67: what is drawn over something else is taken to fail (DK64: 0.56 measured, 0.57 so)
    for om, tri, n, sp in row['modes']:
        b = bits(om)
        for (r, w), (cost, m) in sp.items():
            acc += cost * np.array(span_loss(b, r, w, p)); used += cost
    acc += row['f']['load'] * np.array(LOAD); used += row['f']['load']
    acc += (t - used) * np.array(OTHER)      # triangle set-up, rectangle overhead, state commands
    return acc / t
def lists(v):
    ff = D + '/v%s_zauto_feat.txt' % v
    F = feats(ff); idx = featidx(ff); M = fmodes(ff)
    if v == '61':
        hw = j61(H + 'v61_ntsc_001.txt'); return [dict(name=n, f=F[3 + i * 18 + 2], modes=M[idx[3 + i * 18 + 2]], hw=h) for i, (n, h) in enumerate(hw.items())]
    first = {'62': 3, '63': 3 + 9 * 21 + 8 * 42, '65': 3 + 17 * 42}[v]
    hw = k6x(H + 'v%s_ntsc_001.txt' % v, ''); ar = k6x(D + '/../../rdp_timing/v%s/ares_reference.txt' % v, ''); rows = []
    for ki, key in enumerate(ar.keys()):
        if key not in hw or len(hw[key]) < 7: continue
        k = first + ki * 21 + 2
        rows.append(dict(name='%s/%s' % key, f=F[k], modes=M[idx[k]], hw=hw[key]))
    return rows
def group(v, n):
    if v == '61': return 'MGC' if n.startswith('mgc') else 'DK64' if n.startswith('dk') else 'BAR first' if any(x in n for x in ('1716','2274','1745','1767','2316','1800','1840','1905')) else 'BAR second'
    if v == '65': return 'v65 z_near' if 'near' in n else 'v65 z_far'
    return 'v' + v
if __name__ == '__main__':
    tot = collections.defaultdict(list); verbose = len(sys.argv) > 1
    for v in ('61', '62', '63', '65'):
        if not os.path.exists(D + '/v%s_zauto_feat.txt' % v): continue
        for r in lists(v):
            p = 0.0 if 'near' in r['name'] else None
            pr = predict(r, p); h = r['hw']
            if verbose: print('   %-30s est. %.2f | data %5.2f pred %5.2f | inst %5.2f pred %5.2f' % (r['name'], r['f']['zpass'] if p is None else p, h['chase']['loss'], pr[0], h['icache']['loss'], pr[1]))
            tot[group(v, r['name'])].append((pr[0] - h['chase']['loss'], pr[1] - h['icache']['loss'], 9.95 - h['chase']['loss'], 6.1 - h['icache']['loss']))
    print('== mean of predicted - console (data fill, instruction fill; back to back) | the same for the constants 9.95 / 6.1 of series v23 | rms of predicted - console')
    allr = []
    for g, v in tot.items():
        a = np.array(v); allr.append(a)
        print('   %-11s n=%2d | %+5.2f %+5.2f | %+5.2f %+5.2f | %.2f %.2f' % (g, len(v), a[:,0].mean(), a[:,1].mean(), a[:,2].mean(), a[:,3].mean(), np.sqrt((a[:,0]**2).mean()), np.sqrt((a[:,1]**2).mean())))
    a = np.vstack(allr); print('   rms over all %d lists | %.2f %.2f | %.2f %.2f' % (len(a), *np.sqrt((a ** 2).mean(0))))
