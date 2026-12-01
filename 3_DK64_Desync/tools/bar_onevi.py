# bar_onevi.py <console frames> <model frames> [frames [window]]: Beetle Adventure Racing, in-game logger: along a scene
# (the first <frames> frames of the console's log, default 400 = scene 3 of bar_tasklog7_s3), in windows of <window> VI
# (default 64): how many frames there are, how many take one VI, and the dp time (task start to DP interrupt, VI) of the
# one-VI and of the longer frames, console and model. A frame takes one VI when its DP interrupt comes before the next
# vertical interrupt (about 0.91 VI after the task's start) and the CPU has the next list ready.
import sys, numpy as np
def load(fn):
    R = []
    for l in open(fn):
        f = l.split()
        if l.startswith('#') or len(f) < 9: continue
        R.append((int(f[1]), float(f[2]), float(f[6]), float(f[7])))   # start VI, go->done, dp-go, next_go-go
    v0 = R[0][0]
    return [(r[0] - v0,) + r[1:] for r in R]
c = load(sys.argv[1]); m = load(sys.argv[2]); nfr = int(sys.argv[3]) if len(sys.argv) > 3 else 400; win = int(sys.argv[4]) if len(sys.argv) > 4 else 64
end = c[nfr - 1][0] + 1
def s(x):
    one = [r for r in x if r[3] < 1.5]; two = [r for r in x if r[3] >= 1.5]
    f = lambda v: f'{np.mean(v):.3f}' if v else '  -  '
    return f'frames {len(x):3d}  one VI {len(one):3d}  dp {f([r[2] for r in one])} (rsp {f([r[1] for r in one])})  longer: dp {f([r[2] for r in two])}'
tot = [0, 0]
for lo in range(0, end, win):
    cc = [r for r in c if lo <= r[0] < min(lo + win, end)]; mm = [r for r in m if lo <= r[0] < min(lo + win, end)]
    tot[0] += sum(1 for r in cc if r[3] < 1.5); tot[1] += sum(1 for r in mm if r[3] < 1.5)
    print(f'VI {lo:4d}  console {s(cc)}\n         model   {s(mm)}')
print('one-VI frames: console', tot[0], 'model', tot[1])
