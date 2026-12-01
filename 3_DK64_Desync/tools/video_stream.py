# video_stream.py recording.mp4 out.npz: per picture of the recording the mean absolute difference from the picture before
# (480x270 grey, cropped to the picture area) and the mean brightness; streaming (a long 1080p recording does not fit in memory)
import sys, subprocess, numpy as np
fn, out = sys.argv[1], sys.argv[2]
W, H = 480, 270
def pipe(vf):
    return subprocess.Popen(['ffmpeg', '-v', 'error', '-i', fn, '-vf', vf, '-f', 'rawvideo', '-pix_fmt', 'gray', '-'], stdout=subprocess.PIPE)
p = pipe(f"select='not(mod(n,50))',scale={W}:{H},format=gray"); raw = p.stdout.read(); p.wait()
a = np.frombuffer(raw, dtype=np.uint8).reshape(-1, H, W); m = a.mean(axis=0)
cols = np.where(m.mean(axis=0) > 8)[0]; rows = np.where(m.mean(axis=1) > 8)[0]
r0, r1, c0, c1 = rows.min() + 2, rows.max() - 2, cols.min() + 2, cols.max() - 2
p = pipe(f"scale={W}:{H},format=gray"); mad = []; bright = []; prev = None
while True:
    b = p.stdout.read(W * H)
    if len(b) < W * H: break
    f = np.frombuffer(b, dtype=np.uint8).reshape(H, W)[r0:r1, c0:c1].astype(np.int16)
    bright.append(f.mean())
    mad.append(0.0 if prev is None else np.abs(f - prev).mean())
    prev = f
p.wait()
np.savez(out, mad=np.array(mad), bright=np.array(bright), crop=np.array([r0, r1, c0, c1]))
print(len(mad), 'pictures, crop rows', r0, r1, 'cols', c0, c1)
