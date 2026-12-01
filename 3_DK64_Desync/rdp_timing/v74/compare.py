#!/usr/bin/env python3
"""compare.py console.txt [ares.txt]: rdp_timing v74, series C (the place of the CPU's transfers: megabyte or RDRAM chip of 2 MiB).
RDP clocks lost per CPU cache line fill, read from DPC_PIPEBUSY on the console (it stops with the RDP) and from DPC_CLOCK in ares
(ares does not count DPC_PIPEBUSY). Columns: megabyte 1 (chip 0, nothing of the RDP's), 2 (chip 1, beside the colour buffer),
3 (colour buffer), 4 (depth buffer), 5 (chip 2, beside the depth buffer), 6 (chip 3, beside the command list), 7 (command list).
If the place acts per megabyte, columns 1, 2, 5 and 6 are equal; if per chip, 2 follows 3, 5 follows 4 and 6 follows 7."""
import sys, collections
def load(p, col):
    d = collections.OrderedDict()
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'C' and len(f) >= 9 and f[4].isdigit():
            d.setdefault((f[1], f[3]), collections.OrderedDict())[f[2]] = float(f[col])
    return d
hw = load(sys.argv[1], 8); ar = load(sys.argv[2], 6) if len(sys.argv) > 2 else {}
print('== list, load | console (DPC_PIPEBUSY): megabyte 1 2 3 4 5 6 7 | minus megabyte 1: 2 3 4 5 6 7 | ares (DPC_CLOCK): 1 2 3 4 5 6 7')
for (n, c), v in hw.items():
    if c == 'none': continue
    x = list(v.values()); a = list(ar.get((n, c), {}).values())
    print('   %-22s %-6s | %s | %s | %s' % (n, c, ' '.join('%5.2f' % t for t in x), ' '.join('%+5.2f' % (t - x[0]) for t in x[1:]), ' '.join('%5.2f' % t for t in a)))
last = [l.rstrip('\n') for l in open(sys.argv[1], errors='replace') if l.strip()][-1]
print('== last line of the console file: ' + last[:120])
