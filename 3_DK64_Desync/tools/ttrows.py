import sys, collections
def load(fn):
    r = collections.OrderedDict()
    for l in open(fn, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: r.setdefault((f[1], f[2]), []).append((int(f[5]), int(f[6]), int(f[7])))
    return r
c = load(sys.argv[1]); ms = [load(x) for x in sys.argv[2:]]
for k in c:
    if not all(k in m for m in ms): continue
    a = c[k][1:] or c[k]; o = '%-10s %-22s' % k
    cd = sum(x[1] for x in a) / len(a)
    for m in ms:
        b = m[k][1:] or m[k]; md = sum(x[1] for x in b) / len(b)
        o += ' %+6.2f%%' % (100 * (md / cd - 1))
    print(o + '   console t_dp %.0f' % cd)
