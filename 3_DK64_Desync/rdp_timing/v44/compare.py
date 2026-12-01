#!/usr/bin/env python3
"""rdp_timing v44: wide spans, console vs ares. usage: compare.py <console results> [ares_reference.txt]"""
import sys
def load(p):
    out = {}
    for line in open(p, encoding='utf-8', errors='replace'):
        f = line.rstrip('\n').split('\t')
        if f[0] != 'W' or len(f) < 11: continue
        out[(f[1], int(f[2]))] = dict(clock=int(f[6]), span=float(f[7]), px=float(f[8]), bclk=float(f[9]), probe=int(f[10]))
    return out
hw = load(sys.argv[1]); ares = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
cases = []; widths = []
for c, w in hw:
    if c not in cases: cases.append(c)
    if w not in widths: widths.append(w)
widths.sort()
print('clk per span: console / ares (ratio), and the console bytes per RDP clock')
print('%-12s' % 'case' + ''.join('%22s' % ('w%d' % w) for w in widths))
for c in cases:
    row = '%-12s' % c
    for w in widths:
        h = hw.get((c, w)); a = ares.get((c, w))
        if h and a and h['clock']: row += '  %6.1f/%6.1f %.3f' % (h['span'], a['span'], h['span'] / a['span'])
        else: row += '%22s' % '-'
    print(row)
print()
print('%-12s' % 'B/clk hw' + ''.join('%22s' % ('w%d' % w) for w in widths))
for c in cases:
    print('%-12s' % c + ''.join('%22.3f' % hw[(c, w)]['bclk'] if (c, w) in hw else '%22s' % '-' for w in widths))
print('\nper-pixel increment 318 -> 638 px (clk/px), console / ares:')
for c in cases:
    if (c, 318) in hw and (c, 638) in hw and (c, 638) in ares:
        print('  %-12s %.3f / %.3f' % (c, (hw[(c, 638)]['span'] - hw[(c, 318)]['span']) / 320, (ares[(c, 638)]['span'] - ares[(c, 318)]['span']) / 320))
