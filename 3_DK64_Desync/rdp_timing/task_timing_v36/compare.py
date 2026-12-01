#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v36. Cache line fills that jump about (data, instructions) and stores, in megabyte 4, beside the task (idle: t_sp) and beside the RDP alone (idle+bigfifo+frozen: t_dp).
RDP clocks lost per fill = (time - time of the row without a load in the same group) x 1041667 / fills, console | ares, for each task.
A group = the same VI, AI and RSP activity (the part of the vi column before the load suffix). Last run of each row."""
import sys, collections, re
VI = 781250.0; CLK = 1041667.0
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in 'TL' and len(f) > 6:
            m = 0 if f[3] == 'idle' else 1
            g = re.match(r'^(.*?)(_(?:d|i|s|chase)\w*)?$', f[2])
            k = (f[1], g.group(1), m, g.group(2) or '(none)')
            if f[0] == 'T': t[k] = (int(f[5 + m]) / VI, int(f[14]))
            else: l2[k] = int(f[5 + m])
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
tasks = list(collections.OrderedDict((k[0], 1) for k in ht))
def per(t, l, task, pre, m, r):
    k = (task, pre, m, r); b = (task, pre, m, '(none)')
    return (t[k][0] - t[b][0]) * CLK / (l[k] * (64 if r.startswith('_i') else 1)) if k in t and b in t and l.get(k) else None
fmt = lambda x: '%9.2f' % x if x is not None else '        -'
for pre, m in collections.OrderedDict(((k[1], k[2]), 1) for k in ht):
    rows = list(collections.OrderedDict((k[3], 1) for k in ht if k[1] == pre and k[2] == m))
    print('== %s, %s; without a load [VI] console / ares: %s' % (pre, 'beside the RDP alone' if m else 'beside the task, until the RSP is done', '  '.join('%s %.4f / %s' % (t[4:], ht[(t, pre, m, '(none)')][0], '%.4f' % at[(t, pre, m, '(none)')][0] if (t, pre, m, '(none)') in at else '-') for t in tasks)))
    for r in rows:
        if r == '(none)': continue
        print('   %-11s | clocks per fill, console: %s | ares: %s | fills per VI %d' % (r, ' '.join(fmt(per(ht, hl, t, pre, m, r)) for t in tasks), ' '.join(fmt(per(at, al, t, pre, m, r)) for t in tasks), hl[(tasks[0], pre, m, r)] / ht[(tasks[0], pre, m, r)][0]))
print('VI attempts: ' + ','.join(sorted({str(v[1]) for v in ht.values()})))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
