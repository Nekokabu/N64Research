import sys, statistics as st
sys.path.insert(0, '.')
import decode_tasklog as D
VI = D.VI_TICKS
def analyse(path):
    start_vi, c0, ent = D.load(path)
    frames = []; fr = None; last_vi = None; yield_ack = None
    for t, kind, p in ent:
        if kind == 1:
            if (p >> 8) == 1 and not (p & 1):
                if fr: frames.append(fr)
                fr = dict(go=None, done=None, dp=None, a_tail=[], a_rsp=[], seg_open=False)
        elif kind == 2 and fr:
            if fr['go'] is None: fr['go'] = t
            fr['seg_open'] = True
        elif kind == 3 and fr:
            ev = p >> 8; ex = p & 0xFF
            if ev == 7: last_vi = t
            elif ev == 4:
                typ = (ex >> 5) & 3; e = ex & 0x1F
                if typ == 2:
                    if fr['done'] is None and yield_ack is not None: fr['a_rsp'].append((t - yield_ack, t - last_vi if last_vi else 0)); yield_ack = None
                    elif last_vi is not None: fr['a_tail'].append((t - last_vi, t <= (fr['dp'] or 1e30)))
                elif typ == 1 and fr['seg_open']:
                    fr['seg_open'] = False
                    if e & 0x08: yield_ack = t
                    elif fr['done'] is None: fr['done'] = t
            elif ev == 9 and fr['dp'] is None and fr['go'] is not None: fr['dp'] = t
    return frames
def summ(frames, f0, f1):
    fs = [f for f in frames[f0:f1] if f['go'] and f['done'] and f['dp']]
    by = {}
    for f in fs: by.setdefault((len(f['a_rsp']), len(f['a_tail'])), []).append(((f['done'] - f['go']) / VI, (f['dp'] - f['done']) / VI))
    ar = [a[0] / VI for f in fs for a in f['a_rsp']]; at = [a[0] / VI for f in fs for a in f['a_tail']]
    return len(fs), st.mean((f['done'] - f['go']) / VI for f in fs), st.mean((f['dp'] - f['done']) / VI for f in fs), len(ar), st.mean(ar) if ar else 0, len(at), st.mean(at) if at else 0, by
H = analyse('../hw/mgc_tasklog_hw_001.srm'); A = analyse(sys.argv[1] if len(sys.argv) > 1 else 'ares_v13_main.srm')
for lab, f0, f1 in [('part4', 0, 1217), ('part5', 1217, 1968), ('logo', 1968, 2233)]:
    res = {}
    for tag, fr in (('hw  ', H), ('ares', A)):
        n, rsp, tail, nr, dr, nt, dt, by = res[tag] = summ(fr, f0, f1)
        print('%s %s frames %d  gfx go->done %.4f  tail %.4f | audio while gfx RSP (yield ack -> audio done): %d x %.4f VI | audio in tail (VI irq -> audio done): %d x %.4f VI' % (lab, tag, n, rsp, tail, nr, dr, nt, dt))
    keys = sorted(set(res['hw  '][7]) | set(res['ares'][7]))
    for k in keys:
        h = res['hw  '][7].get(k, []); a = res['ares'][7].get(k, [])
        if len(h) > 20 and len(a) > 20:
            print('    (audio in rsp, in tail)=%s: hw %4d frames rsp %.4f tail %.4f sum %.4f | ares %4d frames rsp %.4f tail %.4f sum %.4f | sum diff %+.4f' % (k, len(h), st.mean(x[0] for x in h), st.mean(x[1] for x in h), st.mean(x[0]+x[1] for x in h), len(a), st.mean(x[0] for x in a), st.mean(x[1] for x in a), st.mean(x[0]+x[1] for x in a), st.mean(x[0]+x[1] for x in a) - st.mean(x[0]+x[1] for x in h)))
