#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v32. Cache line fills with a pause after each, beside the RDP alone
(idle+bigfifo+frozen: t_dp) and beside the task (idle: t_sp). RDP clocks lost per fill = (time - time without a load) x 1042667 / fills,
console | ares, for each task; then the fills per VI of the first task. Last run of each row."""
import sys, collections
VI = 781250.0; CLK = 1042667.0
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in 'TL' and len(f) > 6:
            m = 0 if f[3] == 'idle' else 1
            k = (f[1], m, f[2].replace('game_own+ai_l44', '') or '(none)')
            if f[0] == 'T': t[k] = (int(f[5 + m]) / VI, int(f[14]))
            else: l2[k] = int(f[5 + m])
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
tasks = list(collections.OrderedDict((k[0], 1) for k in ht))
def per(t, l, task, m, r):
    k = (task, m, r); b = (task, m, '(none)')
    return (t[k][0] - t[b][0]) * CLK / l[k] if k in t and b in t and l.get(k) else None
fmt = lambda x: '%9.2f' % x if x is not None else '        -'
for m, title in ((1, 'beside the RDP alone'), (0, 'beside the task (8 KiB FIFO), until the RSP is done')):
    rows = list(collections.OrderedDict((k[2], 1) for k in ht if k[1] == m))
    if not rows: continue
    print('== %s; without a load [VI] console / ares: %s' % (title, '  '.join('%s %.4f / %s' % (t[4:], ht[(t, m, '(none)')][0], '%.4f' % at[(t, m, '(none)')][0] if (t, m, '(none)') in at else '-') for t in tasks)))
    print('%-13s | clocks per fill, console: %s | ares: %s | fills per VI' % ('load', ' '.join('%9s' % t[4:] for t in tasks), ' '.join('%9s' % t[4:] for t in tasks)))
    for r in rows:
        if r == '(none)': continue
        k = (tasks[0], m, r)
        print('%-13s |                           %s |       %s | %d' % (r, ' '.join(fmt(per(ht, hl, t, m, r)) for t in tasks), ' '.join(fmt(per(at, al, t, m, r)) for t in tasks), hl[k] / ht[k][0] if k in hl else 0))
print('VI attempts: ' + ','.join(sorted({str(v[1]) for v in ht.values()})))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
