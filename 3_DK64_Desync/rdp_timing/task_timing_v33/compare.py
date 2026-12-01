#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v33. Cache line fills beside the RDP alone (idle+bigfifo+frozen: t_dp) and beside
the task (idle: t_sp), with the VI off / on and the AI off / on. RDP clocks lost per fill = (time - time without a load under the
same VI and AI) x 1042667 / fills, console | ares, for each task. Last run of each row."""
import sys, collections
VI = 781250.0; CLK = 1042667.0
PRE = ('vi_off', 'game_own+ai_l44', 'game_own_l44')
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in 'TL' and len(f) > 6:
            m = 0 if f[3] == 'idle' else 1
            pre = next(x for x in PRE if f[2].startswith(x))
            k = (f[1], pre, m, f[2][len(pre):] or '(none)')
            if f[0] == 'T': t[k] = (int(f[5 + m]) / VI, int(f[14]))
            else: l2[k] = int(f[5 + m])
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
tasks = list(collections.OrderedDict((k[0], 1) for k in ht))
def per(t, l, task, pre, m, r):
    k = (task, pre, m, r); b = (task, pre, m, '(none)')
    return (t[k][0] - t[b][0]) * CLK / l[k] if k in t and b in t and l.get(k) else None
fmt = lambda x: '%9.2f' % x if x is not None else '        -'
for pre in ('vi_off', 'game_own_l44', 'game_own+ai_l44'):
    for m, title in ((1, 'beside the RDP alone'), (0, 'beside the task, until the RSP is done')):
        rows = list(collections.OrderedDict((k[3], 1) for k in ht if k[1] == pre and k[2] == m))
        if not rows: continue
        print('== %s, %s; without a load [VI] console / ares: %s' % (pre, title, '  '.join('%s %.4f / %s' % (t[4:], ht[(t, pre, m, '(none)')][0], '%.4f' % at[(t, pre, m, '(none)')][0] if (t, pre, m, '(none)') in at else '-') for t in tasks)))
        for r in rows:
            if r == '(none)': continue
            print('   %-10s | clocks per fill, console: %s | ares: %s' % (r, ' '.join(fmt(per(ht, hl, t, pre, m, r)) for t in tasks), ' '.join(fmt(per(at, al, t, pre, m, r)) for t in tasks)))
print('VI attempts (VI rows): ' + ','.join(sorted({str(v[1]) for k, v in ht.items() if k[1] != 'vi_off'})))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
