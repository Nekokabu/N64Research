#!/usr/bin/env python3
# task_timing v49: the cuts of v46 / v47 (segs_v47.txt), with chosen pieces cut into units = a primitive (triangle, rectangle,
# texture load) with the state commands in front of it, three ways: every unit alone; in pairs (0,1) (2,3) ...; in pairs (0) (1,2) (3,4) ...
# usage: make_segs.py cmdlog_full.txt segs_v47.txt   (cmdlog: "task address code clocks words..." from the harness's ARES_CMD_LOG=2)
# output: segs.h, segs.txt (variant, task, piece, offsets, the v47 piece, units in it (0 = an uncut v47 piece), index of its first unit,
#         then per unit: offset of its primitive, code, first word)
import sys, collections
FINE = {"bar_f120": [16, 20, 30, 32, 38, 39, 42, 43, 46, 47, 51, 52, 53, 56, 57, 60, 70], "bar_f135": [10, 20, 24, 33, 42, 45, 46, 49, 50, 57, 61, 62, 70], "bar_f146": [20, 23, 40, 41, 43, 44, 50, 60, 61, 70],
        "bar_f262": [7, 8, 9, 13, 14, 20, 41, 50, 79], "bar_f300": [8, 9, 13, 20, 50, 69, 81]}
PRIM = set(range(8, 16)) | {0x24, 0x25, 0x36, 0x30, 0x33, 0x34}
cmds = collections.defaultdict(list)
for l in open(sys.argv[1]):
    p = l.split(); cmds[p[0]].append((int(p[1], 16) - 0x500000, int(p[2], 16), float(p[3]), p[4]))
coarse = collections.defaultdict(list)
for l in open(sys.argv[2]):
    f = l.split('\t'); coarse[f[0]].append((int(f[2]), int(f[3])))
h = open("segs.h", "w"); t = open("segs.txt", "w")
h.write("/* made by make_segs.py: byte offsets of the cuts in each task's RDP list (the last one = the list's Sync_Full); three variants x five tasks */\n")
names = list(FINE)
for v in range(3):
    for i, name in enumerate(names):
        L = cmds[name]; pieces = []; uid = 0
        for k, (a, b) in enumerate(coarse[name]):
            if k not in FINE[name]: pieces.append((a, k, [])); continue
            units, start = [], None       # (start offset, primitive offset, code, word)
            for c in [c for c in L if a <= c[0] < b]:
                if start is None: start = c[0]
                if c[1] in PRIM: units.append((start, c[0], c[1], c[3])); start = None
            if start is not None: units.append((start, start, 0, '0'))   # state commands after the last primitive
            assert units[0][0] == a
            groups = [[u] for u in units] if v == 0 else [units[j:j + 2] for j in range(0, len(units), 2)] if v == 1 else [units[:1]] + [units[j:j + 2] for j in range(1, len(units), 2)]
            for g in groups: pieces.append((g[0][0], k, [(uid + n, u) for n, u in enumerate(g)])); uid += len(g)
        end = coarse[name][-1][1]
        for j, p in enumerate(pieces):
            nxt = pieces[j + 1][0] if j + 1 < len(pieces) else end
            t.write(f"{v}\t{name}\t{j}\t{p[0]}\t{nxt}\t{p[1]}\t{len(p[2])}\t" + "\t".join(f"{n}:{u[1]}:{u[2]:02x}:{u[3]}" for n, u in p[2]) + "\n")
        h.write(f"static const uint32_t seg_{v}_{i}[] = {{ " + ", ".join(str(p[0]) for p in pieces) + f", {end} }};\n")
        print(v, name, "pieces", len(pieces), "units", uid)
h.write("static const struct { const char *name; const uint32_t *b, *wait; int n; } segtab[] = {\n")
for v in range(3):
    for i, name in enumerate(names): h.write(f'    {{ "{name}", seg_{v}_{i}, seg_{v}_{i}, (int)(sizeof seg_{v}_{i} / sizeof seg_{v}_{i}[0]) - 1 }},\n')
h.write("};\n")
