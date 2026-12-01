#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v31. Cache line fills beside the RDP alone (Beetle Adventure Racing (J) intro tasks,
1 MiB FIFO, the VI and the AI as in the game), by how far apart the lines are. Per load: RDP clocks lost per fill =
(t_dp - t_dp without a load) x 1042667 / fills, console | ares, for each task. _alt rows: per round (one instruction + one data fill).
Last run of each row."""
import sys, collections
VI = 781250.0; CLK = 1042667.0
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in 'TL' and len(f) > 6:
            k = (f[1], f[2].replace('game_own+ai_l44', '') or '(none)')
            if f[0] == 'T': t[k] = (int(f[5]) / VI, int(f[6]) / VI, int(f[14]))
            else: l2[k] = int(f[6])
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
tasks = list(collections.OrderedDict((k[0], 1) for k in ht)); rows = list(collections.OrderedDict((k[1], 1) for k in ht))
def per(t, l, task, r):
    k = (task, r); b = (task, '(none)')
    if k not in t or b not in t: return None
    fills = l[k] * (64 if r.startswith('_i') and 'b1' not in r else 1)
    return (t[k][1] - t[b][1]) * CLK / fills if fills else 0.0
print('RDP alone without a load, t_dp [VI] console / ares: ' + '  '.join('%s %.4f / %s' % (t, ht[(t, '(none)')][1], '%.4f' % at[(t, '(none)')][1] if (t, '(none)') in at else '-') for t in tasks))
print('%-10s | clocks per fill, console: %s | ares: %s | fills per VI (console, first task)' % ('load', ' '.join('%9s' % t[4:] for t in tasks), ' '.join('%9s' % t[4:] for t in tasks)))
for r in rows:
    if r == '(none)': continue
    c = [per(ht, hl, t, r) for t in tasks]; a = [per(at, al, t, r) for t in tasks]
    k = (tasks[0], r)
    print('%-10s |                           %s |       %s | %d' % (r, ' '.join('%9.2f' % x if x is not None else '        -' for x in c), ' '.join('%9.2f' % x if x is not None else '        -' for x in a),
          hl[k] * (64 if r.startswith('_i') and 'b1' not in r else 1) / ht[k][1] if k in hl else 0))
print('VI attempts: ' + ','.join(sorted({str(v[2]) for v in ht.values()})))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
