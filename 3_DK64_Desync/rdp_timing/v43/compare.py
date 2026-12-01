#!/usr/bin/env python3
"""rdp_timing v43: VI slowdown per span class and VI mode, console vs ares.
usage: compare.py <console results> [ares_reference.txt]
Only console rows whose VI was alive (last column 1: both probes above the VI-off probe) count; dead rows are listed separately."""
import sys, collections
def load(path):
    rows = []
    for line in open(path, encoding='utf-8', errors='replace'):
        f = line.rstrip('\n').split('\t')
        if f[0] != 'V' or len(f) < 17: continue
        rows.append(dict(pas=int(f[1]), case=f[2], mode=f[3], clock=int(f[8]), ratio=float(f[10]),
                         probe_off=int(f[11]), before=int(f[12]), after=int(f[13]), vcur=int(f[14]), attempts=int(f[15]), alive=int(f[16])))
    return rows
hw = load(sys.argv[1])
ares = load(sys.argv[2] if len(sys.argv) > 2 else 'ares_reference.txt')
modes = []; cases = []
for r in hw:
    if r['mode'] not in modes: modes.append(r['mode'])
    if r['case'] not in cases: cases.append(r['case'])
def table(rows, title, use_alive=True):
    if not use_alive: rows = [dict(r, alive=1) for r in rows]
    print(title)
    print('%-15s' % 'case' + ''.join('%18s' % m for m in modes if m != 'vi_off'))
    for c in cases:
        out = '%-15s' % c
        for m in modes:
            if m == 'vi_off': continue
            v = [r for r in rows if r['case'] == c and r['mode'] == m and r['alive']]
            dead = [r for r in rows if r['case'] == c and r['mode'] == m and not r['alive']]
            if v: out += '%12.4f (%d)  ' % (sum(r['ratio'] for r in v) / len(v), len(v))
            elif dead: out += '%12s (%d)  ' % ('dead', len(dead))
            else: out += '%18s' % '-'
        print(out)
    print()
table(hw, '== console: ratio to the VI off (mean over the alive passes; (n) = passes) ==')
table(ares, '== ares (series v13 harness): ratio to the VI off ==', use_alive=False)
print('== console / ares (alive rows only) ==')
print('%-15s' % 'case' + ''.join('%18s' % m for m in modes if m != 'vi_off'))
for c in cases:
    out = '%-15s' % c
    for m in modes:
        if m == 'vi_off': continue
        v = [r for r in hw if r['case'] == c and r['mode'] == m and r['alive']]
        a = [r for r in ares if r['case'] == c and r['mode'] == m]   # ares does not model the VI's slowdown of the CPU probe in every mode: its alive flag is ignored
        if v and a: out += '%18.4f' % ((sum(r['ratio'] for r in v) / len(v)) / (sum(r['ratio'] for r in a) / len(a)))
        else: out += '%18s' % '-'
    print(out)
print()
dead = [r for r in hw if not r['alive']]
print('dead rows (VI not fetching): %d of %d; attempts > 1: %d' % (len(dead), len(hw), sum(1 for r in hw if r['attempts'] > 1)))
for r in dead: print('  pass %d %-15s %-18s probe off %d before %d after %d vcur %d attempts %d' % (r['pas'], r['case'], r['mode'], r['probe_off'], r['before'], r['after'], r['vcur'], r['attempts']))
print('\nVI-off clock, console vs ares (clk):')
for c in cases:
    h = [r['clock'] for r in hw if r['case'] == c and r['mode'] == 'vi_off']; a = [r['clock'] for r in ares if r['case'] == c and r['mode'] == 'vi_off']
    if h and a: print('  %-15s console %8d  ares %8d  ratio %.3f' % (c, min(h), min(a), min(h) / min(a)))
