#!/usr/bin/env python3
# task_timing v53: the RDP's read pointer (DPC_CURRENT) command by command through real tasks, RDP alone, with the VI
# off and with the VI showing different places; console against the model.
#   python3 compare.py console.txt [model.txt] [-v]      (-v: every stand of 6000 ticks and more)
import sys, statistics as st
TH = 6000
def load(fn):
    T = {}; Q = {}; S = {}
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 7: T.setdefault((f[1], f[2] + f[3].replace('idle', '')), []).append((int(f[5]), int(f[6])))
        elif f[0] == 'Q' and len(f) > 5:
            t = p = c = 0; rows = []
            for tok in f[5].split():
                a, b, d = (int(x, 16) for x in tok.split('.')); t += a; p += b; c += d; rows.append((t, p, c))
            Q[(f[1], f[2])] = (int(f[4]), rows)
        elif f[0] == 'S' and len(f) > 4:
            S.setdefault((f[1], f[2]), []).append([(int(c), int(t), int(d)) for t, d, c in (x.split(':') for x in f[5:])])
    return T, Q, S
def stands(runs, th=TH): return [x for x in runs[-1] if x[2] >= th and x[1] > 0]   # the last run; not the wait before the first fetch
def waits(tsp, rows):
    ends = [(t, p) for i, (t, p, c) in enumerate(rows) if i == 0 or p != rows[i - 1][1]]
    return [b[0] - a[0] for a, b in zip(ends, ends[1:]) if b[0] <= tsp]
def clears_end(runs):
    # the tick at which the second screen clear is done: the end of the last stand of 15000 ticks and more that begins in
    # the first 40000 ticks. (The console's pointer stands 23 to 32 words on: where the RSP has not handed over that much yet
    # it stops at DPC_END first, and with the whole list handed over one stand covers both clears. The end is the same.)
    e = [st.median(t + d for c, t, d in r if d >= 15000 and 0 < t < 40000 and t + d == max(t2 + d2 for c2, t2, d2 in r if d2 >= 15000 and 0 < t2 < 40000)) for r in runs if any(d >= 15000 and 0 < t < 40000 for c, t, d in r)]
    return st.mean(e) if e else 0
def pairs(hr, mr):
    x = stands(hr); y = stands(mr); used = set(); out = []
    for c, t, d in x:
        j = next((i for i, (mc, mt, md) in enumerate(y) if i not in used and 0 <= c - mc <= 300), None)
        if j is not None: used.add(j)
        out.append(((c, t, d), y[j] if j is not None else None))
    return out, [y[i] for i in range(len(y)) if i not in used]
def summary(runs):
    s = stands(runs)
    return {'stands': len(s), 'sum of stands': sum(x[2] for x in s), 'the same, run before': sum(x[2] for x in stands(runs[:-1])) if len(runs) > 1 else 0,
            'longest stand': max((x[2] for x in s), default=0), 'clears: done at': clears_end(runs)}
args = [a for a in sys.argv[1:] if a != '-v']
hT, hQ, hS = load(args[0]); mT, mQ, mS = load(args[1] if len(args) > 1 else 'ares_reference.txt')
print('== RSP halted / DP interrupt (ticks, median): console | model | model - console')
for k in hT:
    a = [st.median(x[i] for x in hT[k]) for i in (0, 1)]; b = [st.median(x[i] for x in mT[k]) for i in (0, 1)] if k in mT else None
    print(f'  {k[0]:<10} {k[1] or "(quiet)":<42} {a[0]:8.0f} {a[1]:8.0f} | ' + (f'{b[0]:8.0f} {b[1]:8.0f} | {100 * (b[0] / a[0] - 1):+5.2f}% {100 * (b[1] / a[1] - 1):+5.2f}%' if b else '-'))
