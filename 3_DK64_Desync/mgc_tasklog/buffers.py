#!/usr/bin/env python3
"""buffers.py ARES.srm: frame time (graphics task go -> DP interrupt) of the MGC demo by the colour buffer the frame draws
into, console (../hw/mgc_tasklog_hw_001.srm) and ares. The demo uses 0x700000 / 0x500000 / 0x600000 in turn (frame 0 of
this log = list 3671 = 0x700000; ARES_IMG_LOG of the harness prints the buffers and the command buffer, 0x79xxxx). Each
frame is compared with the mean of its two neighbours, which draw the other two buffers, so the content cancels:
the column is 2/3 of that difference = the buffer's frames minus the mean of all three, in RDP clocks."""
import sys, io, contextlib, statistics as st
sys.path.insert(0, '.')
sys.argv = [sys.argv[0]] + (sys.argv[1:] or ['ares_v18_main.srm'])
with contextlib.redirect_stdout(io.StringIO()):
    import audio_split as A
VI_CLK = 62500000 * 1001 / 60000.0
def T(f): return (f['dp'] - f['go']) / A.VI if f['go'] and f['done'] and f['dp'] else None
names = {0: '0x700000', 1: '0x500000', 2: '0x600000'}
for lab, f0, f1 in [('part 4', 0, 1217), ('part 5', 1217, 1968), ('logo', 1968, 2233)]:
    for tag, fr in (('console', A.H), ('ares', A.A)):
        row = '%-7s %-8s' % (lab, tag)
        for m in (1, 2, 0):
            d = []
            for i in range(f0 + 1, f1 - 1):
                if i % 3 != m: continue
                a, b, c = T(fr[i - 1]), T(fr[i]), T(fr[i + 1])
                if a and b and c: d.append((b - (a + c) / 2) * 2 / 3 * VI_CLK)
            row += ' | %s %+7.0f +-%4.0f clk (%d)' % (names[m], st.mean(d), st.stdev(d) / len(d) ** .5, len(d))
        print(row)
