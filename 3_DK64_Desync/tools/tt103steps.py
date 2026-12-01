#!/usr/bin/env python3
"""tt103steps.py CONSOLE MODEL TRILOG LIST:DUMP:SEGMENT [...]: task_timing v103, the prefix rows of the MGC part 5 lists. For
every step of 32 drawing commands: what the step holds (triangles by code and other modes, their spans, pixels and lines
from the model's triangle log, texture loads and their texels from the list) and the step's time, console and model,
in RDP clocks. Then a least-squares fit of console - model over the steps of all the lists given.
LIST = a list dumped with ARES_DUMP_LISTS, DUMP = the dump's name in the result, SEGMENT = the number (from 0) of the
task in the triangle log (ARES_TRI_LOG=1 ARES_TASK_LOG=1) that ran the whole list. Author: Nekokabu <nekokabu@gmail.com>"""
import sys, re, struct, collections
import numpy as np
LEN = {0x08: 4, 0x09: 6, 0x0a: 12, 0x0b: 14, 0x0c: 12, 0x0d: 14, 0x0e: 20, 0x0f: 22, 0x24: 2, 0x25: 2}
def rows(fn):
    T = collections.defaultdict(list)
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        m = re.match(r'q_off_p(\d+)$', f[2]) if len(f) > 7 and f[0] == 'T' else None
        if m: T[(f[1], int(m.group(1)))].append(int(f[6]))
    return {k: sum(v) / len(v) * 4 / 3 for k, v in T.items()}
def segments(fn):
    seg = []
    for l in open(fn, errors='replace'):
        if l.startswith('TASK start'): seg.append([])
        elif seg and (l.startswith('TRI') or l.startswith('RECT')): seg[-1].append(l)
    return seg
def steps(listfn, tri):
    d = open(listfn, 'rb').read(); n = struct.unpack('>I', d[8:12])[0]; st = d.find(bytes.fromhex('fe0000000046a000')); p = st
    out = []; cur = collections.Counter(); k = 0; ti = 0; om = None
    while p < st + n:
        w0, w1 = struct.unpack('>II', d[p:p + 8]); c = (w0 >> 24) & 0x3f
        if c == 0x2f: om = w1
        if c == 0x33: cur['loads'] += 1; cur['texels'] += ((w1 >> 12) & 0xfff) + 1
        if c in (0x35, 0x32, 0x3d, 0x26, 0x27, 0x28, 0x2f, 0x3c): cur['state'] += 1
        if 8 <= c <= 15 or c in (0x36, 0x24, 0x25):
            if 8 <= c <= 15:
                f = dict(x.split('=') for x in tri[ti].split()[1:]); ti += 1
                kind = 'c' if (c & 1 and int(f['zu'])) else 'b' if c & 1 else 'y' if int(f['ir']) else 'x'
                cur['n_' + kind] += 1; cur['spans'] += int(f['spans']); cur['px'] += int(f['px']); cur['lines'] += int(f['lines']); cur['model_tri'] += float(f['cyc'])
                cur['sp_' + kind] += int(f['spans']); cur['px_' + kind] += int(f['px'])
            else: cur['rect'] += 1; ti += 1
            k += 1
            if k % 32 == 0: out.append(cur); cur = collections.Counter()
        p += 8 * LEN.get(c, 1)
    if sum(cur.values()): out.append(cur)
    return out
c, m = rows(sys.argv[1]), rows(sys.argv[2]); seg = segments(sys.argv[3]); X = []; Y = []
keys = ['n_x', 'n_y', 'n_b', 'n_c', 'loads']
for spec in sys.argv[4:]:
    listfn, dump, s = spec.split(':'); S = steps(listfn, seg[int(s)])
    print(dump, ' cut   x   y   b   c  spans     px  loads texels  console    model  c-m   (c-m)/tri')
    for i, f in enumerate(S):
        a, b = i * 32, (i + 1) * 32
        if (dump, b) not in c or (dump, a) not in c: continue
        dc = c[(dump, b)] - c[(dump, a)]; dm = m[(dump, b)] - m[(dump, a)]; nt = f['n_x'] + f['n_y'] + f['n_b'] + f['n_c']
        print('%s %5d %3d %3d %3d %3d %6d %6d %5d %6d %8.0f %8.0f %+6.0f %+7.1f' % (' ' * len(dump), b, f['n_x'], f['n_y'], f['n_b'], f['n_c'], f['spans'], f['px'], f['loads'], f['texels'], dc, dm, dc - dm, (dc - dm) / max(nt, 1)))
        if nt >= 30: X.append([f[k] for k in keys] + [f['spans'], f['px']]); Y.append(dc - dm)
X = np.array(X, float); Y = np.array(Y)
for name, cols in (('triangles by kind + loads', [0, 1, 2, 3, 4]), ('+ spans', [0, 1, 2, 3, 4, 5]), ('+ spans + pixels', [0, 1, 2, 3, 4, 5, 6]), ('spans + pixels + loads only', [4, 5, 6])):
    A = X[:, cols]; co, res, rk, sv = np.linalg.lstsq(A, Y, rcond=None); r = Y - A @ co
    print('fit %-28s %s   rms before %.0f after %.0f (clocks a step, %d steps)' % (name, ' '.join('%s %+.1f' % ((keys + ['span', 'px'])[j], v) for j, v in zip(cols, co)), np.sqrt((Y ** 2).mean()), np.sqrt((r ** 2).mean()), len(Y)))
