#!/usr/bin/env python3
"""make_dmas91.py harness_stderr OUTDIR: the replay tables of task_timing v91, from the stderr of the harness running
task_timing v90 with ARES_TASK_LOG=1 ARES_DMA_LOG=1 (lines TASK start and DMALOG). The first run of each dump with the
1 MiB FIFO in megabyte 5 and the RDP frozen becomes <dump>.dmas (format: see task_timing_v22/make_dmas.py; a pause =
19 RSP cycles + 3 a delay iteration)."""
import sys, struct
NAMES = ['bar_s1716', 'bar_h2414', 'bar_g2760', 'bar_g3395']; OVERHEAD = 19.0; ITER = 3.0
segs, cur = [], None
for l in open(sys.argv[1], errors='replace'):
    if l.startswith('TASK start'): cur = []; segs.append(cur)
    elif l.startswith('DMALOG') and cur is not None:
        f = l.split(); cur.append((int(f[1], 16), int(f[2]), int(f[3]), int(f[4]), int(f[5])))
frozen = [s for s in segs if s and s[0][4]]
for n, name in enumerate(NAMES):
    s = frozen[n * 6]; out = []; nt = 0   # v90: six frozen runs a dump with the VI off (m5, m4, frame buffer; two runs each)
    for i, (addr, length, write, gap, _) in enumerate(s):
        it = 0 if i == 0 else max(0, round((gap - OVERHEAD) / ITER))
        while it > 0xFFFF: out.append((0x40000000 | 8, 0xFFFF)); it -= 0xFFFF + int(OVERHEAD / ITER)
        it = max(it, 0); size = (length | 7) + 1
        while size > 0:
            piece = min(size, 1008)
            out.append(((0x80000000 if write else 0) | addr, (piece - 1) << 16 | it)); nt += 1
            addr += piece; size -= piece; it = 0
    open('%s/%s.dmas' % (sys.argv[2], name), 'wb').write(b''.join(struct.pack('>II', a, b) for a, b in out))
    print(name, len(s), 'transfers ->', nt, 'entries', len(out))
