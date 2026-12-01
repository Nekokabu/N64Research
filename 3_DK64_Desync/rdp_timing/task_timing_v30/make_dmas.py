#!/usr/bin/env python3
"""make_dmas.py harness_stderr OUTDIR [overhead iter]: the replay tables of task_timing v22.
The stderr of the harness running task_timing v21 with ARES_TASK_LOG=1 ARES_DMA_LOG=1 holds, for every run of a task,
its SP DMA transfers (DMALOG address, length register, write, RDP clocks since the previous transfer ended, RDP frozen).
The first run of each dump with the 1 MiB FIFO and the RDP frozen (the RSP alone) becomes <dump>.dmas:
big-endian pairs (bit 31 write | address, (length - 1) << 16 | delay iterations), transfers over 1008 bytes split."""
import sys, struct
NAMES = ['bar_s1716', 'bar_s1727', 'bar_s1745', 'bar_s1767', 'bar_s1772', 'bar_s1905']
OVERHEAD = float(sys.argv[3]) if len(sys.argv) > 3 else 13.0   # RSP cycles from the end of a transfer to the start of the next with no delay
ITER = float(sys.argv[4]) if len(sys.argv) > 4 else 2.0         # RSP cycles per delay iteration
segs, cur = [], None
for l in open(sys.argv[1], errors='replace'):
    if l.startswith('TASK start'): cur = []; segs.append(cur)
    elif l.startswith('DMALOG') and cur is not None:
        f = l.split(); cur.append((int(f[1], 16), int(f[2]), int(f[3]), int(f[4]), int(f[5])))
frozen = [s for s in segs if s and s[0][4]]
per = len(frozen) // len(NAMES)
for n, name in enumerate(NAMES):
    s = frozen[n * per]; out = []; nt = 0
    for i, (addr, length, write, gap, _) in enumerate(s):
        it = 0 if i == 0 else max(0, round((gap - OVERHEAD) / ITER))
        while it > 0xFFFF: out.append((0x40000000 | 0x00000008, 0xFFFF)); it -= 0xFFFF + int(OVERHEAD / ITER)   # a pause longer than the field: delay-only entries
        it = max(it, 0)
        size = (length | 7) + 1
        while size > 0:
            piece = min(size, 1008)
            out.append(((0x80000000 if write else 0) | addr, (piece - 1) << 16 | it)); nt += 1
            addr += piece; size -= piece; it = 0
    open('%s/%s.dmas' % (sys.argv[2], name), 'wb').write(b''.join(struct.pack('>II', a, b) for a, b in out))
    print(name, len(s), 'transfers ->', nt, 'entries', len(out), 'bytes', sum((x[1] | 7) + 1 for x in s), 'writes', sum(x[2] for x in s), 'RSP cycles between transfers', sum(x[3] for x in s[1:]))
