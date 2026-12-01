#!/usr/bin/env python3
"""make_cpu.py TRACE.cpu OUT.cpu: a CPU bus trace of the harness (ARES_CPU_TRACE: big-endian pairs of bus clock units
since the task's start and kind << 28 | charged << 27 | address) as the table task_timing v38 replays: pairs of
COP0 Count ticks since the go (units / 4) and kind << 28 | address; transfers in megabyte 4 and above are dropped
(the ROM's own megabytes); a zero pair ends the table."""
import sys, struct
d = open(sys.argv[1], 'rb').read(); n = len(d) // 8
rec = struct.unpack('>%dI' % (2 * n), d)
out = []
for t, a in zip(rec[0::2], rec[1::2]):
    ad = a & 0x7FFFF0
    if ad >> 20 >= 4: continue
    out += [t // 4, (a >> 28) << 28 | ad]
out += [0, 0]
open(sys.argv[2], 'wb').write(struct.pack('>%dI' % len(out), *out))
print(sys.argv[2], len(out) // 2 - 1, 'transfers, last at', out[-4] if len(out) > 2 else 0, 'ticks')
