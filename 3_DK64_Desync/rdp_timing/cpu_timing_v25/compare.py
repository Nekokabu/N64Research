#!/usr/bin/env python3
# cpu_timing v25: console result against the model.   python3 compare.py console.txt [model.txt]
import sys, statistics as st, collections
def load(fn):
    w = collections.defaultdict(list); v = {}; order = []
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'W' and len(f) >= 4: w[f[1]].append(int(f[3]))
        elif f[0] == 'V' and len(f) >= 12: v[f[1]] = f[2:]; order.append(f[1])
    return w, v, order
h, hv, order = load(sys.argv[1]); m, _, _ = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
print('== CPU cycles per round of the loop beyond the same loop with a nop: console | model | console - model   (ticks of 512 rounds: console (spread) | model)')
for n in order:
    if n not in h: continue
    base = hv[n][0]; t = st.median(h[n]); mm = st.median(m[n]) if n in m else None
    if not base: print(f'  {n:<13} the loop {t * 2 / 512:6.2f} cycles a round ({t:.0f} ticks) | {mm if mm is not None else "-"}   {hv[n][-1]}'); continue
    a = (t - st.median(h[base])) * 2 / 512; b = (mm - st.median(m[base])) * 2 / 512 if mm is not None and base in m else None
    print(f'  {n:<13} {a:7.2f} | ' + (f'{b:7.2f} | {a - b:+6.2f}' if b is not None else '      - |      -') + f'   ({t:7.0f} ({max(h[n]) - min(h[n])}) | {mm if mm is not None else "-":>7})   {hv[n][-1]}')
