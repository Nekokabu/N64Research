#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v57, series F.
RDP clocks lost per SP DMA = (DPC_CLOCK - DPC_CLOCK of 'none' under the same VI) / transfers,
by megabyte of the transfer's RDRAM side, with the VI off, in the title's mode, and in the title's mode
with the VI showing the megabyte the DMA uses. Rows whose VI could not be confirmed running are marked '!'."""
import sys, collections
def load(p):
    none, rows, order = {}, collections.OrderedDict(), []
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] != 'F' or len(f) < 12: continue
        lst, vi, cond, place, clock, ops, att = f[1], f[2], f[3], f[4], int(f[7]), int(f[8]), int(f[11])
        if cond == 'none': none[lst, vi] = clock; continue
        rows[lst, cond, place, vi] = ((clock - none[lst, vi]) / ops if ops else 0.0, att)
        if (lst, cond, place) not in order: order.append((lst, cond, place))
    return none, rows, order
hw = load(sys.argv[1]); ar = load(sys.argv[2]) if len(sys.argv) > 2 else None
def cell(d, k):
    if d is None or k not in d[1]: return '     -'
    v, att = d[1][k]; return '%6.1f%s' % (v, '' if att else '!')
last = None
for lst, cond, place in hw[2]:
    if lst != last:
        last = lst
        print('== %s: list VI on / off x%.4f' % (lst, hw[0].get((lst, 'game'), 0) / hw[0][lst, 'vi_off']))
        print('   %-20s %-10s | VI off: console (ares) | game VI: console (ares) | game / off | VI shows the DMA megabyte: console (ares)' % ('condition', 'megabyte'))
    o, g, m = (lst, cond, place, 'vi_off'), (lst, cond, place, 'game'), (lst, cond, place, 'game_vi_dma_mib')
    r = 'x%.2f' % (hw[1][g][0] / hw[1][o][0]) if g in hw[1] and o in hw[1] and hw[1][o][0] > 0 else '-'
    print('   %-20s %-10s | %s (%s)        | %s (%s)          | %-10s | %s (%s)' % (cond, place, cell(hw, o), cell(ar, o), cell(hw, g), cell(ar, g), r, cell(hw, m), cell(ar, m)))
