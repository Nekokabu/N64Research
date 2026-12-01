#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: task_timing v29 (also reads v25 to v28 files). v29: every row is game_own+ai_l44, the suffix = how the CPU waits for the RSP (see the header of the result file); the last line of a task compares the game (logger, CPU waiting in a loop reading SP_STATUS) with the _spin_sp row, which waits in the same loop. v28: the base row is game_own+ai_l44 (the task started where the game starts it, the AI playing). Beetle Adventure Racing (J) intro tasks replayed with the game's own 8 KiB FIFO and
the CPU polling, the VI showing different places and the AI playing or not (the vi column). Times in VI (781250 COP0 ticks), last run.
For each task: go -> RSP halt, go -> DP interrupt, and the same minus the 'game' row (v24's condition: our status picture in megabyte 7);
console DPC_TMEM / DPC_BUFBUSY minus the 'game' row in RDP clocks (ares does not count them; on the console BUFBUSY counts while
commands are waiting or in work, PIPEBUSY follows DPC_CLOCK from the first DP_END write on). A row marked INVALID had no VI (attempts 0).
IN_GAME: the same frame in the game's own log with the CPU waiting (bar_tasklog, hook_idle; console hw_006, ares series v25):
go -> RSP done (ares: series v27). The question: what the game has beyond the replay started on the game's line."""
import sys, collections
VI = 781250.0
IN_GAME = {'bar_s1716': (10, 0.689, 0.683), 'bar_s1727': (21, 0.587, 0.574), 'bar_s1745': (39, 0.826, 0.803), 'bar_s1772': (66, 1.599, 1.555)}   # console hw_006, ares series v27
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) >= 15 and f[3] == 'idle':
            x = [int(f[5]) / VI, int(f[6]) / VI, int(f[14])] + ([int(f[15]), int(f[16]), int(f[17])] if len(f) >= 18 else [0, 0, 0]) + [int(f[10])]
            d.setdefault(f[1], collections.OrderedDict())[f[2]] = x          # the last run stays
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
for n, v in hw.items():
    base = next((k for k in ('game_own+ai_l44', 'game_own+ai_l333', 'game') if k in v), None)
    g = v.get(base); a = ar.get(n, {}); ag = a.get(base)
    ig = IN_GAME.get(n)
    print('== %s%s' % (n, ('   in the game (frame %d, CPU waiting): go -> RSP done console %.3f, ares %.3f; minus the ' + base + ' row: console %+.3f, ares %+.3f') %
          (ig[0], ig[1], ig[2], ig[1] - g[0], ig[2] - ag[0]) if ig and g and ag else ''))
    print('   %-17s | console: RSP    DP   | minus base: RSP     DP    | TMEM   BUFBUSY minus game [clk] | ares: RSP    DP   minus game: RSP     DP   | VI attempts' % 'vi')
    for k, x in v.items():
        y = a.get(k)
        print('   %-17s |        %.3f %.3f |          %+.3f %+.3f |  %+7d  %+7d              |      %s | %d' % (k, x[0], x[1], x[0] - g[0] if g else 0, x[1] - g[1] if g else 0,
              x[3] - g[3] if g else 0, x[5] - g[5] if g else 0,
              '%.3f %.3f            %+.3f %+.3f' % (y[0], y[1], y[0] - ag[0], y[1] - ag[1]) if y and ag else '-', x[2]) + ('   INVALID (no VI)' if x[2] == 0 and not k.startswith('vi_off') else ''))
    sp = 'game_own+ai_l44_spin_sp'
    if sp in v:
        print('   rounds of the wait loop (console): ' + ', '.join('%s %d' % (k.split('_spin_')[1], x[6]) for k, x in v.items() if '_spin_' in k))
        if ig: print('   in the game minus the %s row (the same wait loop): console %+.4f VI (%+.1f%%), ares %s' % (sp, ig[1] - v[sp][0], 100 * (ig[1] - v[sp][0]) / v[sp][0], '%+.4f' % (ig[2] - a[sp][0]) if sp in a else '-'))
    if 'game_own_l44' in v and 'game_own_l333' in v: print('   start on half-line 44 minus 333 (RSP): console %+.4f, ares %s; with the AI: console %s, ares %s' % (v['game_own_l44'][0] - v['game_own_l333'][0], '%+.4f' % (a['game_own_l44'][0] - a['game_own_l333'][0]) if 'game_own_l44' in a and 'game_own_l333' in a else '-', '%+.4f' % (v['game_own+ai_l44'][0] - v['game_own+ai_l333'][0]) if 'game_own+ai_l333' in v and 'game_own+ai_l44' in v else '-', '%+.4f' % (a['game_own+ai_l44'][0] - a['game_own+ai_l333'][0]) if 'game_own+ai_l333' in a and 'game_own+ai_l44' in a else '-'))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:100])
