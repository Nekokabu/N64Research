#!/usr/bin/env python3
# BAR logger v6: the stretch "audio task done -> graphics task loaded -> go" split at the logger's new points.
#   python3 tools/bar_events6.py console.srm [model.srm]      (ticks of Count; 1 tick = 2 CPU cycles)
import sys, statistics as st
sys.path.insert(0, 'bar_tasklog'); sys.path.insert(0, '.')
import decode_tasklog as D
NAMES = ['audio done (SP event) -> dispatch', 'dispatch -> eret (context restored)', 'eret -> osWritebackDCacheAll', 'osWritebackDCacheAll', 'its return -> osSpTaskLoad', 'osSpTaskLoad -> go', 'audio done -> osSpTaskLoad']
def analyse(path, nframes=120):
    s, c, ent = D.load(path)
    out = [[] for _ in NAMES]; other = {'every osWritebackDCacheAll': [], 'every dispatch -> eret': []}
    frames = 0; i = 0; last6 = None; last80 = None
    for j, (t, k, p) in enumerate(ent):
        if k == 6: last6 = t
        elif k == 7 and last6 is not None: other['every dispatch -> eret'].append(t - last6); last6 = None
        elif k == 8 and p == 0: last80 = t
        elif k == 8 and p == 1 and last80 is not None: other['every osWritebackDCacheAll'].append(t - last80); last80 = None
    while i < len(ent) and frames < nframes:
        t, k, p = ent[i]
        if k == 1 and not (p & 1) and p >> 8 == 1: frames += 1
        if k == 3 and p >> 8 == 4 and (p >> 5) & 3 == 2:          # SP event, the task loaded last was the audio task
            want = [(6, None), (7, None), (8, 0), (8, 1), (1, None), (2, None)]; ts = [t]; j = i + 1; ok = True
            for wk, wp in want:
                while j < len(ent) and not (ent[j][1] == wk and (wp is None or ent[j][2] == wp)):
                    if ent[j][1] == 3: ok = False          # another interrupt in between: not this shape
                    j += 1
                if j >= len(ent) or not ok: ok = False; break
                ts.append(ent[j][0]); j += 1
            if ok and ts[5] - ts[0] < 0.05 * D.VI_TICKS:
                for n in range(6): out[n].append(ts[n + 1] - ts[n])
                out[6].append(ts[5] - ts[0])
        i += 1
    return out, other
def f(v): return 'n %4d mean %7.0f med %7.0f' % (len(v), st.mean(v), st.median(v)) if v else 'n    0'
a, ao = analyse(sys.argv[1]); b, bo = analyse(sys.argv[2]) if len(sys.argv) > 2 else (None, None)
print('ticks of Count: console' + (' | model | model - console' if b else ''))
for n, name in enumerate(NAMES):
    line = '  %-38s %s' % (name, f(a[n]))
    if b: line += ' | %s | %+6.0f (%+.1f%%)' % (f(b[n]), st.mean(b[n]) - st.mean(a[n]), (st.mean(b[n]) / st.mean(a[n]) - 1) * 100) if a[n] and b[n] else ' | ' + f(b[n])
    print(line)
for name in ao:
    line = '  %-38s %s' % (name, f(ao[name]))
    if b: line += ' | %s | %+6.0f (%+.1f%%)' % (f(bo[name]), st.mean(bo[name]) - st.mean(ao[name]), (st.mean(bo[name]) / st.mean(ao[name]) - 1) * 100) if ao[name] and bo[name] else ''
    print(line)
