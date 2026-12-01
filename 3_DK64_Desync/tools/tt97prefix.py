# tt97prefix.py <console> <model>: task_timing v97 / v98: the RDP alone on a list cut after n drawing commands (rows
# q_off_pNNNN, or kNNNN_pNNNN for one list). Per list and cut: the console's time (ticks of Count), model - console so
# far (ticks), what the step since the cut before adds to it (clocks), and the kinds of drawing in that step (P line:
# triangles of mode a / b / c / x, texture rectangles, fill rectangles).
import sys, collections, re
def load(fn):
    T = collections.defaultdict(list); P = {}
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        m = re.search(r'_p(\d+)$', f[2]) if len(f) > 7 and f[0] == 'T' else None
        if m: T[(f[1], int(m.group(1)))].append(int(f[6]))
        if f[0] == 'P' and len(f) > 10: P[(f[1], int(f[3]))] = [int(x) for x in f[5:11]]
    return {k: sum(v) / len(v) for k, v in T.items()}, P
c, cp = load(sys.argv[1]); m, mp = load(sys.argv[2])
for d in sorted(set(k[0] for k in c)):
    print(d, ' cut  console  model-console  step (clocks)  a/b/c/x/tex/fill in the step')
    prev = None; pk = None; pn = None
    for n in sorted(k[1] for k in c if k[0] == d):
        if (d, n) not in m: continue
        dd = m[(d, n)] - c[(d, n)]; kept = cp.get((d, n))
        new = pn is None or n - pn > 32
        step = [a - b for a, b in zip(kept, pk)] if kept and pk and not new else kept
        print(f'  {n:5d} {c[(d, n)]:9.0f} {dd:+7.0f}  {"" if prev is None or new else format((dd - prev) * 4 / 3, "+7.0f"):>7s}  {step}')
        prev = dd; pk = kept; pn = n
