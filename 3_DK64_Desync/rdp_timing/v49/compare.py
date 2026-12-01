#!/usr/bin/env python3
"""rdp_timing v49: narrow spans by Z_COMPARE / Z_UPDATE / IMAGE_READ. usage: compare.py <console results> [ares_reference.txt]"""
import sys
def load(p):
    d = {}
    for l in open(p, encoding='utf-8', errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'E' and len(f) >= 8: d[(f[1], int(f[2]), f[3])] = float(f[7])
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
ws = sorted({k[1] for k in hw})
print('clk/span console / ares v13 (difference)')
print('%-20s %-5s' % ('case', 'z') + ''.join('%24s' % ('w%d' % w) for w in ws))
seen = []
for k in hw:
    if (k[0], k[2]) in seen: continue
    seen.append((k[0], k[2]))
    print('%-20s %-5s' % (k[0], k[2]) + ''.join('  %7.2f/%7.2f %+6.1f' % (hw[(k[0], w, k[2])], ar[(k[0], w, k[2])], hw[(k[0], w, k[2])] - ar[(k[0], w, k[2])]) if (k[0], w, k[2]) in hw else '%24s' % '-' for w in ws))
