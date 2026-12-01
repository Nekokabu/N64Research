#!/usr/bin/env python3
# task_timing v48: the cuts of v46 / v47 (segs_v47.txt), with chosen pieces cut again at every command.
# usage: make_segs.py cmdlog_full.txt segs_v47.txt   (cmdlog: "task address code clocks words..." from the harness's ARES_CMD_LOG=2)
# output: segs.h, segs.txt (piece, offsets, model clocks, commands, the v47 piece it belongs to, 1 if cut per command, code and first word of its first command)
import sys, collections
FINE = {"bar_f120": [16, 32, 38, 39, 42, 43, 46, 47, 51, 52, 53, 56, 57], "bar_f135": [10, 24, 33, 42, 45, 46, 49, 57, 61, 62], "bar_f146": [23, 40, 41, 43, 44, 60, 61],
        "bar_f262": [7, 8, 9, 13, 14, 41, 79], "bar_f300": [8, 9, 13, 69, 81]}
cmds = collections.defaultdict(list)
for l in open(sys.argv[1]):
    p = l.split(); cmds[p[0]].append((int(p[1], 16) - 0x500000, p[2], float(p[3]), p[4]))
coarse = collections.defaultdict(list)
for l in open(sys.argv[2]):
    f = l.split('\t'); coarse[f[0]].append((int(f[2]), int(f[3])))
h = open("segs.h", "w"); t = open("segs.txt", "w")
h.write("/* made by make_segs.py: byte offsets of the cuts in each task's RDP list (the last one = the list's Sync_Full) */\n")
for i, name in enumerate(FINE):
    L = cmds[name]; cuts = []
    for k, (a, b) in enumerate(coarse[name]):
        inside = [c for c in L if a <= c[0] < b]
        if k in FINE[name]:
            for c in inside: cuts.append((c[0], k, 1, c[2], 1, c[1], c[3]))
        else: cuts.append((a, k, 0, sum(c[2] for c in inside), len(inside), inside[0][1], inside[0][3]))
    end = coarse[name][-1][1]
    for j, c in enumerate(cuts):
        nxt = cuts[j + 1][0] if j + 1 < len(cuts) else end
        t.write(f"{name}\t{j}\t{c[0]}\t{nxt}\t{c[3]:.0f}\t{c[4]}\t{c[1]}\t{c[2]}\t{c[5]}\t{c[6]}\n")
    h.write(f"static const uint32_t seg_{i}[] = {{ " + ", ".join(str(c[0]) for c in cuts) + f", {end} }};\n")
    print(name, "pieces", len(cuts))
h.write("static const struct { const char *name; const uint32_t *b, *wait; int n; } segtab[] = {\n")
for i, name in enumerate(FINE): h.write(f'    {{ "{name}", seg_{i}, seg_{i}, (int)(sizeof seg_{i} / sizeof seg_{i}[0]) - 1 }},\n')
h.write("};\n")
