#!/usr/bin/env python3
"""games.py OUTDIR [OUTDIR...]: DK64 / BAR task logs taken in the harness (run_set.sh) against the console logs.
DK64: frame periods (next go - go) rounded to VI over the frames both logs hold (the game's frame delta: 2 = 30 fps, 3 = 20 fps).
BAR: frames and VI of the intro's segments (cut where no graphics task runs for more than 10 VI) and frames per 60 VI."""
import re, subprocess, sys, os, collections
F = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def frames(txt):
    rows = []
    for l in txt.splitlines():
        if re.match(r'^\s*\d+\s+\d+', l):
            r = l.split()
            try: rows.append((int(r[0]), int(r[1]), float(r[2]), float(r[6]), float(r[7])))
            except ValueError: pass
    return rows
def decode(dirn, srm): return frames(subprocess.run([sys.executable, F + '/' + dirn + '/decode_tasklog.py', srm], capture_output=True, text=True).stdout)
def dk_hist(rows, n):
    h = collections.Counter(min(5, max(1, round(r[4]))) for r in rows[:n] if r[4] == r[4])
    return h
def segs(rows):
    out = []; cur = []
    for r in rows:
        cur.append(r)
        if r[4] != r[4] or r[4] > 10: out.append(cur); cur = []
    if cur: out.append(cur)
    return [s for s in out if len(s) > 20]
def blocks(s):
    t0 = s[0][1]; b = collections.Counter((r[1] - t0) // 60 for r in s)
    return ' '.join('%3d' % b[i] for i in range(max(b) + 1))
hd = frames(open(F + '/hw/dk64_tasklog_hw_002_frames.txt').read())
hb = frames(open(F + '/hw/bar_tasklog_hw_005_normal_frames.txt').read())
for O in sys.argv[1:]:
    tag = os.path.basename(O.rstrip('/'))
    try:
        d = open(O + '/ram_dk', 'rb').read(); open(O + '/ares_dk.srm', 'wb').write(d[0x170000:0x178000])
        ad = decode('dk64_tasklog', O + '/ares_dk.srm')
        n = min(len(hd), len(ad)) - 1
        hh, ah = dk_hist(hd, n), dk_hist(ad, n)
        vh = sum(r[4] for r in hd[:n]); va = sum(r[4] for r in ad[:n])
        diff = sum(1 for i in range(n) if round(hd[i][4]) != round(ad[i][4]))
        print('%-10s DK64 %d frames: console delta 2/3/4+ = %d/%d/%d (%.0f VI) | ares %d/%d/%d (%.0f VI, %+.1f%%) | frames with a different delta %d' % (tag, n, hh[2], hh[3], hh[4] + hh[5], vh, ah[2], ah[3], ah[4] + ah[5], va, 100 * (va / vh - 1), diff))
    except Exception as e: print(tag, 'DK64 failed', e)
    try:
        d = open(O + '/ram_bar', 'rb').read(); open(O + '/ares_bar.srm', 'wb').write(d[0x710000:0x718000])
        ab = decode('bar_tasklog', O + '/ares_bar.srm')
        hs, as_ = segs(hb), segs(ab)
        for i in range(min(len(hs), len(as_), 2)):
            hv = hs[i][-1][1] - hs[i][0][1]; av = as_[i][-1][1] - as_[i][0][1]
            print('%-10s BAR seg%d: console %d frames in %d VI (%.3f VI/frame) | ares %d frames in %d VI (%.3f, %+.1f%%)' % (tag, i, len(hs[i]), hv, hv / len(hs[i]), len(as_[i]), av, av / len(as_[i]), 100 * ((av / len(as_[i])) / (hv / len(hs[i])) - 1)))
            print('           blocks hw : ' + blocks(hs[i])); print('           blocks ar : ' + blocks(as_[i]))
    except Exception as e: print(tag, 'BAR failed', e)
