# tt98tri.py <console> <model> <triangle log>: task_timing v98: the time of single drawing commands = the difference of
# two neighbouring cuts (rows kNNNN_pXXXX), console and model, in RDP clocks, beside what the model's triangle log
# (ARES_TRI_LOG=1 ARES_TASK_LOG=1; the lists in the order k4230, k4769, k5000, two runs each) says about them.
# Output: list, cut from-to, mode (a/b/c/x/r), triangles, spans, pixels, spans failing the depth test as a whole,
# share of the tested pixels that pass, console clocks, model clocks, console - model.
import sys, re, collections
def load(fn):
    T = collections.defaultdict(list)
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        m = re.match(r'(k\d+)_p(\d+)$', f[2]) if len(f) > 7 and f[0] == 'T' else None
        if m: T[(m.group(1), int(m.group(2)))].append(int(f[6]))
    return {k: sum(v) / len(v) for k, v in T.items()}
def trilog(fn):
    L = [l for l in open(fn, errors='replace') if l.startswith('TRI') or l.startswith('RECT')]
    out = {}; pos = 0
    for name, n in (('k4230', 1244), ('k4769', 368), ('k5000', 374)):
        rows = []
        for l in L[pos:pos + n]:
            d = {a: float(b) for a, b in re.findall(r'(\w+)=([-\d.]+)', l)}
            d['rect'] = l.startswith('RECT'); rows.append(d)
        out[name] = rows; pos += 2 * n
    return out
def mode(d):
    if d['rect']: return 'r'
    if not d['zc']: return 'x'
    return 'a' if d['ir'] and d['zu'] else 'b' if d['ir'] else 'c'
def rows(cfn, mfn, tfn):
    c = load(cfn); m = load(mfn); t = trilog(tfn); out = []
    for name in ('k4230', 'k4769', 'k5000'):
        cuts = sorted(k[1] for k in c if k[0] == name)
        for a, b in zip(cuts, cuts[1:]):
            if b - a > 4 or (name, a) not in m or (name, b) not in m: continue
            tr = t[name][a:b]
            out.append(dict(list=name, a=a, b=b, mode=''.join(sorted(set(mode(d) for d in tr))), n=b - a,
                spans=sum(d.get('spans', d.get('rows', 0)) for d in tr), px=sum(d.get('px', 0) for d in tr), hid=sum(d.get('hid', 0) for d in tr),
                zpass=sum(d.get('zpass', 0) for d in tr), zpx=sum(d.get('zpx', 0) for d in tr), lines=sum(d.get('lines', 0) for d in tr),
                cyc=sum(d['cyc'] for d in tr), con=(c[(name, b)] - c[(name, a)]) * 4 / 3, mod=(m[(name, b)] - m[(name, a)]) * 4 / 3))
    return out
if __name__ == '__main__':
    for r in rows(*sys.argv[1:4]):
        print(f"{r['list']} {r['a']:4d}-{r['b']:4d} {r['mode']:2s} n={r['n']} spans={r['spans']:4.0f} px={r['px']:6.0f} hid={r['hid']:3.0f} pass={r['zpass'] / max(1, r['zpx']):4.2f} console={r['con']:7.0f} model={r['mod']:7.0f} {r['con'] - r['mod']:+6.0f}")
