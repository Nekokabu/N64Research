#!/usr/bin/env python3
# video_frames.py recording.mp4 out.txt: the pictures of a 60 fps recording of the console at which the game shows a new frame.
#   ffmpeg decodes to 480x270 grey; a picture is new when its mean absolute difference from the one before is above 0.1
#   (a digital capture: repeated pictures differ by less than 0.06, new ones by 0.18 and more).
# video_frames.py --scenes console.txt model.txt: runs of frames between pauses of 20 VI and more, with their frame counts.
import sys, subprocess, collections
import numpy as np
def scenes(fr):
    out = []; start = None; n = 0; c = collections.Counter()
    for a, b in zip(fr, fr[1:]):
        g = b - a
        if g >= 20:
            if start is not None and a - start >= 300: out.append((start, a, n, dict(c)))
            start = b; n = 0; c = collections.Counter()
        else:
            if start is None: start = a
            n += 1; c[min(g, 4)] += 1
    return [s for s in out if s[3].get(1, 0) < 0.5 * s[2]]
if sys.argv[1] == '--scenes':
    for fn in sys.argv[2:]:
        fr = [int(l) for l in open(fn) if l.strip() and not l.startswith('#')]
        print(fn)
        for s in scenes(fr): print(f'  {s[0]:5d}..{s[1]:5d}  {s[1] - s[0]:4d} VI  frames {s[2]:4d}  1/2/3/4 VI = {s[3].get(1, 0)}/{s[3].get(2, 0)}/{s[3].get(3, 0)}/{s[3].get(4, 0)}')
else:
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', sys.argv[1], '-vf', 'scale=480:270,format=gray', '-f', 'rawvideo', '-pix_fmt', 'gray', '-'], capture_output=True).stdout
    a = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 270, 480)
    m = a[::50].mean(axis=0); cols = np.where(m.mean(axis=0) > 8)[0]; rows = np.where(m.mean(axis=1) > 8)[0]
    b = a[:, rows.min() + 2:rows.max() - 2, cols.min() + 2:cols.max() - 2].astype(np.int16)
    mad = np.abs(b[1:] - b[:-1]).mean(axis=(1, 2))
    open(sys.argv[2], 'w').write('\n'.join(str(i + 1) for i in np.where(mad > 0.1)[0]) + '\n')
