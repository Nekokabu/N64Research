#!/usr/bin/env python3
# task_timing v50: the RSP's output (DPC_END) and the RDP's read pointer (DPC_CURRENT) through real tasks, console against the model.
#   python3 compare.py console.txt [model.txt] [-v]
import sys, statistics as st
def load(fn):
    T = {}; Q = {}
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 7: T.setdefault((f[1], f[2]), []).append((int(f[5]), int(f[6])))
        elif f[0] == 'Q' and len(f) > 5:
            t = p = c = 0; rows = []
            for tok in f[5].split():
                a, b, d = (int(x, 16) for x in tok.split('.')); t += a; p += b; c += d; rows.append((t, p, c))
            Q[f[1]] = (int(f[4]), rows)
    return T, Q
def stats(tsp, rows):
    ends = [(t, p) for i, (t, p, c) in enumerate(rows) if i == 0 or p != rows[i - 1][1]]
    gaps = [b[0] - a[0] for a, b in zip(ends, ends[1:]) if b[0] <= tsp]
    tot = sum(gaps) or 1
    lead = [p - c for t, p, c in rows if t <= tsp]
    stall = []; last_t, last_c = rows[0][0], rows[0][2]
    for t, p, c in rows[1:]:
        if c != last_c: stall.append(t - last_t); last_t, last_c = t, c
    return {'writes': len(ends), 'wait>2000': sum(1 for g in gaps if g > 2000), 'wait>12000': sum(1 for g in gaps if g > 12000),
            'longest wait': max(gaps), 'time in waits>2000 %': 100 * sum(g for g in gaps if g > 2000) / tot,
            'a request waits (mean)': sum(g * g for g in gaps) / (2 * tot), 'a request waits >12000 %': 100 * sum(g - 12000 for g in gaps if g > 12000) / tot,
            'lead mean': st.mean(lead), 'lead p10': sorted(lead)[len(lead) // 10],
            'pointer still (longest)': max(stall), 'pointer still >2000': sum(1 for s in stall if s > 2000), 'bytes fetched': rows[-1][2]}
args = [a for a in sys.argv[1:] if a != '-v']
hT, hQ = load(args[0]); mT, mQ = load(args[1] if len(args) > 1 else 'ares_reference.txt')
print('== RSP halted / DP interrupt (ticks, median): console | model | model - console')
for k in hT:
    a = [st.median(x[i] for x in hT[k]) for i in (0, 1)]; b = [st.median(x[i] for x in mT[k]) for i in (0, 1)] if k in mT else None
    print(f'  {k[0]:<10} {k[1][15:] or "(quiet)":<8} {a[0]:8.0f} {a[1]:8.0f} | ' + (f'{b[0]:8.0f} {b[1]:8.0f} | {100 * (b[0] / a[0] - 1):+5.2f}% {100 * (b[1] / a[1] - 1):+5.2f}%' if b else '-'))
print()
print('== the traced run: the RSP\'s writes of DPC_END and the waits between them; the RDP\'s read pointer (console | model)')
print('   "a request waits" = how long a yield request at a random moment would wait for the RSP\'s next write (the RSP does not look at the request while it waits for the RDP)')
for d in hQ:
    a = stats(*hQ[d]); b = stats(*mQ[d]) if d in mQ else None
    print(f'  {d}')
    for k in a: print(f'    {k:<26} {a[k]:10.1f} | ' + (f'{b[k]:10.1f}' if b else '-'))
    if '-v' in sys.argv:
        for name, q in (('console', hQ[d]), ('model', mQ.get(d))):
            if not q: continue
            ends = [(t, p) for i, (t, p, c) in enumerate(q[1]) if i == 0 or p != q[1][i - 1][1]]
            gaps = sorted(((b[0] - a[0], a[0]) for a, b in zip(ends, ends[1:])), reverse=True)[:12]
            print(f'    {name}: the longest waits (ticks @ start): ' + ' '.join(f'{g}@{t}' for g, t in gaps))
