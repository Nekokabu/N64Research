#!/usr/bin/env python3
"""task_timing v39: the time between two output writes of the RSP (F lines), console against the emulator, fitted to
what the emulator's RSP did in that stretch (ares_endlog.txt: ARES_END_LOG=1).
usage: tt39fit.py console.txt ares_reference.txt ares_endlog.txt"""
import sys, numpy as np
def flines(p):
    r = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'F': r.setdefault(f[1], []).append([(int(x.split(':')[0]) * 4 / 3, int(x.split(':')[1], 16)) for x in f[6:]])
    return r
hw, ar = flines(sys.argv[1]), flines(sys.argv[2])
log = {}
for l in open(sys.argv[3]):
    f = l.split(); log.setdefault(int(f[1]), []).append((int(f[2], 16), [int(x) for x in f[3:]]))
names = sorted(hw, key=lambda n: n); tasks = sorted(log)
PIPE = 'slots dual gpr2 gpr1 vr3 vr2 vr1 store branch stalls x10 x11'.split()
OPS = 'nop shift jr alu jump branchop alui mfc0 mtc0 mfc2 mtc2 vmul vadd vcmp vlog vrcp load storeop lwc2 swc2 other o21 o22 o23'.split()
rows = []
for name, task in zip(['bar_s1716', 'bar_s1727', 'bar_s1745', 'bar_s1767', 'bar_s1772', 'bar_s1905'], tasks):
    cum = {}
    for end, c in log[task]: cum[end] = np.array(c, float)
    def times(runs):
        t = {}
        for run in runs:
            for tt, e in run: t.setdefault(e, []).append(tt)
        return {e: sum(v) / len(v) for e, v in t.items() if len(v) == len(runs)}
    th, ta = times(hw[name]), times(ar[name])
    ends = [e for e, _ in log[task] if e in th and e in ta and e != 0x600000]
    for a, b in zip(ends, ends[1:]):
        d = cum[b] - cum[a]
        rows.append((name, th[b] - th[a], ta[b] - ta[a], d))
print('%d stretches' % len(rows))
H = np.array([r[1] for r in rows]); A = np.array([r[2] for r in rows]); D = np.stack([r[3] for r in rows])
busy = D[:, 0] / 3; ndma = D[:, 1]; b8 = D[:, 2] / 8; dmacyc = D[:, 3] / 3; pipe = D[:, 4:16]; ops = D[:, 16:40]
print('sum over the stretches, RSP cycles: console %.0f, ares (its F lines) %.0f, ares busy counter %.0f; DMA: %d transfers, %.0f x 8 bytes, %.0f cycles in the model' % (H.sum(), A.sum(), busy.sum(), ndma.sum(), b8.sum(), dmacyc.sum()))
def fit(y, cols, label):
    X = np.stack([c for _, c in cols], 1); x, *_ = np.linalg.lstsq(X, y, rcond=None); r = y - X @ x
    cov = np.linalg.inv(X.T @ X) * (r @ r) / (len(y) - len(x)); se = np.sqrt(np.diag(cov))
    print('%s: rms residual %.1f cycles per stretch (mean stretch %.0f)' % (label, np.sqrt((r ** 2).mean()), y.mean()))
    for (n, _), v, s in zip(cols, x, se): print('      %-22s %8.3f +- %.3f' % (n, v, s))
    return x
work = busy - dmacyc
base = [('work (busy - DMA)', work), ('per DMA', ndma), ('per 8 bytes', b8)]
fit(A, base, 'ares   = a x work + b x DMAs + c x bytes/8')
fit(H, base, 'console= a x work + b x DMAs + c x bytes/8')
slots, stalls = pipe[:, 0], pipe[:, 9]
fit(H, [('slots', slots), ('stalls', stalls), ('per DMA', ndma), ('per 8 bytes', b8)], 'console= slots, stalls, DMAs, bytes')
fit(A, [('slots', slots), ('stalls', stalls), ('per DMA', ndma), ('per 8 bytes', b8)], 'ares   = slots, stalls, DMAs, bytes')
fit(H - A, [('slots', slots), ('per DMA', ndma), ('per 8 bytes', b8), ('gpr2', pipe[:, 2]), ('gpr1', pipe[:, 3]), ('vr3', pipe[:, 4]), ('vr2', pipe[:, 5]), ('vr1', pipe[:, 6]), ('store', pipe[:, 7]), ('branch', pipe[:, 8]), ('mfc0', ops[:, 7]), ('mtc0', ops[:, 8])], 'console - ares = pipeline events')
