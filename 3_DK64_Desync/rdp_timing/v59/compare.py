#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v59, series H.
RDP clocks lost per CPU cache line transfer (data fill 'chase', instruction fill 'icache', random store 'rwrite')
by where the transfer is: a megabyte the list does not use, the megabyte of the command list, of the colour buffer,
of the depth buffer; VI off, the title's VI mode, and that mode with the VI showing the load's megabyte.
Rows whose VI could not be confirmed running are marked '!'."""
import sys, collections
def load(p):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'H' or len(f) < 12: continue
        d[f[1], f[2], f[3], f[4]] = (float(f[9]), int(f[7]), int(f[11]))
    return d
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else {}
def cell(d, k):
    if k not in d: return '     -'
    return '%5.1f%s' % (d[k][0], ' ' if d[k][2] else '!')
lists = []
for k in hw:
    if k[0] not in lists: lists.append(k[0])
for li in lists:
    off = hw.get((li, 'vi_off', 'none', '-')); on = hw.get((li, 'game', 'none', '-'))
    print('== %s: list VI on / off x%.4f%s' % (li, on[1] / off[1] if on and off else 0, '' if not on or on[2] else '  ** VI NOT RUNNING in the game rows **'))
    print('   load    megabyte   | VI off: console (ares) | game VI: console (ares) | VI shows the load megabyte: console (ares)')
    for c in ('chase', 'icache', 'rwrite'):
        for pl in ('other_mib', 'list_mib', 'color_mib', 'depth_mib'):
            print('   %-7s %-10s | %s (%s)        | %s (%s)         | %s (%s)' % (c, pl, cell(hw, (li, 'vi_off', c, pl)), cell(ar, (li, 'vi_off', c, pl)), cell(hw, (li, 'game', c, pl)), cell(ar, (li, 'game', c, pl)),
                  cell(hw, (li, 'game_vi_load_mib', c, pl)), cell(ar, (li, 'game_vi_load_mib', c, pl))))
