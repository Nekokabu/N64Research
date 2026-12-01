#!/usr/bin/env python3
"""rdp_timing v45: VI slowdown by VI origin (same megabyte as the RDP target or not) and colour image width.
usage: compare.py <console results> [ares_reference.txt]   (console rows with alive = 0 are left out)"""
import sys
def load(path):
    rows = []
    for line in open(path, encoding='utf-8', errors='replace'):
        f = line.rstrip('\n').split('\t')
        if f[0] != 'V' or len(f) < 18: continue
        rows.append(dict(pas=int(f[1]), case=f[2], mode=f[3], origin=f[4], clock=int(f[9]), ratio=float(f[11]), before=int(f[13]), after=int(f[14]), attempts=int(f[16]), alive=int(f[17])))
    return rows
hw = load(sys.argv[1]); ares = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
cases = []; cols = []
for r in hw:
    if r['case'] not in cases: cases.append(r['case'])
    k = (r['mode'], r['origin'])
    if r['mode'] != 'vi_off' and k not in cols: cols.append(k)
def cell(rows, c, k, use_alive):
    v = [r for r in rows if r['case'] == c and (r['mode'], r['origin']) == k and (r['alive'] or not use_alive)]
    return sum(r['ratio'] for r in v) / len(v) if v else None
for title, rows, ua in (('console (alive rows): ratio to the VI off', hw, True), ('ares series v13 harness', ares, False)):
    print('== %s ==' % title)
    print('%-10s' % 'case' + ''.join('%22s' % (m[:4] + ' ' + o[:8]) for m, o in cols))
    for c in cases:
        print('%-10s' % c + ''.join(('%22.4f' % x) if x else '%22s' % 'dead' for x in (cell(rows, c, k, ua) for k in cols)))
    print()
dead = [r for r in hw if not r['alive']]
print('dead rows: %d of %d' % (len(dead), len(hw)))
print('VI-off clock console / ares:')
for c in cases:
    h = [r['clock'] for r in hw if r['case'] == c and r['mode'] == 'vi_off']; a = [r['clock'] for r in ares if r['case'] == c and r['mode'] == 'vi_off']
    if h and a: print('  %-10s %8d %8d  %.3f' % (c, min(h), min(a), min(h) / min(a)))
