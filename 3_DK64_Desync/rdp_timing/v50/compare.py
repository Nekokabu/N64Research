#!/usr/bin/env python3
"""rdp_timing v50: rows cut by the scissor in Y (G) and depth spans by the depth buffer's megabyte (F).
usage: compare.py <console results> [ares_reference.txt]"""
import sys
def load(p):
    g = {}; f = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'G' and len(c) >= 10: g[(c[1], c[2], int(c[3]))] = (int(c[4]), int(c[5]), int(c[6]), float(c[9]))
        if c[0] == 'F' and len(c) >= 9: f[(c[1], c[2], int(c[3]), c[4])] = float(c[8])
    return g, f
hg, hf = load(sys.argv[1]); ag, af = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
print('G: clk per primitive, console / ares v14; "extra" = above the same case and width with the same rows inside (in8 / in80) and nothing cut; per row = extra / rows cut')
base = {'above4_in8': 'in8', 'above16_in8': 'in8', 'above64_in8': 'in8', 'in8_below4': 'in8', 'in8_below16': 'in8', 'in8_below64': 'in8',
        'above16_in80_below16': 'in80', 'above64_in80_below64': 'in80'}
for k in hg:
    a, i, b, v = hg[k]; ar = ag.get(k, (0, 0, 0, float('nan')))[3]
    s = '%-10s %-22s w%-3d above %2d in %2d below %2d  %9.2f / %9.2f' % (k[0], k[1], k[2], a, i, b, v, ar)
    if k[1] in base and (k[0], base[k[1]], k[2]) in hg:
        e = v - hg[(k[0], base[k[1]], k[2])][3]; s += '   extra %+8.2f  per row %+6.2f' % (e, e / (a + b))
    elif i == 0: s += '   per row %6.2f' % (v / (a + b))
    print(s)
print()
print('F: clk per span, console / ares v14 (difference); ares runs with its estimated pass rate, so compare "far" rows first')
ws = sorted({k[2] for k in hf}); seen = []
print('%-10s %-20s %-5s' % ('layout', 'case', 'z') + ''.join('%24s' % ('w%d' % w) for w in ws))
for k in hf:
    if (k[0], k[1], k[3]) in seen: continue
    seen.append((k[0], k[1], k[3]))
    print('%-10s %-20s %-5s' % (k[0], k[1], k[3]) + ''.join('  %7.2f/%7.2f %+6.1f' % (hf[(k[0], k[1], w, k[3])], af.get((k[0], k[1], w, k[3]), float('nan')), hf[(k[0], k[1], w, k[3])] - af.get((k[0], k[1], w, k[3]), float('nan'))) if (k[0], k[1], w, k[3]) in hf else '%24s' % '-' for w in ws))
print()
print('F: same megabyte / other megabyte (console), per case and width')
for k in hf:
    if not k[0].endswith('_same'): continue
    o = (k[0].replace('_same', '_other'), k[1], k[2], k[3])
    if o in hf and hf[o]: print('%-4s %-20s w%-3d %-5s same %7.2f other %7.2f  ratio %.3f  diff %+6.1f' % (k[0][:3], k[1], k[2], k[3], hf[k], hf[o], hf[k] / hf[o], hf[k] - hf[o]))
