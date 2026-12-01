#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v38. The game's own CPU bus traffic (as the emulator made it during this task in the
game) replayed beside the task (idle: go -> RSP done) and beside the RDP alone (idle+bigfifo+frozen: unfreeze -> DP interrupt).
Times in VI; 'replay - walk' = what the replayed fills cost (the table's own reads are in both), per fill in RDP clocks.
IN_GAME: the frame in the game, go -> RSP done [VI]: CPU waiting (console hw_006; the emulator), normal run of the emulator (the trace's run)."""
import sys, collections
VI = 781250.0; CLK = 1041667.0
IN_GAME = {'bar_s1716': (10, 0.689, 0.914), 'bar_s1727': (21, 0.587, 0.779)}
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] in 'TL' and len(f) > 6:
            m = 0 if f[3] == 'idle' else 1
            k = (f[1], m, f[2].replace('game_own+ai_l44', '') or '(none)')
            if f[0] == 'T': t[k] = int(f[5 + m]) / VI
            else: l2[k] = int(f[5 + m])
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
for task in collections.OrderedDict((k[0], 1) for k in ht):
    for m, title in ((0, 'beside the task, go -> RSP done'), (1, 'beside the RDP alone')):
        rows = [k[2] for k in ht if k[0] == task and k[1] == m]
        if not rows: continue
        print('== %s, %s%s' % (task, title, '   (in the game: frame %d, CPU waiting console %.3f; the emulator\'s normal run, where the trace is from, %.3f)' % IN_GAME[task] if task in IN_GAME and m == 0 else ''))
        for r in rows:
            k = (task, m, r); a = at.get(k)
            print('   %-12s console %.4f (entries %6d) | ares %s' % (r, ht[k], hl.get(k, 0), '%.4f (entries %6d)' % (a, al.get(k, 0)) if a is not None else '-'))
        for r in ('_replay', '_fast'):
            k = (task, m, r); w = (task, m, '_walk'); n0 = (task, m, '(none)')
            if k in ht and w in ht:
                base = w if r == '_replay' else n0
                c = ht[k] - ht[base]; a = at[k] - at[base] if k in at and base in at else None
                print('   %s - %s: console %+.4f VI (%.2f clk per entry) | ares %s | console / ares %s' % (r, base[2], c, c * CLK / max(1, hl[k]), '%+.4f VI (%.2f)' % (a, a * CLK / max(1, al[k])) if a is not None else '-', '%.3f' % (c / a) if a else '-'))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
