#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v30. CPU bus traffic beside a real task (Beetle Adventure Racing (J) intro), waiting
without a register read. Per task and load: the time (VI), its increase over the row without a load, the loads done and the
increase per load in RDP clocks (1 VI = 1042667 clocks), console and ares.
  idle                = the game's 8 KiB FIFO: go -> RSP done
  +bigfifo+frozen     = 1 MiB FIFO, the RDP frozen: the RSP alone (go -> RSP done), then the RDP alone (unfreeze -> DP interrupt)
Last run of each row."""
import sys, collections
VI = 781250.0; CLK = 1042667.0
def load(p):
    t = collections.OrderedDict(); l2 = {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T': t[(f[1], f[3], f[2].replace('game_own+ai_l44', '') or '(none)')] = (int(f[5]) / VI, int(f[6]) / VI, int(f[14]))
        if f[0] == 'L': l2[(f[1], f[3], f[2].replace('game_own+ai_l44', '') or '(none)')] = (int(f[5]), int(f[6]))
    return t, l2
ht, hl = load(sys.argv[1]); at, al = load(sys.argv[2]) if len(sys.argv) > 2 else ({}, {})
def line(k, col, cnt, t, l, base):
    if k not in t: return '       -'
    x = t[k][col]; n = l[k][cnt]; b = t[base][col]
    return '%.4f %+.4f %6d %6.2f' % (x, x - b, n, (x - b) * CLK / n if n and k != base else 0)
for task in collections.OrderedDict((k[0], 1) for k in ht):
    for mode, parts in (('idle', (('go -> RSP done', 0, 0),)), ('idle+bigfifo+frozen', (('the RSP alone', 0, 0), ('the RDP alone', 1, 1)))):
        rows = [k for k in ht if k[0] == task and k[1] == mode]
        if not rows: continue
        for name, col, cnt in parts:
            print('== %s  %s: %s   (time [VI], increase, loads, clocks per load)  console | ares%s' % (task, mode, name, '   attempts %s' % ','.join(sorted({str(ht[k][2]) for k in rows}))))
            base = (task, mode, '(none)')
            for k in rows:
                print('   %-14s %s | %s' % (k[2], line(k, col, cnt, ht, hl, base), line(k, col, cnt, at, al, base)))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
