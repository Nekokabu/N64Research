#!/usr/bin/env python3
"""The time between two output writes of the RSP in the replayed tasks (task_timing v39's F lines, console) against
the emulator's own count of it, by what SP DMA transfers the stretch holds.
usage: tt41fit.py console_v39.txt log   (log: 'task DMALOG addr len write gap frozen pbus' and 'task ENDLOG ...' lines
of the harness, ARES_END_LOG=1 ARES_DMA_LOG=1, for the first _end run of each dump)"""
import sys, numpy as np
NAMES = ['bar_s1716', 'bar_s1727', 'bar_s1745', 'bar_s1767', 'bar_s1772', 'bar_s1905']
hw = {}
for l in open(sys.argv[1], errors='replace'):
    f = l.rstrip('\n').split('\t')
    if f[0] == 'F': hw.setdefault(f[1], []).append({int(x.split(':')[1], 16): int(x.split(':')[0]) * 4 / 3 for x in f[6:]})
tasks = {}
for l in open(sys.argv[2]):
    f = l.split(); tasks.setdefault(int(f[0]), []).append(f[1:])
rows = []
for name, task in zip(NAMES, sorted(tasks)):
    runs = hw[name]; th = {e: sum(r[e] for r in runs) / len(runs) for e in runs[0] if all(e in r for r in runs)}
    cur = None; prev_end = None; prev_busy = None; rowstate = {}
    for f in tasks[task]:
        if f[0] == 'DMALOG':
            a, L, w, gap, pb = int(f[1], 16), int(f[2]) + 8, int(f[3]), int(f[4]), int(f[6])
            mb = a >> 20; newrow = rowstate.get(mb) != (a >> 11); rowstate[mb] = (a + L - 8) >> 11
            if cur is not None: cur.append((a, L, w, gap, newrow))
        else:
            end, busy = int(f[2], 16), int(f[3]) / 3
            if prev_end in th and end in th and cur is not None: rows.append((name, th[end] - th[prev_end], busy - prev_busy, cur))
            prev_end, prev_busy, cur = end, busy, []
H = np.array([r[1] for r in rows]); A = np.array([r[2] for r in rows]); R = H - A
print('%d stretches; console %.0f, emulator %.0f RSP cycles (%+.2f%%); console - emulator per stretch: mean %+.1f, median %+.1f' % (len(rows), H.sum(), A.sum(), (A.sum() / H.sum() - 1) * 100, R.mean(), np.median(R)))
def feat(d):
    rd = [x for x in d if not x[2]]; wr = [x for x in d if x[2]]
    return [1, len(rd), sum(x[1] for x in rd) / 8, sum(1 for x in rd if x[3] == 0), sum(1 for x in rd if x[4]), len(wr), sum(1 for x in wr if x[4]), sum(1 for x in rd if x[0] >> 20 in (1, 2)), sum(1 for x in rd if x[0] >> 20 == 3), sum(1 for x in rd if x[0] >> 20 == 0)]
names = ['per stretch', 'per read', 'per 8 bytes read', 'read handed over during a transfer', 'read in a new row', 'per write', 'write in a new row', 'read from megabyte 1 / 2', 'read from megabyte 3', 'read from megabyte 0']
X = np.array([feat(r[3]) for r in rows], float)
for cols in ([0, 1], [0, 1, 2, 3, 4], [0, 1, 2, 3, 4, 6], [0, 2, 3, 4, 7, 8, 9]):
    x, *_ = np.linalg.lstsq(X[:, cols], R, rcond=None); res = R - X[:, cols] @ x
    se = np.sqrt(np.diag(np.linalg.inv(X[:, cols].T @ X[:, cols])) * (res @ res) / (len(R) - len(cols)))
    print('fit (rms %.1f): ' % np.sqrt((res ** 2).mean()) + ', '.join('%s %+.2f (+-%.2f)' % (names[c], v, s) for c, v, s in zip(cols, x, se)))
nr = X[:, 1]
for k in range(0, 6):
    m = nr == k if k < 5 else nr >= 5
    if m.sum(): print('stretches with %s reads: %4d, console - emulator mean %+6.1f, median %+6.1f, quartiles %+.1f / %+.1f' % (str(k) if k < 5 else '5+', m.sum(), R[m].mean(), np.median(R[m]), np.percentile(R[m], 25), np.percentile(R[m], 75)))
