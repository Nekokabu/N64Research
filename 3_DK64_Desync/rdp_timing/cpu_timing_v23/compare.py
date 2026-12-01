#!/usr/bin/env python3
# cpu_timing v23: console result against the model.
#   python3 compare.py console.txt [recompiler.txt [interpreter.txt]]
# C lines are compared with the recompiler's run (the interpreter does not charge the interlocks), S and I lines with
# the interpreter's (the recompiler lets the RSP's thread catch up at the end of a block only: a row of nops is one
# block, and it takes interrupts at the end of a block).
import sys, statistics as st, collections
def load(fn):
    c = collections.defaultdict(list); s = {}; i = collections.defaultdict(list); d = {}; order = []
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'C' and len(f) >= 5: c[f[2]].append(int(f[4]))
        elif f[0] == 'D' and len(f) >= 6: d[f[1]] = (f[4], f[5]); order.append(f[1])
        elif f[0] == 'S' and len(f) >= 10: s[(f[1], f[2])] = (int(f[3]), int(f[4]), int(f[5]), int(f[6]), int(f[7]), f[9])
        elif f[0] == 'I' and len(f) >= 8: i[f[1]].append((int(f[2]), int(f[3]), int(f[4]), int(f[6]), int(f[7])))
    return c, s, i, d, order
def edge(v):                       # the first d from which no run showed busy any more
    if v is None: return None
    d0, str_ = v[4], v[5]
    return d0 + (str_.index('0') if '0' in str_ else len(str_))
def partial(v):                    # how many d behind the edge showed busy again in some run
    return sum(1 for ch in v[5][v[5].index('0'):] if ch != '0') if v and '0' in v[5] else 0
h = load(sys.argv[1]); rec = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt'); itp = load(sys.argv[3] if len(sys.argv) > 3 else 'ares_reference_interpreter.txt')
print('== cycles per round beyond the base loop: console | model | console - model   (ticks: console (spread) | model)')
for n in h[4]:
    if n not in h[0]: continue
    base = h[3][n][0]; t = st.median(h[0][n]); m = st.median(rec[0][n]) if n in rec[0] else None
    if not base: print(f'  {n:<14} base loop {t:6.0f} ({max(h[0][n]) - min(h[0][n])}) | {m if m is not None else "-":>6}   {h[3][n][1]}'); continue
    hb = st.median(h[0][base]); mb = st.median(rec[0][base]) if base in rec[0] else None
    a = (t - hb) * 2 / 256; b = (m - mb) * 2 / 256 if m is not None and mb is not None else None
    print(f'  {n:<14} {a:7.2f} | ' + (f'{b:6.2f} | {a - b:+6.2f}' if b is not None else '     - |      -') + f'     ({t:6.0f} ({max(h[0][n]) - min(h[0][n])}) | {m if m is not None else "-":>6})   {h[3][n][1]}')
print()
print('== SP DMA started by the CPU: the smallest number of slots between the length write and a read of SP_STATUS that shows it over')
print('   case, row before, bytes: console | model | console - model   (d behind the edge at which a run showed busy again: console | model)   bisection: console | model')
for k in h[1]:
    a = h[1][k]; b = itp[1].get(k); ea = edge(a); eb = edge(b)
    flag = '' if a[1] == 3 and a[2] == 0 else f'   !! busy at d = 0 in {a[1]} runs, at d = max in {a[2]}'
    print(f'  {k[0]:<12} {k[1]:<5} {a[0]:5d}: {ea:5d} | ' + (f'{eb:5d} | {ea - eb:+4d}' if eb is not None else '    - |    -') + f'   ({partial(a)} | {partial(b)})   {a[3]} | {b[3] if b else "-"}{flag}')
    print(f'      console from d = {a[4]:4d}: {a[5]}')
    if b: print(f'      model   from d = {b[4]:4d}: {b[5]}')
print()
print('== SP interrupts: cycles per round over the same loop with a write that raises nothing: console | model   (the handler\'s count of 256 rounds: console | model)')
def med(v): return st.median(x[3] for x in v)
for n, v in h[2].items():
    nops, slots, raise_ = v[0][0], v[0][1], v[0][2]
    if not raise_: print(f'  {n:<12} base loop {med(v):7.0f} ticks | {med(itp[2][n]) if n in itp[2] else "-"}'); continue
    b = f'base_n{nops}'; m = itp[2].get(n)
    a = (med(v) - med(h[2][b])) * 2 / 256 if b in h[2] else float('nan')
    mm = (med(m) - med(itp[2][b])) * 2 / 256 if m and b in itp[2] else None
    ca = sorted(set(x[4] for x in v)); cm = sorted(set(x[4] for x in m)) if m else []
    print(f'  {n:<12} {a:7.2f} | ' + (f'{mm:6.2f} | {a - mm:+6.2f}' if mm is not None else '     - |      -') + f'   (count {ca} | {cm})   {nops} nops in the body, {slots} slots in the handler')
