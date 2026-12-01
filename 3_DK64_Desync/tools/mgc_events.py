# mgc_events.py <video diffs .npz> <model task log>...: MGC 2011 demo, unmodified ROM. The demo's loading pauses and the
# picture on which the "@" appears beside the RETRO logo, from a recording of the console (tools/video_stream.py; the
# demo is interlaced, 59.94 fields a second, one picture a field) and from the model (headless with ARES_TASK_LOG=1:
# the "TASK start" lines), in VI counted from the start of the demo's first part.
#   video: a pause = 5 pictures and more that differ by less than 0.5 (0.7 for the long pause before the first part);
#          the "@" = the single picture that changes inside the still logo.
#   model: a pause = 5 VI and more between two frames; the "@" comes with the 245th frame of the logo part (the frame
#          from which the RSP takes 0.05 VI longer in the logger's logs of the console and of the model, tools/mgc_logo.py;
#          the picture changes there in the model, and the console's log has it 336.9 VI after the part's start, the
#          recording 337). Until 2026-11-29 this tool took the 272nd frame, which was wrong by 27 frames (31 VI).
import sys, re, gzip, numpy as np
def video(fn):
    d = np.load(fn); m = d['mad']
    def runs(thr, minlen, lo, hi):
        out = []; s = None
        for i in range(lo, hi):
            if m[i] < thr:
                if s is None: s = i
            else:
                if s is not None and i - s >= minlen: out.append((s, i - 1))
                s = None
        return out
    big = [r for r in runs(0.7, 30, 0, len(m)) if r[1] < len(m) // 3]
    start = big[-1][1] + 1                                  # the first picture after the last long still stretch of the titles
    p = runs(0.5, 5, start, len(m))
    still = [r for r in runs(0.7, 60, start, len(m))]       # the still logo: two stretches with the "@" between them
    at = next(a[1] + 1 for a, b in zip(still, still[1:]) if b[0] - a[1] <= 3)
    pauses = [r for r in p if r[1] < at - 60]
    return start, [r[1] + 1 for r in pauses], at
def model(fn):
    fr = []; last = None
    for l in (gzip.open(fn, 'rt', errors='replace') if fn.endswith('.gz') else open(fn, errors='replace')):
        g = re.match(r'TASK start #(\d+) type (\d+) gfx#(\d+) clock (\d+) vi (\d+) sync (\d+)', l)
        if g and g.group(2) == '1' and g.group(6) != last: fr.append(int(g.group(5))); last = g.group(6)
    gaps = [i + 1 for i, (a, b) in enumerate(zip(fr, fr[1:])) if b - a >= 5]
    start = next(i for i in gaps if fr[i] - fr[i - 1] >= 30)
    after = [i for i in gaps if i > start]
    logo = after[-1] if fr[after[-1]] - fr[after[-1] - 1] >= 12 else after[-2]
    logo = [i for i in after if fr[i] - fr[i - 1] >= 12][-1]
    return fr[start], [fr[i] for i in after if i <= logo], fr[logo + 244]
v = video(sys.argv[1]); cols = [('console', v)] + [(f.split('/')[-1], model(f)) for f in sys.argv[2:]]
print('VI from the start of the first part to the first frame after each pause, and to the "@"; (difference to the console)')
for name, (s, p, at) in cols:
    ev = [x - s for x in p] + [at - s]
    ref = [x - v[0] for x in v[1]] + [v[2] - v[0]]
    # the model has one pause more (5 VI at the start of the fourth part) that the recording does not show as a still stretch
    if len(ev) == len(ref) + 1: txt = [f'{ev[0]}', f'[{ev[1]}]'] + [f'{e}' for e in ev[2:]]; ev2 = [ev[0]] + ev[2:]
    else: txt = [f'{e}' for e in ev]; ev2 = ev
    print(f'{name:28s} start at {s:5d}   ' + '  '.join(txt) + '   (' + ' '.join(f'{a - b:+d}' for a, b in zip(ev2, ref)) + ')')
    seg = [b - a for a, b in zip([0] + ev2, ev2)]
    print(f'{"":28s} parts: ' + ' / '.join(str(x) for x in seg))
