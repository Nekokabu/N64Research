#!/usr/bin/env python3
"""activity4.py: activity3.py with the spans that blend without depth taken from rdp_timing v73 (the row of activity3 came from
"no_zcmp", which still updates the depth buffer): by cycle type from 33 pixels on, texture rectangles apart; back-to-back values,
as the comparison is with the console's back-to-back loads. Run with the pass share 1 / overdraw (patch 0029) and with 1."""
import numpy as np, collections, sys
import activity3 as B, activity2 as A
NRD_NARROW = ([9.65, 9.65, 10.0, 10.4, 10.0], [4.45, 4.45, 5.3, 6.1, 5.3])          # v73 w4, w16 (1- and 2-cycle alike); 8 and 32 pixels between
NRD_WIDE = {1: ((9.04, 3.97), (9.06, 1.67)), 0: ((10.33, 4.94), (8.94, 3.2))}        # 2-cycle / 1-cycle: 33 to 64 pixels, wider
NRD_RECT = {1: (8.76, 1.33), 0: (8.83, 3.02)}                                        # 320-pixel texture rectangles
old = A.span_loss
def span_loss(b, r, w, p):
    if b['cyc'] < 2 and not (b['zcmp'] or b['zupd']) and b['imrd']:
        if r and w >= 5: return NRD_RECT[b['cyc']]
        if w >= 5: return NRD_WIDE[b['cyc']][w - 5]
        return (NRD_NARROW[0][w], NRD_NARROW[1][w])
    return old(b, r, w, p)
A.span_loss = span_loss
def run(label):
    tot = collections.defaultdict(list)
    for v in ('61', '62', '63', '65'):
        P = B.pipe_losses(v)
        for r in A.lists(v):
            key = r['name'].replace('.bin', '')
            if key not in P or 'chase' not in P[key] or 'icache' not in P[key]: continue
            pr = A.predict(r, 0.0 if 'near' in r['name'] else None)
            tot[A.group(v, r['name'])].append((pr[0] - P[key]['chase'], pr[1] - P[key]['icache']))
    a = np.vstack([np.array(v) for v in tot.values()])
    print(label + ' | '.join('%s %+.2f %+.2f' % (g, np.array(v)[:, 0].mean(), np.array(v)[:, 1].mean()) for g, v in tot.items()) + ' | rms %.2f %.2f' % tuple(np.sqrt((a ** 2).mean(0))))
if __name__ == '__main__':
    run('pass share 1 / overdraw: ')
    A.overdraw = lambda f: 1.0
    run('pass share 1           : ')
