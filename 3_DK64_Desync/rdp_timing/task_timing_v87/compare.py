#!/usr/bin/env python3
# task_timing v56: the time of every command of the RDP alone (P lines: every change of DPC_CURRENT).
#   python3 compare.py console.txt [model.txt] [window bytes, default 4096]
# For each task and row: the number of changes, and the ticks per window of the list (console | model).
# The console's pointer stands 23 to 32 words past the command in work; the console's windows are taken 208 bytes on.
import sys, statistics as st
def load(fn):
    P = {}
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'P' and len(f) > 5:
            t = c = 0; rows = [(0, 0)]
            for tok in f[5].split():
                a, b = (int(x, 16) for x in tok.split('.')); t += a; c += b * 8; rows.append((t, c))
            P.setdefault((f[1], f[2].replace('+bigfifo+frozen', '')), []).append(rows)
    return P
def t_at(rows, target):
    for t, c in rows:
        if c >= target: return t
    return rows[-1][0]
args = [a for a in sys.argv[1:] if not a.isdigit()]; W = next((int(a) for a in sys.argv[1:] if a.isdigit()), 4096)
h = load(args[0]); m = load(args[1] if len(args) > 1 else 'ares_reference.txt')
for k in h:
    a = h[k][-1]; b = m[k][-1] if k in m else None
    print(f'== {k[0]} {k[1]}: changes {len(a) - 1} | {len(b) - 1 if b else "-"}, bytes {a[-1][1]} | {b[-1][1] if b else "-"}, ticks to the last change {a[-1][0]} | {b[-1][0] if b else "-"}')
    if not b: continue
    for c0 in range(0, b[-1][1] - W + 1, W):
        x = st.mean(t_at(r, c0 + W + 208) - t_at(r, c0 + 208) for r in h[k]); y = st.mean(t_at(r, c0 + W) - t_at(r, c0) for r in m[k])
        print(f'   {c0:7d}  {x:8.0f} | {y:8.0f}  {100 * (y / x - 1) if x else 0:+6.1f}%')
