#!/usr/bin/env python3
"""task_timing v48: the RDP alone, the pieces of v47 that the model had short cut at every command (VI off).
usage: compare.py console.txt [ares_reference.txt] [v47 console.txt] [-v]
RDP clocks per piece = ticks x 4/3, mean of the runs, minus (sum of the pieces - whole list) / pieces of the same side.
Printed: per v47 piece that was cut up, the sum of its commands (console | ares) and the v47 console value of the whole piece;
per command code the totals; the 40 commands with the largest difference (-v: every command of the cut-up pieces)."""
import sys, os, collections
VI = 781250.0
args = [a for a in sys.argv[1:] if a != '-v']; verbose = '-v' in sys.argv
NAME = {0x08: 'tri', 0x09: 'tri z', 0x0a: 'tri tex', 0x0b: 'tri tex z', 0x0c: 'tri shade', 0x0d: 'tri shade z', 0x0e: 'tri shade tex', 0x0f: 'tri shade tex z', 0x24: 'tex rect', 0x25: 'tex rect flip', 0x26: 'Sync_Load', 0x27: 'Sync_Pipe',
        0x28: 'Sync_Tile', 0x29: 'Sync_Full', 0x2d: 'Set_Scissor', 0x2e: 'Set_Prim_Depth', 0x2f: 'Set_Other_Modes', 0x30: 'Load_TLUT', 0x32: 'Set_Tile_Size', 0x33: 'Load_Block', 0x34: 'Load_Tile', 0x35: 'Set_Tile', 0x36: 'Fill_Rectangle',
        0x37: 'Set_Fill_Color', 0x38: 'Set_Fog_Color', 0x39: 'Set_Blend_Color', 0x3a: 'Set_Prim_Color', 0x3b: 'Set_Env_Color', 0x3c: 'Set_Combine', 0x3d: 'Set_Texture_Image', 0x3e: 'Set_Z_Image', 0x3f: 'Set_Color_Image'}
def load(p):
    t, s = {}, {}
    for l in open(p, errors='replace'):
        f = l.rstrip('\n').split('\t')
        if f[0] == 'T' and len(f) > 8: t.setdefault((f[1], f[2], f[3]), []).append((int(f[5]), int(f[6])))
        if f[0] == 'S': s.setdefault(f[1], []).append((int(f[4]), [(int(e.split(':')[0]), int(e.split(':')[1]), int(e.split(':')[-1], 16)) for e in f[7:]]))
    return t, s
def read_segs(p):
    r = collections.defaultdict(list)
    for l in open(p):
        f = l.rstrip('\n').split('\t'); r[f[0]].append(f)
    return r
here = os.path.dirname(os.path.abspath(__file__))
segs = read_segs(os.path.join(here, 'segs.txt'))
def pieces(t, s, name):
    runs = [r for r in s.get(name, []) if len(r[1]) == r[0] + 1]
    key = (name, 'vi_off', 'idle+bigfifo+frozen')
    if not runs or key not in t: return None
    n = runs[0][0]; whole = min(x[1] for x in t[key]) * 4 / 3
    clk = [sum(r[1][k][0] for r in runs) / len(runs) * 4 / 3 for k in range(1, n + 1)]
    spr = [(max(r[1][k][0] for r in runs) - min(r[1][k][0] for r in runs)) * 4 / 3 for k in range(1, n + 1)]
    tm = [runs[0][1][k][1] - runs[0][1][k - 1][1] for k in range(1, n + 1)]
    over = (sum(clk) - whole) / n; fl = [e[2] for r in runs for e in r[1]]
    return [x - over for x in clk], spr, tm, whole, over, sum(1 for f in fl if f), sum(r[1][0][0] for r in runs) / len(runs) * 4 / 3
con, ar = load(args[0]), load(args[1]) if len(args) > 1 else None
old = load(args[2]) if len(args) > 2 else None
oldsegs = read_segs(os.path.join(here, 'segs_v47.txt')) if old else None
bycode = collections.defaultdict(lambda: [0, 0.0, 0.0]); top = []
for name in segs:
    c = pieces(con[0], con[1], name); a = pieces(ar[0], ar[1], name) if ar else None
    if not c: print('%s: no complete run on the console' % name); continue
    print('%s: %d pieces; whole list console %.0f%s clocks; a piece beyond its commands %.1f%s; Sync_Full alone %.0f%s; entries with a flag %d' % (name, len(c[0]), c[3], ' | ares %.0f (%+.2f%%)' % (a[3], (a[3] / c[3] - 1) * 100) if a else '',
          c[4], ' | %.1f' % a[4] if a else '', c[6], ' | %.0f' % a[6] if a else '', c[5]))
    if not a: continue
    o = pieces(old[0], old[1], name) if old else None
    grp = collections.defaultdict(list)
    for j, f in enumerate(segs[name]): grp[int(f[6])].append(j)
    print('  v47 piece  commands   console     ares   ares-console   console TMEM | ares loads   v47 console (whole piece)')
    for k in sorted(grp):
        js = grp[k]
        if segs[name][js[0]][7] != '1': continue
        cs, as_ = sum(c[0][j] for j in js), sum(a[0][j] for j in js)
        loads = sum(float(segs[name][j][4]) for j in js if int(segs[name][j][8], 16) in (0x30, 0x33, 0x34))
        print('  %9d  %8d  %8.0f %8.0f  %+7.0f (%+5.1f%%)  %8d | %8.0f   %s' % (k, len(js), cs, as_, as_ - cs, (as_ - cs) / max(cs, 1) * 100, sum(c[2][j] for j in js), loads, '%8.0f' % o[0][k] if o else ''))
        for j in js:
            code = int(segs[name][j][8], 16); b = bycode[code]; b[0] += 1; b[1] += c[0][j]; b[2] += a[0][j]
            top.append((a[0][j] - c[0][j], name, k, j, code, segs[name][j][9], c[0][j], a[0][j], c[1][j], c[2][j], int(segs[name][j][2])))
print('\nper command code (the cut-up pieces of all tasks): count, console mean, ares mean, sum of ares - console')
for code, b in sorted(bycode.items(), key=lambda x: x[1][2] - x[1][1]): print('  %02x %-17s %5d  %8.1f %8.1f  %+9.0f' % (code, NAME.get(code, ''), b[0], b[1] / b[0], b[2] / b[0], b[2] - b[1]))
print('\ncommands with the largest difference' if not verbose else '\nevery command of the cut-up pieces')
print('  task       v47 piece  piece  offset  code                first word        console (spread)     ares   ares-console   console TMEM')
for d, name, k, j, code, w, cc, aa, sp, tm, off in (sorted(top, key=lambda x: (x[1], x[3])) if verbose else sorted(top, key=lambda x: -abs(x[0]))[:40]):
    print('  %-10s %9d  %5d  %6d  %02x %-16s %s  %8.0f (%4.0f)  %8.0f  %+8.0f  %8d' % (name, k, j, off, code, NAME.get(code, ''), w, cc, sp, aa, d, tm))
