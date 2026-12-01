#!/usr/bin/env python3
"""task_timing v39: where the RSP's time goes - console against the emulator.
usage: compare.py console.txt ares_reference.txt [rows]
Times in RSP cycles (62.5 MHz; COP0 ticks x 4/3). A sample share x the run's length = the time spent there."""
import sys
def load(p):
    t, h, pr = {}, {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2].replace('game_own+ai_l44', '') or '(none)', f[3]), []).append(int(f[5]) * 4 / 3)
        elif f[0] == 'H': h[(f[1], f[2].replace('game_own+ai_l44', ''), f[3])] = [int(x) for x in f[4:8]]
        elif f[0] == 'P':
            d = pr.setdefault((f[1], f[2].replace('game_own+ai_l44', ''), f[3]), {})
            for k, x in enumerate(f[6:22]): d[(int(f[4]), int(f[5], 16) + k)] = int(x)
    return t, h, pr
ht, hh, hp = load(sys.argv[1]); at, ah, ap = load(sys.argv[2]); rows = int(sys.argv[3]) if len(sys.argv) > 3 else 30
mean = lambda v: sum(v) / len(v)
tasks = sorted({k[0] for k in ht})
print('== length of the RSP\'s run, RSP cycles (mean of the runs): console | ares | ares - console')
for cpu in ('idle+bigfifo+frozen', 'idle'):
    for task in tasks:
        for cond in ('(none)', '_st', '_pc'):
            k = (task, cond, cpu)
            if k in ht and k in at: print('   %-10s %-20s %-7s %9.0f | %9.0f | %+7.0f (%+.2f%%)' % (task, cpu, cond, mean(ht[k]), mean(at[k]), mean(at[k]) - mean(ht[k]), (mean(at[k]) / mean(ht[k]) - 1) * 100))
print('== share of the samples with DMA busy, and the time that is (RSP cycles): console | ares')
for k in sorted(hh):
    if k not in ah: continue
    tk = (k[0], k[1], k[2]); hn, hb, hf, hi = hh[k]; an, ab, af, ai = ah[k]; tc, ta = mean(ht[tk]), mean(at[tk])
    print('   %-10s %-20s %-4s samples %6d / %6d | busy %5.2f%% / %5.2f%% | DMA busy %7.0f / %7.0f (%+6.0f) | not busy %7.0f / %7.0f (%+6.0f) | full %.2f%% / %.2f%%, io %.2f%% / %.2f%%' % (
        k[0], k[2], k[1], hn, an, 100 * hb / hn, 100 * ab / an, tc * hb / hn, ta * ab / an, ta * ab / an - tc * hb / hn, tc * (hn - hb) / hn, ta * (an - ab) / an, ta * (an - ab) / an - tc * (hn - hb) / hn,
        100 * hf / hn, 100 * af / an, 100 * hi / hn, 100 * ai / an))
for cpu in ('idle+bigfifo+frozen', 'idle'):
    tot = {}
    for task in tasks:
        k = (task, '_pc', cpu)
        if k not in hp or k not in ap: continue
        hn, an = sum(hp[k].values()), sum(ap[k].values()); tc, ta = mean(ht[k]), mean(at[k])
        for b in set(hp[k]) | set(ap[k]):
            r = (b[0], b[1] & ~15); c = tot.setdefault(r, [0.0, 0.0])
            c[0] += tc * hp[k].get(b, 0) / hn; c[1] += ta * ap[k].get(b, 0) / an
    if not tot: continue
    print('== %s: time per 16 instructions, all tasks together, RSP cycles (busy = DMA busy set): console | ares | ares - console; the %d largest differences' % (cpu, rows))
    sc, sa = sum(v[0] for v in tot.values()), sum(v[1] for v in tot.values())
    for r, v in sorted(tot.items(), key=lambda x: -abs(x[1][1] - x[1][0]))[:rows]:
        print('   %s %03X-%03X  %8.0f | %8.0f | %+7.0f (%+.1f%%)' % ('busy' if r[0] else '    ', r[1] * 4, r[1] * 4 + 60, v[0], v[1], v[1] - v[0], (v[1] / v[0] - 1) * 100 if v[0] else 0))
    print('   total %8.0f | %8.0f | %+7.0f' % (sc, sa, sa - sc))
