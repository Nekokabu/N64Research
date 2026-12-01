#!/usr/bin/env python3
"""activity5.py: the v61 game lists (29), console read from DPC_PIPEBUSY: data fills back to back, one every ~250 and ~1000 CPU cycles,
against two tables: activity4's (back-to-back values throughout) and the same with, for spans wider than 64 pixels, the mean of the
three sparse rates of v72 / v73 (where back-to-back and sparse fills differ: 2-cycle blends, write-only, failing spans)."""
import numpy as np, collections
import activity4 as C, activity3 as B, activity2 as A
def console():
    d = {}; none = {}
    for l in open(B.H + 'v61_ntsc_001.txt', errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'J' or len(f) < 11: continue
        k = f[1].replace('.bin', '')
        if f[2] == 'none': none[k] = int(f[8])
        elif int(f[5]): d.setdefault(k, {})[f[2]] = (int(f[8]) - none[k]) / int(f[5])
    return d
def run(label):
    P = console(); tot = collections.defaultdict(list)
    for r in A.lists('61'):
        k = r['name'].replace('.bin', ''); pr = A.predict(r); h = P[k]
        tot[A.group('61', r['name'])].append((pr[0] - h['chase'], pr[0] - (h['chase_gap250'] + h['chase_gap1000']) / 2, pr[1] - h['icache']))
    a = np.vstack([np.array(v) for v in tot.values()])
    print(label + ' | '.join('%s %+.2f %+.2f %+.2f' % (g, *np.array(v).mean(0)) for g, v in tot.items()) + ' | rms %.2f %.2f %.2f' % tuple(np.sqrt((a ** 2).mean(0))))
if __name__ == '__main__':
    print('predicted - console: data fill against back-to-back, against sparse (mean of ~250 and ~1000 cycles); instruction fill back to back')
    run('back-to-back table      : ')
    for k, (d, i) in {'Zrd_pass': (13.5, 9.2), 'Zwr_pass': (12.1, 8.9), 'Zcmp_pass': (9.0, 4.2), 'Zrd_fail': (4.4, 1.5), 'Zwr_fail': (2.6, 1.6), 'Nwr': (5.7, 3.0)}.items():
        A.T[k][0][6] = d; A.T[k][1][6] = i
    C.NRD_WIDE = {1: ((9.04, 3.97), (2.66, 1.34)), 0: ((10.33, 4.94), (9.3, 4.75))}
    C.NRD_RECT = {1: (1.8, 0.7), 0: (8.0, 4.6)}
    A.RECT_WR = (8.7, 4.5)
    run('sparse rows beyond 64 px: ')
