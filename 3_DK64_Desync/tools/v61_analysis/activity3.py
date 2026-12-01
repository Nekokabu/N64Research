#!/usr/bin/env python3
"""activity3.py [v | list-name]: as activity2.py, with the table read again from DPC_PIPEBUSY (rdp_timing v72) and the console's losses
beside the game lists read from DPC_PIPEBUSY as well (v61 J rows, v62 / v63 / v65 K rows), which leaves out the delay until the ROM's
load loop notices the end of the list. Entries v72 did not measure again (v60's widths) are kept. Nothing is fitted."""
import numpy as np, collections, sys, os
import activity2 as A
from feat import H
from fm import bits
T3 = {
 'Zrd_pass': ([12.4,12.4,11.8,11.1, 9.8,10.5,11.5], [6.7,6.7,6.4,6.8,6.1,6.5,7.8]),    # v72 base_pass w4 8 16 32 64 256
 'Zwr_pass': ([11.8,11.8,11.4,11.0,10.7,10.5,12.2], [6.5,6.5,6.6,6.7,6.5,6.25,8.6]),   # v72 no_imrd_pass w4 16 64 256
 'Zcmp_pass':([10.7,11.7,11.1,10.4, 9.0, 9.2, 9.4], [6.7,7.3,7.4,6.5,5.8,5.6,5.4]),    # v60; v72 no_zupd_w128
 'Zrd_fail': ([ 9.7, 9.3, 8.6, 8.4, 6.3, 5.2, 4.0], [5.1,6.3,6.1,5.8,4.5,3.4,2.9]),    # v60; v72 zfail_w128 (mean of the four rates: back to back 3.8 here and 5.7 in v64)
 'Zwr_fail': ([ 9.7, 9.3, 8.6, 7.5, 5.0, 3.2, 3.0], [5.1,6.0,5.8,5.0,3.0,1.65,1.6]),   # v60; v72 no_imrd w32 64 128 256
 'Nrd':      ([10.3,11.0,10.9,10.8, 9.6,10.4,11.5], [5.9,6.2,6.2,6.9,5.8,6.2,7.3]),    # v60; v72 no_zcmp w8 32 64 128 256
 'Nwr':      ([13.5,13.5,13.2,12.9,13.4,14.0, 5.7], [7.8,7.8,7.4,7.0,6.4,5.75,3.4]),   # v72 wo_tex w4 16 64; w256: its sparse rows
}
A.T = T3
A.RECT_WR, A.FILL_WIDE, A.FILL_NARROW, A.COPY, A.LOAD, A.OTHER = (8.7, 4.5), (12.1, 11.7), (7.1, 5.4), (6.0, 4.3), (3.8, 3.55), (4.25, 4.2)
def pipe_losses(v):
    d = {}; none = {}
    for l in open(H + 'v%s_ntsc_001.txt' % v, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'J' and len(f) >= 11: key, load, ops, pipe = f[1].replace('.bin', ''), f[2], int(f[5]), int(f[8])
        elif f[0] == 'K' and len(f) >= 13: key, load, ops, pipe = '%s/%s' % (f[1].replace('.bin', ''), f[2]), f[3], int(f[6]), int(f[9])
        else: continue
        if load == 'none': none[key] = pipe
        elif key in none and ops: d.setdefault(key, {})[load] = (pipe - none[key]) / ops
    return d
if __name__ == '__main__':
    tot = collections.defaultdict(list); arg = sys.argv[1] if len(sys.argv) > 1 else ''
    for v in ('61', '62', '63', '65'):
        P = pipe_losses(v)
        for r in A.lists(v):
            key = r['name'].replace('.bin', '')
            if key not in P or 'chase' not in P[key] or 'icache' not in P[key]: continue
            p = 0.0 if 'near' in r['name'] else None
            pr = A.predict(r, p); hc, hi = P[key]['chase'], P[key]['icache']
            if arg == 'v': print('   %-30s est. %.2f | data %5.2f pred %5.2f | inst %5.2f pred %5.2f' % (r['name'], r['f']['zpass'] if p is None else p, hc, pr[0], hi, pr[1]))
            if arg and arg != 'v' and arg in r['name']:
                t = r['f']['total']; q = 1.0 / A.overdraw(r['f']['zpass']) if p is None else p; parts = collections.defaultdict(lambda: [0.0, 0.0]); used = 0.0
                for om, tri, n, sp in r['modes']:
                    b = bits(om)
                    for (rr, w), (cost, m) in sp.items():
                        k = 'fill' if b['cyc'] == 3 else 'copy' if b['cyc'] == 2 else ('Z ' if b['zcmp'] or b['zupd'] else 'noZ ') + ('rd' if b['imrd'] else 'wr') + (' rect' if rr else '') + (' w>64' if w == 6 else ' w33-64' if w == 5 else '')
                        parts[k][0] += cost; parts[k][1] += cost * A.span_loss(b, rr, w, q)[0]; used += cost
                parts['loads'] = [r['f']['load'], r['f']['load'] * A.LOAD[0]]; used += r['f']['load']; parts['set-up and state'] = [t - used, (t - used) * A.OTHER[0]]
                print('== %s: pass share %.2f, console data %.2f inst %.2f, predicted %.2f %.2f' % (r['name'], q, hc, hi, pr[0], pr[1]))
                for k, (c, l) in sorted(parts.items(), key=lambda x: -x[1][0]): print('   %-22s %5.1f%% of the time, %5.2f clk per data fill' % (k, 100 * c / t, l / c if c else 0))
            tot[A.group(v, r['name'])].append((pr[0] - hc, pr[1] - hi, 9.95 - hc, 6.1 - hi))
    print('== mean of predicted - console (data fill, instruction fill; back to back, console read from DPC_PIPEBUSY) | the same for the constants 9.95 / 6.1 | rms of predicted - console')
    allr = []
    for g, v in tot.items():
        a = np.array(v); allr.append(a)
        print('   %-11s n=%2d | %+5.2f %+5.2f | %+5.2f %+5.2f | %.2f %.2f' % (g, len(v), a[:,0].mean(), a[:,1].mean(), a[:,2].mean(), a[:,3].mean(), np.sqrt((a[:,0]**2).mean()), np.sqrt((a[:,1]**2).mean())))
    a = np.vstack(allr); print('   rms over all %d lists | %.2f %.2f | %.2f %.2f' % (len(a), *np.sqrt((a ** 2).mean(0))))
