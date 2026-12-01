#!/usr/bin/env python3
"""rdp_timing v52: RSP instruction timing (R), SP DMA beside the RDP (S0 / S). usage: compare.py <console results> [ares_reference.txt]"""
import sys
def load(p):
    R = {}; S0 = {}; S = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'R' and len(c) >= 7: R[c[1]] = (int(c[2]), float(c[5]), float(c[6]))
        if c[0] == 'S0' and len(c) >= 8: S0[c[1]] = (c[2], int(c[3]), int(c[4]), float(c[6]), float(c[7]))
        if c[0] == 'S' and len(c) >= 10 and c[6].isdigit(): S[(c[1].replace('.bin', ''), c[2])] = (c[3], int(c[4]), int(c[5]), int(c[6]), int(c[7]), float(c[8]), float(c[9]))
    return R, S0, S
hR, hS0, hS = load(sys.argv[1]); aR, aS0, aS = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
print('R: RSP cycles per iteration above the empty loop (the loop itself: console %.3f, ares %.3f cycles)' % (hR['empty_loop'][1], aR['empty_loop'][1]))
print('%-20s %5s %9s %9s %7s   cycles per instruction (console / ares)' % ('test', 'instr', 'console', 'ares', 'diff'))
for k, (n, cyc, net) in hR.items():
    if k == 'empty_loop' or k not in aR: continue
    print('%-20s %5d %9.3f %9.3f %+7.3f   %.3f / %.3f' % (k, n, net, aR[k][2], net - aR[k][2], net / n, aR[k][2] / n))
print()
print('S0: SP DMA with the RDP idle: ticks busy per transfer (console / ares), ticks per transfer with gap and loop (console / ares)')
for k, v in hS0.items():
    a = aS0.get(k)
    print('%-20s %-5s %5d B gap %5d   busy %7.2f / %7.2f   period %8.2f / %8.2f' % (k, v[0], v[1], v[2], v[3], a[3] if a else float('nan'), v[4], a[4] if a else float('nan')))
print()
print('S: RDP clocks lost per transfer = (clock - clock of none) / transfers: console / ares; and the transfer\'s busy ticks relative to the RDP idle (S0): console / ares')
lists = []
for k in hS:
    if k[0] not in lists: lists.append(k[0])
conds = [k for k in hS0]
print('%-20s' % 'condition' + ''.join('%34s' % L for L in lists))
for c in conds:
    row = '%-20s' % c
    for L in lists:
        k = (L, c); b = (L, 'none')
        if k not in hS or b not in hS or not hS[k][4]: row += '%34s' % '-'; continue
        h = (hS[k][3] - hS[b][3]) / hS[k][4]
        a = (aS[k][3] - aS[b][3]) / aS[k][4] if k in aS and b in aS and aS[k][4] else float('nan')
        hb = hS[k][5] / hS0[c][3] if hS0[c][3] else 0; ab = aS[k][5] / aS0[c][3] if k in aS and c in aS0 and aS0[c][3] else float('nan')
        row += '  %6.1f / %6.1f  x%.2f / x%.2f' % (h, a, hb, ab)
    print(row)
