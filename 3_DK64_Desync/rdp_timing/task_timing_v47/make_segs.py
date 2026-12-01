#!/usr/bin/env python3
# task_timing v46 / v47: cut each task's RDP list into pieces of about equal model time.
# input: the series v29 harness's per-command log of task_timing v45 (ARES_CMD_LOG=1: "CMD address code clocks word"),
# three identical lists per task (the +bigfifo+frozen runs); output: segs.h and segs.txt (piece, offsets, model clocks, commands)
import sys
NAMES = ["bar_s1716", "bar_f120", "bar_f135", "bar_f146", "bar_f152", "bar_f214", "bar_f245", "bar_f262", "bar_f300"]
PIECES = 100
LEN = {**{c: 1 for c in range(64)}, 0x08: 4, 0x09: 6, 0x0a: 12, 0x0b: 14, 0x0c: 12, 0x0d: 14, 0x0e: 20, 0x0f: 22, 0x24: 2, 0x25: 2}
lists, cur = [], []
for l in open(sys.argv[1]):
    p = l.split()
    cur.append((int(p[1], 16) - 0x500000, int(p[2], 16), float(p[3]), p[4]))
    if int(p[2], 16) == 0x29: lists.append(cur); cur = []
assert len(lists) == 3 * len(NAMES), len(lists)
h = open("segs.h", "w"); t = open("segs.txt", "w")
h.write("/* made by make_segs.py: byte offsets of the cuts in each task's RDP list (the last one = the list's Sync_Full) */\n")
for i, name in enumerate(NAMES):
    L = lists[3 * i]
    assert [c[:2] for c in L] == [c[:2] for c in lists[3 * i + 1]]
    off = 0
    for o, code, cost, w in L: assert o == off, (name, o, off); off += 8 * LEN[code]
    total = sum(c[2] for c in L[:-1]); step = total / PIECES
    cuts, costs, acc, k0 = [0], [], 0.0, 0
    for k, (o, code, cost, w) in enumerate(L[:-1]):
        acc += cost
        if acc >= step and k + 1 < len(L) - 1:
            cuts.append(L[k + 1][0]); costs.append(acc); t.write(f"{name}\t{len(cuts) - 2}\t{cuts[-2]}\t{cuts[-1]}\t{acc:.0f}\t{k + 1 - k0}\n"); acc = 0.0; k0 = k + 1
    cuts.append(L[-1][0]); costs.append(acc); t.write(f"{name}\t{len(cuts) - 2}\t{cuts[-2]}\t{cuts[-1]}\t{acc:.0f}\t{len(L) - 1 - k0}\n")
    h.write(f"static const uint32_t seg_{i}[] = {{ " + ", ".join(str(c) for c in cuts) + " };\n")
    # v47: how long to wait for a piece without touching the bus: the model's clocks as COP0 ticks (x 3/4), plus a quarter, plus 2000
    h.write(f"static const uint32_t seg_wait_{i}[] = {{ " + ", ".join(str(int(c * 0.75 * 1.25) + 2000) for c in costs) + " };\n")
    print(name, "commands", len(L), "bytes", off, "model clocks", round(total), "pieces", len(cuts) - 1)
h.write("static const struct { const char *name; const uint32_t *b, *wait; int n; } segtab[] = {\n")
for i, name in enumerate(NAMES): h.write(f'    {{ "{name}", seg_{i}, seg_wait_{i}, (int)(sizeof seg_{i} / sizeof seg_{i}[0]) - 1 }},\n')
h.write("};\n")
