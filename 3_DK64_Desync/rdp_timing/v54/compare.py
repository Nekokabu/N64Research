#!/usr/bin/env python3
"""rdp_timing v54: the AI beside the lists (A), the lists in 344 B chunks read and fed by the RSP (G).
usage: compare.py <console results> [ares_reference.txt]"""
import sys
def load(p):
    A = {}; G = {}; order = []
    for l in open(p, encoding='utf-8', errors='replace'):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'A' and len(c) >= 7 and c[5].isdigit(): A[(c[1], c[2], c[3])] = int(c[5]); order.append(('A', c[1], c[2], c[3]))
        if c[0] == 'G' and len(c) >= 8 and c[5].isdigit():
            n = sum(1 for o in order if o[0] == 'G' and o[1] == c[1] and o[2] == c[2])     # the paced feeds by their order: the pace itself depends on the list's clock
            k = '0' if c[2].startswith('read') else ('back to back', 'spread over 30%', 'spread over 60%')[min(n, 2)]
            G[(c[1], c[2], k)] = (int(c[5]), int(c[7])); order.append(('G', c[1], c[2], k))
    return A, G, order
hA, hG, order = load(sys.argv[1]); aA, aG, _ = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
print('A: clocks more than with the AI idle, console (per stereo sample played during the list) | ares')
for k in order:
    if k[0] != 'A' or k[2] == '0': continue
    L = k[1]; b = hA.get((L, '0', 'none')); v = hA[k[1:]]
    if not b: continue
    samples = v / 62500000.0 * int(k[2])
    a = aA.get(k[1:]); ab = aA.get((L, '0', 'none'))
    print('  %-16s %6s Hz %-10s %+8d (%.2f clk per sample) | %s' % (L.replace('.bin', ''), k[2], k[3], v - b, (v - b) / samples, '%+d' % (a - ab) if a and ab else '-'))
print('G: 344 B chunks: clocks per chunk of the RSP feed minus the list read in place , console | ares')
for k in order:
    if k[0] != 'G': continue
    L = k[1]
    if k[2].startswith('read'):
        far = hG.get((L, 'read far(0x700000)', '0'))
        print('  %-16s %-20s %9d  (%+d against 0x700000) | %s' % (L.replace('.bin', ''), k[2], hG[k[1:]][0], hG[k[1:]][0] - far[0] if far else 0, aG.get(k[1:], ('-',))[0]))
    else:
        b = hG.get((L, 'read other_mib', '0')); v = hG[k[1:]]; a = aG.get(k[1:]); ab = aG.get((L, 'read other_mib', '0'))
        if b: print('  %-16s %-14s %-16s %7.1f | %s' % (L.replace('.bin', ''), k[2], k[3], (v[0] - b[0]) / v[1], '%.1f' % ((a[0] - ab[0]) / a[1]) if a and ab else '-'))