print()
print(f'== the pointer\'s stands of {TH} ticks and more (console | model | model - console)')
for k in hS:
    a = summary(hS[k]); b = summary(mS[k]) if k in mS else None
    print(f'  {k[0]} {k[1]}')
    if k in hQ:
        g = waits(*hQ[k]); a['a request waits (mean)'] = sum(x * x for x in g) / (2 * (sum(g) or 1)); a['longest wait'] = max(g)
        if b and k in mQ: g = waits(*mQ[k]); b['a request waits (mean)'] = sum(x * x for x in g) / (2 * (sum(g) or 1)); b['longest wait'] = max(g)
    for n in a: print(f'    {n:<24} {a[n]:10.0f} | ' + (f'{b[n]:10.0f} | {100 * (b[n] / a[n] - 1):+6.1f}%' if b and a[n] else f'{b[n]:10.0f}' if b else '-'))
    if '-v' in sys.argv and b:
        pr, rest = pairs(hS[k], mS[k])
        print('      console: bytes fetched, begins at, ticks | model: the same | model - console, console bytes - model bytes')
        for (c, t, d), m in pr:
            print(f'      {c:7d} {t:8d} {d:6d} | ' + (f'{m[0]:7d} {m[1]:8d} {m[2]:6d} | {100 * (m[2] / d - 1):+6.1f}% {c - m[0]:4d}' if m else '-'))
        for mc, mt, md in rest: print(f'      {"":22} | {mc:7d} {mt:8d} {md:6d} | (no stand on the console)')
print()
print('== by condition: the tick at which the second clear is done (console | model), and the stands after the clears that pair up: number, model - console (median, sum)')
rows = {}
for k in hS: rows.setdefault(k[1], []).append(k)
for v in rows:
    for k in rows[v]:
        ca = clears_end(hS[k]); cb = clears_end(mS[k]) if k in mS else 0
        line = f'  {v:<44} {k[0]:<10} clears {ca:6.0f} | {cb:6.0f} {100 * (cb / ca - 1) if ca and cb else 0:+6.1f}%'
        if k in mS:
            pr = [(h, m) for h, m in pairs(hS[k], mS[k])[0] if m and h[1] > 60000 and m[1] > 60000]
            if pr: line += f'   stands {len(pr):3d}  median {100 * st.median(m[2] / h[2] - 1 for h, m in pr):+5.1f}%  sum {sum(h[2] for h, m in pr):7d} | {sum(m[2] for h, m in pr):7d} {100 * (sum(m[2] for h, m in pr) / sum(h[2] for h, m in pr) - 1):+5.1f}%'
        print(line)

print()
print('== the VI on over the VI off, stand by stand (the RDP alone; stands of 2000 ticks and more at the same place of the list; all tasks)')
print('   median of the ratio by the length of the stand with the VI off, and the upper quartile (a stand in the vertical blanking has 1.00): console | model')
OFF = 'off_trace+bigfifo+frozen'
def ratios(S, name):
    out = []
    for k in S:
        if k[1] != name or (k[0], OFF) not in S: continue
        a = {c: (t, d) for c, t, d in S[(k[0], OFF)][-1]}; b = {c: (t, d) for c, t, d in S[k][-1]}
        out += [(a[c][1], b[c][1] / a[c][1]) for c in a if c in b and a[c][0] > 0]
    return out
def q(x, f): x = sorted(x); return x[min(len(x) - 1, int(f * len(x)))] if x else float('nan')
for name in dict.fromkeys(k[1] for k in hS):
    if name == OFF or 'frozen' not in name: continue
    h = ratios(hS, name); m = ratios(mS, name)
    print(f'  {name}')
    for lo, hi in ((2000, 4000), (4000, 8000), (8000, 20000), (20000, 10 ** 9)):
        x = [r for l, r in h if lo <= l < hi]; y = [r for l, r in m if lo <= l < hi]
        print(f'    {lo:6d} to {hi if hi < 10 ** 9 else 0:6d}: n {len(x):3d}  median {q(x, .5):.3f}  upper quartile {q(x, .75):.3f} | n {len(y):3d}  median {q(y, .5):.3f}  upper quartile {q(y, .75):.3f}')
print()
print('== DP interrupt, the VI on over the VI off (the RDP alone, median of the runs): console | model')
for name in dict.fromkeys(k[1] for k in hT):
    if 'frozen' not in name or name.startswith('off_trace'): continue
    line = f'  {name:<44}'
    for d in dict.fromkeys(k[0] for k in hT):
        try:
            a = st.median(x[1] for x in hT[(d, name)]) / st.median(x[1] for x in hT[(d, 'off_trace+bigfifo+frozen')])
            b = st.median(x[1] for x in mT[(d, name)]) / st.median(x[1] for x in mT[(d, 'off_trace+bigfifo+frozen')])
            line += f'  {d} {a:.4f} | {b:.4f}'
        except (KeyError, st.StatisticsError): pass
    print(line)
