#!/usr/bin/env python3
# task_timing v55: the RDP alone under one bus load at a time; the time of every 128 bytes of the list (F lines).
#   python3 compare.py console.txt [model.txt] [window bytes, default 4096]
# For each task: the ticks per window with the polling loop alone, and what each load adds to it (console | model).
import sys, statistics as st
def load(fn):
    T = {}; F = {}
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 7: T.setdefault((f[1], f[2]), []).append((int(f[5]), int(f[6])))
        elif f[0] == 'F' and len(f) > 5: F.setdefault((f[1], f[2].replace('+bigfifo+frozen', '')), []).append([int(x, 16) for x in f[5].split()])
    return T, F
args = [a for a in sys.argv[1:] if not a.isdigit()]; W = next((int(a) for a in sys.argv[1:] if a.isdigit()), 4096) // 128
hT, hF = load(args[0]); mT, mF = load(args[1] if len(args) > 1 else 'ares_reference.txt')
print('== DP interrupt (ticks from the unfreeze, median): console | model | model - console')
for k in hT:
    a = st.median(x[1] for x in hT[k]); b = st.median(x[1] for x in mT[k]) if k in mT else None
    print(f'  {k[0]:<10} {k[1]:<24} {a:8.0f} | ' + (f'{b:8.0f} | {100 * (b / a - 1):+5.2f}%' if b else '-'))
rows = list(dict.fromkeys(k[1] for k in hF)); base = rows[0]
def win(F, d, r, i):   # mean of the runs
    return st.mean(sum(run[i:i + W]) for run in F[(d, r)] if len(run) >= i + W) if (d, r) in F and any(len(run) >= i + W for run in F[(d, r)]) else None
for d in dict.fromkeys(k[0] for k in hF):
    n = min(len(run) for run in hF[(d, base)])
    print(f'\n== {d}: ticks per {W * 128} bytes of the list with {base}, and what each load adds (console | model)')
    print('  from byte ' + f'{base:>19}' + ''.join(f'{r.replace("off_trace", "") or r:>19}' for r in rows[1:]))
    for i in range(0, n - W + 1, W):
        a = win(hF, d, base, i); b = win(mF, d, base, i)
        line = f'  {i * 128:8d}  {a:8.0f} | {b:8.0f}' if b is not None else f'  {i * 128:8d}  {a:8.0f} |        -'
        for r in rows[1:]:
            x = win(hF, d, r, i); y = win(mF, d, r, i)
            line += f'  {100 * (x / a - 1):+6.1f}% | ' + (f'{100 * (y / b - 1):+6.1f}%' if y is not None and b else '      -')
        print(line)
